#pragma once

#include <Tempest/Vec>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "graphics/pfx/pfxobjects.h"

class WorldView;
class World;

// [PATCHES] realFire: flames of torches, camp fires, hearths and candles as ray-marched volumes (shader/fire/fire.frag,
// the gas itself is shader/fire/flame.glsl) in place of their sprites. Level 1 bends them by a rule for wind and
// motion. Level 2 also solves the flow of the hot gas on a small grid for the torch of the hero and the nearest camp
// fires (shader/fire/fire_sim.comp): the flow carries the flame of the torch, which trails and curls behind a hand
// that moves, and it stirs a fire of logs. Far flames keep their sprites, and so do the flames of spells.
// The flames are also what the windows show of them (WindowGlass, shader/window/window_pane.frag), at any level.
// In an open lantern ([PATCHES] lanternGlow, LanternGlow) the flame is small, fitted to the cage and out of the wind.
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
      float         simMix    = 0; // 0: bent by rule, 1: bent by the flow of its grid
      float         kind      = 0; // 0: candle, 1: torch, 2: fire of logs
      float         flicker   = 1; // brightness of the light of the flame against its mean
      float         smoke     = 0; // 0..1: smoke of the game above the flame is drawn with it, see setFlameShare
      float         pad       = 0;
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
      float         pending  = 0;   // seconds since the last step
      float         step     = 0;   // seconds that the step of this frame covers
      bool          due      = false; // this frame steps the flow
      float         confinement = 0; // strength of the eddies given back to the flow
      float         patchy   = 0;   // how unevenly the gas cools
      float         spots    = 0;   // above this value of the noise a fire burns, 0 for the one source of a torch
      float         maxDrift = 0;   // the farthest the flow draws the gas of the flame aside, cm
      float         stir     = 0;   // how hard the source pushes the gas about, against its speed
      };

    // level 0: the sprites stay as they are, only `seen` is filled, for the windows
    void update(World& world, WorldView& view, const Tempest::Vec3& camera, int level);
    // gives all flames back to their sprites
    void clear(WorldView* view);

    std::vector<Instance>   instances; // farthest first; drawn in place of their sprites
    // All flames near the camera as a window shows them, whatever is drawn of them in the open: there the sprites of
    // a far flame do, which the traced view of a window does not have. Without grids
    std::vector<Instance>   seen;
    std::array<Sim,MaxSims> sim;
    float                   dt   = 0;  // seconds since the frame before, 0 while the game stands
    float                   time = 0;  // seconds

  private:
    struct State {
      Tempest::Vec3 pos;
      Tempest::Vec3 velocity;           // smoothed, cm per second
      Tempest::Vec3 shelterAt;
      float         exposure = -1;
      float         drop     = 0;       // cm from the foot under the emitter down to what a fire burns on
      uint32_t      seen     = 0;
      // the light that this flame throws, looked for now and then
      int64_t       light    = -1;
      uint32_t      lightAt  = 0;
      };
    std::unordered_map<uint64_t,State> state; // by emitter
    uint64_t lastTick = 0;
    uint32_t frame    = 0;
    bool     active   = false;
  };
