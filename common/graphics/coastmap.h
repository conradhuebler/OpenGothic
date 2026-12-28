#pragma once

#include <zenkit/Mesh.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <vector>

// Where the sea of a level meets its land: when a wave from the open sea gets to each place and which way it runs
// there, how far the shore is, how deep the water and how sheltered. Built once per level from the world mesh,
// read by shader/water/coast.glsl.
class CoastMap final {
  public:
    // Matched in shader/water/coast.glsl
    struct Texel final {
      uint16_t travelTime = 0; // to the shore, ms above MinTime; land counts below zero
      uint16_t depth      = 0; // mm above MinDepth
      int8_t   dirX       = 0; // where the waves run, shorter where they meet from two sides
      int8_t   dirZ       = 0;
      uint8_t  open       = 0; // sheltered to open sea
      uint8_t  sea        = 0;
      float    arrival    = 0; // seconds a wave from the open sea needs to get here
      };

    struct Sample final {
      float         travelTime = 0;
      float         depth      = 0;
      Tempest::Vec2 dir;
      float         open       = 0;
      float         sea        = 0;
      float         arrival    = 0;
      };

    struct Wave final {
      float         height = 0; // cm above the still water
      Tempest::Vec2 dir;        // where the waves run
      float         push   = 0; // how hard they push a swimmer along dir, 0..1
      };

    explicit CoastMap(const zenkit::Mesh& mesh);

    bool   isEmpty() const { return texels.empty(); }
    Sample sample(float x, float z) const;
    // The waves of shader/water/coast.glsl on the clock of the scene, without the chop and the ripples on top
    Wave   wave(float x, float z, uint32_t tickCount, float seaState, float seaRich) const;
    size_t byteSize() const { return texels.capacity()*sizeof(Texel); }
    // The sea ends where the level does, not at a shore: beyond it an open sea can be drawn
    bool   reachesEdge() const { return atEdge; }
    // Where a sea beyond the level may lie although it would drown dry land elsewhere: only on the side of places p with
    // dot(p.xz, side.xy) >= side.z. Zero direction: not at all, or all around where the sea reaches the edge
    Tempest::Vec3 openSide() const { return side; }
    // Height of the sea beyond the level, and the lowest it is taken to be. A sloping sea goes on at its foot, so that
    // a beach there still looks over it
    float  openHeight() const { return tilt>0.f ? lowest        : level;  }
    float  openTrough() const { return tilt>0.f ? lowest-2*tilt : lowest; }

    Tempest::Vec2      origin;
    float              cellSize = 200;
    float              level    = 0;
    float              amplitude = 0; // wave_max_amplitude of the water of the sea
    float              lowest    = 0; // lowest the water of the sea lies, below level for a modelled swell
    // Where the swell of the open sea runs: from the open water to the land of the level
    Tempest::Vec2      swellDir  = {-0.825336f, -0.564642f};
    int                w        = 0;
    int                h        = 0;
    std::vector<Texel> texels;

  private:
    static constexpr float MinTime  = -8.f;   // seconds
    static constexpr float MinDepth = -500.f; // cm

    bool          atEdge = false;
    Tempest::Vec3 side;
    float         tilt   = 0; // half the height of a sea whose mesh slopes
    float swell  = 0; // height range of a modelled swell

    struct Grid;

    bool findSea(const zenkit::Mesh& mesh, bool waves);
    void rasterize(const zenkit::Mesh& mesh, Grid& g, bool waves) const;
    bool findEdge(const Grid& g, Tempest::Vec3* openSide = nullptr) const;
    // One sheet of open sea all over: for a sea that slopes, which the map of a single level can't follow
    void packOpen();
    // Would a sea at `level` drown land that the level shows dry, as in a desert valley with a lake
    bool floodsLand(const zenkit::Mesh& mesh) const;
    void dropSmallIslands(Grid& g) const;
    void travelTime(const Grid& g, std::vector<float>& time) const;
    void findSwell(const Grid& g, const std::vector<float>& time);
    void exposure(const Grid& g, std::vector<float>& exposed, std::vector<float>& lit) const;
    void arrival(const Grid& g, const std::vector<float>& time, const std::vector<float>& lit, std::vector<float>& arrive) const;
    void pack(const Grid& g, const std::vector<float>& time, const std::vector<float>& exposed, const std::vector<float>& arrive);
    void blur(std::vector<float>& v, int radius) const;
  };
