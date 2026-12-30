#pragma once

#include <Tempest/Device>
#include <Tempest/Shader>

#include <zenkit/world/VobTree.hh>

#include "graphics/backdrop.h"
#include "graphics/coastmap.h"
#include "graphics/hullmap.h"
#include "graphics/mesh/landscape.h"
#include "graphics/meshobjects.h"
#include "graphics/mesh/protomesh.h"
#include "graphics/pfx/pfxobjects.h"
#include "graphics/sky/sky.h"
#include "lightsource.h"
#include "lightgroup.h"
#include "sceneglobals.h"
#include "visualobjects.h"

class World;
class Camera;
class ParticleFx;
class PfxEmitter;
class PackedMesh;
class gtime;

class WorldView {
  public:
    WorldView(const PackedMesh& wmesh, std::string_view skyPreset, std::shared_ptr<const CoastMap> coast = nullptr,
              const RoofMap* roof = nullptr, std::shared_ptr<const FallMap> falls = nullptr,
              std::shared_ptr<const HullMap> hull = nullptr);
    ~WorldView();

    const LightSource&        mainLight() const;
    const Tempest::Vec3&      ambientLight() const;
    std::pair<Tempest::Vec3, Tempest::Vec3> bbox() const;

    bool isInPfxRange(const Tempest::Vec3& pos) const;

    void preFrameUpdate(const Camera& camera, uint64_t tickCount, uint8_t fId);
    void postFrameupdate();

    void prepareGlobals(Tempest::Encoder<Tempest::CommandBuffer> &cmd, uint8_t fId);

    void setGbuffer(const Tempest::Texture2d& diffuse,
                    const Tempest::Texture2d& norm);
    void setShadowMaps (const Tempest::Texture2d* shadow[]);
    void setVirtualShadowMap(bool enabled,
                             const Tempest::ZBuffer& pageData,
                             const Tempest::StorageImage& pageTbl,
                             const Tempest::StorageImage& pageHiZ,
                             const Tempest::StorageBuffer& pageList);
    void setHiZ(const Tempest::Texture2d& hiZ);
    void setSceneImages(const Tempest::Texture2d& clr, const Tempest::Texture2d& depthAux, const Tempest::ZBuffer& depthNative);
    void setWindEnabled(bool enabled, uint64_t period);
    void setTemporalJitter(bool enabled, uint32_t phases);
    void setMipBias(float bias) { sGlobal.setMipBias(bias); }
    void setWaterRipples(float strength) { sGlobal.setWaterRipples(strength); }
    void setWaterFoam(float strength) { sGlobal.setWaterFoam(strength); }
    void setBumpMapping(float strength) { sGlobal.setBumpMapping(strength); }
    void setNormalMapStrength(float strength) { sGlobal.setNormalMapStrength(strength); }
    void setSmoothTextures(bool smooth) { sGlobal.setSmoothTextures(smooth); }
    void setShadowRanges(float lamp, float sun) { sGlobal.setShadowRanges(lamp, sun); }
    void setWeather(const Tempest::Vec4& w, const Tempest::Vec4& deck);
    void setHazeStrength(float strength) { sGlobal.setHazeStrength(strength); }
    void setSunRays(float strength) { sGlobal.setSunRays(strength); }
    void setShadowDebug(bool on) { sGlobal.setShadowDebug(on); }
    void logShadowCascades(const Camera& camera, const Tempest::Vec3& ldir,
                           const Tempest::Matrix4x4* shadow, const Tempest::Matrix4x4* shadowLwc);
    void setCameraObstructionFade(float distance, const Tempest::Vec4& target) { sGlobal.setCameraObstructionFade(distance, target); }
    void setWaterLevel(float y, float waves) { sGlobal.setWaterLevel(y, waves); }
    void setSwimmer(const Tempest::Vec4& v) { sGlobal.setSwimmer(v); }
    void setWaterCoast(bool enabled, const Tempest::Vec3& camera) {
      sGlobal.setCoast(enabled ? coast.get() : nullptr, camera);
      sGlobal.setCameraCalm(hull!=nullptr ? hull->calm(camera.x, camera.z) : 1.f);
      }
    void setSeaState(float s) { sGlobal.setSeaState(s); }
    void setSeaRich(float r)  { sGlobal.setSeaRich(r); }
    const HullMap* hulls() const { return hull.get(); }
    auto sharedHulls() const { return hull; }
    // the hulls as they are now (HullTracker)
    void setHulls(std::shared_ptr<const HullMap> hull);
    bool hasSea() const;
    float seaState() const { return sGlobal.seaState(); }
    void setOpenSea(bool enabled) { sGlobal.setOpenSea(enabled ? coast.get() : nullptr); }
    void setWetness(float wet, float puddles, float strength) { sGlobal.setWetness(wet, puddles, strength); }
    void setHail(float cover) { sGlobal.setHail(cover); }
    void setSteam(float s) { sGlobal.setSteam(s); }
    void setMinBrightness(float b) { sGlobal.setMinBrightness(b); }
    void setCaveDark(float d) { sGlobal.setCaveDark(d); }
    void setSkyVis(std::shared_ptr<const SkyVis> vis) { sGlobal.setSkyVis(std::move(vis)); }
    void setDarkRooms(float d) { sGlobal.setDarkRooms(d); }
    void setDust(float d) { sGlobal.setDust(d); }
    void setAmbientScale(float s) { sGlobal.setAmbientScale(s); }
    void setClouds3d(bool on, bool exactShadow) { sGlobal.setClouds3d(on, exactShadow); }
    void setCloudStyle(bool fromPicture, float stormSeed) { sGlobal.setCloudStyle(fromPicture, stormSeed); }
    void setCloudPassage(float front, const Tempest::Vec3& cell, float fleece) { sGlobal.setCloudPassage(front, cell, fleece); }
    void setWindStorm(float strength, float gustPhase) { sGlobal.setWindStorm(strength, gustPhase); }
    void setShower(const Tempest::Vec4& cell, const Tempest::Vec3& fall) { sGlobal.setShower(cell, fall); }
    void setWindAll(bool all) { sGlobal.setWindAll(all); }
    void setGrassBend(const Tempest::Vec4* p, size_t count) { sGlobal.setGrassBend(p,count); }
    void setLowFog(float ground, float clouds, const Tempest::Vec2& drift) { sGlobal.setLowFog(ground,clouds,drift); }
    // [PATCHES] distantLands, null without neighbouring lands
    // the editor: the level's land anew, as after pieces of it were removed
    void      setLandscape(const PackedMesh& wmesh);
    void      setBackdrop(std::unique_ptr<Backdrop> b) { distant = std::move(b); }
    Backdrop* backdrop() const { return distant.get(); }

