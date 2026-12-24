#pragma once

#include <Tempest/Vec>
#include <cstdint>
#include <unordered_map>
#include <vector>

class WorldView;
class World;

// Hot air rises over fires, candles, lava and the flames of spells, and what lies behind it wavers
// (shader/heat_haze.frag). Gathers the hot places near the camera: flames of particles, those of spells too
// (PfxBucket::hotEmitters), lit lights with a flame (LightSource::heat; candles are meshes with a light), and the
// lava of the level (RoofMap::lava). A fire that is out has no particles and a dimmed light, and so no hot air.
class HeatHaze final {
  public:
    static constexpr size_t MaxSources = 96;

    // as the shader reads it
    struct Source {
      Tempest::Vec3 pos;           // foot of the column of air
      float         radius    = 0; // cm at the foot
      float         height    = 0; // cm
      float         amplitude = 0; // cm by which the picture behind moves
      float         exposure  = 0; // part of the wind of the weather that reaches it
      float         speed     = 0; // cm per second upwards
      };

    void update(World& world, const WorldView& view, const Tempest::Vec3& camera, float strength);
    void clear() { sources.clear(); }

    std::vector<Source> sources;

  private:
    struct Shelter {
      Tempest::Vec3 at;
      float         exposure = 1;
      uint32_t      seen     = 0;
      };
    float exposureOf(World& world, uint64_t id, const Tempest::Vec3& at);

    std::unordered_map<uint64_t,Shelter> shelter; // by light or emitter
    uint32_t                             frame = 0;
  };
