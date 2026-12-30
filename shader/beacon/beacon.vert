#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"

// The glow of a beacon (Fires): a quad before the flame, never smaller than a few pixels however far off

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(push_constant, std430) uniform Push {
  vec4 flame; // xyz: its place, w: how much it burns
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

// radius of the flame, and the least radius of its point on the screen
const float FlameRadius = 90.0;
const float LeastPixels = 2.0;
const float HaloTimes   = 5.0;

void main() {
  const vec3  to   = scene.camPos - push.flame.xyz;
  const float dist = max(length(to), 1.0);
  // near by the flame itself is seen
  power = push.flame.w*smoothstep(push.fadeNear, push.fadeFar, dist);
  uv    = quad[gl_VertexIndex];

  // the lantern room of the tower does not hide its own light
  const vec3 at   = push.flame.xyz + to*(min(400.0, dist*0.5)/dist);
  vec4       clip = scene.viewProject*vec4(at, 1.0);
  const float pixels = abs(scene.project[1][1])*0.5*float(scene.screenRes.y)*FlameRadius/dist;
  clip.xy += uv*(max(pixels, LeastPixels)*HaloTimes*2.0*scene.screenResInv)*clip.w;
  // farther than the far plane it is still there, before the sky
  clip.z = min(clip.z, clip.w*0.999999);
  gl_Position = power>0.0 ? clip : vec4(0,0,-1,1);
  }
