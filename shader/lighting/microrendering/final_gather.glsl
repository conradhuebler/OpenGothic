#ifndef MICRORENDERING_FINAL_GATHER_GLSL
#define MICRORENDERING_FINAL_GATHER_GLSL

#include "lighting/microrendering/microrendering.glsl"

layout(binding = 5, std430) readonly buffer HashTable { uint hashTable[]; };
layout(binding = 6, std430) readonly buffer Probes { uint numProbes; probe probes[]; };
layout(binding = 7) uniform sampler2D depth;

uint findProbe(ivec3 gridPos) {
  const uint h = probeGridPosHash(gridPos) % uint(hashTable.length());
  uint id = hashTable[h];
  for(int i = 0; i < 8 && id != NULL && id <= numProbes && id < probes.length(); ++i) {
    if(probes[id].pos == gridPos)
      return id;
    id = probes[id].pNext;
    }
  return NULL;
  }

float gatherOpen = 1; // of the probes around the pixel last gathered

vec3 finalGather(ivec2 pixel, vec3 normal) {
  const ivec2 size = textureSize(depth, 0);
  const float z    = texelFetch(depth, pixel, 0).r;
  if(numProbes == 0u || z >= SKY_DEPTH)
    return skyIrradiance(normal); //TODO: store plain sky in probe zero

  const vec3 pos = probeWorldPos(pixel, size, z, scene.viewProjectInv);
  const int  lod = probeGridComputeLod(distance(pos, scene.camPos), scene.project[1][1], size);

  probeQuery cage;
  probeQueryInitialize(cage, pos, lod);

  const vec3 f = fract(pos / cage.step);
  const vec4 basis = probeSh2Basis(normal);
  vec3  light  = vec3(0);
  float weight = 0.0;
  float open   = 0.0;
  float openW  = 0.0;
  float litW   = 0.0;
  vec3  lit    = vec3(0);
  while(probeQueryProceed(cage)) {
    const ivec3 corner = ivec3(cage.iterator - 1);
    const vec3  tri    = mix(f, 1.0 - f, notEqual(corner & ivec3(1, 2, 4), ivec3(0)));
    const float w      = tri.x * tri.y * tri.z;
    if(w <= 0.0 || dot(probeQueryWorldPos(cage) - pos, normal) < -0.1)
      continue;

    const uint id = findProbe(probeQueryGridPos(cage));
    if(id == NULL)
      continue;

    const vec3 sh = vec3(dot(probes[id].sh2R, basis), dot(probes[id].sh2G, basis), dot(probes[id].sh2B, basis));
    light  += sh * w;
    weight += w;
    // a probe counts for more the more of the sky it sees: one at a wall may sit inside of it or behind it, and
    // would darken the sunny side
    const float o = probes[id].open;
    const float k = w * smoothstep(0.0, 0.1, o);
    lit   += sh * k;
    litW  += k;
    open  += o * o * w;
    openW += o * w;
    }
  if(weight > 0.0)
    gatherOpen = openW > 0.0 ? open / openW : 0.0;
  // [PATCHES] darkCaves: the same for the light they give back; where none sees the sky their dark stays
  if(scene.darkRooms > 0.0 && litW > 0.05*weight)
    return max(lit / litW, vec3(0));
  return weight > 0.0 ? max(light / weight, vec3(0)) : skyIrradiance(normal);
  }

#endif
