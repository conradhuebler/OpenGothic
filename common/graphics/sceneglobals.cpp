#include <cmath>
#include <algorithm>
#include "sceneglobals.h"

#include <Tempest/Pixmap>
#include <cstring>

#include "graphics/coastmap.h"
#include "graphics/roofmap.h"
#include "graphics/skyvis.h"
#include "graphics/shaders.h"
#include "graphics/sky/sky.h"
#include "worldview.h"

static uint32_t nextPot(uint32_t x) {
  x--;
  x |= x >> 1;
  x |= x >> 2;
  x |= x >> 4;
  x |= x >> 8;
  x |= x >> 16;
  x++;
  return x;
  }

SceneGlobals::SceneGlobals() {
  auto& device = Resources::device();

  uboGlobalCpu.sunDir=Tempest::Vec3::normalize({1,1,-1});
  uboGlobalCpu.lightDir=uboGlobalCpu.sunDir;
  uboGlobalCpu.viewProject.identity();
  uboGlobalCpu.viewProjectInv.identity();
  for(auto& s:uboGlobalCpu.viewShadow)
    s.identity();

  for(auto& i:shadowMap)
    i = &Resources::fallbackBlack();
  setSkyVis(nullptr);

  vsmPageData = nullptr;
  vsmPageTbl  = nullptr;
  vsmPageHiZ  = nullptr;
  vsmDbg      = device.image2d(Tempest::TextureFormat::R32U, 64, 64);

  for(uint8_t lay=0; lay<V_Count; ++lay) {
    uboGlobal[lay] = device.ssbo(nullptr,sizeof(UboGlobal));
    }

  for(uint8_t fId=0; fId<Resources::MaxFramesInFlight; ++fId)
    for(uint8_t lay=0; lay<V_Count; ++lay) {
      uboGlobalPf[fId][lay] = device.ubo(UboGlobal());
      }
  }

SceneGlobals::~SceneGlobals() {
  }

bool SceneGlobals::isShadowView(VisCamera v) {
  switch (v) {
    case V_Shadow0:
    case V_Shadow1:
    case V_Vsm:
      return true;
    case V_Main:
    case V_HiZ:
    case V_Count:
      return false;
    }
  return false;
  }

static float halton(uint32_t i, uint32_t base) {
  float f = 1, r = 0;
  for(; i>0; i/=base) {
    f /= float(base);
    r += f*float(i%base);
    }
  return r;
  }

// Shifts the projection by the sub-pixel offset of this frame
Tempest::Matrix4x4 SceneGlobals::jittered(const Tempest::Matrix4x4& p) const {
  auto ret = p;
  for(int k=0; k<4; ++k) {
    ret.set(k, 0, ret.at(k,0) + uboGlobalCpu.jitter.x*ret.at(k,3));
    ret.set(k, 1, ret.at(k,1) + uboGlobalCpu.jitter.y*ret.at(k,3));
    }
  return ret;
  }

