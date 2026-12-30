#include "worldview.h"

#include <Tempest/Application>

#include "graphics/mesh/submesh/packedmesh.h"
#include "game/gametime.h"
#include "world/objects/pfxemitter.h"
#include "camera.h"
#include "shaders.h"
#include "utils/string_frm.h"

#include <Tempest/Log>
#include <algorithm>
#include <cmath>
#include "gothic.h"

using namespace Tempest;

static StorageBuffer hullBuffer(const HullMap* hull) {
  static const uint32_t noHulls[HullMap::HullHead] = {};
  const bool hasHull = hull!=nullptr && !hull->isEmpty();
  return Resources::ssbo(hasHull ? hull->words.data() : noHulls, hasHull ? hull->words.size()*sizeof(uint32_t) : sizeof(noHulls));
  }

WorldView::WorldView(const PackedMesh& wmesh, std::string_view skyPreset, std::shared_ptr<const CoastMap> coastMap,
                     const RoofMap* roof, std::shared_ptr<const FallMap> fallMap,
                     std::shared_ptr<const HullMap> hullMap)
    : aabb(wmesh.bbox()), gSky(skyPreset), gLights(sGlobal), visuals(sGlobal,wmesh.bbox()),
    objGroup(visuals), pfxGroup(*this,sGlobal,visuals), land(visuals,wmesh), coast(std::move(coastMap)), hull(std::move(hullMap)), falls(std::move(fallMap)) {
  // The water shader always reads the buffer, also in levels without a sea
  static const CoastMap::Texel none;
  const bool hasCoast = coast!=nullptr && !coast->isEmpty();
  sGlobal.coastMap = Resources::ssbo(hasCoast ? coast->texels.data() : &none, hasCoast ? coast->texels.size()*sizeof(none) : sizeof(none));
  sGlobal.hullMap = hullBuffer(hull.get());
  sGlobal.setRoof(roof);
  pfxGroup.resetTicks();
  }

void WorldView::setHulls(std::shared_ptr<const HullMap> h) {
  hull = std::move(h);
  Resources::recycle(std::move(sGlobal.hullMap)); // frames in flight still read it
  sGlobal.hullMap = hullBuffer(hull.get());
  }

bool WorldView::hasSea() const {
  return coast!=nullptr && !coast->isEmpty();
  }

void WorldView::setLandscape(const PackedMesh& wmesh) {
  Resources::device().waitIdle();
  land.rebuild(visuals,wmesh);
  }

WorldView::~WorldView() {
  // cmd buffers must not be in use
  Resources::device().waitIdle();
  }

const LightSource& WorldView::mainLight() const {
  return gSky.directLight();
  }

const Tempest::Vec3& WorldView::ambientLight() const {
  return gSky.ambientLight();
  }

std::pair<Vec3, Vec3> WorldView::bbox() const {
  return aabb;
  }

bool WorldView::isInPfxRange(const Vec3& pos) const {
  return pfxGroup.isInPfxRange(pos);
  }

// "toggle shadowdebug": what moves the cascades between frames. The drawing matrix works in world space,
// the sampling one around the camera; both should put a world point on the same texel.
void WorldView::logShadowCascades(const Camera& camera, const Tempest::Vec3& ldir,
                                  const Tempest::Matrix4x4* shadow, const Tempest::Matrix4x4* shadowLwc) {
  static int lines = 0;
  static Tempest::Vec4 prev[Resources::ShadowLayers];
  static int prevAz = 0, prevEl = 0;
  if(lines>=400)
    return;
  const float step = 0.2f*float(M_PI)/180.f;
  const int   az   = int(std::lround(std::atan2(ldir.z, ldir.x)/step));
  const int   el   = int(std::lround(std::asin(std::clamp(ldir.y/std::max(ldir.length(),1e-6f), -1.f, 1.f))/step));
  const auto  zero = camera.originLwc();
  bool changed = (az!=prevAz || el!=prevEl);
  prevAz = az;
  prevEl = el;
  std::string msg(std::string_view(string_frm("shadowdbg t=", Application::tickCount(), " sun=", ldir.x, ",", ldir.y, ",", ldir.z, " az=", az, " el=", el)));
  for(size_t i=0; i<Resources::ShadowLayers; ++i) {
    Tempest::Vec3 a = zero, b = Tempest::Vec3(0);
    shadow[i].project(a);
    shadowLwc[i].project(b);
    const Tempest::Vec4 cur = {shadow[i].at(3,0), shadow[i].at(3,1), a.x-b.x, a.y-b.y};
    changed |= (cur.x!=prev[i].x || cur.y!=prev[i].y);
    prev[i] = cur;
    msg += std::string_view(string_frm(" c", i, "=", cur.x, ",", cur.y, " mismatch", i, "=", cur.z, ",", cur.w));
    }
  if(!changed)
    return;
  ++lines;
  Log::i(msg);
  }

