#pragma once

#include <Tempest/Point>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

/// Where somebody walked lately (breadcrumbs), for [PATCHES] followDirect. A follower who cannot walk straight to the hero
/// walks to the newest of these points that he can reach straight. The points are not trusted: every walk to one of them
/// is tested like any other, so old ones and ones behind a jump do no harm. Not saved.
class FollowTrail final {
  public:
    static constexpr float  Spacing  = 100;  // cm between two points
    static constexpr float  Teleport = 1500; // a longer step than this is no walk
    static constexpr float  Range    = 3000; // points farther from the follower are not looked at
    static constexpr float  MinStep  = 80;   // nor ones he stands on
    static constexpr size_t Capacity = 256;

    void add(const void* world, const Tempest::Vec3& at) {
      if(world!=owner) {
        clear();
        owner = world;
        }
      if(!points.empty()) {
        const float d = (at-points.back()).length();
        if(d<Spacing)
          return;
        if(d>Teleport)
          points.clear();
        }
      if(points.size()>=Capacity)
        points.erase(points.begin(), points.begin()+Capacity/4);
      points.push_back(at);
      }

    void   clear()      { points.clear(); }
    size_t size() const { return points.size(); }

    /// The newest point from `at` on for which `free` holds. Points that the follower has behind him are left alone:
    /// none older than the one next to him. Few points are tested, the older the farther apart
    template<class F>
    bool pick(const void* world, const Tempest::Vec3& at, const F& free, Tempest::Vec3& out) const {
      if(world!=owner || points.empty())
        return false;
      size_t first = 0;
      float  best  = 300;
      for(size_t i=0; i<points.size(); ++i) {
        const auto  d    = points[i]-at;
        const float flat = std::sqrt(d.x*d.x+d.z*d.z);
        if(std::abs(d.y)<150 && flat<best+50) {
          first = i;
          best  = std::min(best,flat);
          }
        }

      size_t seen = 0, next = 0, step = 1, failed = points.size(); // oldest point tested in vain
      for(size_t i=points.size(); i>first; --i) {
        const auto& p    = points[i-1];
        const auto  d    = p-at;
        const float flat = std::sqrt(d.x*d.x+d.z*d.z);
        if(flat>Range || flat<MinStep)
          continue;
        // every point near the newest one and near the follower's end, in between with growing gaps
        if(seen++<next && i-1>first+2)
          continue;
        if(free(p)) {
          // the gap to the last point that was not free may hold a newer one
          out = p;
          for(size_t lo=i-1, hi=failed; lo+1<hi;) {
            const size_t mid = (lo+hi)/2;
            if((points[mid]-at).length()<=Range && free(points[mid])) {
              out = points[mid];
              lo  = mid;
              } else {
              hi = mid;
              }
            }
          return true;
          }
        failed = i-1;
        if(seen>3)
          step += step/2+1;
        next = seen+step-1;
        }
      return false;
      }

  private:
    const void*                owner = nullptr;
    std::vector<Tempest::Vec3> points;
  };
