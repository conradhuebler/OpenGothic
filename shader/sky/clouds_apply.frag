#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"

// Puts the volumetric clouds (clouds_march.frag) in front of the sky. The blending keeps of the sky what the
// clouds let through (a) and adds their light.

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D clouds;

layout(location = 0) out vec4 outColor;

void main() {
  const vec2 uv = gl_FragCoord.xy*scene.screenResInv;
  const vec2 px = 1.0/vec2(textureSize(clouds, 0));
  // The march starts every pixel at another depth, which shows as grain: a tent over three pixels takes it out
  vec4 c = textureLod(clouds, uv, 0)*4.0;
  c += (textureLod(clouds, uv + vec2(px.x,0), 0) + textureLod(clouds, uv - vec2(px.x,0), 0) +
        textureLod(clouds, uv + vec2(0,px.y), 0) + textureLod(clouds, uv - vec2(0,px.y), 0))*2.0;
  c += textureLod(clouds, uv + px, 0) + textureLod(clouds, uv - px, 0) +
       textureLod(clouds, uv + vec2(px.x,-px.y), 0) + textureLod(clouds, uv - vec2(px.x,-px.y), 0);
  c *= (1.0/16.0);
  outColor = vec4(c.rgb*(scene.GSunIntensity*scene.exposure), c.a);
  }
