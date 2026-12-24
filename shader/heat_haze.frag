#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

#include "heat_haze.glsl"

layout(binding = 1, std430) readonly buffer Sources {
  HeatSource src[];
  };
layout(binding = 2) uniform sampler2D sceneColor; // the picture without hot air
layout(binding = 3) uniform sampler2D depth;

layout(location = 0) in flat int  srcId;
layout(location = 1) in flat vec2 lean;
layout(location = 2) in vec3      toPoint;

layout(location = 0) out vec4 outColor;

const float MaxShift = 14.0; // pixels

// a number in 0..1 for each cell, as for the streaks of the rain (sky/rain.frag)
float hash(vec3 p) {
  const uvec3 q = uvec3(ivec3(p));
  uint        h = q.x*73856093u ^ q.y*19349663u ^ q.z*83492791u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)/65535.0;
  }

// smooth noise in -1..1
float noise(vec3 p) {
  const vec3 i = floor(p);
  const vec3 f = fract(p);
  const vec3 u = f*f*(3.0 - 2.0*f);
  return mix(mix(mix(hash(i),               hash(i + vec3(1,0,0)), u.x),
                 mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), u.x), u.y),
             mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), u.x),
                 mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), u.x), u.y), u.z)*2.0 - 1.0;
  }

void main() {
  const HeatSource s    = src[srcId];
  const vec3       dir  = normalize(toPoint);
  const vec3       foot = s.pos - scene.camPos;
  // the axis of the column leans with the wind
  const vec3       axis = vec3(lean.x, 1.0, lean.y);

  // where the ray of this pixel comes closest to the axis
  const float b     = dot(dir, axis);
  const float c     = dot(axis, axis);
  const float d     = -dot(dir,  foot);
  const float e     = -dot(axis, foot);
  const float denom = c - b*b;
  float       h     = denom>1e-4 ? (e - b*d)/denom : 0.5*s.height;
  h = clamp(h, 0.0, s.height);
  const vec3  onAxis = foot + axis*h;
  const float t      = dot(onAxis, dir);
  if(t<=1.0)
    discard;
  const vec3  point  = dir*t;
  const vec3  local  = point - onAxis;

  const float hn     = h/s.height;
  const float radius = s.radius*mix(1.0, HeatWiden, hn);
  float       weight = clamp(1.0 - dot(local,local)/(radius*radius), 0.0, 1.0);
  // nothing in the flame's foot, most above it, thinning out upwards
  weight *= weight*smoothstep(0.0, 0.14, hn)*pow(1.0 - hn, 1.2);
  if(weight<=0.002)
    discard;

  // only what lies behind the hot air wavers
  const vec4  clip   = scene.viewProject*vec4(scene.camPos + point, 1.0);
  const float zAir   = linearDepth(clip.z/clip.w, scene.clipInfo);
  const ivec2 at     = ivec2(gl_FragCoord.xy);
  const float zScene = linearDepth(texelFetch(depth, at, 0).r, scene.clipInfo);
  weight *= clamp((zScene - zAir)/max(0.7*radius, 4.0), 0.0, 1.0);
  if(weight<=0.002)
    discard;

  // streaks that rise with the air: fixed in the world, so they do not swim with the camera
  const float time = float(scene.tickCount32 % 1048576u)*0.001;
  const float cell = max(0.55*s.radius, 2.5);
  const vec3  seed = fract(s.pos.xzy*0.0137)*64.0;
  const vec3  q    = vec3(local.x, (h - s.speed*time)*0.45, local.z)/cell + seed;
  vec2 n = vec2(noise(q), noise(q + vec3(17.3, 5.1, 9.7)));
  n += 0.5*vec2(noise(q*2.1 + vec3(3.1, 0.0, 7.7)), noise(q*2.1 + vec3(11.9, 4.2, 1.3)));

  const float pixelPerCm = abs(scene.project[1][1])*0.5*float(scene.screenRes.y)/max(zAir, 1.0);
  vec2        shift      = n*vec2(1.0, 0.6)*(s.amplitude*weight*pixelPerCm);
  const float len        = length(shift);
  if(len>MaxShift)
    shift *= MaxShift/len;

  // what stands in front of the hot air is not pulled into it
  vec2 uv = (gl_FragCoord.xy + shift)*scene.screenResInv;
  if(linearDepth(textureLod(depth, uv, 0).r, scene.clipInfo) < zAir)
    uv = gl_FragCoord.xy*scene.screenResInv;

  outColor = vec4(textureLod(sceneColor, uv, 0).rgb, smoothstep(0.0, 0.06, weight));
  }
