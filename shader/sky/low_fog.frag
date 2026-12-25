#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_control_flow_attributes : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;
layout(binding = 2) uniform sampler2D levelMap; // RoofMap::level
layout(binding = 3) uniform sampler2D skyLUT;

#include "sky/cloud_deck.glsl"
#include "water/open_sea.glsl"

layout(location = 0) out vec4 outColor;

// Fog on the ground and low clouds of the weather, marched along the view ray: an exponential height fog
// (as in Quilez, "Better fog", https://iquilezles.org/articles/fog/, not checked against that page) whose level
// follows the land, and a thin layer of value noise above the wide hollows. Output: light (premultiplied), cover

const float FogFalloff   = 2.5*100.0;  // cm, how fast ground fog thins out above its level
const float FogDensity   = 0.00014;    // per cm
const float CloudBottom  = 8.0*100.0;  // cm above the wide level of the land
const float CloudThick   = 70.0*100.0;
const float CloudDensity = 0.00009;    // per cm

// x: level of the ground fog, y: ground, z: level of the clouds; cm
vec3 levelAt(vec2 xz) {
  const vec2 uv = (xz - scene.levelOrigin.xy)*scene.levelOrigin.z*scene.levelRange.zw;
  return vec3(scene.levelRange.x) + textureLod(levelMap, uv, 0).xyz*scene.levelRange.y;
  }

// Noise of cells of a size in meters; faded to its mean where the steps of the march are too coarse to see it
float grain(vec2 xz, float cell, float step) {
  const float see = 1.0 - smoothstep(0.6, 1.6, step/(cell*100.0));
  return see>0.0 ? mix(0.5, cloudNoise(xz/(cell*100.0)), see) : 0.5;
  }

float groundDensity(vec3 p, float step) {
  const vec3  lv    = levelAt(p.xz);
  // none in caves and cellars, well below the land
  const float above = smoothstep(-2000.0, -1000.0, p.y-lv.y);
  if(above<=0.0 || p.y-lv.x>5.0*FogFalloff)
    return 0.0;
  const float hollow = 0.35 + 0.65*smoothstep(0.0, 400.0, lv.x-lv.y);
  const vec2  xz     = p.xz + scene.lowFog.zw;
  // wisps, so it never lies as a flat sheet
  const float wisps  = 0.2 + 1.6*(0.65*grain(xz + vec2(0, p.y*1.7), 16.0, step) +
                                  0.35*grain(xz - vec2(p.y*2.3, 0), 5.0, step));
  return above*hollow*wisps*exp(-max(p.y-lv.x, 0.0)/FogFalloff);
  }

float cloudDensity(vec3 p, float t, float step, out float high) {
  const vec3 lv = levelAt(p.xz);
  high = (p.y - lv.z - CloudBottom)/CloudThick;
  if(high<=0.0 || high>=1.0)
    return 0.0;
  const vec2  xz   = p.xz + scene.lowFog.zw*2.0;
  // banks of some hundred meters, their rims torn by smaller ones that change with the height, so they billow
  const float n    = 0.6*grain(xz, 200.0, step) + 0.4*grain(xz + vec2(p.y*3.0, -p.y*2.0), 80.0, step);
  // farther out more of the sky is taken, so they gather along the horizon
  const float open = mix(0.72, 0.45, clamp(scene.lowFog.y, 0.0, 1.0)) - 0.05*smoothstep(60000.0, 250000.0, t);
  if(n<=open-0.1)
    return 0.0;
  const float torn  = grain(xz + vec2(p.y*4.0, p.y*5.0), 40.0, step) - 0.5;
  const float round = smoothstep(0.0, 0.3, high)*(1.0 - smoothstep(0.4, 1.0, high));
  return smoothstep(open, open+0.16, n + 0.3*torn)*round;
  }

