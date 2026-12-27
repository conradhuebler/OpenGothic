#pragma once

#include <zenkit/Mesh.hh>
#include <zenkit/MultiResolutionMesh.hh>
#include <zenkit/Stream.hh>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Land seen from afar as a height field of its level mesh: closed from every side it is looked at, with walls down to
// the sea at its open edges, one texture per point. Trees stand on it. No engine types in here, so it can be run on its own.
class BarrierMesh;

class BackdropMesh final {
  public:
    static constexpr float Cell     = 500.f; // cm between two points of the field
    static constexpr float FineCell = 250.f; // of the neighbours with detail 1
    // land of a stand-in lower than this above the sea is left to the sea and its waves
    static constexpr float SeaMargin  = 60.f;
    static constexpr float BasinFloor = 150.f; // where the floor of an inland basin is put, clear of that margin
    static constexpr float Slope = 1.1f;  // of the flanks made up where a field ends
    static constexpr float KeepOffSlope = 0.45f; // of the shore made up where a neighbour is kept off the ways
    static constexpr float KeepOffLand  = 10000.f; // cm a neighbour that is kept off the ways stays off any land of the level

    // Vertex::tex: an index into Data::textures, or NoTexture, and flags
    static constexpr uint32_t NoTexture = 0x1FFFFFFF;
    static constexpr uint32_t Triplanar = 0x80000000; // a texture without coordinates of its own
    static constexpr uint32_t OwnLand   = 0x40000000; // the current level, drawn only beyond its draw distance

    struct Vertex final {
      float    pos[3] = {};
      uint32_t normal = 0; // x,y,z as signed bytes
      uint32_t color  = 0; // RGBA8, as in a texture: the average of it
      float    uv[2]  = {};
      uint32_t tex    = NoTexture; // into Data::textures
      };

    // a file of the game, or null
    using OpenFile = std::function<std::unique_ptr<zenkit::Read>(const std::string&)>;

    // Where a neighbour lies in the current level: turned about the vertical through its origin, then moved.
    // yaw in degrees, counter clockwise seen from above with north (+z) up
    struct Place final {
      float offset[3] = {};
      float yaw       = 0;

      void  apply(float p[3]) const;
      };

    // Open sea where a neighbour would stand implausibly close, as off the quays of Khorinis, where the squeezed pass
    // puts the western range of the Valley of Mines a stone's throw away: up to three circles, in cm of the level; none
    // with radius 0
    struct Bay final {
      struct Circle final {
        float x = 0, z = 0, radius = 0;
        };
      Circle at[3];
      // And no neighbour stands within this many cm of a way point of the level (Footprint::walked): where two lands
      // are laid into each other, as those of L'Hiver, a stand-in must not rise out of the sea one swims in or lean
      // on the slope one walks. It then also stays KeepOffLand off all land of the level. Beyond it the stand-in comes up out of the sea at KeepOffSlope. 0: not kept off
      float  keepOff = 0;
      // With near land as a barrier (BarrierMesh) only the first `open` circles stay open sea: the others were laid
      // where a stand-in must not rise beside a way, which the barrier settles by its own distance
      int    open    = 3;

      bool holds(float x, float z) const;
      };

    // cm a place lies behind the line where near land of a neighbour begins (BarrierMesh); negative before it
    struct Clearance final {
      int32_t            x0 = 0, z0 = 0, w = 0, h = 0; // in cells
      float              cell = Cell;
      std::vector<float> dist;

      float at(float x, float z) const; // 1e9 outside of the field
      };

    // Where the current level has land above its sea, on the same points as the fields of the neighbours
    struct Footprint final {
      int32_t              x0 = 0, z0 = 0, w = 0, h = 0; // in cells
      float                seaLevel = 0;
      float                cell     = Cell;
      Bay                  bay;                          // no neighbour is put there
      std::vector<uint8_t> mask;                         // 1 on own land
      std::vector<float>   height;                       // of that land, -1e9 where it is only enclosed by it
      std::vector<float>   walked;                       // x, z of the way points of the level, for Bay::keepOff
      // With it the neighbours are not kept off by Bay::keepOff: they end where less than nearEnd, before that
      // stands their real land
      std::shared_ptr<const Clearance> near;
      float                nearEnd = 0;

      bool     own(int x, int z) const;
      bool     covers(float x, float z) const;
      };

    struct Data final {
      std::vector<Vertex>                      vertices;
      std::vector<uint32_t>                    indices;
      std::vector<std::string>                 textures;
      std::unordered_map<std::string,uint32_t> textureIds;
      size_t                                   ownIndices = 0; // the first ones: the land of the level itself
      size_t                                   treeStart  = 0; // the last ones: trees

