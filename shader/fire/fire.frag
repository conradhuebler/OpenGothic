#version 450

#extension GL_GOOGLE_include_directive : enable

// Flames as volumes of hot gas: the ray of each pixel is walked through the box of a flame, and what glows on the way
// is added up. What the gas looks like is in flame.glsl; the picture of the noise is made by fire_noise.comp, the
// flow of level 2 by fire_sim.comp.

#include "scene.glsl"
#include "common.glsl"
#include "fire/fire.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1, std430) readonly buffer Flames {
  FireInstance flame[];
  };
layout(binding = 2) uniform sampler2D depth;
layout(binding = 3) uniform sampler3D noise;
layout(binding = 4) uniform sampler3D grid0;
layout(binding = 5) uniform sampler3D grid1;
layout(binding = 6) uniform sampler3D grid2;

layout(location = 0) in flat int fireId;
layout(location = 1) in vec3     toPoint;

layout(location = 0) out vec4 outColor;

#define fireNoiseTex noise
vec4 fireGridAt(int id, vec3 uvw) {
  if(id==0)
    return textureLod(grid0, uvw, 0.0);
  if(id==1)
    return textureLod(grid1, uvw, 0.0);
  return textureLod(grid2, uvw, 0.0);
  }
#include "fire/flame.glsl"

void main() {
  const FireInstance f   = flame[fireId];
  const vec3         dir = normalize(toPoint);
  const vec3         cam = scene.camPos;

  vec3 lo, hi;
  fireBox(f, lo, hi);
  const vec3  inv = 1.0/dir;
  const vec3  a   = (lo - cam)*inv;
  const vec3  b   = (hi - cam)*inv;
  const vec3  mn  = min(a, b);
  const vec3  mx  = max(a, b);
  float       t0  = max(max(mn.x, mn.y), max(mn.z, 5.0));
  float       t1  = min(min(mx.x, mx.y), mx.z);
  // written so that a number that is none ends here too
  if(!(t1>t0))
    discard;

  // up to what stands in the way: the linear depth grows with the distance along the ray
  const float zs   = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  const vec4  ref  = scene.viewProject*vec4(cam + dir*1000.0, 1.0);
  const float zRef = linearDepth(ref.z/ref.w, scene.clipInfo);
  if(zs<1.0)
    t1 = min(t1, linearDepth(zs, scene.clipInfo)*1000.0/max(zRef, 1.0));
  // written so that a number that is none ends here too
  if(!(t1>t0))
    discard;

  // as many steps as the flame has pixels to show for, and none shorter than a third of its finest wisps
  const float pixels = abs(scene.project[1][1])*0.5*float(scene.screenRes.y)*f.height/max(t0, 50.0);
  const float finest = f.kind<0.5 ? 0.25*f.radius : 0.12*f.radius;
  // the box of a grid is mostly air, which costs little
  const bool  grid   = f.sim>=0 && f.simMix>0.0;
  const float wanted = min(pixels*(grid ? 0.5 : 0.4), (t1 - t0)/finest);
  const int   steps  = wanted>12.0 ? int(min(wanted, grid ? 96.0 : 72.0)) : 12;
  // the pattern changes with every frame, so that what smooths the picture over time also smooths the steps
  const float jitter = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) +
                             0.61803399*float(scene.tickCount32 % 16u));
  const float time   = float(scene.tickCount32 % 1048576u)*0.001;

  const vec4 ret = flameMarch(f, cam, dir, t0, t1, steps, jitter, time);
  if(ret.a<=0.0005 && dot(ret.rgb, vec3(1.0))<=0.0005)
    discard;
  outColor = ret;
  }
