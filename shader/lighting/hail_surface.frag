#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(push_constant, std430) uniform UboPush {
  vec3 originLwc;
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform usampler2D gbufNormal;
layout(binding = 2) uniform sampler2D  depth;
layout(binding = 3) uniform sampler2D  roofMap;

// the colours of the g-buffer go this far towards white; alpha stays zero, it holds flags there
layout(location = 0) out vec4 outColor;

#define HAIL_PRINT_BINDING 4
#include "lighting/hail.glsl"

void main() {
  const ivec2 fragCoord = ivec2(gl_FragCoord.xy);
  const float z         = texelFetch(depth, fragCoord, 0).r;
  const uint  code      = texelFetch(gbufNormal, fragCoord, 0).r;

  const vec2  ndc  = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  pos4 = scene.viewProjectLwcInv*vec4(ndc, z, 1.0);
  const vec3  rel  = pos4.xyz/pos4.w;
  // derivatives before any branch
  const float px   = min(length(dFdx(rel)), length(dFdy(rel)));
  if(z>=1.0)
    discard;

  const vec3  pos   = rel + push.originLwc;
  const vec3  norm  = decodeNormal(code);
  float       cover = hailAt(pos, norm, px, code);
  if(cover<=0.002)
    discard;
  // standing water swallows the grains
  cover *= 1.0 - wetnessAt(pos, norm, length(rel), 0.0, code).puddle;
  // by night the white stands out under the moon far more than the ground does: take it back with the night brightness
  const float white = mix(0.35, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
  outColor = vec4(cover*white*vec3(0.74, 0.77, 0.82), 0.0);
  }
