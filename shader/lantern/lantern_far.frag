#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(location = 0) in  vec2       uv;
layout(location = 1) in  flat float power;
layout(location = 0) out vec4       outColor;

void main() {
  const float r = length(uv); // 1: edge of the halo, 0.33: edge of the point
  if(r>=1.0)
    discard;
  const float point = 1.0 - smoothstep(0.2, 0.45, r);
  const float halo  = exp(-r*r*6.0)*(1.0-r);
  // rain and haze take some of it
  const float clear = 1.0 - 0.5*max(scene.weather.x, scene.weather.z);
  outColor = vec4((vec3(0.8,0.4,0.11)*point + vec3(0.22,0.10,0.03)*halo)*(power*clear), 0);
  }
