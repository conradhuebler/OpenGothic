#pragma once

#include <Tempest/Vec>
#include <cstdint>
#include <unordered_map>
#include <vector>

class Npc;
class World;

// Where characters walk: grass, wheat and bushes are pushed away there and swing back (shader/wind.glsl).
// Each character near the camera pushes where it stands; behind a walking one a trail of fading, swinging points
// stays for a moment.
class GrassBend final {
  public:
    static constexpr size_t MaxPoints = 32;

    // xyz: place of the feet (cm), w: strength of the push, negative while the plants swing back past rest
    void update(const World& world, const Tempest::Vec3& camera, uint64_t time);
    void clear();

    Tempest::Vec4 point[MaxPoints] = {};
    size_t        count = 0;

  private:
    struct Trail {
      Tempest::Vec3 pos;
      uint64_t      time = 0;
      };
    struct Walker {
      Tempest::Vec3 last;
      uint64_t      seen = 0;
      Tempest::Vec3 before;    // place in the frame before
      float         speed = 0; // cm per second, smoothed
      };

    std::vector<Trail>                    trail;
    std::unordered_map<const Npc*,Walker> walkers;
    uint64_t                              lastTime = 0;
  };
