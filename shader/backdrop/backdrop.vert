#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "common.glsl"
#include "scene.glsl"

// The land of the neighbouring levels ([PATCHES] distantLands). It lies far past the far plane of the scene, so it
// has a depth buffer of its own with no far end: depth = 1 - BackdropNear/distance
const float BackdropNear = 1000.0;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(location = 0) in vec3 inPos;
layout(location = 1) in uint inNormal;
layout(location = 2) in uint inColor;
layout(location = 3) in vec2 inUv;
layout(location = 4) in uint inTex;

layout(location = 0) out vec3 outPos;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outColor;
layout(location = 3) out vec2 outUv;
layout(location = 4) out flat uint outTex;
layout(location = 5) out float outRidge;

invariant gl_Position;

void main() {
  outPos    = inPos;
  outNormal = unpackSnorm4x8(inNormal).xyz;
  outColor  = unpackUnorm4x8(inColor).rgb;
  outRidge  = unpackUnorm4x8(inColor).a*2.0 - 1.0;
  outUv     = inUv;
  outTex    = inTex;
  gl_Position   = scene.viewProject*vec4(inPos,1.0);
  gl_Position.z = gl_Position.w - BackdropNear;
  }
