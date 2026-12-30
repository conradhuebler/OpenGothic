#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/Vec>

#include <algorithm>
#include <cstring>

#include "graphics/dynamic/frustrum.h"
#include "rtscene.h"
#include "resources.h"
#include "graphics/fallmap.h"

class Sky;
class WorldView;
class CoastMap;
class RoofMap;
class SkyVis;

class SceneGlobals final {
  public:
    SceneGlobals();
    ~SceneGlobals();

    enum VisCamera : uint8_t {
      V_Shadow0    = 0,
      V_Shadow1    = 1,
      V_ShadowLast = 1,
      V_Main       = 2,
      V_HiZ        = 3,
      V_Vsm        = 4,
      V_Count
      };

    static bool isShadowView(VisCamera v);

    // Water level that turns caustics off, matched in shader/lighting/caustics.glsl
    static constexpr float NoWater = -1e9f;

    // proj is without jitter; with taaJitter set it gets this frame's sub-pixel offset
    Tempest::Vec2 jitter() const { return uboGlobalCpu.jitter; } // in NDC
    void setViewProject(const Tempest::Matrix4x4& view, const Tempest::Matrix4x4& proj,
                        float zNear, float zFar,
                        const Tempest::Matrix4x4 *sh);
    void setViewLwc(const Tempest::Matrix4x4& view, const Tempest::Matrix4x4& proj, const Tempest::Matrix4x4 *sh);
    void setViewVsm(const Tempest::Matrix4x4& view, const Tempest::Matrix4x4& viewLwc);
    void setSky(const Sky& s);
    void setWorld(const WorldView& wview);
    void setUnderWater(bool w);
    void setCoast(const CoastMap* map, const Tempest::Vec3& camera);
    void setCameraCalm(float calm) { uboGlobalCpu.coastCameraCalm = calm; }
    void setWaterFalls(const FallMap* map, const Tempest::Vec3& camera);
    void setRoof(const RoofMap* map);
    // [PATCHES] skyLight, see shader/lighting/sky_vis.glsl; nullptr for none
    void setSkyVis(std::shared_ptr<const SkyVis> vis);
    bool hasSkyVis() const { return skyVis!=nullptr; }
    auto levelTexture() const -> const Tempest::Texture2d& { return levelMap.isEmpty() ? Resources::fallbackBlack() : levelMap; }
    bool hasLevels() const { return !levelMap.isEmpty(); }
    // ground fog and low clouds (0..1 of the thickest), and how far the wind has carried them (cm)
    void setLowFog(float ground, float clouds, const Tempest::Vec2& drift) {
      uboGlobalCpu.lowFog = Tempest::Vec4(ground, clouds, drift.x, drift.y);
      }
    float groundFog() const { return uboGlobalCpu.lowFog.x; }
    float lowClouds() const { return uboGlobalCpu.lowFog.y; }
    auto roofTexture() const -> const Tempest::Texture2d& { return roofMap.isEmpty() ? Resources::fallbackBlack() : roofMap; }
    void setHail(float cover) { uboGlobalCpu.hail = cover; }
    void  setSteam(float s) { uboGlobalCpu.steam = s; }
    float steam() const     { return uboGlobalCpu.steam; }
    void setWetness(float wet, float puddles, float strength) {
      uboGlobalCpu.wetness     = wet;
      uboGlobalCpu.puddles     = puddles;
      uboGlobalCpu.wetStrength = strength;
      }
    // plants are pushed aside at these places, see GrassBend
    void setGrassBend(const Tempest::Vec4* p, size_t count) {
      std::memcpy(uboGlobalCpu.grassBendPrev, uboGlobalCpu.grassBend, sizeof(uboGlobalCpu.grassBend));
      uboGlobalCpu.grassBendCount[1] = uboGlobalCpu.grassBendCount[0];
      uboGlobalCpu.grassBendCount[0] = int32_t(count);
      std::copy(p, p+count, uboGlobalCpu.grassBend);
      }
    void setSeaState(float s) { uboGlobalCpu.seaState = s; }
    void setSeaRich(float r) { uboGlobalCpu.seaRich = r; }
    void setMinBrightness(float b) { uboGlobalCpu.minBrightness = b; }
    void setCaveDark(float d) { uboGlobalCpu.caveDark = d; }
    void setDarkRooms(float d) { uboGlobalCpu.darkRooms = d; }
    void setWindAll(bool all) { uboGlobalCpu.windAll = all ? 1.f : 0.f; }
    // exactShadow: their shadows come from the map of cloud_shadow.comp
    void setClouds3d(bool on, bool exactShadow) { uboGlobalCpu.cloudOpt.x = on ? (exactShadow ? 2.f : 1.f) : 0.f; }
    void setCloudStyle(bool fromPicture, float stormSeed) {
      uboGlobalCpu.cloudOpt.y = fromPicture ? 1.f : 0.f;
      uboGlobalCpu.cloudOpt.z = stormSeed;
      }
    // front: 1 while the cover grows, -1 while it goes; cell: see Weather::stormCell; fleece: see Weather::fleece
    void setCloudPassage(float front, const Tempest::Vec3& cell, float fleece) {
      uboGlobalCpu.cloudOpt.w = front;
      uboGlobalCpu.cloudStorm = Tempest::Vec4(cell.x, cell.y, cell.z, fleece);
      }
    void setShower(const Tempest::Vec4& cell, const Tempest::Vec3& fall) {
      uboGlobalCpu.shower     = cell;
      uboGlobalCpu.showerFall = Tempest::Vec4(fall.x, fall.y, fall.z, 0);
      }
    void setWindStorm(float strength, float gustPhase) {
      uboGlobalCpu.windStorm = strength;
      uboGlobalCpu.windGust  = gustPhase;
      }
    float seaState() const { return uboGlobalCpu.seaState; }
    float seaRich()  const { return uboGlobalCpu.seaRich; }
    float waterWaves() const { return uboGlobalCpu.waterWaves; }
    bool hasCoast() const { return uboGlobalCpu.coastSize.x>0; }
    void setOpenSea(const CoastMap* map);
    bool hasOpenSea() const { return uboGlobalCpu.openSea.x>0; }
    float openSeaLevel() const { return uboGlobalCpu.openSea.y; }
    void setWaterLevel(float y, float waves);
    void setCameraObstructionFade(float distance, const Tempest::Vec4& target);

