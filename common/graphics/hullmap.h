#pragma once

#include <zenkit/World.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

// Where the hulls of ships, boats and rafts stand in the sea of a level: the water is not drawn inside them, and its
// waves are calmer next to them. Built once per level from the wooden objects, and the wooden parts of the level mesh,
// that cross the water: what their cross sections enclose, seen from above, is a hull. Read by shader/water/hull.glsl.
class HullMap final {
  public:
    using Opener = std::function<std::unique_ptr<zenkit::Read>(std::string_view)>;

    // level: height of the sea (CoastMap)
    HullMap(const zenkit::World& world, const Opener& open, float level);

    bool   isEmpty() const { return tiles==0; }
    size_t byteSize() const { return words.capacity()*sizeof(words[0]) + boats.capacity()*sizeof(Boat); }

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
    struct Tri { Tempest::Vec3 a, b, c; };
    struct Hulls;

    void addObjects(Hulls& h, const std::vector<std::shared_ptr<zenkit::VirtualObject>>& vobs, const Opener& open);
    void addLevel  (Hulls& h, const zenkit::Mesh& mesh) const;
    void pack      (const Hulls& h);

    Tempest::Vec2 origin;
    int           w = 0, h = 0;
    int           tiles = 0;
    float         level = 0;
  };
