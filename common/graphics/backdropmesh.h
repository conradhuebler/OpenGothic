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

    // Where the current level has land above its sea, on the same points as the fields of the neighbours
    struct Footprint final {
      int32_t              x0 = 0, z0 = 0, w = 0, h = 0; // in cells
      float                seaLevel = 0;
      std::vector<uint8_t> mask;                         // 1 on own land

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

    static Footprint footprint(const zenkit::Mesh& level);

    // Adds the land of `level`, moved by `offset` into the current level
    static void      build(Data& out, const zenkit::Mesh& level, const float offset[3], const Footprint& own,
                           const ColorOf& colorOf);

    static bool      load(Data& out, const std::filesystem::path& path);
    static void      save(const Data& data, const std::filesystem::path& path);
  };
