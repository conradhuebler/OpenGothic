#ifndef RTSM_COMMON_GLSL
#define RTSM_COMMON_GLSL

#include "common.glsl"

#define DEBUG_IMG 1

const uint NULL               = 0;

const int  RTSM_PAGE_TBL_SIZE = 32;  // small for testing, 64 can be better
const int  RTSM_PAGE_MIPS     = 16;
const float RTSM_SUN_DEPTH    = 8*10*5120.0; // depth range of viewVirtualShadow along the light, see camera.cpp

const int  RTSM_LARGE_TILE    = 128;
const int  RTSM_SMALL_TILE    = 32;
const int  RTSM_BIN_SIZE      = 32;
const int  RTSM_LIGHT_TILE    = 64;

const uint MaxSlices          = 16;
const uint MaxVert            = 64;
const uint MaxPrim            = 64;
const uint MaxInd             = (MaxPrim*3);

const float NormalBias        = 0.0015;
// omni pass: geometry of the level itself, ground and walls, in the flags of a triangle (the byte of the bucket flags,
// of which the pass reads only BK_SOLID) and, for a whole meshlet, in the vertex count of its header. A light
// without shadows is stopped by the level alone, and so is the part of every light without a shadow, see FillLight
const uint  RTSM_TRI_LEVEL    = 0x80;
const uint  RTSM_MESH_LEVEL   = 0x80000000;
const uint  BIN_BAD_BIT       = 0x80000000;

const uint  sizeof_Light      = 2 + 4*6;
// second word of a light of a tile, before rtsm_omni_compact: some pixel of the tile is within its range
const uint  LIGHT_IN_RANGE    = 1;
// one tile-light pair of the omni pass: tile and light (2), and behind it a light without occluders (10), for when the
// list of its triangles finds no memory: the tile is then lit without a shadow instead of staying black
const uint  sizeof_OmniLight  = 5 + 5; // header and colour of a list in rtsm_omni_primitive, without its triangles
const uint  sizeof_OmniTask   = 2 + sizeof_OmniLight;

struct RtsmHeader {
  uint visCount;
  uint one1;
  uint one2;
  };

struct LightId {
  uint id;
  uint aabb_low;
  uint aabb_high;
  uint planeBits;
  };

// [PATCHES] lampShadowRange: 0 for a light whose shadows are traced, 1 for one that only gives light, between them
// over a quarter of the range, so that nothing changes at once as the camera moves. All passes ask this the same way:
// rtsm_omni_bboxes gives a light that is 1 no ray, and with that no geometry (see LIGHT_IN_RANGE)
float lampFarPart(const vec3 lightPos, const vec3 camPos, const float shadowRange) {
  if(shadowRange<=0)
    return 0;
  return clamp((distance(lightPos, camPos) - shadowRange)/(0.25*shadowRange), 0.0, 1.0);
  }

// utility

float edgeFunction(const vec2 a, const vec2 b, const vec2 c) {
  return (c.x - a.x) * (b.y - a.y) - (c.y - a.y) * (b.x - a.x);
  }

vec4 bboxOf(vec2 a, vec2 b, vec2 c) {
  vec4 ret;
  ret.x = min(a.x, min(b.x, c.x));
  ret.z = max(a.x, max(b.x, c.x));
  ret.y = min(a.y, min(b.y, c.y));
  ret.w = max(a.y, max(b.y, c.y));
  return ret;
  }

bool bboxIntersect(vec4 a, vec4 b) {
  if(b.z < a.x || b.x > a.z)
    return false;
  if(b.w < a.y || b.y > a.w)
    return false;
  return true;
  }

bool bboxIncludes(vec4 aabb, vec2 p) {
  if(aabb.x < p.x && p.x < aabb.z &&
     aabb.y < p.y && p.y < aabb.w)
    return true;
  return false;
  }

//
bool planetOcclusion(float viewPos, vec3 sunDir) {
  const float y = RPlanet + max(viewPos*0.1, 0);
  if(rayIntersect(vec3(0,y,0), sunDir, RPlanet)>=0)
    return true;
  return false;
  }

// primitive-list
uint packMeshHeader(uint bucketId, uint primCnt) {
  return (bucketId << 8) | (primCnt & 0xFF);
  }

uint unpackPrimitiveCount(uint v) {
  return v & 0xFF;
  }

uint unpackBucketId(uint v) {
  return v >> 8;
  }

// A triangle of a meshlet in the scratch buffer, in one word: where the meshlet starts and which of its 64
// triangles. A meshlet starts on an even word, so 27 bits of address are enough for the 512 MB the buffer grows to.
// (Eight bits for the triangle left 24 for the address, which is exactly the first 64 MB: beyond them the address was
// cut off, the pass read whatever lay there as a triangle and as its texture number, and the device was lost.)
uint packPrimitiveId(uint meshlet, uint prim) {
  return (meshlet << 5) | prim;
  }

uint unpackPrimitiveMeshlet(uint pkg) {
  return (pkg >> 5) & ~1u;
  }

uint unpackPrimitiveIndex(uint pkg) {
  return pkg & 0x3F;
  }

// omni-lights
uint rayToFace(vec3 d) {
  const vec3 ad = abs(d);
  if(ad.x > ad.y && ad.x > ad.z)
    return d.x>=0 ? 0 : 1;
  if(ad.y > ad.x && ad.y > ad.z)
    return d.y>=0 ? 2 : 3;
  if(ad.z > ad.x && ad.z > ad.y)
    return d.z>=0 ? 4 : 5;
  return 0;
  }

vec3 vecToFace(vec3 pos, uint face){
  // cubemap-face
  switch(face) {
    case 0: pos = vec3(pos.yz, +pos.x); break;
    case 1: pos = vec3(pos.zy, -pos.x); break;
    case 2: pos = vec3(pos.zx, +pos.y); break;
    case 3: pos = vec3(pos.xz, -pos.y); break;
    case 4: pos = vec3(pos.xy, +pos.z); break;
    case 5: pos = vec3(pos.yx, -pos.z); break;
    }
  return pos.xyz;
  }

vec2 rayToFace(vec3 pos, uint face) {
  // cubemap-face
  switch(face) {
    case 0: pos = vec3(pos.yz, +pos.x); break;
    case 1: pos = vec3(pos.zy, -pos.x); break;
    case 2: pos = vec3(pos.zx, +pos.y); break;
    case 3: pos = vec3(pos.xz, -pos.y); break;
    case 4: pos = vec3(pos.xy, +pos.z); break;
    case 5: pos = vec3(pos.yx, -pos.z); break;
    }
  return pos.xy/pos.z;
  }

vec3 faceToRay(vec2 xy, uint face) {
  vec3 pos = /*normalize*/(vec3(xy, 1.0));
  switch(face) {
    case 0: pos = vec3(+pos.z, pos.xy); break;
    case 1: pos = vec3(-pos.z, pos.yx); break;
    case 2: pos = vec3(pos.y, +pos.z, pos.x); break;
    case 3: pos = vec3(pos.x, -pos.z, pos.y); break;
    case 4: pos = vec3(pos.xy, +pos.z); break;
    case 5: pos = vec3(pos.yx, -pos.z); break;
    }
  return pos;
  }

#endif
