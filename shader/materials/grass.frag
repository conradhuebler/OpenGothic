#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

// The g-buffer of generated grass and flowers, as main.frag writes it for cut out plants

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(location = 0) in vec3 shColor;
layout(location = 1) in vec3 shNormal;
#if defined(MOTION_VECTORS)
layout(location = 2) in vec4 shPrevClip;
#endif

layout(location = 0) out vec4 outDiffuse;
layout(location = 1) out uint outNormal;
#if defined(MOTION_VECTORS)
layout(location = 2) out vec2 outVelocity;
#endif

void main() {
  // the flag of cut out materials in alpha, see encodeHintBits of main.frag
  outDiffuse = vec4(shColor, 4.0/255.0);
  outNormal  = (encodeNormal(normalize(shNormal)) & ~SurfaceBits) | SurfaceCutout;
#if defined(MOTION_VECTORS)
  const vec2 ndc = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  outVelocity = encodeVelocity((ndc - scene.jitter) - shPrevClip.xy/shPrevClip.w);
#endif
  }
