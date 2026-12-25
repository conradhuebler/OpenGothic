#pragma once

#include <Tempest/Vec>

#include <algorithm>
#include <cmath>

/// Does the segment a-b pass the box, seen from above, with this margin
inline bool passesBox(const Tempest::Vec3& a, const Tempest::Vec3& b, const Tempest::Vec3* box, float margin) {
  float t0 = 0, t1 = 1;
  const float from[2] = {a.x, a.z};
  const float dir [2] = {b.x-a.x, b.z-a.z};
  const float lo  [2] = {std::min(box[0].x,box[1].x)-margin, std::min(box[0].z,box[1].z)-margin};
  const float hi  [2] = {std::max(box[0].x,box[1].x)+margin, std::max(box[0].z,box[1].z)+margin};
  for(int i=0; i<2; ++i) {
    if(std::abs(dir[i])<0.001f) {
      if(from[i]<lo[i] || from[i]>hi[i])
        return false;
      continue;
      }
    float ta = (lo[i]-from[i])/dir[i];
    float tb = (hi[i]-from[i])/dir[i];
    if(ta>tb)
      std::swap(ta,tb);
    t0 = std::max(t0,ta);
    t1 = std::min(t1,tb);
    if(t0>t1)
      return false;
    }
  return true;
  }
