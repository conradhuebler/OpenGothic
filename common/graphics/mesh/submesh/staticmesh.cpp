#include "staticmesh.h"

#include <cassert>
#include "gothic.h"

#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/shaders.h"

StaticMesh::StaticMesh(const PackedMesh& mesh, bool rtAccel) {
  const Vertex* vert=mesh.vertices.data();
  vbo  = Resources::vbo<Vertex>  (vert,mesh.vertices.size());
  ibo  = Resources::ibo<uint32_t>(mesh.indices.data(),mesh.indices.size());
  ibo8 = Resources::ssbo(mesh.indices8.data(),mesh.indices8.size());

  static_assert(size_t(MaxLods)==size_t(PackedMesh::MaxLods));
  sub.resize(mesh.subMeshes.size());
  for(size_t i=0;i<mesh.subMeshes.size();++i) {
    sub[i].texName   = mesh.subMeshes[i].material.texture;
    sub[i].material  = Resources::loadMaterial(mesh.subMeshes[i].material,mesh.isUsingAlphaTest);
    sub[i].iboOffset = mesh.subMeshes[i].iboOffset;
    sub[i].iboLength = mesh.subMeshes[i].iboLength;
    if(sub[i].material.lantern!=Material::NoLantern && sub[i].iboLength>0) {
      Tempest::Vec3 lo( 1e9f,  1e9f,  1e9f);
      Tempest::Vec3 hi(-1e9f, -1e9f, -1e9f);
      for(size_t r=sub[i].iboOffset; r<sub[i].iboOffset+sub[i].iboLength; ++r) {
        const float* p = mesh.vertices[mesh.indices[r]].pos;
        lo = Tempest::Vec3(std::min(lo.x,p[0]), std::min(lo.y,p[1]), std::min(lo.z,p[2]));
        hi = Tempest::Vec3(std::max(hi.x,p[0]), std::max(hi.y,p[1]), std::max(hi.z,p[2]));
        }
      sub[i].center = (lo+hi)*0.5f;
      sub[i].radius = (hi-lo).length()*0.5f;
      sub[i].half   = (hi-lo)*0.5f;
      }
    // Progressive edge collapse destroys disconnected cutout cards (foliage/needles)
    if(sub[i].material.alpha!=Material::AlphaTest) {
      for(size_t l=0; l<MaxLods; ++l) {
        sub[i].lod[l].firstMeshlet = mesh.subMeshes[i].lod[l].firstMeshlet;
        sub[i].lod[l].meshletCount = mesh.subMeshes[i].lod[l].meshletCount;
        }
      }
    }
  bbox.assign(mesh.bbox());

  if(rtAccel && Shaders::options().doRtScene) {
    for(size_t i=0;i<mesh.subMeshes.size();++i) {
      // drawn only, rays do not meet it
      if(mesh.subMeshes[i].rim!=0)
        continue;
      sub[i].blas = Resources::blas(vbo, ibo, sub[i].iboOffset, sub[i].iboLength);
      }
    }
  }

const Tempest::AccelerationStructure* StaticMesh::blas(size_t iboOffset, size_t iboLen) const {
  for(auto& i:sub)
    if(i.iboOffset==iboOffset && i.iboLength==iboLen && !i.blas.isEmpty()) {
      return &i.blas;
      }
  return nullptr;
  }

StaticMesh::StaticMesh(const Material& mat, std::vector<Resources::Vertex> cvbo, std::vector<uint32_t> cibo) {
  assert(cvbo.size()<=PackedMesh::MaxVert);
  assert(cibo.size()<=PackedMesh::MaxInd);

  if(Shaders::options().doMeshShading || true) {
    const size_t vert = cvbo.size();
    const size_t prim = cibo.size()/3;

    cvbo.resize(PackedMesh::MaxVert);
    std::vector<uint8_t> ibo(PackedMesh::MaxPrim*4);
    for(size_t i=0; i<cibo.size(); i+=3) {
      size_t at = (i/3)*4;
      ibo[at+0] = uint8_t(cibo[i+0]);
      ibo[at+1] = uint8_t(cibo[i+1]);
      ibo[at+2] = uint8_t(cibo[i+2]);
      ibo[at+3] = 0;
      }
    size_t at = (PackedMesh::MaxPrim)*4 - 4;
    ibo[at + 0] = uint8_t(0);
    ibo[at + 1] = uint8_t(0);
    ibo[at + 2] = uint8_t(prim);
    ibo[at + 3] = uint8_t(vert);

    ibo8 = Resources::ssbo(ibo.data(),ibo.size());
    }
  vbo  = Resources::vbo<Vertex>(cvbo.data(),cvbo.size());
  ibo  = Resources::ibo(cibo.data(),cibo.size());

  sub.resize(1);
  for(size_t i=0;i<1;++i) {
    sub[i].texName   = "";
    sub[i].material  = mat;
    //sub[i].iboLength = Gothic::options().doMeshShading ? PackedMesh::MaxInd : ibo.size();
    sub[i].iboLength = PackedMesh::MaxInd;
    if(Shaders::options().doRtScene)
      sub[i].blas = Resources::blas(vbo, ibo, 0, ibo.size());
    }
  bbox.assign(cvbo);
  }
