#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

// Shimmer over ground the sun has heated, see common/graphics/heathaze.h. The air is hot in a layer of a few meters
// over the highest surface of the level (RoofMap); a view ray that runs long inside that layer is bent about. That
// is the far, flat ground and what is seen just above it. Looking down, or close by, the way through it is short.

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D  sceneColor; // the picture without hot air
layout(binding = 2) uniform sampler2D  depth;
layout(binding = 3) uniform usampler2D gbufNormal;
layout(binding = 4) uniform sampler2D  roofMap;

layout(push_constant, std430) uniform Push {
  float strength;
  };

#include "heat_noise.glsl"

layout(location = 0) out vec4 outColor;

const float NearStart = 2000.0;  // cm: nothing moves closer than this, where one fights and aims
const float NearFull  = 7000.0;
const float Reach     = 30000.0; // the air past this adds nothing to see
const float Layer     = 160.0;   // cm, how fast the air cools upwards
const float PathScale = 3500.0;  // cm of way through the hot air for most of the wavering
const float Amplitude = 0.0028;  // of the height of the picture, about 4 pixels of 1440
const int   Steps     = 14;

float roofHeightAt(vec2 xz) {
  const vec2 uv = (xz - scene.roofMap.xy)*scene.roofMap.z*scene.roofHeight.zw;
  return scene.roofHeight.x + textureLod(roofMap, uv, 0).r*scene.roofHeight.y;
  }

// how hot the air is at a place on the ray, 0 far above the ground and below a roof
float heatAt(vec3 p, float t) {
  const float above = p.y - roofHeightAt(p.xz);
  return exp(-max(above,0.0)/Layer) * smoothstep(-250.0, -80.0, above) * smoothstep(NearStart, NearFull, t);
  }

void main() {
  if(scene.roofMap.w<=0.0)
    discard;
  const ivec2 at    = ivec2(gl_FragCoord.xy);
  const float z     = texelFetch(depth, at, 0).r;
  const vec2  ndc   = gl_FragCoord.xy*scene.screenResInv*2.0 - vec2(1.0);
  const vec4  near4 = scene.viewProjectLwcInv*vec4(ndc, 0.0, 1.0);
  const bool  sky   = z==1.0;
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, sky ? 0.999 : z, 1.0);
  const vec3  ray   = pos4.xyz/pos4.w - near4.xyz/near4.w;
  const float len   = length(ray);
  const vec3  dir   = ray/max(len, 1e-3);
  // steeper than this no ray stays in the layer
  if(dir.y>0.14 || dir.y<-0.35)
    discard;

  const float end = sky ? Reach : min(len, Reach);
  if(end<=NearStart)
    discard;

  // from the far end of the ray towards the camera, closer together at the far end, where it meets the ground
  float way   = 0.0;
  float tPrev = end;
  float hPrev = heatAt(scene.camPos + dir*end, end);
  for(int i=1; i<=Steps; ++i) {
    const float k = float(i)/float(Steps);
    const float t = end - (end-NearStart)*k*sqrt(k);
    const float h = heatAt(scene.camPos + dir*t, t);
    way  += 0.5*(h+hPrev)*(tPrev-t);
    tPrev = t;
    hPrev = h;
    }
  // no band of the sky well above the horizon
  const float amount = (1.0 - exp(-way/PathScale)) * (1.0 - smoothstep(0.06, 0.14, dir.y));

  // streaks that rise, fixed to the directions of the world: they stay put when the camera turns
  const float time = float(scene.tickCount32 % 1048576u)*0.001;
  const vec3  q    = dir*vec3(110.0, 260.0, 110.0) - vec3(0.0, 4.5*time, 0.0);
  vec2 n = vec2(noise(q), noise(q + vec3(17.3, 5.1, 9.7)));
  n += 0.5*vec2(noise(q*2.1 + vec3(3.1, -2.5*time, 7.7)), noise(q*2.1 + vec3(11.9, -2.5*time, 1.3)));

  const float height = float(scene.screenRes.y);
  vec2 shift = n*vec2(0.45, 1.0)*(Amplitude*height*amount*min(strength, 2.0));
  vec2 uv    = (gl_FragCoord.xy + shift)*scene.screenResInv;

  // what stands closer is not pulled into the distance
  const float dist = sky ? 1e9 : linearDepth(z, scene.clipInfo);
  const float zAt  = textureLod(depth, uv, 0).r;
  if(zAt<1.0 && linearDepth(zAt, scene.clipInfo) < 0.7*min(dist, Reach))
    uv = gl_FragCoord.xy*scene.screenResInv;

  vec3  color = textureLod(sceneColor, uv, 0).rgb;
  float cover = smoothstep(0.02, 0.12, amount);

  // A faint inferior mirage: flat ground far off, seen at a grazing angle, mirrors what is above the horizon
  if(!sky && len>6000.0 && dir.y<0.0) {
    const vec3  nrm   = normalFetch(gbufNormal, at);
    const float graze = -dot(dir, nrm);
    float mirror = smoothstep(0.035, 0.008, graze) * smoothstep(0.96, 0.99, nrm.y) * smoothstep(6000.0, 11000.0, len);
    if(mirror>0.0) {
      const vec3 up = vec3(dir.x, 0.003 - dir.y + 0.002*n.y, dir.z);
      const vec4 c  = scene.viewProject*vec4(scene.camPos + up*100000.0, 1.0);
      const vec2 m  = c.xy/c.w*0.5 + vec2(0.5);
      if(c.w>0.0 && all(greaterThan(m, vec2(0.0))) && all(lessThan(m, vec2(1.0)))) {
        const float zm = textureLod(depth, m, 0).r;
        if(zm==1.0 || linearDepth(zm, scene.clipInfo) > 0.8*dist) {
          mirror *= min(strength, 1.0)*(0.55 + 0.15*n.x);
          color   = mix(color, textureLod(sceneColor, m, 0).rgb, mirror);
          cover   = max(cover, step(0.01, mirror));
          }
        }
      }
    }

  outColor = vec4(color, cover);
  }
