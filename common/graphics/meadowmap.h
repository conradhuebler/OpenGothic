#pragma once

#include <zenkit/Mesh.hh>
#include <zenkit/vobs/VirtualObject.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Where a level may carry generated grass and flowers (Grass): the triangles of its ground, kept per tile of 8 m,
// and the height of the highest solid surface over each place, to keep caves and rooms bare. Built once per level
// from the world mesh, which is dropped after loading. Whether a place of such a triangle is a meadow at all is
// told by the colour of its texture there.
class MeadowMap final {
  public:
    static constexpr float Tile = 800; // cm

    struct Triangle {
      Tempest::Vec3 pos[3];
      Tempest::Vec2 uv[3];
      uint32_t      texture = 0; // index in textures
      };

    // Ground trodden down around a camp fire, a cooking place or a bench of the level: no flowers and herbs grow
    // there, the grass is short and thin
    struct Trample {
      Tempest::Vec3 pos;
      float         radius = 0;
      };

    explicit MeadowMap(const zenkit::Mesh& mesh, const std::vector<std::shared_ptr<zenkit::VirtualObject>>& vobs = {});

    bool   isEmpty() const { return triangles.empty(); }
    size_t byteSize() const;

    // indices into triangles of those reaching into the tile, nullptr for none
    auto   tile(int x, int z) const -> const std::vector<uint32_t>*;
    // those reaching into the tile, nullptr for none
    auto   trampled(int x, int z) const -> const std::vector<Trample>*;
    size_t trampleCount() const { return trampleSpots; }
    // height of the highest rock, earth, wood, metal or snow of the level within a meter of a place
    float  solidHeight(float x, float z) const;

    std::vector<Triangle>    triangles;
    std::vector<std::string> textures;

    // How much grass a ground of this colour grows, 0..1: olive and green do, brown, grey and sand do not.
    // path: of the texture of a path, whose dirt is nearly as olive as the verges and has to be told apart by its blue
    static float green(uint8_t r, uint8_t g, uint8_t b, bool path);
    bool         isPath(uint32_t texture) const;
    // floor of the dark woods, where nettles stand in what else stays bare
    bool         isShaded(uint32_t texture) const;

  private:
    void buildCover(const zenkit::Mesh& mesh);
    void addTrampled(const zenkit::VirtualObject& vob);

    std::unordered_map<uint64_t,std::vector<uint32_t>> tiles;
    std::unordered_map<uint64_t,std::vector<Trample>>  trampledTiles;
    size_t                                             trampleSpots = 0;

    std::vector<float> cover;
    Tempest::Vec2      origin;
    float              cellSize = 100;
    int                w = 0, h = 0;
  };