    void setTime(uint64_t time);
    void commitUbo(uint8_t fId);
    void prepareGlobals(Tempest::Encoder<Tempest::CommandBuffer> &cmd, uint8_t frameId);

    void setResolution(uint32_t w, uint32_t h);
    void setHiZ(const Tempest::Texture2d& hiZ);
    void setShadowMap(const Tempest::Texture2d* tex[]);

    void setVirtualShadowMap(bool enabled,
                             const Tempest::ZBuffer&       vsmPageData,
                             const Tempest::StorageImage&  pageTbl,
                             const Tempest::StorageImage&  pageHiZ,
                             const Tempest::StorageBuffer& vsmPageList);

    const Tempest::Matrix4x4& viewProject() const;
    const Tempest::Matrix4x4& viewProjectInv() const;
    const Tempest::Matrix4x4& viewShadow(uint8_t view) const;
    const Tempest::Vec3       clipInfo() const;

    const Tempest::Matrix4x4  viewProjectLwc() const;
    const Tempest::Matrix4x4  viewProjectLwcInv() const;

    uint64_t                          tickCount = 0;
    const Tempest::Texture2d*         shadowMap[2] = {};

    Tempest::Matrix4x4                view, proj;
    Tempest::Matrix4x4                viewLwc;
    Tempest::Vec3                     originLwc;
    float                             znear = 0;
    float                             objectDistance = 0;

    const Tempest::Texture2d*         sceneColor   = &Resources::fallbackBlack();
    const Tempest::Texture2d*         sceneDepth   = &Resources::fallbackBlack();
    const Tempest::Texture2d*         skyIrradiance = &Resources::fallbackBlack();
    const Tempest::Texture2d*         zbuffer      = &Resources::fallbackBlack();

    const Tempest::Texture2d*         gbufDiffuse  = &Resources::fallbackBlack();
    const Tempest::Texture2d*         gbufNormals  = &Resources::fallbackBlack();

    const Tempest::Texture2d*         hiZ          = &Resources::fallbackTexture();

    const Tempest::StorageBuffer*     lights        = nullptr;
    Tempest::StorageBuffer            coastMap;
    Tempest::StorageBuffer            hullMap; // see HullMap
    Tempest::Texture2d                roofMap; // see RoofMap; empty for a level without one
    Tempest::Texture2d                levelMap; // RoofMap::level
    // SkyVis: head and brick of each cell; probes of the coarse grid and of the bricks; what the parts of the
    // cells of the bricks see
    Tempest::StorageBuffer            skyVisIndex, skyVisProbes, skyVisSees;
    std::shared_ptr<const SkyVis>     skyVis;

    const Tempest::Texture2d*         vsmPageData   = nullptr;
    const Tempest::StorageImage*      vsmPageTbl    = nullptr;
    const Tempest::StorageImage*      vsmPageHiZ    = nullptr;
    const Tempest::StorageBuffer*     vsmPageList   = nullptr;
    bool                              vsmEnabled    = false;
    Tempest::StorageImage             vsmDbg;

