#pragma once

#include <Tempest/RenderPipeline>
#include <Tempest/CommandBuffer>
#include <Tempest/Matrix4x4>
#include <Tempest/Widget>
#include <Tempest/Device>
#include <Tempest/UniformBuffer>
#include <Tempest/VectorImage>

#include <functional>
#include <optional>
#include <utility>

#include "worldview.h"
#include "grass.h"
#include "grassbend.h"
#include "footprints.h"
#include "heathaze.h"
#include "realfire.h"
#include "lanternglow.h"
#include "windowglass.h"
#include "shaders.h"
#include "fsr2.h"
#include "dlss.h"

class Camera;
class InventoryMenu;
class OverviewMenu;
class VideoWidget;

class Renderer final {
  public:
    enum HudStage : uint8_t {
      BeforeWater,
      AfterWater,
      AfterReflections,
      Count,
      };

    using HudCallback = std::function<void(Tempest::Encoder<Tempest::CommandBuffer>&)>;

    Renderer();
    ~Renderer();

    void onWorldChanged();

    void         setHudCallback(HudStage stage, HudCallback callback);
    // the level editor, view only: the far lands of the neighbours are not drawn
    void         setFarLandsHidden(bool hidden) { farLandsHidden = hidden; }
    ShadowMethod shadowMethod() const;
    GiMethod     giMethod() const;
    void         setShadowMethod(ShadowMethod method);
    void         setGiMethod(GiMethod method);
    void         setDialogFocus(const std::optional<std::pair<Tempest::Vec3,Tempest::Vec3>>& speakers);

    void draw(Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId,
              Tempest::VectorImage::Mesh& uiLayer, Tempest::VectorImage::Mesh& numOverlay,
              InventoryMenu &inventory, OverviewMenu& overview, VideoWidget& video, float hdrPeakNits = 0);
    void draw(Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId,
              WorldView& view, Camera& camera, gtime gameTime, uint64_t tickCount);

    void dbgDraw(Tempest::Painter& painter);
    void logSettings() const;
    void drawDbgCounters(Tempest::Encoder<Tempest::CommandBuffer>& cmd);

    Tempest::Attachment screenshoot(uint8_t frameId, Tempest::Size size);

    const Tempest::ZBuffer& depthBuffer() const { return zbuffer; }

  private:
    enum Quality : uint8_t {
      None,
      VolumetricLQ,
      VolumetricHQ,
      Epipolar,
      PathTrace,
      };
    Tempest::Size internalResolution(Tempest::Size src) const;
    float         internalResolutionScale() const;

    void updateCamera(const WorldView& wview, const Camera &camera);
    bool requiresRtScene() const;
    bool hasRealRooms() const;
    bool requiresLightsTree() const;

    Tempest::StorageImage&  usesImage2d(Tempest::StorageImage& ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h, bool mips = false);
    Tempest::StorageImage&  usesImage2d(Tempest::StorageImage& ret, Tempest::TextureFormat frm, Tempest::Size sz, bool mips = false);
    Tempest::StorageImage&  usesImage3d(Tempest::StorageImage& ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h, uint32_t d, bool mips = false);
    Tempest::ZBuffer&       usesZBuffer(Tempest::ZBuffer&      ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h);
    Tempest::Attachment&    usesAttachment(Tempest::Attachment&ret, Tempest::TextureFormat frm, Tempest::Size sz);
    Tempest::Attachment&    usesAttachment(Tempest::Attachment&ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h);
    Tempest::StorageBuffer& usesSsbo(Tempest::StorageBuffer& ret, size_t size);
    Tempest::StorageBuffer& usesSsboInit(Tempest::StorageBuffer& ret, size_t size);
    Tempest::StorageBuffer& usesScratch(Tempest::StorageBuffer& ret, size_t size);

    void prepareUniforms(WorldView& wview, const Camera& camera);
    void resetViewport(Tempest::Size size, Tempest::Size fullRes);
    void resetShadowmap();
    void resetSkyFog();