    // The waves the scene shows at a point of the sea, nothing without a sea there
    void setWaterFalls(const Tempest::Vec3& camera) { sGlobal.setWaterFalls(falls.get(), camera); }
    CoastMap::Wave waterWave(const Tempest::Vec3& pos) const;
    float          waterSurfaceOffset(const Tempest::Vec3& pos) const;
    void setSkyIrradiance(const Tempest::Texture2d& t) { sGlobal.skyIrradiance = &t; }

    void dbgLights      (DbgPainter& p) const;

    bool updateLights(const gtime gameTime);
    bool updateRtScene();
    void findFigures(std::vector<uint32_t>& out, const Tempest::Vec3& near, float range,
                     const std::function<bool(const Tempest::Vec3&, float)>& wanted) const {
      visuals.findFigures(out, near, range, wanted);
      }
    void drawFigures(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const std::vector<uint32_t>& figures) {
      visuals.drawFigures(cmd, figures);
      }
    void findLanterns(std::vector<VisualObjects::Lantern>& out) const { visuals.findLanterns(out); }
    void drawLantern (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint32_t id, uint32_t params) {
      visuals.drawLantern(cmd, id, params);
      }
    bool replaceTexture(const Tempest::Texture2d& source, const Tempest::Texture2d& replacement);

    void updateFrustrum (const Frustrum fr[]);
    void visibilityPass (Tempest::Encoder<Tempest::CommandBuffer>& cmd, int pass);
    void visibilityVsm  (Tempest::Encoder<Tempest::CommandBuffer>& cmd);

    void drawHiZ        (Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    uint32_t staticRevision() const { return visuals.staticRevision(); }
    // world streaming: objects of the level come and go while the game runs (RtScene::setStreamed)
    void     setStreamed(bool s) { sGlobal.rtScene.setStreamed(s); }
    // a jump to another place: what is near has changed, ray tracing must not wait
    void     rtSceneNow() { sGlobal.rtScene.notifyNow(); }
    void prepareShadow  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t layer,
                         uint8_t types = DrawCommands::AllTypes);
    void drawShadow     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t frameId, uint8_t layer,
                         uint8_t types = DrawCommands::AllTypes);
    void drawVsm        (Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void drawGBuffer    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t frameId);
    void drawWater      (Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t frameId);

    MeshObjects::Mesh   addView      (std::string_view visual, int32_t headTex, int32_t teethTex, int32_t bodyColor);
    MeshObjects::Mesh   addView      (const ProtoMesh* visual);
    MeshObjects::Mesh   addItmView   (std::string_view visual, int32_t material);
    MeshObjects::Mesh   addAtachView (const ProtoMesh::Attach& visual, const int32_t version);
    MeshObjects::Mesh   addStaticView(const ProtoMesh* visual, bool staticDraw = false);
    MeshObjects::Mesh   addStaticView(std::string_view visual);
    MeshObjects::Mesh   addDecalView (const zenkit::VisualDecal& vob);
    PfxEmitter          addPfxView   (const ParticleFx* effect);
    PfxEmitter          addPfxView   (const zenkit::VirtualObject& vob);
    LightGroup::Light   addLight     (const zenkit::VLight& vob, const uint64_t timeOffset);
    LightGroup::Light   addLight     (std::string_view preset, const uint64_t timeOffset);

    void                dbgClusters(Tempest::Painter& p, Tempest::Vec2 wsz);

    const SceneGlobals& sceneGlobals() const { return sGlobal; }
    const Sky&          sky() const { return gSky; }
    const Landscape&    landscape() const { return land; }
    const LightGroup&   lights() const { return gLights; }
    const PfxObjects&   particles() const { return pfxGroup; }
    PfxObjects&         particles()       { return pfxGroup; }
    const DrawClusters& clusters() const;
    const DrawCommands& drawCommands() const;
    const DrawBuckets&  drawBuckets() const;
    auto                instanceSsbo() const -> const Tempest::StorageBuffer&;

  private:
    std::pair<Tempest::Vec3, Tempest::Vec3> aabb;
    SceneGlobals  sGlobal;
    Sky           gSky;
    LightGroup    gLights;
    VisualObjects visuals;

    MeshObjects   objGroup;
    PfxObjects    pfxGroup;
    Landscape     land;
    std::shared_ptr<const CoastMap> coast;
    std::shared_ptr<const HullMap>  hull;
    std::shared_ptr<const FallMap>  falls;
    std::unique_ptr<Backdrop>       distant;

    bool needToUpdateCmd(uint8_t frameId) const;
    void invalidateCmd();

  friend class LightGroup::Light;
  friend class PfxEmitter;
  friend class TrlObjects;
  };
