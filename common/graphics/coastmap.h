#pragma once

#include <zenkit/Mesh.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <vector>

// Where the sea of a level meets its land: how long a wave takes to the shore, how deep the water is and which way
// the shore lies. Built once per level from the world mesh, read by shader/water/coast.glsl.
class CoastMap final {
  public:
    // Matched in shader/water/coast.glsl
    struct Texel final {
      uint16_t travelTime = 0; // to the shore, ms above MinTime; land counts below zero
      uint16_t depth      = 0; // mm above MinDepth
      int8_t   dirX       = 0; // to the shore, shorter where shores compete
      int8_t   dirZ       = 0;
      uint8_t  open       = 0; // sheltered to open sea
      uint8_t  sea        = 0;
      };

    struct Sample final {
      float         travelTime = 0;
      float         depth      = 0;
      Tempest::Vec2 dir;
      float         open       = 0;
      float         sea        = 0;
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
    Wave   wave(float x, float z, uint32_t tickCount, float seaState) const;
    size_t byteSize() const { return texels.capacity()*sizeof(Texel); }

    Tempest::Vec2      origin;
    float              cellSize = 200;
    float              level    = 0;
    int                w        = 0;
    int                h        = 0;
    std::vector<Texel> texels;

  private:
    static constexpr float MinTime  = -8.f;   // seconds
    static constexpr float MinDepth = -500.f; // cm

    struct Grid;

    bool findSea(const zenkit::Mesh& mesh);
    void rasterize(const zenkit::Mesh& mesh, Grid& g) const;
    void dropSmallIslands(Grid& g) const;
    void travelTime(const Grid& g, std::vector<float>& time) const;
    void pack(const Grid& g, const std::vector<float>& time);
    void blur(std::vector<float>& v, int radius) const;
  };