void WorldView::preFrameUpdate(const Camera& camera, uint64_t tickCount, uint8_t fId) {
  sGlobal.objectDistance = Gothic::settingsObjectDistance();
  const auto ldir = gSky.directLight().dir();
  Tempest::Matrix4x4 shadow   [Resources::ShadowLayers];
  Tempest::Matrix4x4 shadowLwc[Resources::ShadowLayers];
  for(size_t i=0; i<Resources::ShadowLayers; ++i) {
    shadow   [i] = camera.viewShadow(ldir,i);
    shadowLwc[i] = camera.viewShadowLwc(ldir,i);
    }

  if(sGlobal.shadowDebug())
    logShadowCascades(camera, ldir, shadow, shadowLwc);

  sGlobal.setViewProject(camera.view(),camera.projective(),camera.zNear(),camera.zFar(),shadow);
  sGlobal.setViewLwc(camera.viewLwc(),camera.projective(),shadowLwc);
  sGlobal.setViewVsm(camera.viewShadowVsm(ldir), camera.viewShadowVsmLwc(ldir));
  sGlobal.originLwc = camera.originLwc();
  sGlobal.setUnderWater(camera.isInWater());
  sGlobal.setSky(gSky);
  sGlobal.setWorld(*this);

  pfxGroup.setViewerPos(camera.originLwc());
  pfxGroup.tick(tickCount);
  gLights.tick(tickCount);
  sGlobal.setTime(tickCount);
  sGlobal.commitUbo(fId);

  pfxGroup.preFrameUpdate(fId);
  visuals .preFrameUpdate();
  }

void WorldView::prepareGlobals(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  sGlobal.prepareGlobals(cmd, fId);
  gLights.prepareGlobals(cmd, fId);
  visuals.prepareGlobals(cmd, fId);
  }

void WorldView::setGbuffer(const Texture2d& diffuse, const Texture2d& norm) {
  sGlobal.gbufDiffuse = &diffuse;
  sGlobal.gbufNormals = &norm;
  sGlobal.setResolution(uint32_t(diffuse.w()),uint32_t(diffuse.h()));
  }

void WorldView::setShadowMaps(const Tempest::Texture2d* sh[]) {
  const Texture2d* shadow[Resources::ShadowLayers] = {};
  for(size_t i=0; i<Resources::ShadowLayers; ++i)
    if(sh[i]==nullptr || sh[i]->isEmpty())
      shadow[i] = &Resources::fallbackBlack(); else
      shadow[i] = sh[i];
  sGlobal.setShadowMap(shadow);
  }

void WorldView::setVirtualShadowMap(bool enabled,
                                    const Tempest::ZBuffer&       pageData,
                                    const Tempest::StorageImage&  pageTbl,
                                    const Tempest::StorageImage&  pageHiZ,
                                    const Tempest::StorageBuffer& pageList)  {
  sGlobal.setVirtualShadowMap(enabled, pageData, pageTbl, pageHiZ, pageList);
  }

void WorldView::setHiZ(const Tempest::Texture2d& hiZ) {
  sGlobal.setHiZ(hiZ);
  }

void WorldView::setSceneImages(const Tempest::Texture2d& clr, const Tempest::Texture2d& depthAux, const Tempest::ZBuffer& depthNative) {
  sGlobal.sceneColor = &clr;
  sGlobal.sceneDepth = &depthAux;
  sGlobal.zbuffer    = &textureCast<const Texture2d&>(depthNative);
  }

void WorldView::setTemporalJitter(bool enabled, uint32_t phases) {
  sGlobal.taaJitter = enabled;
  sGlobal.taaPhases = phases;
  visuals.setKeepPreviousInstances(enabled);
  }

void WorldView::setWindEnabled(bool enabled, uint64_t period) {
  sGlobal.zWindEnabled = enabled && period>0;
  sGlobal.windPeriod   = period;
  }

void WorldView::dbgLights(DbgPainter& p) const {
  gLights.dbgLights(p);
  }

