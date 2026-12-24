#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;
layout(binding = 2) uniform sampler2D fog; // low_fog.frag, half the resolution

layout(location = 0) out vec4 outColor;

// Lays the fog marched at half resolution over the picture. Of the four texels around a pixel those count whose
// march ended at about the depth of the pixel, so no fringe stands around things in front of the fog
void main() {
  const ivec2 at    = ivec2(gl_FragCoord.xy);
  const ivec2 size  = textureSize(fog, 0);
  const ivec2 full  = textureSize(depth, 0);
  // texel i was marched for the pixel 2i
  const vec2  pos   = vec2(at)*0.5;
  const ivec2 base  = ivec2(pos);
  const vec2  f     = pos - vec2(base);
  const float z     = linearDepth(texelFetch(depth, at, 0).r, scene.clipInfo);

  vec4  sum   = vec4(0);
  float total = 0.0;
  for(int i=0; i<4; ++i) {
    const ivec2 o  = ivec2(i&1, i>>1);
    const ivec2 p  = min(base+o, size-1);
    const float zi = linearDepth(texelFetch(depth, min(p*2, full-1), 0).r, scene.clipInfo);
    const vec2  b  = mix(1.0-f, f, vec2(o));
    const float w  = (b.x*b.y + 1e-3)/(1e-3 + abs(z-zi)/max(z,1e-4));
    sum   += texelFetch(fog, p, 0)*w;
    total += w;
    }
  outColor = sum/total;
  }