void main() {
  const ivec2 at   = min(ivec2(gl_FragCoord.xy)*2, textureSize(depth,0)-1);
  const float z    = texelFetch(depth, at, 0).r;
  const vec2  ndc  = ((vec2(at)+0.5)*scene.screenResInv)*2.0 - vec2(1.0);
  const vec4  near4 = scene.viewProjectLwcInv*vec4(ndc, 0.0, 1.0);
  // the open sea past the far plane is as far as the sky (water/open_sea.glsl)
  const bool  open  = z==1.0 || (scene.openSea.x>0.0 && z>=OpenSeaFarDepth);
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, open ? 0.999 : z, 1.0);
  const vec3  ray   = pos4.xyz/pos4.w - near4.xyz/near4.w;
  const float len   = length(ray);
  const vec3  dir   = ray/max(len, 1e-3);
  const float solid = open ? 600000.0 : len;
  const float noise = interleavedGradientNoise(gl_FragCoord.xy);

  // Lit by the whole sky and a little by the sun, more so looking towards it
  const float toSun = max(dot(dir, scene.sunDir), 0.0);
  const vec3  sky   = scene.ambient*3.0;
  // half grey: a low sun would turn the mist brown
  const vec3  warm  = mix(scene.sunColor, vec3(dot(scene.sunColor, vec3(0.2125, 0.7154, 0.0721))), 0.6);
  const vec3  sun   = warm*(0.008 + 0.03*toSun*toSun*toSun*toSun);

  // a cloud is a bright thing in the sun, much brighter than the thin mist on the ground
  const vec3  lit   = warm*((0.06 + 0.1*toSun*toSun*toSun*toSun)*mix(0.3, 1.0, smoothstep(0.0, 0.35, scene.sunDir.y))*(0.4 + 1.2*sunSide(dir, scene.sunDir)));

  vec3  light = vec3(0);
  float thru  = 1.0;

  const float ground = scene.lowFog.x;
  if(ground>0.0) {
    const int   Steps = 24;
    const float tMax  = min(solid, 60000.0);
    float prev = 0.0;
    [[loop]]
    for(int i=0; i<Steps; ++i) {
      // short steps near the camera, long ones far away
      const float u    = float(i+1)/float(Steps);
      const float next = tMax*u*u;
      const float ds   = next-prev;
      const float t    = prev + ds*(0.3 + 0.4*noise);
      prev = next;
      const float d    = groundDensity(scene.camPos + dir*t, ds);
      if(d<=0.0)
        continue;
      // thinner in the distance, where the haze takes over: a far basin never turns into a flat grey sheet
      const float a = 1.0 - exp(-d*ds*FogDensity*ground*exp(-t/40000.0)*smoothstep(100.0, 1200.0, t));
      light += thru*a*(sky + sun);
      thru  *= 1.0-a;
      }
    }

  if(scene.lowFog.y>0.0) {
    const int   Steps = 32;
    const float t0    = 3000.0;
    const float tMax  = min(solid, 600000.0);
    const float grow  = pow(max(tMax/t0, 1.0), 1.0/float(Steps));
    float t = t0;
    const float before = thru;
    const vec3  ground3 = light;
    float away = 0.0;
    [[loop]]
    for(int i=0; i<Steps && tMax>t0 && thru>0.02; ++i) {
      const float ds = t*(grow-1.0);
      const float at = t + ds*(0.3 + 0.4*noise);
      t += ds;
      float high = 0.0;
      const float d = cloudDensity(scene.camPos + dir*at, at, ds, high);
      if(d<=0.0)
        continue;
      // no wall right before the camera on a mountain, and gone into the haze at the far end
      const float fade = smoothstep(t0, 20000.0, at)*(1.0 - smoothstep(250000.0, 600000.0, at));
      // by night they would only be black holes in the sky
      const float a    = 1.0 - exp(-d*ds*CloudDensity*fade*(1.0 - 0.7*scene.isNight));
      away  += thru*a*at;
      light += thru*a*(sky*(1.0 + 0.6*high) + lit*(0.5 + high));
      thru  *= 1.0-a;
      }
    const float cover = before-thru;
    if(cover>0.001) {
      // A bank is never a dark stain on the sky: where it would be darker than the sky behind it, and far off
      // anyway, it takes the sky's light; at dusk it is not much brighter than that either
      const vec3  Lum    = vec3(0.2125, 0.7154, 0.0721);
      const vec3  around = textureSkyLUT(skyLUT, vec3(0, RPlanet + scene.plPosY, 0), cloudEyeView(dir), scene.sunDir)*
                           scene.GSunIntensity*mix(1.0, 0.45, scene.weather.y);
      vec3        color  = (light - ground3)/cover;
      const float dark   = clamp(1.0 - dot(color, Lum)/max(dot(around, Lum), 1e-9), 0.0, 1.0);
      const float far    = 1.0 - exp(-(away/cover)/200000.0);
      color = mix(color, around, max(far, 0.85*smoothstep(0.0, 0.5, dark)));
      const float limit  = dot(around, Lum)*mix(20.0, 1.4, max(sunLow(scene.sunDir.y), scene.weather.y*scene.weather.y));
      color *= min(1.0, limit/max(dot(color, Lum), 1e-9));
      light = ground3 + color*cover;
      }
    }

  outColor = vec4(light*scene.exposure, 1.0-thru);
  }
