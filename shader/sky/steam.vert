#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_control_flow_attributes : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D roofMap;
layout(binding = 3) uniform sampler2D gbufDiffuse;

#include "lighting/hail.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"
#include "sky/steam.glsl"

// Wet land steaming in warm sunshine: thin wisps that rise from the ground, the puddles and the roofs, a metre or two,
// and drift with the wind. One place for a wisp per cell of a grid that is fixed to the world; what grows there is
// drawn anew for every rise. The ground and the roofs are the highest surface of the roof map, so nothing steams
// under a roof or in a cave, and the places are those the wetness of the surface is seen at (wetness.glsl)

out gl_PerVertex {
  vec4 gl_Position;
  };
layout(location = 0) out vec2       uv;      // x: -1..1 across the wisp, y: 0..1 up
layout(location = 1) out vec3       toPoint; // from the camera, cm
layout(location = 2) out flat vec4  wisp;    // opacity, seed, age 0..1

const vec2 Corner[6] = { vec2(-1,0), vec2(1,0), vec2(1,1),  vec2(-1,0), vec2(1,1), vec2(-1,1) };

float rand(ivec2 p, uint salt) {
  return float(wetHash(p + ivec2(salt*127u, salt*311u)) & 0xFFFFu)/65535.0;
  }

// 1 if the sun reaches this place: no wall and no hill of the level stands in its way. A few looks only
float sunSeen(vec3 pos) {
  const float Far[4] = { 150.0, 400.0, 1000.0, 2500.0 };
  [[unroll]]
  for(int i=0; i<4; ++i) {
    const vec3 p = pos + scene.sunDir*Far[i];
    if(roofHeightAt(p.xz) > p.y + 60.0)
      return 0.0;
    }
  return 1.0;
  }

void main() {
  // nothing, unless all of the below says otherwise
  gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
  uv          = vec2(0);
  toPoint     = vec3(0);
  wisp        = vec4(0);

  if(scene.roofMap.w<=0.0 || scene.steam<=0.0)
    return;

  const ivec2 cell = ivec2(floor(scene.camPos.xz/SteamCell)) +
                     ivec2(gl_InstanceIndex % SteamGrid, gl_InstanceIndex / SteamGrid) - ivec2(SteamGrid/2);

  const float time  = float(scene.tickCount32 % 1048576u)*0.001;
  const float span  = 4.0 + 3.0*rand(cell, 1u);
  const float turn  = time/span + rand(cell, 2u);
  const float age   = fract(turn);
  // the place of this rise
  const ivec2 born  = cell*ivec2(1,7) + ivec2(int(floor(turn))*13, int(floor(turn)));
  const vec2  xz    = (vec2(cell) + vec2(rand(born, 3u), rand(born, 4u)))*SteamCell;

  const float away  = length(xz - scene.camPos.xz);
  if(away>SteamFar)
    return;
  // behind the camera
  const vec4 test = scene.viewProject*vec4(xz.x, scene.camPos.y, xz.y, 1.0);
  if(test.w < -800.0)
    return;

  // ground or roof; none over an edge or a wall, where the map lies between the two
  const vec2  at   = (xz - scene.roofMap.xy)*scene.roofMap.z*scene.roofHeight.zw;
  const vec4  code = textureGather(roofMap, at, 0);
  const float low  = min(min(code.x, code.y), min(code.z, code.w));
  const float high = max(max(code.x, code.y), max(code.z, code.w));
  if(low<=0.0 || (high-low)*scene.roofHeight.y>180.0)
    return;
  const vec3  ground = vec3(xz.x, roofHeightAt(xz), xz.y);
  if(hailDryLand(ground)<0.5)
    return;

  // dark ground takes up the sun and steams, light ground hardly: by the colour of what is seen there. Half of it
  // where the ground is not in the picture
  float dark = 0.5;
  const vec4 seenAt = scene.viewProject*vec4(ground, 1.0);
  if(seenAt.w>0.0 && all(lessThan(abs(seenAt.xy), vec2(seenAt.w)))) {
    const vec3 albedo = textureLod(gbufDiffuse, seenAt.xy/seenAt.w*0.5 + 0.5, 0.0).rgb;
    dark = 1.0 - smoothstep(0.22, 0.40, dot(albedo, vec3(0.2125, 0.7154, 0.0721)));
    }
  if(dark<=0.05)
    return;

  // how much water there is to give off steam: puddles most, then the soaked ground, and melting graupel
  const Wetness w     = wetnessAt(ground, vec3(0,1,0), away, 0.0, 0u);
  float         water = max(w.wet*0.8, w.puddle);
  water = max(water, hailAt(ground, vec3(0,1,0), 10.0, 0u));
  // thin patches: some places steam much, others around them not at all
  const float patches = smoothstep(0.2, 0.55, wetNoise(xz/900.0 + vec2(3.7, -1.9) + vec2(0.0, -time*0.02)));
  const float give    = smoothstep(0.02, 0.6, water)*patches;
  if(rand(born, 5u)>=give*min(scene.steam, 1.0))
    return;

  const float sun = cloudShadow(ground)*sunSeen(ground + vec3(0, 30, 0))*smoothstep(0.08, 0.4, scene.sunDir.y);
  if(sun<=0.05)
    return;

  // it rises and widens, and the wind (along z) takes it along, faster the higher it is
  const float rise   = (90.0 + 110.0*rand(born, 6u))*age;
  const float wind   = 35.0 + 220.0*min(scene.windStorm, 1.5);
  const float drift  = wind*span*age*(0.4 + 0.6*age);
  const float sway   = 25.0*sin(age*5.0 + 6.3*rand(born, 7u));
  const float width  = (30.0 + 40.0*rand(born, 8u))*(0.6 + 0.9*age);
  const float height = (100.0 + 100.0*rand(born, 9u))*(0.6 + 0.6*age);
  const vec3  foot   = ground + vec3(sway, rise - 10.0, drift);

  const vec3  view   = foot - scene.camPos;
  const vec3  side   = normalize(vec3(view.z, 0.0, -view.x) + vec3(1e-3, 0.0, 0.0));
  const vec2  c      = Corner[gl_VertexIndex];
  const vec3  pos    = foot + side*(c.x*width) + vec3(0.0, c.y*height, c.y*min(wind*0.5, 120.0));

  const float fade   = smoothstep(0.0, 0.2, age)*(1.0 - smoothstep(0.45, 1.0, age))*
                       (1.0 - smoothstep(0.6*SteamFar, SteamFar, away));
  uv          = c;
  toPoint     = pos - scene.camPos;
  wisp        = vec4(fade*sun*min(scene.steam, 1.0)*(1.0 + 0.5*max(scene.steam-1.0, 0.0))*
                     (0.6 + 0.4*smoothstep(0.1, 0.8, water))*dark, rand(born, 10u)*64.0, age, 0.0);
  gl_Position = scene.viewProject*vec4(pos, 1.0);
  }
