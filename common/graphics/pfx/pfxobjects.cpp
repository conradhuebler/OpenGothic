#include "pfxobjects.h"

#include <Tempest/Log>
#include <cstring>

#include "graphics/sceneglobals.h"
#include "gothic.h"

#include "pfxbucket.h"
#include "particlefx.h"

using namespace Tempest;

PfxObjects::PfxObjects(WorldView& world, const SceneGlobals& scene, VisualObjects& visual)
  :world(world), scene(scene), visual(visual) {
  }

PfxObjects::~PfxObjects() {
  }

void PfxObjects::setViewerPos(const Vec3& pos) {
  viewerPos = pos;
  }

void PfxObjects::resetTicks() {
  lastUpdate = size_t(-1);
  }

void PfxObjects::tick(uint64_t ticks) {
  static bool disabled = false;
  if(disabled)
    return;

  if(lastUpdate>ticks) {
    lastUpdate = ticks;
    return;
    }

  uint64_t dt = ticks-lastUpdate;
  if(dt==0)
    return;

  for(auto& i:bucket)
    i.tick(dt,viewerPos);

  for(auto& i:bucket)
    i.buildSsbo();

  lastUpdate = ticks;
  }

void PfxObjects::hotEmitters(const Vec3& camera, float maxDist, std::vector<Hot>& out) const {
  std::lock_guard<std::recursive_mutex> guard(sync);
  for(auto& i:bucket)
    i.hotEmitters(camera, maxDist, out);
  }

void PfxObjects::flames(const Vec3& camera, float maxDist, std::vector<Flame>& out) {
  std::lock_guard<std::recursive_mutex> guard(sync);
  for(auto& i:bucket)
    i.flames(camera, maxDist, out);
  }

void PfxObjects::setFlameShare(const Flame& f, float share) {
  std::lock_guard<std::recursive_mutex> guard(sync);
  f.bucket->setFlameShare(f.index, share);
  }

void PfxObjects::resetFlameShares() {
  std::lock_guard<std::recursive_mutex> guard(sync);
  for(auto& i:bucket)
    i.resetFlameShares();
  }

float PfxObjects::range() {
  return viewRage*Gothic::settingsDistanceFactor();
  }

bool PfxObjects::isInPfxRange(const Vec3& pos) const {
  auto dp = viewerPos-pos;
  return dp.quadLength()<range()*range();
  }

void PfxObjects::preFrameUpdate(uint8_t fId) {
  for(auto i=bucket.begin(), end = bucket.end(); i!=end; ) {
    if(i->isEmpty()) {
      i = bucket.erase(i);
      } else {
      ++i;
      }
    }

  for(auto& i:bucket)
    i.preFrameUpdate(scene, fId);
  }

void PfxObjects::drawGBuffer(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  for(auto& i:bucket)
    i.drawGBuffer(cmd, scene, fId);
  }

void PfxObjects::drawShadow(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, int layer) {
  for(auto& i:bucket)
    i.drawShadow(cmd, scene, fId, layer);
  }

void PfxObjects::drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  for(auto& i:bucket)
    i.drawTranslucent(cmd, scene, fId);
  }

PfxBucket& PfxObjects::getBucket(const ParticleFx &decl) {
  for(auto& i:bucket)
    if(&i.decl==&decl)
      return i;
  bucket.emplace_back(decl,*this,scene,visual);
  return bucket.back();
  }

PfxBucket& PfxObjects::getBucket(const Material& mat, const zenkit::VirtualObject& vob) {
  Tempest::Vec2 dimension {};
  if(auto decal = dynamic_cast<const zenkit::VisualDecal*>(vob.visual.get()))
    dimension = Tempest::Vec2{decal->dimension.x, decal->dimension.y};

  for(auto& i:spriteEmit)
    if(i.pfx->visMaterial==mat &&
       i.visualCamAlign==vob.sprite_camera_facing_mode &&
       i.zBias==vob.bias &&
       i.decalDim==dimension) {
      return getBucket(*i.pfx);
      }
  spriteEmit.emplace_back();
  auto& e = spriteEmit.back();

  e.visualCamAlign = vob.sprite_camera_facing_mode;
  e.zBias          = vob.bias;
  e.decalDim       = dimension;
  e.pfx.reset(new ParticleFx(mat,vob));
  return getBucket(*e.pfx);
  }

