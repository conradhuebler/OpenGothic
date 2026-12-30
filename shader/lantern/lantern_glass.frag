#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"

// The glass of a lit lantern (LanternGlow): a flame seen through milky glass. Blended premultiplied over the lantern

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
  // the flame stirs: two slow waves of unlike periods
  const vec2  sway    = vec2(sin(time*7.3)+sin(time*11.9), sin(time*5.1)+sin(time*13.7))*0.5;

#if defined(PANE)
  // a glass of its own: the light painted on it says where it shines through
  const float lum  = dot(tex.rgb, vec3(0.2126, 0.7152, 0.0722));
  const float glow = 0.12 + lum*(1.0 + 0.08*sway.y);
  outColor = vec4(vec3(0.9, 0.38, 0.09)*(glow*power), 0.0);
#else
  // fret work: its metal stays as it is, the glass fills the holes
  if(tex.a>=0.5)
    discard;
  // the panes of the street lantern lie between 0.16 (top) and 0.88 of their texture
  const vec2  at    = vec2((inUv.x-0.5 - 0.02*sway.x)/0.20, (inUv.y-0.60 - 0.02*sway.y)/(0.27 + 0.02*sway.y));
  const float flame = exp(-dot(at,at));
  const vec2  rim   = vec2((inUv.x-0.5)/0.55, (inUv.y-0.54)/0.55);
  const vec3  glass = mix(vec3(0.72, 0.27, 0.045), vec3(0.30, 0.095, 0.015), clamp(dot(rim,rim), 0.0, 1.0));
  const vec3  color = glass + vec3(0.85, 0.55, 0.20)*flame;
  // out or fading, the holes are holes again
  const float cover = 0.94*smoothstep(0.0, 1.0, level);
  outColor = vec4(color*(power*cover), cover);
#endif
  }