void SceneGlobals::setViewProject(const Tempest::Matrix4x4& v, const Tempest::Matrix4x4& projUnjittered,
                                  float zNear, float zFar,
                                  const Tempest::Matrix4x4* sh) {
  auto vpUnjittered = projUnjittered;
  vpUnjittered.mul(v);
  uboGlobalCpu.viewProjectPrev = hasPrev ? viewProjectPrev : vpUnjittered;
  viewProjectPrev = vpUnjittered;
  hasPrev         = true;

  uboGlobalCpu.jitter = Tempest::Vec2();
  if(taaJitter) {
    // Halton(2,3) over 8 frames, in pixels around the pixel center
    const uint32_t i = (taaFrame++)%std::max(taaPhases, 1u) + 1;
    uboGlobalCpu.jitter = Tempest::Vec2((halton(i,2)-0.5f)*2.f*uboGlobalCpu.screenResInv.x,
                                        (halton(i,3)-0.5f)*2.f*uboGlobalCpu.screenResInv.y);
    }
  const auto p = jittered(projUnjittered);

  view = v;
  proj = p;

  auto vp = p;
  vp.mul(v);

  uboGlobalCpu.view           = v;
  uboGlobalCpu.project        = p;
  uboGlobalCpu.projectInv     = p;
  uboGlobalCpu.projectInv.inverse();
  uboGlobalCpu.viewProject    = vp;
  uboGlobalCpu.viewProjectInv = vp;
  uboGlobalCpu.viewProjectInv.inverse();
  for(size_t i=0; i<Resources::ShadowLayers; ++i)
    uboGlobalCpu.viewShadow[i] = sh[i];

  uboGlobalCpu.clipInfo.x = zNear*zFar;
  uboGlobalCpu.clipInfo.y = zNear-zFar;
  uboGlobalCpu.clipInfo.z = zFar;
  znear                   = zNear;

  uboGlobalCpu.camPos = Tempest::Vec3(0);
  auto viewInv = uboGlobalCpu.view;
  viewInv.inverse();
  viewInv.project(uboGlobalCpu.camPos);

  Tempest::Vec3 min = {0,0.75,0}, max = {0, 0.75f, 0.9f};
  auto inv = uboGlobalCpu.viewShadow[0]; inv.inverse();
  inv.project(min);
  inv.project(max);

  uboGlobalCpu.viewShadow[1].project(min);
  uboGlobalCpu.viewShadow[1].project(max);
  uboGlobalCpu.closeupShadowSlice = Tempest::Vec2(min.z,max.z);

  if(shadowMap[0]==nullptr || shadowMap[0]->size()==Tempest::Size(1))
    uboGlobalCpu.closeupShadowSlice = Tempest::Vec2(-65000);

  uboGlobalCpu.pfxLeft  = Tempest::Vec3::normalize({vp.at(0,0), vp.at(1,0), vp.at(2,0)});
  uboGlobalCpu.pfxTop   = Tempest::Vec3::normalize({vp.at(0,1), vp.at(1,1), vp.at(2,1)});
  uboGlobalCpu.pfxDepth = Tempest::Vec3::normalize({vp.at(0,2), vp.at(1,2), vp.at(2,2)});
  }

void SceneGlobals::setViewLwc(const Tempest::Matrix4x4& view, const Tempest::Matrix4x4& proj, const Tempest::Matrix4x4* sh) {
  viewLwc = view;

  auto m = jittered(proj);
  m.mul(viewLwc);
  m.inverse();
  uboGlobalCpu.viewProjectLwcInv = m;
  for(size_t i=0; i<Resources::ShadowLayers; ++i)
    uboGlobalCpu.viewShadowLwc[i] = sh[i];
  }

void SceneGlobals::setViewVsm(const Tempest::Matrix4x4& view, const Tempest::Matrix4x4& viewLwc) {
  uboGlobalCpu.viewVirtualShadow    = view;
  uboGlobalCpu.viewVirtualShadowLwc = viewLwc;

  auto vsmMat = uboGlobalCpu.viewVirtualShadowLwc;
  vsmMat.mul(uboGlobalCpu.viewProjectLwcInv);

  //shPos += scene.viewVirtualShadowLwc * (scene.viewProjectLwcInv * vec4(off,0,0));
  auto s = uboGlobalCpu.screenResInv*Tempest::Vec2(2);
  uboGlobalCpu.vsmDdx = Tempest::Vec4(s.x,    0, 0,0);
  uboGlobalCpu.vsmDdy = Tempest::Vec4(   0, s.y, 0,0);
  vsmMat.project(uboGlobalCpu.vsmDdx);
  vsmMat.project(uboGlobalCpu.vsmDdy);

  uboGlobalCpu.viewProject2VirtualShadow = vsmMat;
  }

void SceneGlobals::setSky(const Sky& s) {
  uboGlobalCpu.sunDir        = s.sunLight().dir();
  uboGlobalCpu.lightCl       = s.sunLight().color();
  uboGlobalCpu.lightDir      = s.directLight().dir();
  uboGlobalCpu.lightColor    = s.moonLight();
  // the disc as sun.frag draws it: it takes the night to be seen, and a thin moon gives a faint one
  const float lit = 0.5f - 0.5f*std::cos(2.f*float(M_PI)*s.moonPhase());
  const auto  dir = s.moonDirection();
  uboGlobalCpu.moonMirror    = Tempest::Vec4(dir.x, dir.y, dir.z, dir.y>0 ? s.moonIntensity()*0.4f*s.isNight()*lit : 0.f);
  uboGlobalCpu.GSunIntensity = s.sunIntensity();
  uboGlobalCpu.lightAmb      = s.ambientLight();
  uboGlobalCpu.cloudsDir[0]  = s.cloudsOffset(0, tickCount);
  uboGlobalCpu.cloudsDir[1]  = s.cloudsOffset(1, tickCount);
  uboGlobalCpu.isNight       = s.isNight();
  uboGlobalCpu.exposure      = 1;
  }

