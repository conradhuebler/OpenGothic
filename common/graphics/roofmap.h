#pragma once

#include <zenkit/Mesh.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <unordered_set>
#include <vector>

// The highest surface of a level over each place, seen from above: what lies under it is under a roof or in a cave
// and stays dry in the rain. Built once per level from the world mesh, read by shader/lighting/wetness.glsl.
class RoofMap final {
  public:
    explicit RoofMap(const zenkit::Mesh& mesh);

    bool   isEmpty() const { return height.empty(); }
    size_t byteSize() const { return height.capacity()*sizeof(height[0]) + water.capacity()*sizeof(water[0]) + level.capacity()*sizeof(level[0]); }

    Tempest::Vec2         origin;
    float                 cellSize = 100;
    float                 minY     = 0;
    float                 rangeY   = 1;
    int                   w        = 0;
    int                   h        = 0;
    std::vector<uint16_t> height; // above minY, in 1/65535 of rangeY; 0 where the level has nothing
    std::vector<uint16_t> water;  // the same of the surfaces of water: no hail lies under one (lighting/hail.glsl)

    // Coarse heights of the land and the water around each place, for the ground fog and the low clouds of the
    // weather (shader/sky/low_fog.frag). Four values per cell, as above: the level up to which fog fills a hollow,
    // the ground, and the level around which low clouds hang
    float                 levelCell = 400;
    int                   levelW    = 0;
    int                   levelH    = 0;
    std::vector<uint16_t> level;

    // Height of the highest surface over a place, minY where the level has nothing
    float                 heightAt(float x, float z) const;

    // The highest surface as the shaders read it: blended between the cells around a place
    float                 sampleHeight(float x, float z) const;
    // The highest water of the four cells around a place, as hailDryLand (shader/lighting/hail.glsl) asks it
    float                 sampleWater (float x, float z) const;

    // Whether snow of the level lies within reach of a place, see Footprints
    bool                  snowNear(const Tempest::Vec3& pos, float reach) const;

    // Places on the lava of the level, about one per LavaCell: hot air rises there (HeatHaze)
    std::vector<Tempest::Vec3> lava;

  private:
    void buildLevels(const zenkit::Mesh& mesh, float sizeX, float sizeZ);
    void buildLava  (const zenkit::Mesh& mesh);
    void buildSnow  (const zenkit::Mesh& mesh);

    std::unordered_set<uint64_t> snow; // coarse cells with snow in them
  };
