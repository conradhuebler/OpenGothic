#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"
#include "common.glsl"
#include "lighting/tonemapping.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D sunSprite;
layout(binding = 2) uniform sampler2D tLUT;
layout(binding = 3) uniform sampler2D clouds3d; // rgb: light, a: what shows of the sky behind; read only with scene.cloudOpt.x

#include "sky/cloud_deck.glsl"

layout(push_constant, std430) uniform UboPush {
  vec2  sunPos;
  vec2  sunSz;
  vec3  sunDir;
  float GSunIntensity;
  mat4  viewProjectInv;
  uint  isSun;
  float moonPhase; // 0 new, 0.25 first quarter, 0.5 full
  float dayMoon;   // the moon that has risen is seen by day, too
  } push;

layout(location = 0) in  vec2 uv;
layout(location = 1) in  vec2 inPos;

layout(location = 0) out vec4 outColor;

vec3 project(mat4 m, vec3 pos) {
  vec4 p = m*vec4(pos,1);
  return p.xyz/p.w;
  }

// 5.5.2. LUT parameterization
vec3 textureLUT(sampler2D tex, vec3 pos, vec3 sunDir) {
  float height   = length(pos);
  vec3  up       = pos / height;
  float cosAngle = dot(sunDir, up);

  vec2 uv;
  uv.x = 0.5 + 0.5*cosAngle;
  uv.y = (height - RPlanet)/(RAtmos - RPlanet);
  return texture(tex, uv).rgb;
  }

void main() {
  const vec3 pos  = vec3(0, RPlanet+1, 0);
  const vec3 pos0 = project(push.viewProjectInv, vec3(inPos,0.0));
  const vec3 pos1 = project(push.viewProjectInv, vec3(inPos,1.0));
  const vec3 view = normalize(pos1);

  const vec4 clr = texture(sunSprite, uv);
  vec3 lum;
  vec3 pale = vec3(0); // of the moon against the bright sky, already exposed
  if(push.isSun!=0) {
    //lum = srgbDecode(clr.rgb);
    lum = clr.rgb;
    //lum = textureEmmisive(clr.rgb)*1.1;
    lum *= textureLUT(tLUT, pos, push.sunDir).rgb;
    } else {
    lum = textureEmmisive(clr.rgb);
    // The disc of the picture as a ball lit from one side; the glow around it grows with the lit part
    const float a     = 6.2831853*push.moonPhase;
    const vec2  p     = (uv*2.0 - 1.0)/0.38;
    const float r2    = dot(p,p);
    const float share = 0.5 - 0.5*cos(a);
    const vec3  n     = vec3(p, sqrt(max(1.0 - r2, 0.0)));
    const float day   = smoothstep(-0.06, 0.12, dot(n, vec3(sin(a), 0.0, -cos(a))));
    const float disc  = 1.0 - smoothstep(0.85, 1.1, r2);
    // the glow lies around the lit side only, all around at full moon
    const float side  = smoothstep(-0.3, 0.8, p.x*sign(sin(a))/max(length(p), 1e-3));
    const float glow  = share*share*mix(side, 1.0, share*share*share*share);
    // the dark side keeps a trace of the light of the land
    lum *= mix(glow, mix(0.03, 1.0, day), disc);
    pale = srgbDecode(clr.rgb)*(0.15*push.dayMoon*(1.0 - scene.isNight)*disc*day);
    }

  lum *= push.GSunIntensity;
  lum *= scene.exposure;
  lum += pale;
  if(rayIntersect(pos, view, RPlanet)>=0.0) {
    lum = vec3(0.0);
    }

  // Behind the clouds of the weather: nothing added, and the cloud in front stays as it is
  float seen = cloudSkyVisibility(view);
  if(scene.cloudOpt.x>0.0)
    seen *= textureLod(clouds3d, gl_FragCoord.xy*scene.screenResInv, 0).a;
  outColor = vec4(lum*seen, mix(1.0, clr.a, seen));
  }