void WorldView::updateFrustrum(const Frustrum fr[]) {
  for(uint8_t i=0; i<SceneGlobals::V_Count; ++i)
    sGlobal.frustrum[i] = fr[i];
  }

void WorldView::visibilityPass(Tempest::Encoder<Tempest::CommandBuffer>& cmd, int pass) {
  cmd.setDebugMarker("Visibility");
  visuals.visibilityPass(cmd, pass);
  }

void WorldView::visibilityVsm(Tempest::Encoder<Tempest::CommandBuffer>& cmd) {
  visuals.visibilityVsm(cmd);
  }

void WorldView::drawHiZ(Tempest::Encoder<Tempest::CommandBuffer>& cmd) {
  visuals.drawHiZ(cmd);
  }

void WorldView::prepareShadow(Tempest::Encoder<CommandBuffer>& cmd, uint8_t layer, uint8_t types) {
  visuals.prepareShadow(cmd, layer, types);
  }

void WorldView::drawShadow(Tempest::Encoder<CommandBuffer>& cmd, uint8_t fId, uint8_t layer, uint8_t types) {
  visuals.drawShadow(cmd,layer,types);
  if(types & (1u<<DrawCommands::Pfx))
    pfxGroup.drawShadow(cmd,fId,layer);
  }

void WorldView::drawVsm(Tempest::Encoder<Tempest::CommandBuffer>& cmd) {
  visuals.drawVsm(cmd);
  }

void WorldView::drawGBuffer(Tempest::Encoder<CommandBuffer>& cmd, uint8_t fId) {
  visuals.drawGBuffer(cmd);
  pfxGroup.drawGBuffer(cmd, fId);
  }

void WorldView::drawWater(Tempest::Encoder<Tempest::CommandBuffer>& cmd) {
  visuals.drawWater(cmd);
  }

void WorldView::drawTranslucent(Tempest::Encoder<CommandBuffer>& cmd, uint8_t fId) {
  visuals.drawTranslucent(cmd);
  pfxGroup.drawTranslucent(cmd, fId);
  }

PfxEmitter WorldView::addPfxView(const ParticleFx* effect) {
  return PfxEmitter(pfxGroup, effect);
  }

PfxEmitter WorldView::addPfxView(const zenkit::VirtualObject& vob) {
  return PfxEmitter(pfxGroup, vob);
  }

MeshObjects::Mesh WorldView::addView(std::string_view visual, int32_t headTex, int32_t teethTex, int32_t bodyColor) {
  if(auto mesh=Resources::loadMesh(visual))
    return MeshObjects::Mesh(objGroup,*mesh,headTex,teethTex,bodyColor,false);
  return MeshObjects::Mesh();
  }

MeshObjects::Mesh WorldView::addView(const ProtoMesh* mesh) {
  if(mesh!=nullptr) {
    bool staticDraw = false;
    return MeshObjects::Mesh(objGroup,*mesh,0,0,0,staticDraw);
    }
  return MeshObjects::Mesh();
  }

MeshObjects::Mesh WorldView::addItmView(std::string_view visual, int32_t material) {
  if(auto mesh=Resources::loadMesh(visual))
    return MeshObjects::Mesh(objGroup,*mesh,material,0,0,true);
  return MeshObjects::Mesh();
  }

MeshObjects::Mesh WorldView::addAtachView(const ProtoMesh::Attach& visual, const int32_t version) {
  return MeshObjects::Mesh(objGroup,visual,version,false);
  }

MeshObjects::Mesh WorldView::addStaticView(const ProtoMesh* mesh, bool staticDraw) {
  if(mesh!=nullptr)
    return MeshObjects::Mesh(objGroup,*mesh,0,0,0,staticDraw);
  return MeshObjects::Mesh();
  }

MeshObjects::Mesh WorldView::addStaticView(std::string_view visual) {
  if(auto mesh=Resources::loadMesh(visual))
    return MeshObjects::Mesh(objGroup,*mesh,0,0,0,true);
  return MeshObjects::Mesh();
  }

MeshObjects::Mesh WorldView::addDecalView(const zenkit::VisualDecal& vob) {
  if(auto mesh=Resources::decalMesh(vob))
    return MeshObjects::Mesh(objGroup,*mesh,0,0,0,true);
  return MeshObjects::Mesh();
  }

LightGroup::Light WorldView::addLight(const zenkit::VLight& vob, const uint64_t timeOffset) {
  auto l = gLights.add(vob);
  l.setTimeOffset(timeOffset);
  return l;
  }

