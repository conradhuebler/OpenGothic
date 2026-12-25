#pragma once

#include <Tempest/StorageBuffer>
#include <Tempest/Vec>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "resources.h"

class Npc;
class World;
class Skeleton;

// Where characters and animals walk through lying graupel, their feet leave prints (shader/lighting/hail.glsl).
// The prints are kept in a grid of cells fixed to the world that wraps around every 64 m, so nothing has to be
// scrolled with the camera: a shader reads the one cell its place falls into and compares the places in it.
class Footprints final {
  public:
    // the grid, as in shader/lighting/hail.glsl
    static constexpr int   Cells = 128;
    static constexpr int   Slots = 6;
    static constexpr float Cell  = 50; // cm

    // fall: graupel fallen so far in layers of full cover, fresh grains fill what was trodden
    void update(const World& world, const Tempest::Vec3& camera, uint64_t time, float fall);
    // no graupel lies: all is forgotten and freed
    void clear();
    // the copy of this frame; an empty grid of no cells, if nothing is tracked
    void prepare(uint8_t fId);
    auto buffer() const -> const Tempest::StorageBuffer& { return *current; }

  private:
    struct Print {
      float x = 0, z = 0, y = 0, yaw = 0;
      float halfLength = 0, birth = 0, fall = 0, paw = 0; // halfLength 0: free slot
      };
    struct Header {
      float now = 0, fall = 0, cells = 0, pad = 0;
      };

    struct Legs {
      size_t bone[4] = {};
      bool   hand[4] = {};
      size_t count   = 0;
      };
    struct Foot {
      Tempest::Vec3 last;
      Tempest::Vec3 printed;
      bool          swung = false;
      };
    struct Walker {
      const Skeleton* skeleton = nullptr;
      Tempest::Vec3   pos;      // of the body at the last sample
      Foot            foot[4];
      uint64_t        sample = 0;
      uint64_t        seen   = 0;
      };

    const Legs& legsOf(const Skeleton& sk, bool boots);
    void        walk (const World& world, const Npc& npc, Walker& w, uint64_t time, float fall);
    void        stamp(const World& world, Tempest::Vec3 at, float yaw, float halfLength, bool paw, uint64_t time, float fall);

    std::unordered_map<const Npc*,Walker>    walkers;
    std::unordered_map<const Skeleton*,Legs> legs;
    std::vector<Print>                       prints;     // Cells*Cells*Slots, empty as long as nothing was trodden
    std::vector<uint32_t>                    dirty[Resources::MaxFramesInFlight];
    Tempest::StorageBuffer                   gpu[Resources::MaxFramesInFlight];
    bool                                     stale[Resources::MaxFramesInFlight] = {}; // to be written whole
    Tempest::StorageBuffer                   none;
    const Tempest::StorageBuffer*            current = nullptr;
    const World*                             owner   = nullptr;
    Header                                   header;
    uint64_t                                 start    = 0;
    uint64_t                                 lastTime = 0;
  };
