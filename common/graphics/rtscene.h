#pragma once

#include <Tempest/AccelerationStructure>
#include <Tempest/DescriptorArray>
#include <Tempest/StorageBuffer>
#include <Tempest/Texture2d>

#include <unordered_map>
#include <vector>

class Material;
class StaticMesh;

class RtScene {
  public:
    RtScene();

    enum Category : uint8_t {
      None,
      Landscape,
      Static,
      Movable,
      };

    enum CullMask : uint32_t {
      CM_Opaque      = 0x1,
      CM_Transparent = 0x2,
      CM_Water       = 0x4,
      CM_Level       = 0x8,  // opaque geometry of the level: stops even a light without shadows
      CM_Unknown     = 0x80,
      };

    struct RtObjectDesc {
      uint32_t instanceId;
      uint32_t firstPrimitive : 24;
      uint32_t bits: 8;
      };

    void notifyTlas(const Material& m, RtScene::Category cat) const;
    // what refers to a resource that is about to go: no waiting in a streamed level
    void notifyNow() const;
    bool isUpdateRequired(uint64_t now) const;
    // World streaming: objects come and go all the time. The structure of the level is kept as long as its geometry
    // is the same, and the list of instances is rebuilt at most every MinPeriod: building it takes 5 ms with 17 000
    // instances (measured in the game), and what changes is far away. No mesh is released meanwhile, so the older
    // list stays valid
    void setStreamed(bool s) { streamed = s; }

    void addInstance(const Tempest::Matrix4x4& pos, const Tempest::AccelerationStructure& blas,
                     const Material& mat, const StaticMesh& mesh, size_t firstIndex, size_t iboLength, Category cat);
    void buildTlas(uint64_t now);

    Tempest::AccelerationStructure             tlas;

    Tempest::DescriptorArray                   tex;
    Tempest::DescriptorArray                   vbo;
    Tempest::DescriptorArray                   ibo;
    Tempest::StorageBuffer                     rtDesc;

  private:
    struct Slice {
      const void* vbo   = nullptr;
      const void* ibo   = nullptr;
      size_t      first = 0;
      size_t      size  = 0;
      bool        operator==(const Slice&) const = default;
      };

    struct BuildBlas {
      std::vector<Tempest::RtGeometry> geom;
      std::vector<RtObjectDesc>        rtDesc;
      std::vector<Slice>               slices;
      };

    struct Build {
      std::vector<const Tempest::Texture2d*>     tex;
      std::vector<const Tempest::StorageBuffer*> vbo;
      std::vector<const Tempest::StorageBuffer*> ibo;

      // texture, vertices and indices to their place in the lists above: one search per object adds up to
      // milliseconds in a level of 20 000 objects
      struct Key {
        const void* tex = nullptr;
        const void* vbo = nullptr;
        const void* ibo = nullptr;
        bool        operator==(const Key&) const = default;
        };
      struct KeyHash {
        size_t operator()(const Key& k) const {
          return std::hash<const void*>()(k.tex)*31u ^ std::hash<const void*>()(k.vbo)*17u ^ std::hash<const void*>()(k.ibo);
          }
        };
      std::unordered_map<Key,uint32_t,KeyHash>   bucket;

      std::vector<RtObjectDesc>                  rtDesc;
      std::vector<Tempest::RtInstance>           inst;

      BuildBlas                                  staticOpaque;
      BuildBlas                                  staticAt;
      };

    uint32_t aquireBucketId(const Material& mat, const StaticMesh& mesh);
    void     addInstance(const BuildBlas& build, Tempest::AccelerationStructure& blas, std::vector<Slice>& held,
                         Tempest::RtInstanceFlags flags, uint8_t mask);

    static constexpr uint64_t      MinPeriod = 2000; // ms of game time

    Build                          build;
    Tempest::AccelerationStructure blasStaticOpaque;
    Tempest::AccelerationStructure blasStaticAt;
    std::vector<Slice>             heldOpaque, heldAt;

    mutable bool                   needToUpdate = true;
    mutable bool                   urgent       = true;
    bool                           streamed     = false;
    uint64_t                       builtAt      = 0;
  };

