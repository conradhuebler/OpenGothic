#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "common.glsl"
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
  vec4       c  = textureLod(clouds, uv, 0);
  // Under a low sun the thin rims on one side would catch its deep red alone and stand out like a misprint, more so
  // after the gathering over the frames: no cloud is much more colorful than a soft warm tone
  const float low = sunLow(scene.sunDir.y);
  const float lum = dot(c.rgb, vec3(0.2125, 0.7154, 0.0721));
  if(low>0.0 && lum>0.0) {
    const float over = max(c.r, max(c.g, c.b))/lum - 1.0;
    if(over>0.35)
      c.rgb = mix(c.rgb, mix(vec3(lum), c.rgb, 0.35/over), low);
    }
  // by night they would be black holes: the sky shows through them, so they stay a dim blue grey
  const float night = 1.0 - smoothstep(-0.2, -0.04, scene.sunDir.y);
  c.a = mix(c.a, 1.0, 0.55*night);
  outColor = vec4(c.rgb*(scene.GSunIntensity*scene.exposure), c.a);
  }
