#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_samplerless_texture_functions : enable
#extension GL_EXT_control_flow_attributes : enable

#include "common.glsl"
#include "scene.glsl"

layout(push_constant, std430) uniform Push {
  float seaLevel;
  } push;

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inColor;

#if !defined(DEPTH_ONLY)
layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D sceneDepth;
layout(binding = 2) uniform texture2D irradiance;

#include "lighting/ambient.glsl"
#include "lighting/tonemapping.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"

layout(location = 0) out vec4 outColor;

// How far the land is lost in the haze, in cm: none up to here, then a third every so often
const float ClearDistance = 60000.0;
const float HazeDistance  = 500000.0;
const float FarDepth      = 0.9999998; // as OpenSeaFarDepth: short of 1, which means sky

vec3 skyIrradiance(vec3 n) {
  const ivec3 d   = ivec3(n.x>=0 ? 1 : 0, n.y>=0 ? 1 : 0, n.z>=0 ? 1 : 0);
  const vec3  n2  = n*n;
  return texelFetch(irradiance, ivec2(0,d.x), 0).rgb*n2.x +
         texelFetch(irradiance, ivec2(1,d.y), 0).rgb*n2.y +
         texelFetch(irradiance, ivec2(2,d.z), 0).rgb*n2.z;
  }

float noise(vec2 p) {
  const vec2  i = floor(p), f = fract(p);
  const vec2  u = f*f*(3.0-2.0*f);
  const vec4  h = fract(sin(vec4(dot(i,vec2(127.1,311.7)),           dot(i+vec2(1,0),vec2(127.1,311.7)),
                                 dot(i+vec2(0,1),vec2(127.1,311.7)), dot(i+vec2(1,1),vec2(127.1,311.7))))*43758.5453);
  return mix(mix(h.x,h.y,u.x), mix(h.z,h.w,u.x), u.y);
  }
#endif

void main() {
  // the sea of the level lies over what is lower
  if(inPos.y<push.seaLevel)
    discard;

#if !defined(DEPTH_ONLY)
  // behind what the level itself has drawn, at the depth the scene would give this distance
  const float dist  = 1.0/gl_FragCoord.w;
  const float depth = min((scene.clipInfo.x/dist - scene.clipInfo.z)/scene.clipInfo.y, FarDepth);
  if(texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r<depth)
    discard;

  const vec3 n = normalize(inNormal);
  // one colour per point: broken up a little, or it looks like clay
  const float grain  = 0.7 + 0.35*noise(inPos.xz/2300.0) + 0.25*noise((inPos.xz+inPos.yy)/610.0);
  const vec3  albedo = textureAlbedo(inColor*grain);

  const float sun = max(dot(n, scene.lightDir), 0.0) * cloudSunLocal(inPos);
  vec3 color = albedo*ambientLight(n, skyIrradiance(n))*scene.exposure*scene.ambientScale;
  color += albedo*scene.lightColor*sun*Fd_Lambert*scene.exposure;
  color += ambientLeast(albedo, n, 1.0);

  const float away  = length(inPos.xz-scene.camPos.xz);
  const float thick = 1.0 + 6.0*scene.weather.z + 2.0*scene.weather.x;
  const float haze  = 1.0 - exp(-max(away - ClearDistance/thick, 0.0)*thick/HazeDistance);
  outColor = vec4(color, 1.0-haze);
#endif
  }