void SceneGlobals::setWorld(const WorldView &wview) {
  float minY  = wview.bbox().first.y;
  Tempest::Vec3 plPos = Tempest::Vec3(0,0,0);
  uboGlobalCpu.viewProjectInv.project(plPos);
  uboGlobalCpu.plPosY = plPos.y/100.f; //meters
  // NOTE: minZ is garbage in KoM
  uboGlobalCpu.plPosY += (-minY)/100.f;
  uboGlobalCpu.plPosY  = std::clamp(uboGlobalCpu.plPosY, 0.f, 1000.f);
  }

void SceneGlobals::setCameraObstructionFade(float distance, const Tempest::Vec4& target) {
  uboGlobalCpu.cameraFadeNear2 = distance*distance*0.0625f;
  uboGlobalCpu.cameraFadeFar2 = distance*distance;
  uboGlobalCpu.cameraFadeTarget = distance>0 ? target : Tempest::Vec4();
  }

void SceneGlobals::setUnderWater(bool w) {
  uboGlobalCpu.underWater = w ? 1 : 0;
  }

void SceneGlobals::setWaterLevel(float y, float waves) {
  uboGlobalCpu.waterLevel = y;
  uboGlobalCpu.waterWaves = waves;
  }

void SceneGlobals::setCoast(const CoastMap* map, const Tempest::Vec3& camera) {
  if(map==nullptr || map->isEmpty()) {
    uboGlobalCpu.coastSize      = {};
    uboGlobalCpu.coastCameraSea = 0;
    return;
    }
  uboGlobalCpu.coastOrigin = map->origin;
  uboGlobalCpu.coastSize   = Tempest::Point(map->w, map->h);
  uboGlobalCpu.coastScale  = 1.f/map->cellSize;
  uboGlobalCpu.coastLevel  = map->level;

  const auto s = map->sample(camera.x, camera.z);
  uboGlobalCpu.coastCamera     = Tempest::Vec4(s.travelTime, s.depth, s.dir.x, s.dir.y);
  uboGlobalCpu.coastCameraOpen = s.open;
  uboGlobalCpu.coastCameraSea  = std::abs(uboGlobalCpu.waterLevel-map->level)<50.f ? s.sea : 0.f;
  // The ripples go with the swell, in the nearest of the eight directions they can take (seaRipples in gerstner_wave.glsl)
  static const Tempest::Vec2 wind = {-0.825336f, -0.564642f};
  const float turn = std::atan2(wind.x*map->swellDir.y - wind.y*map->swellDir.x, Tempest::Vec2::dotProduct(wind,map->swellDir));
  uboGlobalCpu.seaSwell = Tempest::Vec4(map->swellDir.x, map->swellDir.y, s.arrival, std::round(turn/float(M_PI*0.25))*float(M_PI*0.25));
  }

void SceneGlobals::setOpenSea(const CoastMap* map) {
  const auto side = map!=nullptr ? map->openSide() : Tempest::Vec3();
  uboGlobalCpu.openSeaSide = Tempest::Vec4(side.x, side.y, side.z, 0.f);
  if(map==nullptr || (!map->reachesEdge() && side.x==0.f && side.y==0.f)) {
    uboGlobalCpu.openSea = {};
    return;
    }
  uboGlobalCpu.openSea = Tempest::Vec4(1.f, map->openHeight(), map->amplitude, map->openTrough());
  }

void SceneGlobals::setWaterFalls(const FallMap* map, const Tempest::Vec3& camera) {
  if(map!=nullptr) {
    map->nearest(camera, uboGlobalCpu.waterFalls);
    return;
    }
  for(auto& i:uboGlobalCpu.waterFalls)
    i = Tempest::Vec4();
  }

