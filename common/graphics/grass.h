#pragma once

#include <Tempest/StorageBuffer>
#include <Tempest/CommandBuffer>
#include <Tempest/Pixmap>
#include <Tempest/Vec>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "graphics/dynamic/frustrum.h"
#include "resources.h"

class MeadowMap;
class SceneGlobals;
class World;

// Grass and flowers of the engine on the meadows of a level (MeadowMap), [PATCHES] grassDensity and flowerDensity;
// stinging nettles go with the grass, St John's wort with the flowers.
// The land around the camera is cut into tiles; each is planted once on the CPU, on the triangles of the ground, and
// kept in a slot of one buffer. The blades and petals are made up by the vertex shader (materials/grass.vert), which
// also moves them with the wind and lets them give way to characters. They are drawn into the g-buffer, so light,
// shadows, fog, wetness and graupel come like for everything else.
class Grass final {
  public:
    // as in materials/grass.vert
    static constexpr uint32_t Blades        = 11;
    static constexpr uint32_t BladeVertices = 9;
    static constexpr uint32_t Heads         = 3;
    static constexpr uint32_t HeadVertices  = 72;
    // stems of nettle and St John's wort in one place, and the vertices of each
    static constexpr uint32_t Stems         = 3;
    static constexpr uint32_t StemVertices  = 438;
    static constexpr uint32_t NettleVertices = 804;

    Grass();
    ~Grass();

    // Plants and forgets tiles around the camera; frustrum of the main view, for draw
    void prepare(const World* world, const Tempest::Vec3& camera, const Frustrum& frustrum, uint8_t fId);
    bool isEmpty() const { return draws.empty(); }
    // into the g-buffer
    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals& scene, uint8_t fId);

  private:
    struct Clump {
      float    x = 0, y = 0, z = 0;
      uint32_t color = 0; // r,g,b of the ground, height in cm
      uint32_t info  = 0; // seed 16 bit, rank 8 bit, species of a flower 8 bit
      uint32_t slope = 0; // x and z of the normal of the ground, snorm16
      };

    struct Patch {
      int      x = 0, z = 0;
      bool     used   = false;
      uint32_t grass  = 0;
      uint32_t flower = 0;
      uint32_t herb   = 0;
      uint32_t nettle = 0; // the first of the herbs
      float    minY   = 0, maxY = 0;
      };

    // colour of a ground texture, small enough to hold them all
    struct Ground {
      bool                 loaded = false;
      uint32_t             w = 0, h = 0;
      std::vector<uint8_t> rgb;
      };

    struct Draw {
      uint32_t firstInstance = 0;
      uint32_t count         = 0;
      uint32_t vertices      = 0;
      uint32_t kind          = 0; // 0 grass, 1 flowers, 2 herbs
      float    dist          = 0;
      };

    void clear();
    void plant(const World& world, Patch& tile, std::vector<Clump>& out);
    auto ground(uint32_t texture) -> const Ground&;

    std::shared_ptr<const MeadowMap> map;
    std::vector<Ground>              grounds;

    std::vector<Patch>               tiles;    // by slot
    std::vector<Clump>               clumps;   // slots*(grassCap+flowerCap+herbCap)
    std::vector<uint32_t>            dirty[Resources::MaxFramesInFlight];
    Tempest::StorageBuffer           gpu[Resources::MaxFramesInFlight];
    std::vector<Draw>                draws;

    int                              grassPercent  = 0;
    int                              flowerPercent = 0;
    float                            range         = 0; // cm
    uint32_t                         grassCap      = 0;
    uint32_t                         flowerCap     = 0;
    uint32_t                         herbCap       = 0;
  };
