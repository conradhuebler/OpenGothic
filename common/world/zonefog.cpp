#include "zonefog.h"

#include <algorithm>
#include <cmath>

using namespace Tempest;

// Three levels in four have a default zone of 100 to 200 m
static const float usualRange = 20000;

static float toLinear(uint8_t c) {
  return std::pow(float(c)/255.f, 2.2f);
  }

void ZoneFog::add(const zenkit::VZoneFog& v) {
  Zone z;
  z.range   = v.range_center;
  z.colored = v.override_color;
  if(!(z.range>0))
    return;

  const float grey = toLinear(120);
  z.fog.color = z.colored ? Vec3(toLinear(v.color.r),toLinear(v.color.g),toLinear(v.color.b))/grey : Vec3(1,1,1);
  // A range far beyond the usual one is how the levels take the fog away again
  z.fog.sky   = v.fade_out_sky ? std::min(1.f, 8000.f/z.range) : 0.f;

  if(v.type==zenkit::VirtualObjectType::zCZoneZFogDefault) {
    if(z.colored) {
      base    = z;
      hasBase = true;
      }
    // Archolos has two of them, 30 m and 2.5 km. Not the one that hides the level
    defaultRange = std::max(defaultRange, z.range);
    return;
    }

  // Some boxes of Odyssee are inside out
  z.center = Vec3(v.bbox.max.x+v.bbox.min.x, v.bbox.max.y+v.bbox.min.y, v.bbox.max.z+v.bbox.min.z)*0.5f;
  z.half   = Vec3(std::abs(v.bbox.max.x-v.bbox.min.x), std::abs(v.bbox.max.y-v.bbox.min.y), std::abs(v.bbox.max.z-v.bbox.min.z))*0.5f;
  z.inner  = std::clamp(v.inner_range_percentage, 0.f, 0.95f);
  if(z.half.x<1.f || z.half.y<1.f || z.half.z<1.f)
    return;
  zones.push_back(z);
  }

float ZoneFog::weight(const Zone& z, const Vec3& p) {
  const auto  d = p-z.center;
  const float r = std::max({std::abs(d.x)/z.half.x, std::abs(d.y)/z.half.y, std::abs(d.z)/z.half.z});
  if(r>=1.f)
    return 0;
  if(r<=z.inner)
    return 1;
  const float a = (1.f-r)/(1.f-z.inner);
  return a*a*(3.f-2.f*a);
  }

ZoneFog::Fog ZoneFog::mkFog(const Zone& z, float defaultRange) {
  // The original engine fogs linearly up to the range. exp(-3) is left there, and as with the linear fog little is lost nearby
  auto        f = z.fog;
  const float k = 3.f/(z.range*z.range);
  const float b = z.colored ? 0.f : 3.f/(defaultRange*defaultRange);
  f.density2 = std::max(0.f, k-b);
  return f;
  }

ZoneFog::Fog ZoneFog::at(const Vec3& camera) const {
  const float range = std::max(defaultRange, usualRange);

  Fog   ret;
  float sum = 0, sumColor = 0;
  auto  mix = [&](const Fog& f, float w) {
    ret.density2 += f.density2*w;
    ret.sky      += f.sky*w;
    // The thicker fog has more say in the color
    const float c = w*(f.density2*range*range + f.sky);
    ret.color += f.color*c;
    sumColor  += c;
    };

  for(auto& z:zones) {
    const float w = weight(z,camera);
    if(w<=0)
      continue;
    mix(mkFog(z,range),w);
    sum += w;
    }
  if(sum>1.f) {
    ret.density2 /= sum;
    ret.sky      /= sum;
    }
  if(hasBase && sum<1.f)
    mix(mkFog(base,range),1.f-sum);
  if(sumColor>0)
    ret.color = ret.color/sumColor;
  return ret;
  }
