#pragma once

#include <zenkit/World.hh>

#include <array>
#include <cstdint>
#include <functional>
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
    static constexpr float SeaLevel= 300;  // cm the water may lie off the water the hero swims in: the same sea
    static constexpr float Deep    = 150;  // cm of water one swims in
    static constexpr float SwimWay = 100000;// cm one may have to swim from a spot to where one gets out of the water by a way
    static constexpr float Rim     = 800;  // cm from the end of the sea of a level its neighbour takes the swimmer over
    static constexpr float Strait  = 15000;// cm of water no level lets one swim in, between the seas of two of them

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

    // water to swim in at x,z, its surface next to height y: deep, nothing but the sky above
    bool  water(float x, float z, float y, float tolerance, float& out) const;
    // through such water in a straight line, through no wall
    bool  swim(const float from[3], const float to[3]) const;
    // a spot to swim at, from which one gets through the water to ground by a way point of the level: not a sea
    // behind its mountains, nor a pond without a shore
    bool  swimSpot(float x, float y, float z, Spot& out) const;
    // The sea of the level ends next to x,z though its water goes on: at a wall nobody sees, as levels have them
    // around their bays, or too far from its shores
    bool  atRim(float x, float y, float z) const;
    // deep water under the open sky at x,z, but for what nobody sees: such a wall or lid
    bool  sea(float x, float z, float y, float tolerance, float& out) const;
    // the nearest spot to swim at within `reach` of x,z that `fits`
    bool  nearSwim(float x, float y, float z, float reach, const std::function<bool(const float[3])>& fits, Spot& out) const;
    // such water, on the points of its grid: x, height of the surface, z
    auto  swimPlaces() const -> std::vector<std::array<float,3>>;
    static constexpr float Cell = 400;     // cm, of that grid and of the grid of triangles

    // over walkable ground in a straight line, through no wall
    bool  walk(const float from[3], const float to[3]) const;
    auto  wayPositions() const -> std::vector<const float*>;

  private:
    struct Tri final {
      float a[3], b[3], c[3];
      bool  water  = false;
      bool  unseen = false; // collision without a face: a wall or a lid of the level
      };
    struct Way final {
      float       pos[3];
      std::string name;
      };

    struct At final {
      float y;
      bool  flat, water, unseen;
      };
    bool hit    (const Tri& t, const float o[3], const float d[3]) const;
    void column (float x, float z, std::vector<At>& out) const;
    bool blocked(const float a[3], const float b[3]) const;
    // water at x,z with nothing above it, whatever its depth; the surface next to y
    bool wet    (float x, float z, float y, float tolerance, float& out) const;
    void flood();
    auto cell(float x, float z) const -> const std::vector<uint32_t>*;

    std::vector<Tri>                               tris;
    std::unordered_map<uint64_t,std::vector<uint32_t>> grid;
    std::vector<Way>                               ways;
    std::vector<uint32_t>                          wide;  // water too large for the grid: a sea of few triangles
    struct Shore final {
      uint32_t way = 0; // where one gets out
      float    y   = 0; // the surface
      };
    std::unordered_map<uint64_t,Shore>             shore; // points of the grid in water one gets out of
  };
