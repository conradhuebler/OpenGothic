#pragma once

#include <zenkit/World.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

// How much of the light of the sky reaches each place of a level, computed once per level by tracing rays against
// its geometry (docs/sky-visibility.md). Stored for six directions of a surface (an "ambient cube", as described
// by Mitchell, McTaggart, Green, "Shading in Valve's Source Engine", ch. 7 of the SIGGRAPH 2006 course "Advanced
// Real-Time Rendering in 3D Graphics and Games") on a coarse grid over the whole level
// and on bricks of a finer grid where the light changes within a cell.
//
// A value is the irradiance of a surface facing along an axis, in units of the irradiance of a level surface under
// the open sky, for a sky of even luminance. Light thrown back by the land is in it.
class SkyVis final {
  public:
    struct Geometry {
      std::vector<Tempest::Vec3> vert;
      std::vector<uint32_t>      idx; // three per triangle, only what blocks light
      size_t                     levelTriangles = 0; // the first so many are the level itself, the rest objects
      std::vector<uint8_t>       albedo;             // per triangle, in 1/255: share of the light it throws back
      float                      landAlbedo = 0;     // the same for the land as a whole, by the area that faces up

      uint64_t hash() const; // of the places of the triangles
      };

    // Opens a file of the game by its name (a mesh or a texture), nullptr if there is none
    using Opener = std::function<std::unique_ptr<zenkit::Read>(std::string_view)>;

    // The level mesh and the meshes of the objects that never move
    static Geometry collect(const zenkit::World& world, const Opener& open, bool objects = true);

    struct Quality {
      float   voxel     = 200;   // cm between the probes of a brick
      int     rays      = 256;   // paths per probe
      int     bounces   = 6;     // times light is thrown back by the land
      float   albedo    = 0.25f; // share of the light a surface throws back where its texture does not say
      float   tolerance = 0.10f; // a brick that differs less from the coarse grid is not kept; of the cube root
      int     threads   = 0;     // 0: all but two

      uint32_t tag() const;
      };
    static Quality quick(); // for a level seen for the first time, while it loads
    static Quality fine();  // for the tool that computes ahead

    class Tracer final {
      public:
        explicit Tracer(const Geometry& g);
        ~Tracer();

        struct Hit {
          float         t    = 0;
          Tempest::Vec3 normal;     // towards the origin of the ray
          bool          back = false; // the far side of a surface was hit: the origin lies in a wall or in the rock
          };
        bool trace(const Tempest::Vec3& from, const Tempest::Vec3& dir, float tMax, Hit& hit) const;

        // The six values of a place. direct: the same without the light thrown back. back: share of the rays that
        // ended on the far side of a surface
        void gather(const Tempest::Vec3& pos, uint32_t seed, const Quality& q, float total[6], float direct[6], float& back) const;

        // Irradiance of a surface at pos facing n, in the units above; the reference the grid is checked against.
        // sky: luminance of the sky by direction, nullptr for an even sky of luminance 1. ground: irradiance of
        // level land under that sky, in units of pi
        struct Reference {
          double total  = 0;
          double direct = 0;
          };
        Reference irradiance(const Tempest::Vec3& pos, const Tempest::Vec3& n, int rays, int bounces, float albedo,
                             uint32_t seed, const std::function<float(const Tempest::Vec3&)>* sky = nullptr,
                             float ground = 1.f) const;

      private:
        struct Impl;
        std::unique_ptr<Impl> impl;
      };

    struct Probe {
      uint8_t v[6]  = {}; // +x -x +y -y +z -z, see decode
      uint8_t valid = 0;  // 0: the probe lies in a wall or in the rock
      uint8_t pad   = 0;
      };
    static float   decode(uint8_t v);
    static uint8_t encode(float v);

    struct Stats {
      double seconds     = 0;
      size_t probes      = 0;
      size_t bricksTried = 0;
      size_t bricksKept  = 0;
      };

    SkyVis() = default;
    static SkyVis bake(const Geometry& g, const Tracer& tracer, const Quality& q, Stats* stats = nullptr,
                       const std::function<bool()>& cancel = {});

    bool   save(const std::filesystem::path& path) const;
    bool   load(const std::filesystem::path& path, uint64_t geometryHash);
    // file of a level in the folder of the cache; the hash of the geometry is part of the name
    static std::filesystem::path cacheFile(std::string_view world, uint64_t geometryHash);

    bool   isEmpty() const { return index.empty(); }
    size_t byteSize() const {
      return index.size()*sizeof(index[0]) + (coarse.size()+bricks.size())*sizeof(Probe) + sees.size()*sizeof(sees[0]);
      }

    // What the shader computes (shader/lighting/sky_vis.glsl): the six values at pos. n: normal of the surface there,
    // zero for a place in the air
    void   sample(const Tempest::Vec3& pos, const Tempest::Vec3& n, float out[6]) const;
    // Irradiance of a surface facing n out of the six values, and the same under the open sky on level land
    static float irradiance(const float v[6], const Tempest::Vec3& n);
    static float openIrradiance(const Tempest::Vec3& n, float albedo);

    static constexpr int BrickCells = 8;               // cells of the fine grid along a cell of the coarse one
    static constexpr int BrickProbes = BrickCells + 1; // probes along a brick, the last are those of the next brick

    uint64_t              geometryHash = 0;
    uint32_t              qualityTag   = 0;
    float                 albedo       = 0.25f;
    Tempest::Vec3         origin;
    float                 cell         = 1600; // cm, coarse grid
    int                   dims[3]      = {};   // cells of the coarse grid
    std::vector<uint32_t> index;  // per cell: 0 or 1 + number of its brick
    std::vector<Probe>    coarse; // (dims+1)^3, at the corners of the cells
    std::vector<Probe>    bricks; // BrickProbes^3 each
    // Per cell of a brick: which of its eight corners are seen from the middle of each of its eight parts,
    // bit part*8+corner. Corner and part count x first: bit 0 of their number is x, bit 1 y, bit 2 z
    std::vector<uint64_t> sees;

  private:
    void sampleCoarse(const float g[3], const Tempest::Vec3& pos, const Tempest::Vec3& n, float out[6]) const;
  };
