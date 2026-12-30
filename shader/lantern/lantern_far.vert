#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"

// A lit lantern far off (LanternGlow): a small quad before the glass, never smaller than a pixel or so

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(push_constant, std430) uniform Push {
  vec4  flame; // xyz: its place, w: how brightly it burns
  float radius;
  float fadeNear;
  float fadeFar;
  } push;

out gl_PerVertex {
  vec4 gl_Position;
  };
layout(location = 0) out vec2      uv;
layout(location = 1) out flat float power;

const vec2 quad[6] = {
  {-1,-1}, {-1, 1}, { 1, 1},
  {-1,-1}, { 1, 1}, { 1,-1},
  };

const float LeastPixels = 1.4;
const float HaloTimes   = 3.0;

void main() {
  const vec3  to   = scene.camPos - push.flame.xyz;
  const float dist = max(length(to), 1.0);
  power = push.flame.w*smoothstep(push.fadeNear, push.fadeFar, dist)*mix(0.3, 1.0, scene.isNight);
  uv    = quad[gl_VertexIndex];

  // the lantern itself does not hide its light
  const vec3 at   = push.flame.xyz + to*(min(push.radius*2.0, dist*0.5)/dist);
  vec4       clip = scene.viewProject*vec4(at, 1.0);
  const float pixels = abs(scene.project[1][1])*0.5*float(scene.screenRes.y)*push.radius*0.6/dist;
  clip.xy += uv*(max(pixels, LeastPixels)*HaloTimes*2.0*scene.screenResInv)*clip.w;
  clip.z = min(clip.z, clip.w*0.999999);
  gl_Position = power>0.0 ? clip : vec4(0,0,-1,1);
  }
