#include "landscape.h"

#include <Tempest/Log>
#include <cstddef>

#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/rimmesh.h"
#include "graphics/shaders.h"
#include "utils/saveloadprofile.h"
#include "gothic.h"

using namespace Tempest;

Landscape::Landscape(VisualObjects& visual, const PackedMesh &packed)
  :mesh(packed,false) {
  build(visual,packed);
  }

void Landscape::rebuild(VisualObjects& visual, const PackedMesh& packed) {
  blocks.clear();
  mesh = StaticMesh(packed,false);
  build(visual,packed);
  }

void Landscape::build(VisualObjects& visual, const PackedMesh& packed) {
  SaveLoadProfile::Timer time("load/landscape-gpu-total");
  auto& device = Resources::device();

  meshletDesc = Resources::ssbo(packed.meshletBounds.data(), packed.meshletBounds.size()*sizeof(packed.meshletBounds[0]));
  bvhNodes    = Resources::ssbo(packed.bvhNodes.data(), packed.bvhNodes.size() * sizeof(packed.bvhNodes[0]));
  rayTree     = packed.bvhNodes.empty() ? packed.rayTree : nullptr;
  //bvhNodes    = Resources::ssbo(packed.bvh8Nodes.data(), packed.bvh8Nodes.size()*sizeof(packed.bvh8Nodes[0]));

  time.step("load/landscape-meshlet-buffers");

  // geometry added around the level, by the switches of now
  uint8_t rim = 0;
  if(Gothic::settingsGetI("PATCHES","rimBackFaces")!=0)
    rim |= RimMesh::BackFaces;
  if(Gothic::settingsGetI("PATCHES","rimSlopes")!=0)
    rim |= RimMesh::Slopes;

  blocks.reserve(packed.subMeshes.size());
  for(size_t i=0; i<packed.subMeshes.size(); ++i) {
    auto& sub      = packed.subMeshes[i];
    auto  id       = uint32_t(sub.iboOffset/PackedMesh::MaxInd);
    auto  material = Resources::loadMaterial(sub.material,true);

    if(material.alpha==Material::AdditiveLight || sub.iboLength==0 || (sub.rim&rim)!=sub.rim) {
      continue;
      }

    if(Shaders::options().doRtScene && sub.rim==0) {
      mesh.sub[i].blas = device.blas(mesh.vbo,mesh.ibo,sub.iboOffset,sub.iboLength);
      }

    Block b;
    b.mesh = visual.get(mesh,material,sub.iboOffset,sub.iboLength,&packed.meshletBounds[id],DrawCommands::Landscape);
    b.mesh.setObjMatrix(Matrix4x4::mkIdentity());
    blocks.emplace_back(std::move(b));
    }
  time.step("load/landscape-blocks-and-rays");
  }

const Tempest::StorageBuffer& Landscape::bvh() const {
  if(rayTree!=nullptr) {
    if(auto* nodes = rayTree->nodes()) {
      bvhNodes = Resources::ssbo(nodes->data(), nodes->size()*sizeof((*nodes)[0]));
      rayTree.reset();
      } else {
      rayTree->request();
      }
    }
  return bvhNodes;
  }
