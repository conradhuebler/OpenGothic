#pragma once

#include <zenkit/World.hh>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

// A map of a level drawn from the level itself, as ink on parchment: coasts, hills, woods, houses and paths. Keeps of
// the level what a top view needs; the picture is made when a map is opened, see render().
// Uses nothing of the renderer, so it can be tried out without the game.
class WorldMap final {
  public:
    // An area of the level seen from above, x0<x1 and z0<z1; z1 is the north edge
    struct Area final {
      float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
      float w() const { return x1-x0; }
      float h() const { return z1-z0; }
      bool  isEmpty() const { return !(x1>x0 && z1>z0); }
      };

    explicit WorldMap(const zenkit::World& world);

    bool   isEmpty() const { return tris.empty(); }
    // most of the ways run below a ceiling: a cave or a dungeon, of which a view from above shows nothing
    bool   isIndoor() const { return indoor; }
    size_t byteSize() const { return tris.capacity()*sizeof(Tri) + trees.capacity()*sizeof(Tree); }

    // A part of a picture of width x height pixels of an area; the pen is the size of strokes and symbols, 1 for a
    // picture of 1536 pixels. Parts of the same picture fit together.
    struct View final {
      uint32_t width = 0, height = 0;
      int      x = 0, y = 0;
      uint32_t w = 0, h = 0;
      float    pen = 1;
      };

    // What to draw for a map item that claims to show `requested`. whole: it is the map of the whole level, which is
    // taken from the level itself. Else that area, unless it does not fit this level
    Area   choose(const Area& requested, bool whole) const;
    // RGBA of the part, the first row is the north edge
    std::vector<uint8_t> render(const Area& area, const View& view) const;
    static View wholeView(uint32_t width, uint32_t height);
    // size of the picture of an area, its longer side is `longSide`
    static void imageSize(const Area& area, uint32_t longSide, uint32_t& width, uint32_t& height);

  private:
    enum Kind : uint8_t {
      None,
      Ground,
      Path,
      Roof,
      Water,
      Leaves,
      };

    struct Tri final {
      float x[3], y[3], z[3];
      Kind  kind;
      };

    struct Tree final {
      float x, z;
      bool  conifer;
      };

    struct Painter;

    static Kind kindOf(const zenkit::Material& m);
    void        addTree(const zenkit::VirtualObject& vob);

    std::vector<Tri>  tris;
    std::vector<Tree> trees;
    Area              ways;   // of the way net, the part of the level one can walk
    bool              indoor = false;
  };
