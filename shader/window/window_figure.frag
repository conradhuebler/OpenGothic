#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

// Characters and other moving things for the windows: what is there, for window_pane.frag to light and to cut off

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 6) uniform texture2D textureMain;
layout(binding = 7) uniform sampler   samplerMain;

layout(push_constant, std430) uniform Push {
  uint instanceId;
  uint alphaTest;
  } push;

// as Varyings of shader/materials/materials_common.glsl with -DFORWARD
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inPos;

layout(location = 0) out vec4  outAlbedo;
layout(location = 1) out uint  outNormal;
layout(location = 2) out float outDistance;

void main() {
  const vec4 tex = texture(sampler2D(textureMain,samplerMain), inUv, scene.mipBias);
  if(push.alphaTest!=0 && tex.a<0.5)
    discard;
  outAlbedo   = vec4(tex.rgb, 1);
  outNormal   = encodeNormal(normalize(inNormal));
  outDistance = length(inPos - scene.camPos);
  }
