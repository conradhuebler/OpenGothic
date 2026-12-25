#pragma once

#include <Tempest/Vec>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "graphics/pfx/pfxobjects.h"

class WorldView;
class World;

// [PATCHES] realFire: flames of torches, camp fires and candles as ray-marched volumes (shader/fire/fire.frag) in place
// of their sprites. Level 1 shapes them with noise. Level 2 also solves the flow of the hot gas on a small grid for the
// torch of the hero and the nearest camp fires (shader/fire/fire_sim.comp). The grid moves with its flame, the air
// stays behind, so that a carried torch trails. Far flames keep their sprites, and so do the flames of spells.
class RealFire final {
  public:
    static constexpr size_t MaxFlames = 48;
    static constexpr size_t MaxSims   = 3;
    static constexpr int    GridX     = 40, GridY = 56, GridZ = 40;

    // as the shader reads it
    struct Instance {
      Tempest::Vec3 pos;           // foot of the flame
      float         radius    = 0; // cm
      Tempest::Vec3 lean;          // shift of the tip by wind and motion, cm
      float         height    = 0; // cm
      Tempest::Vec3 boxMin;        // of the grid of a simulated flame
      float         cell      = 0; // cm
      float         intensity = 0;
      float         seed      = 0;
      int32_t       sim       = -1;// grid of the flame, -1 for none
      float         simMix    = 0; // 0: noise, 1: grid
      };

    // one grid of level 2
    struct Sim {
      bool          active = false;
      bool          reset  = false; // the grid holds nothing of this flame yet
      uint64_t      id     = 0;
      Tempest::Vec3 boxMin;
      Tempest::Vec3 shift;          // of the box since the step before, cm
      Tempest::Vec3 wind;           // of the air around it, cm per second
      Tempest::Vec3 source;         // foot of the flame in cells
      float         radius   = 0;   // of the source, cells
      float         cell     = 0;   // cm
      float         buoyancy = 0;   // cm per second^2 for the hottest gas
      float         cooling  = 0;   // per second
      float         speed    = 0;   // of the gas that leaves the source, cm per second
      float         age      = 0;   // seconds
      float         confinement = 0; // strength of the eddies given back to the flow
      float         patchy   = 0;   // how unevenly the gas cools
      float         spots    = 0;   // above this value of the noise a fire burns, 0 for the one source of a torch
      };

    void update(World& world, WorldView& view, const Tempest::Vec3& camera, int level);
    // gives all flames back to their sprites
    void clear(WorldView* view);

    std::vector<Instance>   instances; // farthest first
    std::array<Sim,MaxSims> sim;
    float                   dt   = 0;  // seconds since the frame before, 0 while the game stands
    float                   time = 0;  // seconds

  private:
    struct State {
      Tempest::Vec3 pos;
      Tempest::Vec3 velocity;           // smoothed, cm per second
      Tempest::Vec3 shelterAt;
      float         exposure = -1;
      uint32_t      seen     = 0;
      };
    std::unordered_map<uint64_t,State> state; // by emitter
    uint64_t lastTick = 0;
    uint32_t frame    = 0;
    bool     active   = false;
  };
