#pragma once

#include <Tempest/Vec>
#include <zenkit/Mesh.hh>

#include <cstdint>
#include <unordered_map>
#include <vector>

// Where the water of a level goes, for what swims in it ([ENGINE] waterCurrent, docs/seamless-world.md). Water with a
// moving texture flows the way its picture moves: the same velocity the renderer drifts the ripples with
// (textureFlow in shader/water/flow.glsl), here by triangle and by place.
class WaterFlow final {
  public:
    explicit WaterFlow(const zenkit::Mesh& mesh);

    static constexpr float MaxSpeed = 400.f; // cm/s; faster water is taken for a mistake of the texture coordinates
    static constexpr float Above    = 150.f; // cm a body may be over the surface
    static constexpr float Below    = 600.f; // and under it

    bool          isEmpty() const { return tris.empty(); }
    size_t        size() const { return tris.size(); }
    // cm/s, level; zero where the water stands or there is none
    Tempest::Vec3 at(const Tempest::Vec3& pos) const;

    struct Tri {
      Tempest::Vec3 p[3];
      Tempest::Vec3 flow;
      };
    const std::vector<Tri>& triangles() const { return tris; }

  private:
    static constexpr float Cell = 800.f;

    static uint64_t key(int x, int z) { return (uint64_t(uint32_t(x))<<32) | uint64_t(uint32_t(z)); }

    std::vector<Tri>                                tris;
    std::unordered_map<uint64_t,std::vector<uint32_t>> cells;
  };