LightGroup::Light WorldView::addLight(std::string_view preset, const uint64_t timeOffset) {
  auto l = gLights.add(preset);
  l.setTimeOffset(timeOffset);
  return l;
  }

void WorldView::dbgClusters(Tempest::Painter& p, Vec2 wsz) {
  visuals.dbgClusters(p, wsz);
  }

const DrawClusters& WorldView::clusters() const {
  return visuals.clusters();
  }

const DrawCommands& WorldView::drawCommands() const {
  return visuals.drawCommands();
  }

const DrawBuckets& WorldView::drawBuckets() const {
  return visuals.drawBuckets();
  }

const Tempest::StorageBuffer& WorldView::instanceSsbo() const {
  return visuals.instanceSsbo();
  }

CoastMap::Wave WorldView::waterWave(const Tempest::Vec3& pos) const {
  if(!sGlobal.hasCoast() || std::abs(pos.y-coast->level)>400.f)
    return {};
  auto ret = coast->wave(pos.x, pos.z, uint32_t(sGlobal.tickCount), sGlobal.seaState(), sGlobal.seaRich());
  if(hull!=nullptr)
    ret.height *= hull->calm(pos.x, pos.z);
  return ret;
  }

// Height of the drawn surface above the still water: the sea waves and, on top, the short waves of the material,
// as waterSurfaceHeight() in shader/water/gerstner_wave.glsl has it
float WorldView::waterSurfaceOffset(const Tempest::Vec3& pos) const {
  const float material = sGlobal.waterWaves();
  float       chop     = 1;
  float       chopTurn = 0;
  if(sGlobal.hasCoast() && std::abs(pos.y-coast->level)<=400.f) {
    const auto c = coast->sample(pos.x, pos.z);
    chop = 1.f - 0.6f*c.sea*c.open;
    if(hull!=nullptr)
      chop *= hull->calm(pos.x, pos.z);
    // seaChopTurn in shader/water/gerstner_wave.glsl
    if(c.sea>0.f)
      chopTurn = std::atan2(-coast->swellDir.y, -coast->swellDir.x) + 0.52f;
    }

  float height = 0;
  Vec2  src    = {pos.x, pos.z};
  if(material>0.f) {
    const float amplitude = std::max(10.f, material*0.5f)*chop;
    const float time      = float(uint32_t(sGlobal.tickCount))*0.001f;
    float       wsum      = 0, wx = 1;
    for(int i=0; i<10; ++i) {
      wsum += wx;
      wx   *= 0.8f;
      }
    for(int pass=0; pass<3; ++pass) {
      Vec2  at     = src, shift = {0,0};
      float freq   = 0.6f*0.005f, speed = 2.f, turn = chopTurn, weight = 1.f;
      height = 0;
      for(int i=0; i<10; ++i) {
        const Vec2  dir = {std::cos(turn), std::sin(turn)};
        const float a   = weight*amplitude/wsum;
        const float x   = (dir.x*at.x + dir.y*at.y)*freq + time*speed;
        const float res = a*std::cos(x);
        height += a*std::sin(x);
        shift  += dir*res;
        at     += dir*(res*weight*0.48f);
        turn   += 12.f;
        weight *= 0.8f;
        freq   *= 1.18f;
        speed  *= 1.07f;
        }
      // the waves also move the surface sideways: find the point that lands here
      src = Vec2(pos.x,pos.z) - shift;
      }
    }
  return height + waterWave(Tempest::Vec3(src.x,pos.y,src.y)).height;
  }

void WorldView::setWeather(const Tempest::Vec4& w, const Tempest::Vec4& deck) {
  sGlobal.setWeather(w, deck);
  gSky.setWeather(w.y, deck.z, w.w);
  }

bool WorldView::updateLights(const gtime gameTime) {
  gSky.updateLight(gameTime);
  if(!gLights.updateLights())
    return false;
  sGlobal.lights = &gLights.lightsSsbo();
  return true;
  }

bool WorldView::updateRtScene() {
  if(!Shaders::options().doRtScene)
    return false;
  if(!visuals.updateRtScene(sGlobal.rtScene))
    return false;
  return true;
  }

bool WorldView::replaceTexture(const Texture2d& source, const Texture2d& replacement) {
  return visuals.replaceTexture(source,replacement);
  }

void WorldView::postFrameupdate() {
  visuals.postFrameupdate();
  }