void SceneGlobals::setSkyVis(std::shared_ptr<const SkyVis> vis) {
  if(vis==skyVis && !skyVisIndex.isEmpty())
    return;
  if(!skyVisIndex.isEmpty()) {
    Resources::recycle(std::move(skyVisIndex));
    Resources::recycle(std::move(skyVisProbes));
    Resources::recycle(std::move(skyVisSees));
    }
  skyVis = std::move(vis);
  // the head of the index, as sky_vis.glsl reads it; all zero: there is no data
  std::vector<uint32_t> index(16, 0);
  static const uint32_t none[2] = {};
  if(skyVis==nullptr || skyVis->isEmpty()) {
    skyVis       = nullptr;
    skyVisIndex  = Resources::ssbo(index.data(), index.size()*sizeof(index[0]));
    skyVisProbes = Resources::ssbo(none, sizeof(none));
    skyVisSees   = Resources::ssbo(none, sizeof(none));
    return;
    }
  auto bits = [](float f) {
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
    };
  const auto& v = *skyVis;
  index[0] = uint32_t(v.dims[0]);
  index[1] = uint32_t(v.dims[1]);
  index[2] = uint32_t(v.dims[2]);
  index[3] = uint32_t(v.sees.size());
  index[4] = bits(v.origin.x);
  index[5] = bits(v.origin.y);
  index[6] = bits(v.origin.z);
  index[7] = bits(v.cell);
  index[8] = bits(v.albedo);
  index[9] = uint32_t(v.coarse.size());
  index.insert(index.end(), v.index.begin(), v.index.end());
  skyVisIndex = Resources::ssbo(index.data(), index.size()*sizeof(index[0]));

  static_assert(sizeof(SkyVis::Probe)==8, "sky_vis.glsl reads a probe as two words");
  std::vector<SkyVis::Probe> probes;
  probes.reserve(v.coarse.size()+v.bricks.size());
  probes.insert(probes.end(), v.coarse.begin(), v.coarse.end());
  probes.insert(probes.end(), v.bricks.begin(), v.bricks.end());
  skyVisProbes = Resources::ssbo(probes.data(), probes.size()*sizeof(probes[0]));
  skyVisSees   = v.sees.empty() ? Resources::ssbo(none, sizeof(none)) : Resources::ssbo(v.sees.data(), v.sees.size()*sizeof(v.sees[0]));
  }

void SceneGlobals::setRoof(const RoofMap* map) {
  if(map==nullptr || map->isEmpty()) {
    roofMap                 = Tempest::Texture2d();
    uboGlobalCpu.roofMap    = {};
    uboGlobalCpu.roofHeight = {};
    levelMap                 = Tempest::Texture2d();
    uboGlobalCpu.levelOrigin = {};
    return;
    }
  Tempest::Pixmap pm(uint32_t(map->w), uint32_t(map->h), Tempest::TextureFormat::RG16);
  auto* px = reinterpret_cast<uint16_t*>(pm.data());
  for(size_t i=0; i<map->height.size(); ++i) {
    px[2*i+0] = map->height[i];
    px[2*i+1] = map->water [i];
    }
  roofMap                 = Resources::device().texture(pm, false);
  uboGlobalCpu.roofMap    = Tempest::Vec4(map->origin.x, map->origin.y, 1.f/map->cellSize, 1.f);
  uboGlobalCpu.roofHeight = Tempest::Vec4(map->minY, map->rangeY, 1.f/float(map->w), 1.f/float(map->h));

  Tempest::Pixmap lv(uint32_t(map->levelW), uint32_t(map->levelH), Tempest::TextureFormat::RGBA16);
  std::memcpy(lv.data(), map->level.data(), map->level.size()*sizeof(map->level[0]));
  levelMap                 = Resources::device().texture(lv, false);
  uboGlobalCpu.levelOrigin = Tempest::Vec4(map->origin.x, map->origin.y, 1.f/map->levelCell, 1.f);
  uboGlobalCpu.levelRange  = Tempest::Vec4(map->minY, map->rangeY, 1.f/float(map->levelW), 1.f/float(map->levelH));
  }

void SceneGlobals::setTime(uint64_t time) {
  tickCount                = time;
  uboGlobalCpu.waveAnim    = 2.f*float(M_PI)*float(tickCount%3000)/3000.f;
  uboGlobalCpu.tickCount32 = uint32_t(tickCount);

  // A zero direction stops the sway
  // w keeps the previous phase for motion vectors
  const float phase = (float(tickCount%windPeriod)/float(windPeriod)*2.f-1.f)*float(M_PI);
  const float prev  = uboGlobalCpu.wind.y!=0 ? uboGlobalCpu.wind.z : phase;
  uboGlobalCpu.wind = zWindEnabled ? Tempest::Vec4(0,1,phase,prev) : Tempest::Vec4();
  }