    struct UboGlobal final {
      Tempest::Matrix4x4              viewProject;
      Tempest::Matrix4x4              viewProjectInv;
      Tempest::Matrix4x4              viewShadow[Resources::ShadowLayers];
      Tempest::Matrix4x4              viewProjectLwcInv;
      Tempest::Matrix4x4              viewShadowLwc[Resources::ShadowLayers];
      Tempest::Matrix4x4              viewVirtualShadow;
      Tempest::Matrix4x4              viewVirtualShadowLwc;
      Tempest::Matrix4x4              viewProject2VirtualShadow;
      Tempest::Vec4                   vsmDdx, vsmDdy;
      Tempest::Matrix4x4              view, project, projectInv;
      Tempest::Vec3                   sunDir        = {0,0,1};
      float                           waveAnim      = 0;
      Tempest::Vec3                   lightAmb      = {1,1,1};
      float                           exposure      = 1;
      Tempest::Vec3                   lightCl       = {0,0,0};
      float                           GSunIntensity = 0;
      Tempest::Vec4                   frustrum[6];
      Tempest::Vec3                   clipInfo;
      uint32_t                        tickCount32 = 0;
      Tempest::Vec3                   camPos;
      float                           isNight = 0;
      Tempest::Vec2                   screenResInv;
      Tempest::Vec2                   closeupShadowSlice;

      Tempest::Vec3                   pfxLeft  = {};
      uint32_t                        underWater = 0;
      Tempest::Vec3                   pfxTop   = {};
      float                           luminanceMed = 0;
      Tempest::Vec3                   pfxDepth = {};
      float                           plPosY = {};
      Tempest::Point                  hiZTileSize = {};
      Tempest::Point                  screenRes = {};
      Tempest::Vec2                   cloudsDir[2] = {};

      float                           probeGridBias = 3;
      float                           cameraFadeNear2 = 0;
      float                           cameraFadeFar2 = 0;
      float                           waterLevel = NoWater; // around the camera, for caustics
      Tempest::Vec4                    cameraFadeTarget = {};
      Tempest::Vec4                    wind = {}; // direction, phase, previous phase
      float                           waterWaves = 0; // wave_max_amplitude of the water at waterLevel
      float                           mipBias  = 0; // texture LOD bias while an upscaler reconstructs a higher resolution
      float                           shadowDebug = 0;
      float                           waterRipples = 0; // strength of the wind ripples and the sun glitter on water
      Tempest::Matrix4x4              viewProjectPrev; // previous frame, without jitter
      Tempest::Vec2                   jitter;          // sub-pixel offset of this frame, in NDC
      float                           waterFoam = 0;   // strength of the foam on shores and wave crests
      float                           bumpMapping = 0; // depth of the relief taken from the brightness of textures
      Tempest::Vec4                   weather = {};    // rain, cloud cover, fog, lightning
      Tempest::Vec4                   swimmer = {};    // hero position, w: radius without foam
      Tempest::Vec4                   coastCamera = {}; // travel time, depth and direction of the shore at the camera
      Tempest::Vec2                   coastOrigin;
      Tempest::Point                  coastSize = {}; // cells of the coast map, 0 without a sea
      float                           coastScale = 0; // cells per cm
      float                           coastLevel = 0; // height of the sea
      float                           coastCameraOpen = 0;
      float                           coastCameraSea = 0;
      float                           seaState = 1; // height of the waves of the sea, 1 on a calm day up to 2
      float                           hazeStrength = 1; // of the haze over distance
      float                           windStorm = 0; // wind of the weather: 0 on a calm day, 1 in a gale
      float                           windGust  = 0; // phase of the gusts that travel with the wind
      Tempest::Vec4                   cloudDeck = {};  // drift in noise cells, thickness of the deck, storm towers
      float                           windAll = 0; // unmarked trees sway in a gale
      float                           wetness = 0;     // of the land under the open sky
      float                           puddles = 0;     // how full they are
      float                           wetStrength = 0; // of the wet look, 0 for none
      Tempest::Vec4                   cloudOpt  = {};  // x: clouds as volumes (2: with their exact shadows), y: deck shaped by a cloud picture, z: number of the storm cloud, w: front
      Tempest::Vec4                   cloudStorm = {}; // xy: the storm cloud, meters from the camera, z: how much of it is left to see, w: fleecy clouds
      Tempest::Vec4                   roofMap    = {}; // origin (xz), cells per cm, 1 if there is a map
      Tempest::Vec4                   roofHeight = {}; // height of code 0, span of the codes, 1/size in cells
      float                           minBrightness = 0; // light every surface gets, whatever the exposure
      float                           sunRays = 0;       // strength of the rays of light in the haze
      float                           normalMapStrength = 0; // of the normal maps of texture packs
      float                           ambientScale = 1; // of the light from all around, by night the choice of the player
      Tempest::Vec3                   lightDir   = {0,0,1}; // of the direct light: the sun or the moon
      float                           hail       = 0;       // graupel lying on the land, see Weather::hailCover
      Tempest::Vec3                   lightColor = {};      // moonlight; the sun is added by sky_exposure.comp
      float                           steam       = 0;       // of wet land in warm sunshine, see Weather::steam
      Tempest::Vec4                   grassBend[32]     = {}; // see GrassBend
      Tempest::Vec4                   grassBendPrev[32] = {};
      int32_t                         grassBendCount[4] = {};
      Tempest::Vec4                   levelOrigin = {}; // origin (xz), cells per cm, 1 if there is a map; see RoofMap
      Tempest::Vec4                   levelRange  = {}; // height of code 0, span of the codes, 1/size in cells
      Tempest::Vec4                   lowFog      = {}; // ground fog, low clouds, drift (cm)
      Tempest::Vec4                   moonMirror = {};      // direction to the moon, its light in a mirror
      Tempest::Vec4                   waterFalls[FallMap::MaxNear] = {}; // see FallMap
      Tempest::Vec4                   shower     = {}; // see Weather::showerCell
      Tempest::Vec4                   showerFall = {}; // see Weather::showerFall
      Tempest::Vec4                   openSea    = {}; // x: 1 to draw it, y: height of the sea, z: its wave amplitude, w: its lowest trough
      Tempest::Vec4                   seaSwell   = {-0.825336f, -0.564642f, 0.f, 0.f}; // xy: where the swell runs, z: arrival of a wave at the camera, w: turn of the ripples
      float                           caveDark   = 0;  // [PATCHES] darkCaves underground, 0..1
      float                           darkRooms  = 0;  // [PATCHES] darkCaves as set
      float                           smoothTextures = 0; // [PATCHES] smoothTextures: of magnified textures
      float                           dust = 0; // of the haze, by the ground of the level (BackdropMesh::dustOf)
      Tempest::Vec4                   openSeaSide = {}; // xy: toward the only open side, z: where it starts, see CoastMap::openSide
      float                           seaRich  = 0;     // share of the extra waves of a heavy sea, see Weather::seaRich
      float                           lampShadowRange = 0; // [PATCHES] lampShadowRange in cm, 0 for no limit
      float                           sunShadowRange  = 0; // [PATCHES] sunShadowRange in cm, 0 for no limit
      float                           coastCameraCalm = 1; // HullMap::calm at the camera
      };

