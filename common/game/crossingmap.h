#pragma once

#include <zenkit/World.hh>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// The ground and the way net of a level that is not loaded, for walking across the border to it (docs/crossing.md).
// No engine types in here, so it can be run on its own (tests/crossing).
class CrossingMap final {
  public:
    static constexpr float MaxWay  = 3000; // cm from a spot to the way point one can walk to from it
    static constexpr float LeftWay = 1500; // cm the hero has to be off the ways of his own level
    static constexpr float Height  = 1000; // cm the ground may lie off the height the hero comes from

    struct Spot final {
      float       pos[3]  = {};
      float       wayDist = 0; // horizontal, to the nearest way point
      std::string way;         // the one that can be walked to
      };

    void build(const zenkit::World& world);

    bool empty() const { return ways.empty(); }
    // horizontal distance to the nearest way point
    float wayDist(float x, float z) const;
    // walkable ground at x,z next to height y: not steep, not under water, with room to stand
    bool  ground(float x, float z, float y, float tolerance, float& out) const;
    // nothing but water above height y at x,z: not under a roof, not in a cave
    bool  openSky(float x, float z, float y) const;
    // a spot under the open sky to stand at x,z, from which one can walk to a way point of the level: so it is not inside of a mountain
    bool  spot(float x, float y, float z, Spot& out) const;

    // over walkable ground in a straight line, through no wall
    bool  walk(const float from[3], const float to[3]) const;
    auto  wayPositions() const -> std::vector<const float*>;

  private:
    struct Tri final {
      float a[3], b[3], c[3];
      bool  water = false;
      };
    struct Way final {
      float       pos[3];
      std::string name;
      };

    bool hit (const Tri& t, const float o[3], const float d[3]) const;
    auto cell(float x, float z) const -> const std::vector<uint32_t>*;

    std::vector<Tri>                               tris;
    std::unordered_map<uint64_t,std::vector<uint32_t>> grid;
    std::vector<Way>                               ways;
  };
