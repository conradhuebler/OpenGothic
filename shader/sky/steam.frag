#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 2) uniform sampler2D depth;

#include "sky/cloud_deck.glsl"

// A wisp of steam (steam.vert): torn by noise that rises through it, soft towards all its rims and where it meets
// a surface

layout(location = 0) in vec2      uv;
layout(location = 1) in vec3      toPoint;
layout(location = 2) in flat vec4 wisp; // opacity, seed, age 0..1

layout(location = 0) out vec4 outColor;

const float Opacity = 0.24;

void main() {
  const float time = float(scene.tickCount32 % 1048576u)*0.001;
  const float seed = wisp.y;
  // bent like a thread of smoke
  const float bend = (cloudNoise(vec2(uv.y*2.5 - time*0.45, seed)) - 0.5)*0.9;
  const float x    = uv.x + bend*uv.y;
  const vec2  p    = vec2(x*1.6 + seed, uv.y*2.8 - time*0.7);
  const float n    = 0.65*cloudNoise(p) + 0.35*cloudNoise(p*2.3 + vec2(7.1, -time*0.3));

  float a = max(1.0 - x*x, 0.0)*(1.0 - smoothstep(0.7, 1.0, abs(uv.x)));
  a *= sqrt(a)*smoothstep(0.0, 0.3, uv.y)*(1.0 - smoothstep(0.4, 1.0, uv.y));
  a *= smoothstep(0.32, 0.72, n)*wisp.x*Opacity*2.0;
  if(a<=0.004)
    discard;

  const float dist   = length(toPoint);
  const vec4  clip   = scene.viewProject*vec4(scene.camPos + toPoint, 1.0);
  const float zSteam = linearDepth(clip.z/clip.w, scene.clipInfo);
  const float zScene = linearDepth(texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r, scene.clipInfo);
  // none right before the eye, none behind the land
  a *= smoothstep(150.0, 900.0, dist);
  a *= clamp((zScene - zSteam)*dist/max(zSteam, 1e-6)/40.0, 0.0, 1.0);
  if(a<=0.004)
    discard;

  // droplets: lit by the whole sky and by the sun, brightest towards it
  const vec3  dir   = toPoint/max(dist, 1.0);
  const float toSun = max(dot(dir, scene.sunDir), 0.0);
  const vec3  warm  = mix(scene.sunColor, vec3(dot(scene.sunColor, vec3(0.2125, 0.7154, 0.0721))), 0.5);
  const vec3  light = (scene.ambient*3.0 + warm*(0.025 + 0.06*toSun*toSun*toSun*toSun))*scene.exposure;
  outColor = vec4(light*a, a);
  }