    Tempest::UniformBuffer<UboGlobal> uboGlobalPf[Resources::MaxFramesInFlight][V_Count];
    Tempest::StorageBuffer            uboGlobal[V_Count];

    Frustrum                          frustrum[V_Count];

    bool                              zWindEnabled = false;
    bool                              taaJitter    = false;
    uint32_t                          taaPhases    = 8; // length of the jitter sequence
    void                              setMipBias(float bias) { uboGlobalCpu.mipBias = bias; }
    void                              setWaterRipples(float strength) { uboGlobalCpu.waterRipples = strength; }
    void                              setWaterFoam(float strength) { uboGlobalCpu.waterFoam = strength; }
    void                              setBumpMapping(float strength) { uboGlobalCpu.bumpMapping = strength; }
    void                              setNormalMapStrength(float s) { uboGlobalCpu.normalMapStrength = s; }
    void                              setDust(float d) { uboGlobalCpu.dust = d; }
    void                              setSmoothTextures(bool s) { uboGlobalCpu.smoothTextures = s ? 1.f : 0.f; }
    void                              setShadowRanges(float lamp, float sun) { uboGlobalCpu.lampShadowRange = lamp; uboGlobalCpu.sunShadowRange = sun; }
    void                              setAmbientScale(float s) { uboGlobalCpu.ambientScale = s; }
    void                              setWeather(const Tempest::Vec4& w, const Tempest::Vec4& deck) {
      uboGlobalCpu.weather   = w;
      uboGlobalCpu.cloudDeck = deck;
      }
    void                              setHazeStrength(float s) { uboGlobalCpu.hazeStrength = s; }
    void                              setSunRays(float s) { uboGlobalCpu.sunRays = s; }
    void                              setSwimmer(const Tempest::Vec4& v) { uboGlobalCpu.swimmer = v; }
    void                              setShadowDebug(bool on) { uboGlobalCpu.shadowDebug = on ? 1.f : 0.f; }
    bool                              shadowDebug() const { return uboGlobalCpu.shadowDebug>0; }
    uint64_t                          windPeriod = 6000;

    RtScene                           rtScene;

  private:
    Tempest::Matrix4x4                jittered(const Tempest::Matrix4x4& proj) const;

    UboGlobal                         uboGlobalCpu;
    Tempest::Matrix4x4                viewProjectPrev;
    bool                              hasPrev  = false;
    uint32_t                          taaFrame = 0;
  };

