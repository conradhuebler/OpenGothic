#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_samplerless_texture_functions : enable

#include "common.glsl"
#include "scene.glsl"

// Into the depth buffer of the scene, so that fog, open sea and the passes after them find land instead of sky
const float BackdropNear = 1000.0;
const float FarDepth     = 0.9999998;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform texture2D backdropDepth;

void main() {
  const float d = texelFetch(backdropDepth, ivec2(gl_FragCoord.xy), 0).r;
  if(d>=1.0)
    discard;
  const float dist = BackdropNear/(1.0-d);
  gl_FragDepth = clamp((scene.clipInfo.x/dist - scene.clipInfo.z)/scene.clipInfo.y, 0.0, FarDepth);
  }
