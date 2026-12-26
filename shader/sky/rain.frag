#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "sky_common.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;
layout(binding = 2) uniform sampler2D roofMap;

layout(location = 0) out vec4 outColor;

#define CLOUD_SHADOW_MAP
#include "cloud_deck.glsl"
#include "lighting/wetness.glsl"

// Rain as streaks on cylinders around the camera, near ones wide and few, far ones thin and many. The idea of drawing
// rain on a shape that travels with the camera is from Wang & Wade, "Rendering Falling Rain and Snow", SIGGRAPH 2004
// Sketches, doi:10.1145/1186223.1186241; the streaks here are procedural instead of textures.
const int   Layers     = 6;
const float DropSpeed  = 900.0; // cm per second, about what a raindrop reaches
const float Column     = 14.0;  // cm between two possible streaks on a cylinder
const float CellHeight = 260.0;
const float BowLight   = 0.05;  // share of the sun light the bow sends to the eye, set by eye

float hash(vec2 p) {
  uvec2 q = uvec2(ivec2(p));
  uint  h = q.x*73856093u ^ q.y*19349663u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)/65535.0;
  }

// How many meters of the way along a view ray lie in the rain under the shower cloud, up to far (m). The rain lags
// half a radius behind its cloud (Weather::showerAt)
float showerPath(vec3 view, float far) {
  if(scene.showerFall.x<=0.0)
    return 0.0;
  const vec2  k    = vec2(0.65, 1.0)/(1.2*max(scene.shower.z, 1.0));
  const vec2  o    = -(scene.shower.xy - vec2(0.0, 0.5*scene.shower.z))*k;
  const vec2  d    = view.xz*k;
  const float a    = max(dot(d,d), 1e-12);
  const float b    = dot(o,d);
  const float disc = b*b - a*(dot(o,o) - 1.0);
  if(disc<=0.0)
    return 0.0;
  // it falls from the base of the cloud
  far = min(far, CloudDeckHeight/max(view.y, 0.01));
  const float t0 = max((-b - sqrt(disc))/a, 0.0);
  const float t1 = min((-b + sqrt(disc))/a, far);
  return max(t1-t0, 0.0);
  }

// Nothing falls under a roof or under rock: 1 for a place in the open air. p: cm, in the world
float airOpen(vec3 p) {
  float roof = 0.0;
  return openSky(p.xz, p.y, 0.0, roof);
  }

// The rainbow: sunlight turned back by the drops, at a fixed angle from the point opposite the sun. Primary bow at
// about 42 degrees (40.6 blue to 42.5 red, red outside), the fainter secondary at 50 to 53 with the colours the other
// way round, and between them Alexander's dark band. Angles as given in https://en.wikipedia.org/wiki/Rainbow
// rgb: light per unit of sun light, a: how much the band darkens
float bowRing(float angle, float at, float width) {
  const float x = (angle-at)/width;
  return exp(-x*x);
  }

vec4 rainbow(float angle) {
  if(angle>58.0)
    return vec4(0);
  vec3 ret = vec3(bowRing(angle, 42.3, 0.6), bowRing(angle, 41.5, 0.6), bowRing(angle, 40.7, 0.6));
  ret += 0.3*vec3(bowRing(angle, 50.6, 0.9), bowRing(angle, 51.7, 0.9), bowRing(angle, 52.9, 0.9));
  // All of the sky inside the primary is brighter: the drops there still send light back once reflected, none does
  // that between the two bows. Most of it just inside the bow
  ret += vec3(0.22)*mix(0.55, 1.0, smoothstep(10.0, 40.0, angle))*(1.0 - smoothstep(40.0, 41.5, angle));
  const float band = smoothstep(42.8, 44.5, angle)*(1.0 - smoothstep(48.0, 49.8, angle));
  return vec4(ret, band);
  }

