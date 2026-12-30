#pragma once

#include <zenkit/MultiResolutionMesh.hh>
#include <zenkit/World.hh>

#include <Tempest/Matrix4x4>
#include <Tempest/Vec>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Where the hulls of ships, boats and rafts stand in the sea of a level: the water is not drawn inside them, and its
// waves are calmer next to them. Built once per level from the wooden objects, and the wooden parts of the level mesh,
// that cross the water: what their cross sections enclose, seen from above, is a hull. Read by shader/water/hull.glsl.
//
// The level mesh stays as it is, objects may arrive, sail off or be hidden: each object is a body of its own, and a
// new map is put together from the level and the bodies as they are now (HullTracker).
class HullMap final {
  public:
    using Opener = std::function<std::unique_ptr<zenkit::Read>(std::string_view)>;

    // cells of the whole level, numbered from the world origin: bit n set where cross section n encloses the cell
    using Cells = std::unordered_map<uint64_t,uint8_t>;

    struct Tri { Tempest::Vec3 a, b, c; };

    // the triangles of a mesh, as hulls are found from them
    struct Shape {
      std::vector<Tri>     tri;
      std::vector<uint8_t> wood;
      Tempest::Vec3        lo, hi;
      bool isEmpty() const { return tri.empty(); }
      void add(const Shape& s, const Tempest::Matrix4x4& m);
      };
    static Shape shapeOf(const zenkit::MultiResolutionMesh& m);
    static Shape loadShape(std::string_view visual, const Opener& open);

    // what a body with this shape at this place encloses in a sea of this height; empty: no hull
    static Cells cellsOf(const Shape& shape, const Tempest::Matrix4x4& transform, float level);

    // An object of the level as it stands in the level file
    struct Body {
      Tempest::Vec3      pos;
      std::string        visual;
      Cells              cells;
      };

    // level: height of the sea (CoastMap)
    HullMap(const zenkit::World& world, const Opener& open, float level);
    // the level mesh of `land`, with these bodies
    HullMap(const HullMap& land, const std::vector<const Cells*>& objects);

    // the objects of the level, movers not among them: those may be anywhere
    std::vector<Body> bodies;
    float  seaLevel() const { return level; }

    bool   isEmpty() const { return tiles==0; }
    size_t byteSize() const;

    // Share of the waves left at a place, 1 away from all hulls
    float  calm  (float x, float z) const;
    // Whether the water at this place lies inside a hull, as the shaders see it
    bool   inside(const Tempest::Vec3& pos) const;

    // A small floating boat of the level, by the position of its object, with where it points
    struct Boat {
      Tempest::Vec3 pos;
      Tempest::Vec2 axis;
      };
    std::vector<Boat> boats;

    // Head of HullHead words, one word per cell of TileSize (tile number + 1, and calm in the upper byte), then the tiles:
    // TileCells x TileCells cells of 4 bits, 0 outside, else the lowest of the sections that encloses the cell
    static constexpr float TileSize  = 400;
    static constexpr int   TileCells = 32;
    static constexpr int   TileWords = TileCells*TileCells/8;
    static constexpr int   HullHead  = 8;
    std::vector<uint32_t>  words;

  private:
    struct Hulls;

    void addObjects(const std::vector<std::shared_ptr<zenkit::VirtualObject>>& vobs, const Opener& open);
    void addLevel  (Hulls& h, const zenkit::Mesh& mesh) const;
    void pack      (const Cells& cells);

    Cells         land; // of the level mesh

    Tempest::Vec2 origin;
    int           w = 0, h = 0;
    int           tiles = 0;
    float         level = 0;
  };
