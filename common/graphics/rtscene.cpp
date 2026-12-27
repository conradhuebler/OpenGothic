#include "rtscene.h"

#include <Tempest/Log>

#include "graphics/mesh/submesh/staticmesh.h"

using namespace Tempest;

static bool isSupported(Material::AlphaFunc alpha, RtScene::Category cat) {
  if(cat!=RtScene::Landscape && cat!=RtScene::Static)
    return false; // not supported
  if(alpha!=Material::Solid && alpha!=Material::AlphaTest && alpha!=Material::Water)
    return false; // not supported
  return true;
  }

RtScene::RtScene() {
  }

void RtScene::notifyTlas(const Material& mat, Category cat) const {
  if(!isSupported(mat.alpha, cat))
    return;
  needToUpdate = true;
  }

void RtScene::notifyNow() const {
  needToUpdate = true;
  urgent       = true;
  }

bool RtScene::isUpdateRequired(uint64_t now) const {
  if(!needToUpdate)
    return false;
  if(streamed && !urgent && now>=builtAt && now<builtAt+MinPeriod)
    return false;
  return true;
  }

uint32_t RtScene::aquireBucketId(const Material& mat, const StaticMesh& mesh) {
  for(size_t i=build.tex.size(); i>0; ) {
    --i;
    if(mat.tex!=build.tex[i] || &mesh.vbo!=build.vbo[i] || &mesh.ibo!=build.ibo[i])
      continue;
    return uint32_t(i);
    }
  build.tex.push_back(mat.tex);
  build.vbo.push_back(&mesh.vbo);
  build.ibo.push_back(&mesh.ibo);
  return uint32_t(build.tex.size()-1);
  }

void RtScene::addInstance(const Matrix4x4& pos, const AccelerationStructure& blas,
                          const Material& mat, const StaticMesh& mesh, size_t firstIndex, size_t iboLength,
                          Category cat) {
  if(!isSupported(mat.alpha, cat))
    return;

  const uint32_t bucketId       = aquireBucketId(mat,mesh);
  const uint32_t firstPrimitive = uint32_t(firstIndex/3);

  RtObjectDesc desc = {};
  desc.instanceId     = bucketId;
  desc.firstPrimitive = firstPrimitive & 0x00FFFFFF; // 24 bit for primmitive + 8 for utility
  if(mat.alpha==Material::Solid)
    desc.bits |= 0x1;
  if(mat.alpha==Material::Water)
    desc.bits |= 0x2;

  RtInstance ix;
  ix.mat  = pos;
  ix.id   = uint32_t(build.rtDesc.size());
  ix.blas = &blas;
  if(mat.alpha==Material::Water)
    ix.flags = RtInstanceFlags::Opaque;
  else if(mat.alpha!=Material::Solid)
    ix.flags = RtInstanceFlags::NonOpaque;
  else
    ix.flags = RtInstanceFlags::Opaque;
  ix.flags = ix.flags | RtInstanceFlags::CullFlip;

  if(mat.alpha==Material::Solid)
    ix.mask = CullMask::CM_Opaque;
  else if(mat.alpha==Material::AlphaTest)
    ix.mask = CullMask::CM_Transparent;
  else if(mat.alpha==Material::Water)
    ix.mask = CullMask::CM_Water;
  else
    ix.mask = CullMask::CM_Unknown;

  if(mat.alpha==Material::Solid && cat==Landscape) {
    build.staticOpaque.geom  .push_back({mesh.vbo, mesh.ibo, firstIndex, iboLength});
    build.staticOpaque.rtDesc.push_back(desc);
    build.staticOpaque.slices.push_back({&mesh.vbo, &mesh.ibo, firstIndex, iboLength});
    return;
    }
  if(mat.alpha==Material::AlphaTest && cat==Landscape) {
    build.staticAt.geom  .push_back({mesh.vbo, mesh.ibo, firstIndex, iboLength});
    build.staticAt.rtDesc.push_back(desc);
    build.staticAt.slices.push_back({&mesh.vbo, &mesh.ibo, firstIndex, iboLength});
    return;
    }

  build.inst.push_back(ix);
  build.rtDesc.push_back(desc);
  }

void RtScene::addInstance(const BuildBlas& ctx, Tempest::AccelerationStructure& blas, std::vector<Slice>& held,
                          RtInstanceFlags flags, uint8_t mask) {
  // In a streamed level the same geometry, in the same order, keeps its structure: building it anew for a million
  // triangles, whenever a tree comes or goes, is what would stall the frame
  if(!streamed || blas.isEmpty() || held!=ctx.slices) {
    auto& device = Resources::device();
    Resources::recycle(std::move(blas));
    blas = device.blas(ctx.geom);
    held = ctx.slices;
    }

  Tempest::RtInstance ix;
  ix.mat   = Matrix4x4::mkIdentity();
  ix.id    = uint32_t(build.rtDesc.size());
  ix.flags = ix.flags | flags;
  ix.flags = ix.flags | RtInstanceFlags::CullFlip;
  ix.mask  = mask;
  ix.blas  = &blas;
  build.inst.push_back(ix);

  build.rtDesc.insert(build.rtDesc.end(), ctx.rtDesc.begin(), ctx.rtDesc.end());
  }

void RtScene::buildTlas(uint64_t now) {
  needToUpdate = false;
  urgent       = false;
  builtAt      = now;

  // the level as a whole, seen by every mask; CM_Level finds the opaque part of it alone
  addInstance(build.staticOpaque, blasStaticOpaque, heldOpaque, Tempest::RtInstanceFlags::Opaque, 0xFF);
  addInstance(build.staticAt, blasStaticAt, heldAt, Tempest::RtInstanceFlags::NonOpaque, uint8_t(0xFF & ~CM_Level));

  Resources::recycle(std::move(tex));
  Resources::recycle(std::move(vbo));
  Resources::recycle(std::move(ibo));
  Resources::recycle(std::move(rtDesc));
  Resources::recycle(std::move(tlas));

  auto& device = Resources::device();
  tex    = device.descriptors(build.tex);
  vbo    = device.descriptors(build.vbo);
  ibo    = device.descriptors(build.ibo);
  rtDesc = device.ssbo(build.rtDesc);
  tlas   = device.tlas(build.inst);

  build = Build();
  }

