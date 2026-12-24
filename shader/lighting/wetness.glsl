#ifndef WETNESS_GLSL
#define WETNESS_GLSL

// Wet land in and after rain. Needs `scene` and the sampler `roofMap` (common/graphics/roofmap.h).
// Where the water stands is drawn from noise that is fixed to the world, so a puddle stays where it is, and from the
// hollows of the ground as far as a map with a meter per cell knows them.

uint wetHash(ivec2 p) {
  uint h = uint(p.x)*73856093u ^ uint(p.y)*19349663u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return h;
  }

// Hashed on whole numbers: a hash of float world coordinates rounds differently from pixel to pixel
float wetNoise(vec2 p) {
  const ivec2 i = ivec2(floor(p));
  const vec2  f = p - vec2(i);
  const vec2  u = f*f*(3.0-2.0*f);
  const float a = float(wetHash(i            ) & 0xFFFFu), b = float(wetHash(i+ivec2(1,0)) & 0xFFFFu);
  const float c = float(wetHash(i+ivec2(0,1)) & 0xFFFFu), d = float(wetHash(i+ivec2(1,1)) & 0xFFFFu);
  return mix(mix(a,b,u.x), mix(c,d,u.x), u.y)/65535.0;
  }

float roofHeightAt(vec2 xz) {
  const vec2 uv = (xz - scene.roofMap.xy)*scene.roofMap.z*scene.roofHeight.zw;
  return scene.roofHeight.x + textureLod(roofMap, uv, 0).r*scene.roofHeight.y;
  }

// 1 under the open sky, 0 where the level has a surface well above this place: under a roof, in a cave.
// Near a wall the map lies between roof and ground, which keeps a strip under the eaves dry.
// below: how far under this place the highest surface has to lie, cm; 0 for the ground itself
float openSky(vec2 xz, float y, float below, out float roof) {
  roof = y;
  if(scene.roofMap.w<=0.0)
    return 1.0;
  roof = roofHeightAt(xz);
  return 1.0 - smoothstep(40.0, 110.0, roof - y + below);
  }

struct Wetness {
  float wet;    // 0..1, how wet the surface is
  float puddle; // 0..1, how much of the pixel is standing water
  };

// pos: place in the world, cm. normal: of the surface. dist: from the camera, cm.
// relief: -1..1, how far the surface rises above its surroundings as far as its texture tells, 0 if unknown
// marks: of the g-buffer (common.glsl). Cut out leaves, grass and reeds are no walls, though their cards stand upright:
// the drops come from all sides between them
Wetness wetnessAt(vec3 pos, vec3 normal, float dist, float relief, uint marks) {
  Wetness ret = Wetness(0.0, 0.0);

  // Nothing gets wet under a roof or in a cave. A wall is asked a step in front of it: the map knows one height
  // per place, and at the wall itself that is the roof above it. There the ground has to lie below: under a
  // pitched roof a step to the side only leads closer to the roof
  const bool  plant = isPlant(marks, normal);
  const float wall  = plant ? 0.0 : 1.0 - abs(normal.y);
  const vec2  at    = pos.xz + (plant ? vec2(0) : normal.xz*(1.5/max(scene.roofMap.z, 1e-6)));
  float       roof = pos.y;
  const float open = openSky(at, pos.y, 120.0*wall, roof);
  if(open<=0.0)
    return ret;

  // Rain falls on what faces up, and the wind (along z, see scene.wind) drives it against walls
  const float faced = plant ? 1.0 :
                      smoothstep(-0.3, 0.5, normal.y) + 0.4*min(scene.windStorm, 1.0)*max(-normal.z, 0.0)*step(-0.2, normal.y);
  // Drying leaves patches: the same places dry first every time. Far away only their average is left
  const float far   = smoothstep(8000.0, 16000.0, dist);
  const vec2  q     = pos.xz + pos.y*vec2(0.31, 0.17);
  const float patchy = mix(0.6*wetNoise(q/230.0) + 0.4*wetNoise(q/61.0 + 19.7), 0.5, far);
  ret.wet = clamp(scene.wetness*1.6 - patchy*0.6, 0.0, 1.0)*min(faced, 1.0)*open;

  const float level = scene.puddles*min(scene.wetStrength, 1.5);
  const float flat_ = plant ? 0.0 : smoothstep(0.90, 0.985, normal.y);
  if(level<=0.0 || flat_<=0.0 || dist>30000.0)
    return ret;

  // Water runs to where the ground is lower than around it
  float hollow = 0.0;
  if(scene.roofMap.w>0.0 && abs(roof-pos.y)<60.0) {
    const float cell   = 1.5/scene.roofMap.z;
    const float around = 0.25*(roofHeightAt(at+vec2(cell,0)) + roofHeightAt(at-vec2(cell,0)) +
                               roofHeightAt(at+vec2(0,cell)) + roofHeightAt(at-vec2(0,cell)));
    hollow = clamp((around-roof)/30.0, -1.0, 1.0)*0.18;
    }
  const float shape = 0.55*wetNoise(pos.xz/190.0 + 7.1) + 0.30*wetNoise(pos.xz/83.0 - 3.3) +
                      0.15*mix(wetNoise(pos.xz/29.0 + 11.9), 0.5, smoothstep(2500.0, 6000.0, dist));
  // how deep the water stands here, in units of that noise; below zero for none
  const float depth = shape + hollow - mix(0.86, 0.61, min(level, 1.0)) + 0.06*max(level-1.0, 0.0) - 0.07*relief;
  const float fade  = flat_*open*(1.0 - smoothstep(20000.0, 30000.0, dist));
  ret.puddle = smoothstep(0.0, 0.02, depth)*fade;
  // the ground around a puddle is soaked, also when the rest has dried
  ret.wet    = max(ret.wet, smoothstep(-0.09, 0.0, depth)*fade*min(level*5.0, 1.0));
  return ret;
  }

#endif
