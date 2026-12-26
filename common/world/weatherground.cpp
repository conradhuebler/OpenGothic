#include "weatherground.h"

#include <algorithm>
#include <cmath>

#include "graphics/roofmap.h"

using namespace Tempest;

static float smooth(float a, float b, float x) {
  const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

static float lerp(float a, float b, float t) {
  return a + (b-a)*t;
  }

// wetHash and wetNoise of wetness.glsl
static uint32_t wetHash(int32_t x, int32_t y) {
  uint32_t h = uint32_t(x)*73856093u ^ uint32_t(y)*19349663u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return h;
  }

static float wetNoise(float x, float y) {
  const float   fx = std::floor(x), fy = std::floor(y);
  const int32_t ix = int32_t(fx),   iy = int32_t(fy);
  const float   u  = (x-fx)*(x-fx)*(3.f-2.f*(x-fx)), v = (y-fy)*(y-fy)*(3.f-2.f*(y-fy));
  auto corner = [&](int dx, int dy) { return float(wetHash(ix+dx, iy+dy) & 0xFFFFu); };
  return lerp(lerp(corner(0,0), corner(1,0), u), lerp(corner(0,1), corner(1,1), u), v)/65535.f;
  }

// openSky of wetness.glsl, for the ground itself
static float openSky(const RoofMap* roof, float x, float z, float y) {
  if(roof==nullptr || roof->isEmpty())
    return 1.f;
  return 1.f - smooth(40.f, 110.f, roof->sampleHeight(x,z) - y);
  }

// wetnessAt of wetness.glsl for ground, without the relief of the texture
static void wetnessAt(const RoofMap* roof, const Vec3& pos, const Vec3& normal, float camDist,
                      const WeatherGround::State& s, float& wet, float& puddle) {
  wet    = 0;
  puddle = 0;
  const float cell = (roof!=nullptr && !roof->isEmpty()) ? 1.5f*roof->cellSize : 0.f;
  const float wall = 1.f - std::abs(normal.y);
  const float ax   = pos.x + normal.x*cell, az = pos.z + normal.z*cell;
  float       top  = pos.y;
  float       open = 1.f;
  if(cell>0.f) {
    top  = roof->sampleHeight(ax,az);
    open = 1.f - smooth(40.f, 110.f, top - pos.y + 120.f*wall);
    }
  if(open<=0.f)
    return;

  const float faced  = smooth(-0.3f, 0.5f, normal.y);
  const float far    = smooth(8000.f, 16000.f, camDist);
  const float qx     = pos.x + pos.y*0.31f, qz = pos.z + pos.y*0.17f;
  const float patchy = lerp(0.6f*wetNoise(qx/230.f, qz/230.f) + 0.4f*wetNoise(qx/61.f+19.7f, qz/61.f+19.7f), 0.5f, far);
  wet = std::clamp(s.wetness*1.6f - patchy*0.6f, 0.f, 1.f)*std::min(faced, 1.f)*open;

  const float level = s.puddles*std::min(s.wetStrength, 1.5f);
  const float flat  = smooth(0.90f, 0.985f, normal.y);
  if(level<=0.f || flat<=0.f || camDist>30000.f)
    return;

  float hollow = 0;
  if(cell>0.f && std::abs(top-pos.y)<60.f) {
    const float around = 0.25f*(roof->sampleHeight(ax+cell,az) + roof->sampleHeight(ax-cell,az) +
                                roof->sampleHeight(ax,az+cell) + roof->sampleHeight(ax,az-cell));
    hollow = std::clamp((around-top)/30.f, -1.f, 1.f)*0.18f;
    }
  const float shape = 0.55f*wetNoise(pos.x/190.f+7.1f, pos.z/190.f+7.1f) +
                      0.30f*wetNoise(pos.x/83.f-3.3f,  pos.z/83.f-3.3f) +
                      0.15f*lerp(wetNoise(pos.x/29.f+11.9f, pos.z/29.f+11.9f), 0.5f, smooth(2500.f, 6000.f, camDist));
  const float depth = shape + hollow - lerp(0.86f, 0.61f, std::min(level, 1.f)) + 0.06f*std::max(level-1.f, 0.f);
  puddle = smooth(0.f, 0.02f, depth)*flat*open*(1.f - smooth(20000.f, 30000.f, camDist));
  }

// hailLayerAt of hail.glsl: the areal cover of the layer as it fell
static float hailAt(const RoofMap* roof, const Vec3& pos, const Vec3& normal, float hail) {
  if(hail<=0.f)
    return 0.f;
  const float slope = smooth(0.45f, 0.8f, normal.y);
  if(slope<=0.f)
    return 0.f;
  const float wx = (wetNoise(pos.x/75.f, pos.z/75.f)           - 0.5f)*220.f;
  const float wz = (wetNoise(pos.x/75.f+57.f, pos.z/75.f+57.f) - 0.5f)*220.f;
  const float x  = pos.x+wx, z = pos.z+wz;
  float open = 0.4f*openSky(roof, x, z, pos.y);
  open += 0.15f*(openSky(roof, x+110.f, z+40.f,  pos.y) + openSky(roof, x-40.f, z+110.f, pos.y) +
                 openSky(roof, x-110.f, z-40.f,  pos.y) + openSky(roof, x+40.f, z-110.f, pos.y));

  float shelter = 0;
  if(roof!=nullptr && !roof->isEmpty()) {
    // under water, or what floats on it
    open *= 1.f - smooth(pos.y-40.f, pos.y-20.f, roof->sampleWater(pos.x,pos.z));
    const float top = roof->sampleHeight(pos.x,pos.z);
    if(std::abs(top-pos.y)<60.f) {
      const float cell   = 1.5f*roof->cellSize;
      const float around = 0.25f*(roof->sampleHeight(pos.x+cell,pos.z) + roof->sampleHeight(pos.x-cell,pos.z) +
                                  roof->sampleHeight(pos.x,pos.z+cell) + roof->sampleHeight(pos.x,pos.z-cell));
      const float upwind = roof->sampleHeight(pos.x,pos.z-cell);
      shelter = 0.2f*std::clamp((around-top)/30.f, -1.f, 1.f) + 0.25f*std::clamp((upwind-top)/80.f, 0.f, 1.f);
      }
    }
  if(open<=0.f)
    return 0.f;

  const float qx     = pos.x + pos.y*0.31f, qz = pos.z + pos.y*0.17f;
  const float patchy = 0.5f*wetNoise(qx/170.f+31.f, qz/170.f+31.f) + 0.3f*wetNoise(qx/53.f-17.f, qz/53.f-17.f) +
                       0.2f*wetNoise(qx/14.f+5.f, qz/14.f+5.f);
  const float cover  = smooth(0.f, 0.5f, hail*0.95f*lerp(0.35f, 1.f, open) + shelter - patchy);
  return cover*slope*smooth(0.f, 0.5f, open);
  }

WeatherGround::Kind WeatherGround::at(const RoofMap* roof, const Vec3& pos, const Vec3& normal, float camDist,
                                      const State& s) {
  float wet = 0, puddle = 0;
  if(s.wetStrength>0.f && (s.wetness>0.f || s.puddles>0.f))
    wetnessAt(roof, pos, normal, camDist, s, wet, puddle);
  // standing water swallows the grains
  if(puddle>0.5f)
    return Puddle;
  if(hailAt(roof, pos, normal, s.hail)>0.35f)
    return Graupel;
  return wet>0.75f ? Soaked : Dry;
  }