void SceneGlobals::commitUbo(uint8_t fId) {
  UboGlobal perView[V_Count];
  uboGlobalPf[fId][V_Main].update(&uboGlobalCpu);

  for(size_t i=V_Shadow0; i<V_Count; ++i) {
    auto& ubo = perView[i];
    ubo = uboGlobalCpu;
    if(isShadowView(VisCamera(i))) {
      // Camera visibility must not change the lighting or the shadows cast by foliage.
      ubo.cameraFadeNear2 = 0;
      ubo.cameraFadeFar2 = 0;
      ubo.cameraFadeTarget = Tempest::Vec4();
      }
    if(V_Shadow0<=i && i<=V_ShadowLast)
      ubo.viewProject = uboGlobalCpu.viewShadow[i-V_Shadow0];
    if(i==V_Vsm)
      ubo.viewProject = uboGlobalCpu.viewVirtualShadow;
    std::memcpy(ubo.frustrum, frustrum[i].f, sizeof(ubo.frustrum));
    }

  for(size_t i=0; i<V_Count; ++i) {
    uboGlobalPf[fId][i].update(&perView[i]);
    }
  }

void SceneGlobals::prepareGlobals(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  static_assert(sizeof(UboGlobal)%sizeof(uint32_t)==0);
  static_assert(offsetof(UboGlobal,cameraFadeTarget)%16==0);
  static_assert(offsetof(UboGlobal,lightDir)%16==0 && offsetof(UboGlobal,lightColor)%16==0);

  cmd.setDebugMarker("Update globals");
  cmd.setFramebuffer({});
  auto& pso = Shaders::inst().copyBuf;
  for(uint8_t lay=0; lay<V_Count; ++lay) {
    cmd.setBinding(0, uboGlobal[lay]);
    cmd.setBinding(1, uboGlobalPf[fId][lay]);
    cmd.setPipeline(pso);
    cmd.dispatchThreads(sizeof(UboGlobal)/sizeof(uint32_t));
    }
  }

void SceneGlobals::setResolution(uint32_t w, uint32_t h) {
  if(w==0)
    w = 1;
  if(h==0)
    h = 1;
  uboGlobalCpu.screenResInv = Tempest::Vec2(1.f/float(w), 1.f/float(h));
  uboGlobalCpu.screenRes    = Tempest::Point(int(w),int(h));
  if(hiZ!=nullptr && !hiZ->isEmpty()) {
    uint32_t hw = nextPot(w);
    uint32_t hh = nextPot(h);

    uboGlobalCpu.hiZTileSize = Tempest::Point(int(hw)/hiZ->w(),int(hh)/hiZ->h());
    }

  uboGlobalCpu.probeGridBias = 4 + std::max(std::log2(float(w*h)/float(1920*1080)), 0.f);
  }

void SceneGlobals::setHiZ(const Tempest::Texture2d& t) {
  hiZ = &t;
  }

void SceneGlobals::setShadowMap(const Tempest::Texture2d* tex[]) {
  for(size_t i=0; i<Resources::ShadowLayers; ++i)
    shadowMap[i] = tex[i];
  }

void SceneGlobals::setVirtualShadowMap(bool enabled,
                                       const Tempest::ZBuffer&       pageData,
                                       const Tempest::StorageImage&  pageTbl,
                                       const Tempest::StorageImage&  pageHiZ,
                                       const Tempest::StorageBuffer& pageList) {
  vsmEnabled = enabled;
  if(enabled) {
    vsmPageData   = &Tempest::textureCast<const Tempest::Texture2d&>(pageData);
    vsmPageTbl    = &pageTbl;
    vsmPageHiZ    = &pageHiZ;
    vsmPageList   = &pageList;
    } else {
    vsmPageData   = nullptr;
    vsmPageTbl    = nullptr;
    vsmPageHiZ    = nullptr;
    vsmPageList   = nullptr;
    }
  }

const Tempest::Matrix4x4& SceneGlobals::viewProject() const {
  return uboGlobalCpu.viewProject;
  }

const Tempest::Matrix4x4& SceneGlobals::viewProjectInv() const {
  return uboGlobalCpu.viewProjectInv;
  }

const Tempest::Matrix4x4& SceneGlobals::viewShadow(uint8_t view) const {
  return uboGlobalCpu.viewShadow[view];
  }

const Tempest::Vec3 SceneGlobals::clipInfo() const {
  return uboGlobalCpu.clipInfo;
  }

const Tempest::Matrix4x4 SceneGlobals::viewProjectLwc() const {
  auto m = proj;
  m.mul(viewLwc);
  return m;
  }

const Tempest::Matrix4x4 SceneGlobals::viewProjectLwcInv() const {
  auto m = proj;
  m.mul(viewLwc);
  m.inverse();
  return m;
  }