      uint32_t texture(const std::string& name);
      };


    // Built is land of the level, but never shown from afar: from there only the shape of a land is to be seen, no
    // camps, buildings, ornaments or what else its people and stories hold
    enum class Kind : uint8_t { Land, Water, Foliage, Built, Hidden };
    static Kind kindOf(const zenkit::Material& m);
    // of the objects of a neighbour only trees are shown; `name` of the visual in upper case
    static bool isTree(const std::string& name);

    // colour of a material, 0xAABBGGRR; 0 for one that is not to be drawn
    using ColorOf = std::function<uint32_t(const zenkit::Material&)>;

    struct Neighbour final {
      std::string zen;
      Place       place;
      // ground it holds stays its own, however high a neighbour listed after it stands there. Without it the higher wins
      bool        keeps = false;
      };

    // The world of the game a level of another name is built on, by vertices they share at the same places, as Velaya on
    // the island of Khorinis; empty for none, and for one that is much larger than it, which may hold the others already
    static std::string builtOn(const zenkit::Mesh& level);

    // The other worlds of the game as seen from the world `stem` (upper case), empty for a world of its own. `island`
    // gets two spots that world has land on, so a world of a mod under the same name is told apart. With `level`, an
    // edition of the game's worlds that lays them elsewhere (L'Hiver) is told by ground only it has and named in `edition`
    static std::vector<Neighbour> ofGame(const std::string& stem, const float (*&island)[2], Bay& bay,
                                         const zenkit::Mesh* level = nullptr, const char** edition = nullptr);

    // How dusty the air over a level is, 0..1, by the mean colour of its ground seen from above: the warm light sand
    // of a desert. Temperate land and islands give 0
    static float     dustOf(const zenkit::Mesh& level, const ColorOf& colorOf);

    // Vertices of textures that `present` says are not there fall back to their colour. Their flags stay
    static void      dropTextures(Data& data, const std::function<bool(uint32_t)>& present);

    // `seaLevel`: where the sea lies, if the caller knows better than the largest flat water of the level
    static Footprint footprint(const zenkit::Mesh& level, float cell = Cell, const float* seaLevel = nullptr);
    // for a level without an open sea: a floor below all of it, where the walls of a stand-in end and nothing is cut
    static float     floorOf(const zenkit::Mesh& level);

    // All of it: first the land of the level itself, then the neighbours: detail -1 none, 0 their height field, 1 a
    // finer one with their trees on it. Returns what could not be loaded
    // With `near`, land of the neighbours close to the ways goes there and the stand-ins begin behind it
    static std::vector<std::string> compose(Data& out, const zenkit::Mesh& level, const std::vector<Neighbour>& list, const Footprint& own,
                                            int detail, const OpenFile& open, const ColorOf& colorOf, BarrierMesh* near = nullptr);

    // One field for all neighbours of a level: where two hold the same land, it is there once
    struct Point final {
      float    y     = -1e9f;
      float    leafY = -1e9f;
      uint32_t color = 0;
      uint32_t leaf  = 0;
      uint32_t tex   = NoTexture;
      // of a point that bears snow: below `snowLine` it is this rock, should a made up flank bring it down
      float    snowLine  = -1e9f;
      uint32_t bareColor = 0;
      uint32_t bareTex   = NoTexture;
      bool     wet   = false; // under a sea of its own world
      };
    struct Field final {
      int                x0 = 0, z0 = 0, w = 0, h = 0; // in cells
      float              cell = Cell;
      std::vector<Point> points;
      bool               kept = false; // land that is in it stays as it is: what is added only fills the rest
      };

    // Puts the land of `level`, placed into the current level with its sea at `seaLevel`, into the field
    static void      add(Data& out, Field& field, const zenkit::Mesh& level, const Place& place, float seaLevel,
                         const ColorOf& colorOf);

    // The triangles of the field around and behind the own land, `sink` cm lower
    static void      finish(Data& out, Field& field, const Footprint& own, float sink);

    // Open edges that hang above the sea: none, if the land is closed
    static size_t    hanging(const Data& data, size_t first, size_t last, float seaLevel);

    // One object of a level, at `pos` with the columns of its rotation in `rot`
    static void      addObject(Data& out, const zenkit::MultiResolutionMesh& mesh, const float pos[3], const float rot[9],
                               const Place& place, const ColorOf& colorOf);
  };
