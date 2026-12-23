#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"

// Puts the volumetric clouds (clouds_march.frag, gathered over the frames by clouds_resolve.frag) in front of the
// sky. The blending keeps of the sky what the clouds let through (a) and adds their light.

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D clouds;

layout(location = 0) out vec4 outColor;

void main() {
  const vec2 uv = gl_FragCoord.xy*scene.screenResInv;
  const vec4 c  = textureLod(clouds, uv, 0);
  outColor = vec4(c.rgb*(scene.GSunIntensity*scene.exposure), c.a);
  }
