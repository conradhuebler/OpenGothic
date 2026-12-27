#pragma once

#include <zenkit/Mesh.hh>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// The land of a neighbouring level as distant scenery: a height field of its level mesh, without objects, one colour per
// point, cut away where the current level has land of its own. No engine types in here, so it can be run on its own.
class BackdropMesh final {
  public:
    static constexpr float Cell  = 500.f; // cm between two points of the field
    static constexpr float Slope = 1.1f;  // of the flanks made up where a field ends

    struct Vertex final {
      float    pos[3] = {};
      uint32_t normal = 0; // x,y,z as signed bytes
      uint32_t color  = 0; // RGBA8, as in a texture
      };

    // Where a neighbour lies in the current level: turned about the vertical through its origin, then moved.
    // yaw in degrees, counter clockwise seen from above with north (+z) up
    struct Place final {
      float offset[3] = {};
      float yaw       = 0;

      void  apply(float p[3]) const;
      };

    // Where the current level has land above its sea, on the same points as the fields of the neighbours
    struct Footprint final {
      int32_t              x0 = 0, z0 = 0, w = 0, h = 0; // in cells
      float                seaLevel = 0;
      std::vector<uint8_t> mask;                         // 1 on own land
      std::vector<float>   height;                       // of that land, -1e9 where it is only enclosed by it

      bool     own(int x, int z) const;
      bool     covers(float x, float z) const;
      uint64_t hash() const;
      };

    struct Data final {
      std::vector<Vertex>   vertices;
      std::vector<uint32_t> indices;
      };

    // colour of a material, 0xAABBGGRR; 0 for one that is not to be drawn
    using ColorOf = std::function<uint32_t(const zenkit::Material&)>;

    struct Neighbour final {
      std::string zen;
      Place       place;
      };

    // The other worlds of the game as seen from the world `stem` (upper case), empty for a world of its own. `island`
    // gets two spots that world has land on, so a world of a mod under the same name is told apart
    static std::vector<Neighbour> ofGame(const std::string& stem, const float (*&island)[2]);

    static Footprint footprint(const zenkit::Mesh& level);

    // One field for all neighbours of a level: where two hold the same land, it is there once
    struct Point final {
      float    y     = -1e9f;
      float    leafY = -1e9f;
      uint32_t color = 0;
      uint32_t leaf  = 0;
      bool     wet   = false; // under a sea of its own world
      };
    struct Field final {
      int                x0 = 0, z0 = 0, w = 0, h = 0; // in cells
      std::vector<Point> points;
      };

    // Puts the land of `level`, placed into the current level with its sea at `seaLevel`, into the field
    static void      add(Field& field, const zenkit::Mesh& level, const Place& place, float seaLevel, const ColorOf& colorOf);

    // The triangles of the field around and behind the own land
    static void      finish(Data& out, Field& field, const Footprint& own);

    static bool      load(Data& out, const std::filesystem::path& path);
    static void      save(const Data& data, const std::filesystem::path& path);
  };
