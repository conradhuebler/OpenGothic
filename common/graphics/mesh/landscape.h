#pragma once

#include <Tempest/Device>
#include <Tempest/Matrix4x4>
#include <Tempest/UniformBuffer>

#include "graphics/visualobjects.h"
#include "graphics/mesh/submesh/staticmesh.h"

class PackedMesh;

class Landscape final {
  public:
    Landscape(VisualObjects& visual, const PackedMesh& wmesh);
    // the editor, after land was removed or put back; nothing may be drawing
    void rebuild(VisualObjects& visual, const PackedMesh& wmesh);

    const Tempest::StorageBuffer& bvh() const { return bvhNodes; }

  private:
    void build(VisualObjects& visual, const PackedMesh& wmesh);
    using Item = VisualObjects::Item;

    struct Block {
      Item mesh;
      };

    std::vector<Block>     blocks;
    StaticMesh             mesh;
    Tempest::StorageBuffer meshletDesc;

    Tempest::StorageBuffer bvhNodes;
  };