void main() {
  const float rain = scene.weather.x;
  if(rain<=0.001 && scene.showerFall.x<=0.0 && scene.showerFall.z<=0.0)
    discard;

  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const float z     = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  // from the camera: differences of places in the world jump by a pixel
  const vec4  near4 = scene.viewProjectLwcInv*vec4(ndc, 0.0, 1.0);
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, z,   1.0);
  const vec3  near  = near4.xyz/near4.w;
  const vec3  pos   = pos4.xyz/pos4.w;
  // The wind drives the rain along z (scene.wind): in a space sheared by the slant it falls straight down again
  const float slant = 0.9*min(scene.windStorm, 1.5);
  vec3        ray   = pos-near;
  ray.z += slant*ray.y;
  const float dist  = length(ray);
  const vec3  dir   = ray/max(dist, 0.001);

  const float time  = float(scene.tickCount32 % 1000000u)*0.001;
  const float flat_ = length(dir.xz);
  const float angle = atan(dir.z, dir.x);

  // Each drop and grain is asked at its own place, so that it rains past the mouth of a cave or a door while
  // nothing falls on this side of it
  const vec3  from = scene.camPos + near;
  const vec3  to   = pos-near;

  float streaks = 0.0;
  float pellets = 0.0;
  for(int i=0; i<Layers; ++i) {
    const float radius = 140.0*pow(1.75, float(i));
    // Looking up or down the cylinders run away to infinity
    if(flat_*dist<radius || flat_<0.08)
      continue;
    const float t      = radius/flat_;
    const float height = scene.camPos.y + near.y + dir.y*t;
    // the place of this cylinder on the view ray, in the world
    const vec3  place  = from + to*(t/dist);
    float       open   = -1.0; // asked only where something is to be drawn

    const float count  = floor(2.0*M_PI*radius/Column);
    // The wind slants the rain
    const float u      = fract(angle/(2.0*M_PI) + 0.5 + height*0.12/(2.0*M_PI*radius))*count;
    const float column = floor(u);
    const float speed  = DropSpeed*(0.8 + 0.4*hash(vec2(column, float(i)*7.0)));
    const float v      = (height + time*speed)/CellHeight + hash(vec2(column, float(i)*7.0 + 3.0))*17.0;
    const float row    = floor(v);
    // graupel in the thick of some showers: small white pellets, faster than the rain
    const float hail = scene.showerFall.y;
    if(hail>0.0 && i<4) {
      const float cell = CellHeight/4.0;
      const float vp   = (height + time*speed*1.7)/cell + hash(vec2(column, float(i)*7.0 + 5.0))*13.0;
      if(hash(vec2(column + float(i)*57.0, floor(vp)))<hail*0.11) {
        const vec2 at = vec2((fract(u)-0.5)*Column, (fract(vp)-0.5)*cell);
        const float grain = 1.0 - smoothstep(0.5, 1.1, length(at));
        if(grain>0.0) {
          open    = airOpen(place);
          pellets = max(pellets, grain*open);
          }
        }
      }
    if(hash(vec2(column + float(i)*131.0, row))>rain*0.7)
      continue;

    // A streak is as long as the drop falls while the eye holds one picture
    const float len    = 0.1 + 0.08*hash(vec2(row, column));
    const float along  = fract(v)/len;
    const float across = abs(fract(u)-0.5)*2.0;
    const float line   = (1.0 - smoothstep(0.05, 0.16, across)) * (along<1.0 ? sin(along*M_PI) : 0.0);
    if(line<=0.0)
      continue;
    if(open<0.0)
      open = airOpen(place);
    streaks += line * open * mix(0.30, 0.14, float(i)/float(Layers-1));
    }

  // Rain in the distance is a grey veil, as far as the way there leads through the open air
  const vec3  look = normalize(to);
  const float span = min(z>=1.0 ? 6000.0 : length(to), 6000.0);
  const float Far[4] = { 0.08, 0.25, 0.55, 0.92 };
  float airy = 0.0;
  for(int i=0; i<4; ++i)
    airy += 0.25*airOpen(from + look*(span*Far[i]));
  float veil = rain*0.35*(1.0 - exp(-dist/12000.0))*airy;

  // m to what is behind the drops; nothing behind the sky
  const vec3  view  = normalize(pos-near);
  const float reach = z>=1.0 ? 1e6 : length(pos-near)*0.01;
  // the shower seen from outside: a shaft of rain under its cloud
  const float path  = showerPath(view, reach);
  if(path>0.0) {
    const float streak = 0.7 + 0.6*cloudNoise(vec2(atan(view.z, view.x)*(128.0/M_PI), view.y*3.0 + time*0.3));
    veil = max(veil, airy*0.55*scene.showerFall.x*streak*(1.0 - exp(-path/1800.0))*smoothstep(-0.02, 0.05, view.y));
    }

  const float alpha = clamp(streaks + veil, 0.0, 0.9);
  // Drops are lit by the whole sky
  const vec3  light = (scene.ambient*3.0 + scene.sunColor*0.01)*scene.exposure;
  outColor = vec4(light*alpha, alpha);
  if(pellets>0.0) {
    const float a = 0.85*pellets;
    outColor = outColor*(1.0-a) + vec4(light*2.5*a, a);
    }

  // the rainbow needs the sun above the horizon, behind the eye, shining on drops in the air
  const float up = smoothstep(0.0, 0.06, scene.sunDir.y);
  if(up<=0.0)
    return;
  const float afar  = scene.showerFall.z*clamp((reach-300.0)/1200.0, 0.0, 1.0);
  const float drops = airy*max(max(rain*min(reach, 1500.0)/700.0, 1.5*afar),
                               scene.showerFall.x*min(path, 1500.0)/1400.0);
  if(drops<=0.0)
    return;
  const float off   = degrees(acos(clamp(-dot(view, scene.sunDir), -1.0, 1.0)));
  const vec4  bow   = rainbow(off);
  if(bow.a<=0.0 && bow.r+bow.g+bow.b<=0.001)
    return;
  // under a closed sky no sun reaches the drops
  const float far = min(reach, 2000.0);
  float lit = 0.0;
  for(int i=0; i<4; ++i)
    lit += 0.25*cloudShadow(scene.camPos + view*(far*(15.0 + 25.0*float(i))));
  // Where the bow comes down is not to be seen: it fades out towards the ground, and nothing of it lies before the
  // land, however much rain is in between
  const float footless = smoothstep(0.01, 0.16, view.y)*(z>=1.0 ? 1.0 : smoothstep(1500.0, 4000.0, reach));
  const float amount   = up*lit*(1.0 - exp(-drops))*footless;
  const vec3  sun    = scene.sunColor/cloudSunAverage();
  outColor.rgb  = outColor.rgb*(1.0 - 0.07*bow.a*amount) + sun*scene.exposure*bow.rgb*(BowLight*amount);
  }
