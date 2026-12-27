#pragma once

#include <algorithm>
#include <cmath>

// A hull on its way down a slip: where its keel lies and how far its bow dips, by how far along the way its middle
// has come. Distances are cm along the slip from its lip, below zero before it. Nothing here knows the engine, see
// tests/controller
namespace ShipLaunch {
  inline constexpr float Support    = 450.f; // the keel rests this far before and behind the middle
  inline constexpr float KeelDepth  = 168.f; // of the middle of the ship above its keel
  inline constexpr float Draft      = 100.f; // of the keel below the water, afloat
  inline constexpr float SwerveWay  = 250.f; // within this way a ship beside the slip has come onto it

  struct Slip {
    float from   = 0; // where the middle starts, below zero
    float keel   = 0; // height of the keel there
    float lip    = 0; // height of the slip at its lip
    float length = 0; // of the slope beyond the lip, level
    float foot   = 0; // height at its lower end
    float water  = 0; // surface of the water at the end

    float ground(float at) const {
      if(at<0)
        return keel + (lip-keel)*std::clamp(from<0 ? (at-from)/-from : 1.f, 0.f, 1.f);
      return lip + (foot-lip)*std::min(at/std::max(length,1.f), 1.f);
      }
    float floating() const { return water-Draft; }
    };

  struct Pose {
    float keel    = 0; // under the middle
    float bow     = 0; // under the fore support
    float tilt    = 0; // of the bow, radians, below zero going down
    bool  afloat  = false;
    };

  inline Pose pose(const Slip& s, float at) {
    Pose p;
    p.bow = std::max(s.ground(at+Support), s.floating());
    const float stern = std::max(s.ground(at-Support), s.floating());
    // a hull pivots on the lip: the middle does not sink into what it lies on
    p.keel   = std::max({(p.bow+stern)*0.5f, s.ground(at), s.floating()});
    p.tilt   = std::atan2(p.bow-stern, 2.f*Support);
    p.afloat = (p.bow<=s.floating()+1.f && stern<=s.floating()+1.f) || at-Support>s.length;
    return p;
    }

  // cm/s^2: it creeps off the blocks and runs on the slope
  inline float pull(const Slip& s, float at) {
    return at>-Support && at<s.length ? 150.f : 60.f;
    }
  }
