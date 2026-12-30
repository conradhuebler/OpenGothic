#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"

// The closed glass of a lit lamp (LanternGlow): a flame seen through milky glass. Added onto the lamp

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 6) uniform texture2D textureMain;
layout(binding = 7) uniform sampler   samplerMain;

layout(push_constant, std430) uniform Push {
  uint instanceId;
  uint params; // level, flicker/2, phase
  } push;

// as Varyings of shader/materials/materials_common.glsl with -DFORWARD
layout(location = 1) in vec2 inUv;

layout(location = 0) out vec4 outColor;

void main() {
  const vec4  p       = unpackUnorm4x8(push.params);
  const float level   = p.x;
  const float flicker = p.y*2.0;
  const float time    = float(scene.tickCount32 % 100000u)*0.001 + p.z*40.0;
  const vec4  tex     = texture(sampler2D(textureMain,samplerMain), inUv, scene.mipBias);
  // by day a flame is pale
  const float power   = level*flicker*mix(0.45, 1.0, scene.isNight);
  // the flame stirs: two slow waves of unlike periods (here: of its brightness)
  const float sway    = (sin(time*5.1)+sin(time*13.7))*0.5;

  // the light painted on the glass says where it shines through
  const float lum  = dot(tex.rgb, vec3(0.2126, 0.7152, 0.0722));
  const float glow = 0.12 + lum*(1.0 + 0.08*sway);
  outColor = vec4(vec3(0.9, 0.38, 0.09)*(glow*power), 0.0);
  }