    void prepareSky       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareSSAO      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareFog       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void freeUnusedImages ();
    void prepareClouds3d  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareCloudNoise(Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void prepareCloudShadow(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareShadowMask(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareIrradiance(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareGi        (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareDdgi      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void prepareMicrorendering(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void prepareExposure  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void checkHoles       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, uint8_t fId);
    void prepareEpipolar  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);

    void prepareLightsBvh (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);

    void prepareSurfels   (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview);
    void surfelsApply     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, int32_t tileSize, bool postPass);
    void surfelsBinning   (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, int32_t tileSize, bool postPass);
    void surfelsTrace     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, Tempest::StorageBuffer& surfels, bool postPass);

    void drawHiZ          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view);
    void buildHiZ         (Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void drawVsm          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view);
    void sizeRtsmScratch  (uint8_t fId);
    void readRtsmScratch  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, uint32_t slot);
    void drawRtsm         (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view);
    void drawRtsmOmni     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view);
    void drawSwr          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view);
    void drawGBuffer      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, WorldView& view);
    void drawGWater       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view);
    void drawLandHaze     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view, const Camera& camera);
    void drawDistantLands (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view, const Camera& camera);
    void drawOpenSea      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view, const Camera& camera);
    void drawSeaHaze      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view, const Camera& camera);
    void drawShadowMap    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, WorldView& view);
    void drawShadowResolve(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view);
    void drawLights       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view);
    void prepareCharacterCapsules(uint8_t fId, const Camera& camera);
    void drawSky          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view);
    void bindSky          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view);
    bool isOpenSeaSeen    (const WorldView& view, const Camera& camera) const;
    void drawAmbient      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& view);
    void updateCaveDark   (WorldView& wview, const Tempest::Vec3& eye);
    void drawTonemapping  (Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawSMAA         (Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawReflections  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, bool underWater);
    bool isLandWet        () const;
    bool isHailLying      () const;
    void drawWetSurface   (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawWetReflection(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawUnderwater   (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, const Camera& camera);
    void drawFog          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    // [PATCHES] localFog: the zones for zone_fog_local.frag, ZoneFogMax as there
    static constexpr size_t ZoneFogMax = 16;
    struct ZoneFogUbo {
      Tempest::Vec4 base;   // color, density2
      Tempest::Vec4 params; // sky of the default zone, range of the colors, number of zones
      struct Zone {
        Tempest::Vec4 centerInner, halfWeight, color, sky;
        } zone[ZoneFogMax];
      };
    Tempest::UniformBuffer<ZoneFogUbo> zoneFogUbo[Resources::MaxFramesInFlight];

    void drawZoneFog(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, const Camera& camera, uint8_t fId);
    void drawLocalZoneFog(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, const Camera& camera, uint8_t fId);
    void drawLowFog (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, const Camera& camera);
    void drawSteam  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, const Camera& camera);
    void drawHeatHaze(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const WorldView& wview);
    void drawFire    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const WorldView& wview);
    void stepFire    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, size_t sim);
    void prepareFire (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);
    void drawTaa          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawFsr2         (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const WorldView& wview, const Camera& camera, Tempest::Size display);
    void drawDof          (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const Camera& camera);
    void drawBloom        (Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void drawSharpen      (Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void bindSceneColor   (Tempest::Encoder<Tempest::CommandBuffer>& cmd, size_t id, const Tempest::Sampler& sampler) const;
    auto sceneColorSize() const -> Tempest::Size;
    void drawSunMoon      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawBeacons      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawSunMoon      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, bool isSun);

    void drawSwRT         (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawPathtrace    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, uint8_t fId);

    void stashSceneAux    (Tempest::Encoder<Tempest::CommandBuffer>& cmd);

    void drawRayQueryDbg  (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawProbesDbg    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawMicrorenderingDbg(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawSurfelsDbg   (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawProbesHitDbg (Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void drawVsmDbg       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawSwrDbg       (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawRtsmDbg      (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawHashDbg      (Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);
    void drawLightTreeDbg (Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview);

    void setupSettings();
    uint32_t shadowMapSize() const;
    void toggleGi();
    void toggleVsm();
    void toggleRtsm();
    void toggleShadowDebug();
    void togglePathtrace();

    GrassBend                 grassBend;
    Grass                     grass;
    Footprints                footprints;
    HeatHaze                  heatHaze;
    RealFire                  realFire;
    LanternGlow       lanternGlow;
    WindowGlass               windowGlass;
    WindowGlass::FigureLayer  windowFigures;

    struct Settings {
      uint32_t       shadowResolution   = 2048;
      bool           shadowDebug        = false;
      bool           swrEnabled         = false;
      bool           swrtEnabled        = false;
      bool           pathTraceEnabled   = false;
      ShadowMethod   shadowMethod       = ShadowMethod::ShadowMap;

      bool           zEnvMappingEnabled = false;
      bool           zCloudShadowScale  = false;
      bool           ssaoHalfResolution = false;
      bool           fogHalfResolution  = false;
      float          cameraObstructionDistance = 0;
      bool           zFogRadial         = false;
      float          waterRipples       = 1;
      float          waterFoam          = 1;
      bool           waterCoast         = true;
      bool           openSea            = true;
      bool           distantLands       = true;
      int            distantDetail      = 1;
      bool           distantBarrier     = false;
      float          distantHaze        = 1.f;
      float          farView            = 1e9f; // cm, how far stand-ins are drawn
      float          bumpMapping        = 0;
      float          normalMapStrength  = 0;
      bool           smoothTextures     = true;  // [PATCHES] smoothTextures: magnified textures without blocks
      float          lampShadowRange    = 0;     // [PATCHES] lampShadowRange in cm: lamps farther off only give light
      float          sunShadowRange     = 0;     // [PATCHES] sunShadowRange in cm: farther off only the land casts sun shadows
      bool           lowFog             = false; // ground fog or low clouds are asked for
      bool           sunShafts          = false; // screen-space sun rays, untested on mobile GPUs
      float          heatHaze           = 1;     // [PATCHES] heatHaze: hot air over fires, 0 for none
      int            realFire           = 0;     // [PATCHES] realFire: 0 sprites, 1 volumes, 2 volumes with simulated flow
      bool             lanternGlow        = true;
      float          stainedGlass       = 1;     // [PATCHES] stainedGlass: glow and light of real glass, 0 for none
      bool           realWindows        = false; // [PATCHES] realWindows: painted windows behave as windows
      float          windowRange        = 120.f;  // [PATCHES] windowRange, in m
      bool           realRooms          = true;  // [PATCHES] realRooms: they show the room of the level behind, with ray query
      bool           innerWindows       = false; // [PATCHES] innerWindows: windows on the inside of such walls
      float          sunRays            = 0;     // [PATCHES] sunRays: strength of the rays of light in the haze, 0 for none
      bool           clouds3d           = false; // the clouds of the weather as volumes instead of a flat deck
      bool           cloudsCoarse       = false; // long steps through empty air
      bool           cloudsSkipHidden   = false; // what the land hides of them is marched every 16th frame only
      float          cloudSoft          = 0;     // [PATCHES] cloudSoft: 3D clouds softer and more subdued, 0..1
      bool           cloudShadowExact   = false; // shadows of the volumes, marched into a map (cloud_shadow.comp)
      bool           cloudsFromSky      = true;  // the flat deck shaped by a cloud picture of the game, else computed
      bool           taaEnabled         = false; // temporal anti-aliasing, experimental
      bool           fsrEnabled         = false; // FSR2 or DLSS: upscaling, or their native anti-aliasing at full resolution
      bool           dlss               = false;
      bool           softShadows        = false; // penumbra blur of the sun shadow maps, PC only
      bool           rtShadows          = false; // ray traced sun shadows, characters from their bone capsules

      float          bloom              = 0; // brightness of the glow
      bool           dof                = false; // in dialogs and cutscenes
      bool           dofGameplay        = false;
      float          dofStrength        = 0; // largest blur radius, share of the image height
      float          sharpen            = 0; // for SMAA and no anti-aliasing

      bool           zWindEnabled       = false;
      uint64_t       windPeriod         = 6000;

      GiMethod       giMethod           = GiMethod::None;
      bool           giToggled          = false;
      bool           aaEnabled          = false;
      uint32_t       aaPreset           = 0;

      float          zVidBrightness     = 0.5;
      float          zVidContrast       = 0.5;
      float          zVidGamma          = 0.5;

      float          sunSize            = 0;
      float          moonSize           = 0;

      float          vidResIndex        = 0;
      float          renderScale        = 1;

      float          vsmMipBias         = 0.25; //TODO: set to lower, eventually
      } settings;

    Frustrum                  frustrum[SceneGlobals::V_Count];
    Tempest::Matrix4x4        proj, viewProj, viewProjLwc;
    Tempest::Matrix4x4        shadowMatrix[Resources::ShadowLayers];
    Tempest::Matrix4x4        shadowMatrixVsm;
    Tempest::Vec3             clipInfo;

    Tempest::Attachment       sceneLinear;
    Tempest::Attachment       hdrComposite;
    float                     hdrPeakRatio = 0;
    Tempest::ZBuffer          zbuffer, shadowMap[Resources::ShadowLayers];
    Tempest::ZBuffer          zbufferUi;
    Tempest::ZBuffer          backdropZ; // [PATCHES] distantLands
    bool                      backdropDrawn = false; // this frame
    bool                      farLandsHidden = false;

    Tempest::Attachment       sceneOpaque;
    Tempest::Attachment       sceneDepth;

    Tempest::Attachment       gbufDiffuse;
    Tempest::Attachment       gbufNormal;
    Tempest::Attachment       gbufVelocity; // RG16, see encodeVelocity in common.glsl

    struct Shadow {
      Tempest::RenderPipeline* directLightPso = nullptr;
      Tempest::StorageImage    mask, maskTmp, penumbra;
      } shadow;

    struct Lights {
      Tempest::RenderPipeline* directLightPso = nullptr;
      } lights;

    struct {
      Tempest::StorageBuffer bvh, tree;
      Tempest::StorageBuffer bvhMorton, bvhAlux, bvhCtrl;
      } lightsTree;

    struct {
      bool                   alternate = false;
      uint8_t                next      = 0;
      bool                   drawn[Resources::ShadowLayers] = {};
      bool                   skip [Resources::ShadowLayers] = {};
      } shadowTurns;
    // The far cascade's level mesh and static objects, drawn again only when the cascade moves. Phones spend
    // most of the shadow time there; each frame copies it and draws only what moves.
    struct {
      bool                   enabled = false;
      bool                   valid   = false;
      Tempest::ZBuffer       depth;
      Tempest::Matrix4x4     matrix;
      uint32_t               revision = 0;
      } farStatic;
    uint32_t worldFrames = 0;

    struct Sky {
      Quality                quality       = Quality::None;
      bool                   fogHalfResolution = false;

      Tempest::TextureFormat lutRGBFormat  = Tempest::TextureFormat::R11G11B10UF;
      Tempest::TextureFormat lutRGBAFormat = Tempest::TextureFormat::RGBA16F;

      Tempest::Sampler       sampler = Tempest::Sampler::bilinear();

      bool                   lutIsInitialized = false;
      Tempest::Attachment    transLut, multiScatLut, viewLut, viewCldLut;
      Tempest::StorageImage  cloudsLut, fogLut3D, fogLut3DMs;
      Tempest::StorageImage  occlusionLut, irradianceLut, sunShafts;
      Tempest::Attachment    lowFog; // ground fog and low clouds at half resolution
      bool                   sunShaftsActive = false;
      // rays of light in the near air, at half resolution: marched, and a second image for the blur
      Tempest::StorageImage  sunRays, sunRaysTmp;
      bool                   sunRaysActive = false;
      // the clouds of the weather as volumes: their noise, made once, and their picture at a third of the screen
      Tempest::StorageImage  cloudNoise;
      Tempest::Attachment    clouds3d;
      // gathered over the frames, at two thirds of the screen; the one written last is the picture of the clouds
      Tempest::Attachment    cloudsHistory[2];
      Tempest::StorageImage  cloudsSkyTiles; // where the sky shows, see clouds_mask.comp
      uint8_t                cloudsCurrent   = 0;
      bool                   cloudsValid     = false;
      uint32_t               cloudsFrame     = 0;
      float                  cloudsDrift     = 0;
      bool                   cloudNoiseReady = false;
      bool                   clouds3dActive  = false;
      // what of the sun gets through the volumes, for the land around the camera; a part of it is marched per frame
      Tempest::StorageImage  cloudShadow;
      bool                   cloudShadowActive = false;
      bool                   cloudShadowValid  = false;
      uint8_t                cloudShadowSlice  = 0;
      // of the last frame: a jump in one of them and the whole map is marched anew
      Tempest::Vec3          cloudShadowCam, cloudShadowSun;
      float                  cloudShadowCover  = 0, cloudShadowDark = 0;
      } sky;

    struct SSAO {
      Tempest::TextureFormat    aoFormat = Tempest::TextureFormat::R8;
      Tempest::StorageImage     ssaoBuf;
      Tempest::StorageImage     ssaoBlur;
      } ssao;

    struct Underwater {
      Tempest::Attachment       blurred;
      } underwater;

    struct Heat {
      Tempest::Attachment       scene; // the picture without hot air
      Tempest::StorageBuffer    sources[Resources::MaxFramesInFlight];
      } heat;

    struct Fire {
      Tempest::StorageBuffer     instances[Resources::MaxFramesInFlight];
      Tempest::StorageBuffer     seen[Resources::MaxFramesInFlight]; // RealFire::seen, for the panes of windows
      Tempest::StorageImage      noise;
      bool                       noiseReady = false;
      struct Grid {
        Tempest::StorageImage    velocity[2], heat[2], pressure[2], aux;
        uint8_t                  now = 0; // which of the pairs holds the flow
        } grid[RealFire::MaxSims];
      } fire;

    struct Smaa {
      Tempest::Attachment       color, edges, weights;
      Tempest::Texture2d        area, search;
      } smaa;

    struct Taa {
      Tempest::StorageImage     history[2];
      Tempest::StorageImage     output; // sharpened for display
      uint8_t                   current = 0;
      bool                      valid   = false;
      } taa;

    // characters as capsules for shadow rays, see shader/lighting/character_capsules.glsl
    struct {
      Tempest::StorageBuffer       buf[Resources::MaxFramesInFlight];
      const Tempest::StorageBuffer* current = nullptr;
      std::vector<Tempest::Vec4>   bones;
      std::vector<uint8_t>         data;
      } capsules;

    struct {
      Tempest::StorageBuffer       buf[Resources::MaxFramesInFlight];
      bool                         pending[Resources::MaxFramesInFlight] = {};
      uint64_t                     frame   = 0;
      uint64_t                     lastLog = 0;
      } holes;

    struct {
      Fsr2                         fsr2;
      Dlss                         dlss;
      Tempest::StorageImage        sharpened; // DLSS has no sharpening of its own
      const Tempest::StorageImage* output       = nullptr;
      uint32_t                     jitterPhases = 8;
      uint64_t                     lastTick     = 0;
      } upscale;

    struct {
      Tempest::StorageImage        down[8], up[7];
      Tempest::StorageImage        color;
      } bloom;

    struct {
      Tempest::StorageBuffer       focus;
      Tempest::StorageImage        halfRes, tiles, back, front;
      Tempest::StorageImage        color;
      std::optional<std::pair<Tempest::Vec3,Tempest::Vec3>> speakers;
      bool                         active   = false;
      uint64_t                     lastTick = 0;
      } dof;

    const Tempest::StorageImage* postColor = nullptr; // the scene after the post effects so far
    Tempest::Attachment          unsharpened;

    struct {
      Tempest::StorageImage     hiZ;
      Tempest::StorageBuffer    counter;
      } hiz;

    struct {
      const uint32_t            atlasDim  = 256; // sqrt(maxProbes)
      const uint32_t            maxProbes = atlasDim*atlasDim; // 65536

      Tempest::StorageBuffer    voteTable, hashTable, freeList;
      Tempest::StorageBuffer    probes;
      Tempest::StorageImage     probesGBuffDiff;
      Tempest::StorageImage     probesGBuffNorm;
      Tempest::StorageImage     probesGBuffRayT;
      Tempest::StorageImage     probesLighting;
      Tempest::StorageImage     probesLightingPrev;
      } gi;

    struct Microrendering {
      const uint32_t            atlasDim  = 256; // sqrt(maxProbes)
      const uint32_t            maxProbes = atlasDim*atlasDim; // 65536
      Tempest::StorageBuffer    voteTable, hashTable, freeList;
      Tempest::StorageBuffer    allocQueue, reuseBit;
      Tempest::StorageBuffer    probes;
      Tempest::StorageBuffer    renderQueue;
      Tempest::StorageBuffer    lightingQueue;

      Tempest::StorageImage     vbuffer, gbufDiff, gbufNorm;
      } microrendering;

    struct {
      struct Push {
        int32_t  origin[3][4] = {}; // per cascade
        uint32_t frame        = 0;
        uint32_t reset        = 0;
        } push;
      Tempest::Vec3             camPos;
      Tempest::Vec3             sunDir;
      uint32_t                  resetFrames = 0;
      Tempest::StorageImage     rays, irradiance, distance, half, fog;
      Tempest::StorageBuffer    probes, lightList, schedule;
      } ddgi;

    struct {
      const Tempest::IVec2      gbufTile   = {8};
      const uint32_t            gbufTilesX = 256;
      const uint32_t            gbufTilesY = 256;
      const uint32_t            maxSurfels = gbufTilesX*gbufTilesY;
      Tempest::StorageBuffer    surfels;

      Tempest::StorageImage     irrImage;
      Tempest::StorageImage     surfCnts, surfBins;
      Tempest::StorageBuffer    surfBinsCtrl, surfList;

      Tempest::StorageBuffer    gbuffFree;
      Tempest::StorageImage     gbuffDiff, gbuffNorm, gbuffHitT;
      } surf;

    struct {
      Tempest::Attachment       frame;
      uint32_t                  numFrames = 0;
      Tempest::Matrix4x4        mvpLast;
      } pt;

    struct {
      Tempest::StorageBuffer    epipoles;
      Tempest::StorageImage     epTrace;
      } epipolar;

    const int32_t VSM_PAGE_SIZE = 128;
    struct {
      Tempest::StorageImage     pageTbl;
      Tempest::StorageImage     pageHiZ;
      Tempest::ZBuffer          pageData;
      Tempest::StorageBuffer    pageList;
      Tempest::StorageBuffer    pageListTmp;
      Tempest::StorageBuffer    pageTblOmni;
      Tempest::StorageBuffer    visibleLights;

      Tempest::StorageImage     fogDbg;
      Tempest::StorageImage     vsmDbg;
      } vsm;

    struct {
      Tempest::StorageImage     outputImage;
      Tempest::StorageImage     outputImageClr;
      bool                      omniLit = false;
      Tempest::StorageImage     omniRaw, omniBlur; // point lights before their shadows get soft edges
      Tempest::StorageImage     omniEdges;         // tiles of 16 pixels in which such a shadow has an edge

      Tempest::StorageImage     pages;
      Tempest::StorageBuffer    visList;
      Tempest::StorageBuffer    posList;
      // posList grows to what the frames ask for: a large world needs several times what a small one does
      size_t                    scratchSize = 64*1024*1024;
      Tempest::StorageBuffer    usage[Resources::MaxFramesInFlight]; // words of posList asked for: sun, point lights
      bool                      usagePending[Resources::MaxFramesInFlight] = {};

      Tempest::StorageImage     meshTiles;
      Tempest::StorageImage     primTiles;

      Tempest::StorageBuffer    visibleLights;
      Tempest::StorageBuffer    drawTasks;
      Tempest::StorageImage     lightTiles;
      Tempest::StorageImage     lightBins, primTilesOmni;

      Tempest::StorageImage     dbg64, dbg32, dbg16, dbg8;
      } rtsm;

    struct {
      Tempest::StorageImage     outputImage;
      } swr;

    struct {
      Tempest::StorageImage     outputImage;
      } swrt;

    HudCallback               hudCallbacks[HudStage::Count];

    Tempest::TextureFormat    shadowFormat  = Tempest::TextureFormat::Depth16;
    Tempest::TextureFormat    zBufferFormat = Tempest::TextureFormat::Depth16;

    Shaders&                  shaders = Shaders::inst(false);

    struct {
      float    now    = 0; // how far the eye is underground, fading towards the target
      float    target = 0;
      float    dark   = 0; // [PATCHES] darkCaves times that
      uint64_t looked = 0;
      uint64_t time   = 0;
      } cave;
  };
