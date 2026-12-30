#pragma once

#include <Tempest/Device>
#include <Tempest/Matrix4x4>
#include <Tempest/UniformBuffer>

#include "graphics/visualobjects.h"
#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/mesh/submesh/staticmesh.h"


class Landscape final {
  public:
    Landscape(VisualObjects& visual, const PackedMesh& wmesh);
    // the editor, after land was removed or put back; nothing may be drawing
    void rebuild(VisualObjects& visual, const PackedMesh& wmesh);

    // The ray tree of the level, for software ray tracing and the GI "microrendering". A level loaded without a
    // reader of it has none: the first call starts building it beside the game, and it stays empty until it is done.
    const Tempest::StorageBuffer& bvh() const;

  private:
    void build(VisualObjects& visual, const PackedMesh& wmesh);
    using Item = VisualObjects::Item;

    struct Block {
      Item mesh;
      };

    std::vector<Block>     blocks;
    StaticMesh             mesh;
    Tempest::StorageBuffer meshletDesc;

    mutable Tempest::StorageBuffer               bvhNodes;
    mutable std::shared_ptr<PackedMesh::RayTree> rayTree;
  };
