#pragma once

#include <zenkit/Mesh.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <vector>

// The highest surface of a level over each place, seen from above: what lies under it is under a roof or in a cave
// and stays dry in the rain. Built once per level from the world mesh, read by shader/lighting/wetness.glsl.
class RoofMap final {
  public:
    explicit RoofMap(const zenkit::Mesh& mesh);

    bool   isEmpty() const { return height.empty(); }
    size_t byteSize() const { return height.capacity()*sizeof(height[0]); }

    Tempest::Vec2         origin;
    float                 cellSize = 100;
    float                 minY     = 0;
    float                 rangeY   = 1;
    int                   w        = 0;
    int                   h        = 0;
    std::vector<uint16_t> height; // above minY, in 1/65535 of rangeY; 0 where the level has nothing
  };
