#include "renderer.h"
#include "graphics/skyvis.h"

#include <Tempest/Application>
#include <Tempest/Color>
#include <Tempest/Fence>
#include <Tempest/Log>
#include <Tempest/StorageImage>
#include <cassert>
#include <cstring>
#include <limits>

#include "ui/inventorymenu.h"
#include "ui/overviewmenu.h"
#include "ui/videowidget.h"
#include "camera.h"
#include "commandline.h"
#include "gothic.h"
#include "game/gamesession.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "physics/dynamicworld.h"
#include "utils/string_frm.h"

#include <AreaTex.h>
#include <SearchTex.h>

using namespace Tempest;

static const bool skyPathTrace = false;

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

static float smoothstep(float edge0, float edge1, float x) {
  float t = std::min(std::max((x - edge0) / (edge1 - edge0), 0.f), 1.f);
  return t * t * (3.f - 2.f * t);
  };

static float linearstep(float edge0, float edge1, float x) {
  float t = std::min(std::max((x - edge0) / (edge1 - edge0), 0.f), 1.f);
  return t;
  };

static Size tileCount(Size sz, int s) {
  sz.w = (sz.w+s-1)/s;
  sz.h = (sz.h+s-1)/s;
  return sz;
  }

Renderer::Renderer() {
  auto& device = Resources::device();
  // Slot-mode Adreno spends far more time drawing the two shadow cascades, most of it in the far one,
  // so it alternates them (near every 2nd frame, far every 4th). Bindless Adreno 740+ uses mega-buffers
  // and matches Xclipse on depth passes, so it updates shadows every frame.
  shadowTurns.alternate = !Shaders::options().doBindless &&
                          std::string_view(device.properties().name).find("Adreno")!=std::string_view::npos;
#if defined(__ANDROID__)
  farStatic.enabled = true;
#endif

  static const TextureFormat sfrm[] = {
    TextureFormat::Depth16,
    TextureFormat::Depth24x8,
    TextureFormat::Depth32F,
    };

  for(auto& i:sfrm) {
    if(device.properties().hasDepthFormat(i) && device.properties().hasSamplerFormat(i)) {
      shadowFormat = i;
      break;
      }
    }

  static const TextureFormat zfrm[] = {
    TextureFormat::Depth32F,
    TextureFormat::Depth24x8,
    TextureFormat::Depth16,
    };
  for(auto& i:zfrm) {
    if(device.properties().hasDepthFormat(i) && device.properties().hasSamplerFormat(i)){
      zBufferFormat = i;
      break;
      }
    }

  // crappy rasbery-pi like hardware
  if(!device.properties().hasStorageFormat(sky.lutRGBAFormat))
    sky.lutRGBAFormat = Tempest::TextureFormat::RGBA8;
  if(!device.properties().hasStorageFormat(sky.lutRGBFormat))
    sky.lutRGBFormat = Tempest::TextureFormat::RGBA8;

  Log::i("GPU = ",device.properties().name);
  Log::i("Depth format = ", Tempest::formatName(zBufferFormat), " Shadow format = ", Tempest::formatName(shadowFormat));

  Gothic::inst().onSettingsChanged.bind(this,&Renderer::setupSettings);
  Gothic::inst().toggleGi  .bind(this, &Renderer::toggleGi);
  Gothic::inst().toggleVsm .bind(this, &Renderer::toggleVsm);
  Gothic::inst().toggleRtsm.bind(this, &Renderer::toggleRtsm);
  Gothic::inst().toggleShadowDebug.bind(this, &Renderer::toggleShadowDebug);

  Gothic::inst().togglePathtrace.bind(this, &Renderer::togglePathtrace);

  settings.giMethod     = Shaders::options().doGi;
  settings.shadowMethod = Shaders::options().doShadows;
  settings.swrEnabled   = Shaders::options().swRenderingPreset > 0;
  settings.swrtEnabled  = Shaders::options().doSoftwareRT;

  sky.sampler = Tempest::Sampler::bilinear();
  sky.sampler.vClamp = ClampMode::ClampToEdge;

  sky.cloudsLut     = device.image2d   (sky.lutRGBAFormat,  2,  1);
  sky.transLut      = device.attachment(sky.lutRGBFormat, 256, 64);
  sky.multiScatLut  = device.attachment(sky.lutRGBFormat,  32, 32);
#if defined(__ANDROID__)
  // Xclipse filters RGBA32F as nearest, which draws the sky in bands; half floats are precise enough for it
  const auto viewLutFormat = Tempest::TextureFormat::RGBA16F;
#else
  const auto viewLutFormat = Tempest::TextureFormat::RGBA32F;
#endif
  sky.viewLut       = device.attachment(viewLutFormat, 128, 64);
  sky.viewCldLut    = device.attachment(viewLutFormat, 512, 256);
  sky.irradianceLut = device.image2d(TextureFormat::RGBA32F, 3,2);

  setupSettings();
  }

Renderer::~Renderer() {
  Gothic::inst().onSettingsChanged.ubind(this,&Renderer::setupSettings);
  }

void Renderer::setupSettings() {
  const int shadowResolution = Gothic::settingsGetI("ENGINE", "shadowMapResolution");
  switch(shadowResolution) {
    case 0:
    case 256:
    case 512:
    case 1024:
    case 1536:
    case 2048:
      settings.shadowResolution = uint32_t(shadowResolution);
      break;
    default:
      // Missing, malformed and unsupported values retain the original shadow quality.
      settings.shadowResolution = 2048;
      break;
    }
  // A key that is not there reads as 0, which is "no shadow map": a card without traced shadows had no sun shadows
  if(settings.shadowMethod==ShadowMethod::ShadowMap && Gothic::settingsGetS("ENGINE","shadowMapResolution").empty())
    settings.shadowResolution = 2048;
  settings.zEnvMappingEnabled = Gothic::settingsGetI("ENGINE","zEnvMappingEnabled")!=0;
  settings.zCloudShadowScale  = Gothic::settingsGetI("ENGINE","zCloudShadowScale") !=0;
  settings.ssaoHalfResolution = Gothic::settingsGetI("ENGINE","ssaoHalfResolution")!=0;
#if defined(__ANDROID__)
  // full-resolution fog costs a lot on phones and looks the same
  settings.fogHalfResolution  = true;
#else
  settings.fogHalfResolution  = Gothic::settingsGetI("ENGINE","fogHalfResolution")==1;
#endif
  const float fadeDistance = Gothic::settingsGetF("ENGINE","cameraObstructionFadeDistance");
  settings.cameraObstructionDistance = Gothic::settingsGetI("ENGINE","cameraObstructionFade")!=0 && std::isfinite(fadeDistance)
                                      ? std::clamp(fadeDistance,50.f,500.f) : 0.f;
  settings.zFogRadial         = Gothic::settingsGetI("RENDERER_D3D","zFogRadial")!=0;
  settings.clouds3d           = Gothic::settingsGetI("PATCHES","clouds3d")!=0;
  settings.cloudShadowExact   = Gothic::settingsGetI("PATCHES","cloudShadowExact")!=0;
  // off by default: the sky differs slightly, and what the view uncovers settles over some frames
  settings.cloudsSkipHidden   = Gothic::settingsGetI("PATCHES","cloudsSkipHidden")!=0;
  // off by default: wisps thinner than two steps come out a little weaker
  settings.cloudsCoarse       = Gothic::settingsGetI("PATCHES","cloudsCoarse")!=0;
  settings.cloudsFromSky      = Gothic::settingsGetI("PATCHES","cloudsFromSky")!=0;
  settings.cloudSoft          = float(std::clamp(Gothic::settingsGetI("PATCHES","cloudSoft"),0,100))*0.01f;
  const float ripples = Gothic::settingsGetF("ENGINE","waterRipples");
  settings.waterRipples       = std::isfinite(ripples) ? std::clamp(ripples, 0.f, 3.f) : 1.f;
  const float foam = Gothic::settingsGetF("ENGINE","waterFoam");
  settings.waterFoam          = std::isfinite(foam) ? std::clamp(foam, 0.f, 3.f) : 1.f;
  settings.waterCoast         = Gothic::settingsGetI("ENGINE","waterCoast")!=0;
  settings.openSea            = Gothic::settingsGetI("PATCHES","openSea")!=0;
  // [PATCHES] farView: how far stand-ins, the level's own and its neighbours, are drawn beyond the draw distance: off, 1, 2, 4, 8 km, all
  static const float farViews[] = {0.f, 100000.f, 200000.f, 400000.f, 800000.f, 1e9f};
  settings.farView            = farViews[std::clamp(Gothic::settingsGetI("PATCHES","farView"),0,5)];
  settings.distantLands       = Gothic::settingsGetI("PATCHES","distantLands")!=0; // the other worlds
  settings.distantDetail      = std::clamp(Gothic::settingsGetI("PATCHES","distantLandsDetail"),0,1);
  settings.distantBarrier     = Gothic::settingsGetI("PATCHES","distantLandsBarrier")!=0;
  settings.distantHaze        = float(std::clamp(Gothic::settingsGetI("PATCHES","distantLandsHaze"),0,200))*0.01f;
  const float bump = Gothic::settingsGetF("ENGINE","bumpMapping");
  settings.bumpMapping        = std::isfinite(bump) ? std::clamp(bump, 0.f, 4.f) : 0.f;
  const float normals = Gothic::settingsGetF("PATCHES","normalMapStrength")/100.f;
  settings.normalMapStrength  = Gothic::settingsGetI("PATCHES","normalMaps")!=0 && std::isfinite(normals)
                                ? std::clamp(normals, 0.f, 3.f) : 0.f;
  settings.smoothTextures     = Gothic::settingsGetI("PATCHES","smoothTextures")!=0;
  settings.stainedGlass       = float(std::clamp(Gothic::settingsGetI("PATCHES","stainedGlass"),0,200))*0.01f;
  settings.realWindows        = Gothic::settingsGetI("PATCHES","realWindows")!=0;
  settings.realRooms          = Gothic::settingsGetI("PATCHES","realRooms")!=0;
  settings.innerWindows       = Gothic::settingsGetI("PATCHES","innerWindows")!=0;
  settings.windowRange        = float(std::clamp(Gothic::settingsGetI("PATCHES","windowRange"), 50, 300));
  // in cm for the shaders; 0 traces every shadow as far as the light is drawn
  const auto shadowRange = [](const char* key) {
    const int m = Gothic::settingsGetI("PATCHES",key);
    return m<=0 ? 0.f : float(std::clamp(m, 10, 2000))*100.f;
    };
  settings.lampShadowRange    = shadowRange("lampShadowRange");
  settings.sunShadowRange     = shadowRange("sunShadowRange");
  settings.lowFog             = Gothic::settingsGetI("PATCHES","groundFog")>0 || Gothic::settingsGetI("PATCHES","lowClouds")>0;
  settings.heatHaze           = float(std::clamp(Gothic::settingsGetI("PATCHES","heatHaze"),0,200))*0.01f;
  settings.realFire           = std::clamp(Gothic::settingsGetI("PATCHES","realFire"),0,2);
  settings.lanternGlow        = Gothic::settingsGetI("PATCHES","lanternGlow")!=0;
#if !defined(__ANDROID__)
  settings.sunRays            = settings.zFogRadial ? float(std::clamp(Gothic::settingsGetI("PATCHES","sunRays"),0,300))*0.01f : 0.f;
  settings.sunShafts          = settings.sunRays>0;
  settings.softShadows        = true;
#endif
  {
    // wind
    settings.zWindEnabled = Gothic::settingsGetI("ENGINE","zWindEnabled")!=0;

    const float period  = Gothic::settingsGetF("ENGINE","zWindCycleTime");
    const float periodV = Gothic::settingsGetF("ENGINE","zWindCycleTimeVar");
    settings.windPeriod = uint64_t((period+periodV)*1000.f);
    if(settings.windPeriod<=0) {
      settings.windPeriod   = 1;
      settings.zWindEnabled = false;
      }
  }

  settings.zVidBrightness     = Gothic::settingsGetF("VIDEO","zVidBrightness");
  settings.zVidContrast       = Gothic::settingsGetF("VIDEO","zVidContrast");
  settings.zVidGamma          = Gothic::settingsGetF("VIDEO","zVidGamma");

  settings.sunSize            = Gothic::settingsGetF("SKY_OUTDOOR","zSunSize");
  settings.moonSize           = Gothic::settingsGetF("SKY_OUTDOOR","zMoonSize");
  if(settings.sunSize<=1)
    settings.sunSize = 200;
  if(settings.moonSize<=1)
    settings.moonSize = 400;

  settings.vidResIndex = Gothic::settingsGetF("INTERNAL","vidResIndex");
  settings.renderScale = settings.vidResIndex==0 ? 1.f : (settings.vidResIndex==1 ? 0.75f : 0.5f);
#if defined(__ANDROID__)
  settings.renderScale = float(std::clamp(Gothic::settingsGetI("ENGINE","renderScale"),50,100))/100.f;
  settings.vidResIndex = settings.renderScale==1.f ? 0 : 1;
#endif
  if(CommandLine::inst().renderScale()>0) {
    settings.renderScale = float(CommandLine::inst().renderScale())/100.f;
    settings.vidResIndex = settings.renderScale==1.f ? 0 : 1;
    }
  // Anti-aliasing: 0 off, 1-2 SMAA presets, 3 TAA, 4 FSR, 5 DLSS. The temporal ones need the motion vectors the
  // material shaders were built with. TAA cannot upscale, so it gives way to FSR below full resolution;
  // FSR and DLSS at full resolution are their native anti-aliasing (DLSS: DLAA).
  const int32_t aaArg    = CommandLine::inst().aaPreset();
  const int32_t aaChoice = Gothic::settingsGetI("ENGINE","antiAliasing");
  settings.aaPreset    = uint32_t(std::clamp(aaArg>=0 ? aaArg : std::min(aaChoice, 2), 0, int32_t(AaPreset::PRESETS_COUNT)-1));
  settings.aaEnabled   = (settings.aaPreset>0) && (settings.vidResIndex==0) && !shaders.motionVectors;
  settings.taaEnabled  = shaders.motionVectors && settings.vidResIndex==0 && aaChoice<4;
  settings.fsrEnabled  = shaders.motionVectors && !settings.taaEnabled;
  settings.dlss        = aaChoice==5;

  const int32_t rtShadowsArg = CommandLine::inst().rtShadows();
  const bool    rtShadowsOn  = rtShadowsArg>=0 ? rtShadowsArg>0 : Gothic::settingsGetI("ENGINE","rtShadows")!=0;
  settings.rtShadows = settings.softShadows && rtShadowsOn && Shaders::options().doRayQuery &&
                       Resources::device().properties().descriptors.nonUniformIndexing &&
                       settings.shadowMethod==ShadowMethod::ShadowMap && settings.shadowResolution>0;

  const auto strength = [](const char* name) {
    return float(std::clamp(Gothic::settingsGetI("PATCHES",name),0,100))/100.f;
    };
  settings.bloom       = Gothic::settingsGetI("PATCHES","bloom")!=0 ? strength("bloomStrength")*4.f : 0.f;
  settings.dof         = Gothic::settingsGetI("PATCHES","dof")!=0;
  settings.dofGameplay = Gothic::settingsGetI("PATCHES","dofGameplay")!=0;
  settings.dofStrength = strength("dofStrength")*0.02f;
  settings.sharpen     = Gothic::settingsGetI("PATCHES","sharpen")!=0 ? strength("sharpenStrength") : 0.f;

  switch(settings.shadowMethod) {
    case ShadowMethod::None:
      shadow.directLightPso = &shaders.directLight;
      lights.directLightPso = &shaders.lights;
      break;
    case ShadowMethod::ShadowMap:
      if(settings.shadowResolution==0)
        shadow.directLightPso = &shaders.directLight;
      else if(settings.rtShadows)
        shadow.directLightPso = &shaders.directLightMask;
      else if(Shaders::options().doRayQuery)
        shadow.directLightPso = settings.softShadows ? &shaders.directLightMaskRq : &shaders.directLightRq;
      else
        shadow.directLightPso = settings.softShadows ? &shaders.directLightMask : &shaders.directLightSh;
      lights.directLightPso = Shaders::options().doRayQuery ? &shaders.lightsRq : &shaders.lights;
      break;
    case ShadowMethod::VirtualShadowMap:
      shadow.directLightPso = &shaders.vsmDirectLight;
      lights.directLightPso = &shaders.lightsVsm;
      break;
    case ShadowMethod::SoftwareRayTracing:
      shadow.directLightPso = &shaders.rtsmDirectLight;
      lights.directLightPso = Shaders::options().doRayQuery ? &shaders.lightsRq : &shaders.lights;
      break;
    }

  // the menu options, unless -gi or the debug toggle picked a method
  if(!CommandLine::inst().hasGiArg() && !settings.giToggled) {
    const int method = Gothic::settingsGetI("ENGINE","giMethod");
    if(method>=0)
      settings.giMethod = GiMethod(std::min(method,int(GiMethod::Count)-1)); else
      settings.giMethod = Gothic::settingsGetI("ENGINE","globalIllumination")!=0 ? GiMethod::Ddgi : GiMethod::None;
    }

  const auto gi = settings.giMethod;
  if(gi==GiMethod::Probes && Shaders::isGi1Supported() && Shaders::options().doRtScene) {
    settings.giMethod = GiMethod::Probes;
    }
  else if(gi==GiMethod::IrrC && Shaders::isGi2Supported() && Shaders::options().doRtScene) {
    settings.giMethod = GiMethod::IrrC;
    }
  else if(gi==GiMethod::Ddgi && Shaders::isGi1Supported() && Shaders::options().doRtScene) {
    settings.giMethod = GiMethod::Ddgi;
    }
  else if(gi==GiMethod::Microrendering && Shaders::isGi3Supported()) {
    settings.giMethod = GiMethod::Microrendering;
    }
  else {
    settings.giMethod = GiMethod::None;
    }

  if(settings.pathTraceEnabled && !Shaders::options().doRtScene)
    settings.pathTraceEnabled = false;

  resetSkyFog();
  resetShadowmap();
  logSettings();
  }

void Renderer::logSettings() const {
  const auto& props = Resources::device().properties();
  const int32_t dlssArg = CommandLine::inst().dlss();
  const bool ssaoHalf = settings.zCloudShadowScale && settings.ssaoHalfResolution && props.hasStorageFormat(TextureFormat::RG32F);
  Log::i("Graphics: GPU=",Resources::device().properties().name," scale=",settings.renderScale,
         " scene=",gbufDiffuse.w(),"x",gbufDiffuse.h(),
         " shadows=",settings.shadowResolution," SMAA=",settings.aaEnabled," TAA=",settings.taaEnabled,
         " temporal upscaler=",settings.fsrEnabled," DLSS requested=",dlssArg>=0 ? dlssArg>0 : settings.dlss," GI=",uint32_t(settings.giMethod),
         " RT shadows=",settings.rtShadows," soft shadows=",settings.softShadows,
         " SSAO=",settings.zCloudShadowScale," SSAO half=",ssaoHalf," fog half=",settings.fogHalfResolution);
  }

uint32_t Renderer::shadowMapSize() const {
  if(settings.shadowResolution>0)
    return settings.shadowResolution;
  // The traced shadows need no shadow map, but the haze has nothing else to ask where the sun gets through:
  // without a map there are no rays of light in it. Only the far layer is drawn then, for the haze alone
  if(settings.shadowMethod==ShadowMethod::SoftwareRayTracing && settings.sunRays>0)
    return 2048;
  return 0;
  }

ShadowMethod Renderer::shadowMethod() const {
  return settings.shadowMethod;
  }

GiMethod Renderer::giMethod() const {
  return settings.giMethod;
  }

void Renderer::setShadowMethod(ShadowMethod method) {
  if(settings.shadowMethod==method)
    return;
  if(method==ShadowMethod::VirtualShadowMap && !Shaders::isVsmSupported())
    return;
  if(method==ShadowMethod::SoftwareRayTracing && !Shaders::isRtsmSupported())
    return;

  Resources::device().waitIdle();
  settings.shadowMethod = method;
  setupSettings();
  }

void Renderer::setGiMethod(GiMethod method) {
  if(settings.giMethod==method)
    return;

  Resources::device().waitIdle();
  settings.giMethod = method;
  setupSettings();
  }

void Renderer::setDialogFocus(const std::optional<std::pair<Vec3,Vec3>>& speakers) {
  dof.speakers = speakers;
  }

void Renderer::toggleGi() {
  auto& device = Resources::device();
  if(!Shaders::options().doRtScene && Shaders::options().doGi!=GiMethod::Microrendering)
    return;

  settings.giToggled = true;
  if(settings.giMethod==GiMethod::None && Shaders::options().doGi!=GiMethod::None)
    settings.giMethod = Shaders::options().doGi;
  else if(settings.giMethod==GiMethod::None && Shaders::isGi1Supported())
    settings.giMethod = GiMethod::Probes; // default for now
  else
    settings.giMethod = GiMethod::None;

  device.waitIdle();
  setupSettings();
  }

void Renderer::toggleVsm() {
  setShadowMethod(settings.shadowMethod==ShadowMethod::VirtualShadowMap ? ShadowMethod::ShadowMap : ShadowMethod::VirtualShadowMap);
  }

void Renderer::toggleShadowDebug() {
  settings.shadowDebug = !settings.shadowDebug;
  Log::i("Shadow cascade debug: ", settings.shadowDebug ? "on" : "off");
  }

void Renderer::toggleRtsm() {
  setShadowMethod(settings.shadowMethod==ShadowMethod::SoftwareRayTracing ? ShadowMethod::ShadowMap : ShadowMethod::SoftwareRayTracing);
  }

void Renderer::togglePathtrace() {
  settings.pathTraceEnabled = !settings.pathTraceEnabled;
  pt.numFrames = 0;
  setupSettings();
  }

void Renderer::onWorldChanged() {
  Resources::recycle(std::move(microrendering.probes));
  Resources::recycle(std::move(microrendering.hashTable));
  Resources::recycle(std::move(microrendering.voteTable));
  Resources::recycle(std::move(microrendering.renderQueue));
  sky.lutIsInitialized = false;
  farStatic.valid      = false;
  resetSkyFog();
  }

void Renderer::setHudCallback(HudStage stage, HudCallback callback) {
  hudCallbacks[stage] = std::move(callback);
  }

void Renderer::updateCamera(const WorldView& wview, const Camera& camera) {
  ddgi.camPos = camera.originLwc();
  proj        = camera.projective();
  viewProj    = camera.viewProj();
  viewProjLwc = camera.viewProjLwc();

  for(size_t i=0; i<Resources::ShadowLayers; ++i)
    shadowMatrix[i] = camera.viewShadow(wview.mainLight().dir(),i);
  shadowMatrixVsm = camera.viewShadowVsm(wview.mainLight().dir());

  auto zNear = camera.zNear();
  auto zFar  = camera.zFar();
  clipInfo.x = zNear*zFar;
  clipInfo.y = zNear-zFar;
  clipInfo.z = zFar;
  }

bool Renderer::requiresRtScene() const {
  if(!Shaders::options().doRtScene)
    return false;

  if(settings.giMethod==GiMethod::Probes || settings.giMethod==GiMethod::IrrC || settings.pathTraceEnabled)
    return true;
  if(settings.shadowMethod==ShadowMethod::ShadowMap || lights.directLightPso==&shaders.lightsRq)
    return true;
  return false;
  }

bool Renderer::hasRealRooms() const {
  return settings.realWindows && settings.realRooms && !Shaders::inst().windowPaneRq.isEmpty();
  }

bool Renderer::requiresLightsTree() const {
  if(!Shaders::isLightsTreeSupported())
    return false;
  if(settings.giMethod==GiMethod::IrrC || settings.pathTraceEnabled)
    return true;
  return false;
  }

StorageImage& Renderer::usesImage3d(Tempest::StorageImage& ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h, uint32_t d, bool mips) {
  if(ret.format()==frm && uint32_t(ret.w())==w && uint32_t(ret.h())==h && uint32_t(ret.d())==d && bool(ret.mipCount()>1)==mips)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().image3d(frm, w, h, d, mips);
  return ret;
  }

StorageImage& Renderer::usesImage2d(Tempest::StorageImage& ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h, bool mips) {
  if(ret.format()==frm && uint32_t(ret.w())==w && uint32_t(ret.h())==h && ret.d()==1 && bool(ret.mipCount()>1)==mips)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().image2d(frm, w, h, mips);
  return ret;
  }

StorageImage& Renderer::usesImage2d(Tempest::StorageImage& ret, Tempest::TextureFormat frm, Tempest::Size size, bool mips) {
  if(ret.format()==frm && ret.size()==size && ret.d()==1 && (ret.mipCount()>1)==mips)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().image2d(frm, size, mips);
  return ret;
  }

ZBuffer& Renderer::usesZBuffer(Tempest::ZBuffer& ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h) {
  if(textureCast<Texture2d&>(ret).format()==frm && uint32_t(ret.w())==w && uint32_t(ret.h())==h)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().zbuffer(frm, w, h);
  return ret;
  }

Attachment& Renderer::usesAttachment(Tempest::Attachment& ret, Tempest::TextureFormat frm, Tempest::Size size) {
  if(textureCast<Texture2d&>(ret).format()==frm && ret.size()==size)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().attachment(frm, size);
  return ret;
  }

Attachment& Renderer::usesAttachment(Tempest::Attachment& ret, Tempest::TextureFormat frm, uint32_t w, uint32_t h) {
  if(textureCast<Texture2d&>(ret).format()==frm && uint32_t(ret.w())==w && uint32_t(ret.h())==h)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().attachment(frm, w, h);
  return ret;
  }

StorageBuffer& Renderer::usesSsbo(Tempest::StorageBuffer& ret, size_t size) {
  if(ret.byteSize()==size)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().ssbo(Uninitialized, size);
  return ret;
  }

StorageBuffer& Renderer::usesSsboInit(Tempest::StorageBuffer& ret, size_t size) {
  if(ret.byteSize()==size)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().ssbo(nullptr, size);
  return ret;
  }

StorageBuffer& Renderer::usesScratch(Tempest::StorageBuffer& ret, size_t size) {
  if(ret.byteSize()>=size)
    return ret;
  Resources::recycle(std::move(ret));
  ret = Resources::device().ssbo(Uninitialized, size);
  return ret;
  }

// The slider of the haze in percent. The haze saturates fast, so below 100 the slider goes with its cube: 50 is an
// eighth of the full haze, 10 next to nothing. From 100 on it is linear
static float hazeOfSetting() {
  const float v = float(std::clamp(Gothic::settingsGetI("PATCHES","hazeStrength"),0,200))*0.01f;
  return v<1.f ? v*v*v : v;
  }

void Renderer::prepareUniforms(WorldView& wview, const Camera& camera) {
  const Texture2d* sh[Resources::ShadowLayers] = {};
  for(size_t i=0; i<Resources::ShadowLayers; ++i)
    if(!shadowMap[i].isEmpty()) {
      sh[i] = &textureCast<const Texture2d&>(shadowMap[i]);
      }
  wview.setShadowMaps(sh);
  wview.setVirtualShadowMap(settings.shadowMethod==ShadowMethod::VirtualShadowMap, vsm.pageData, vsm.pageTbl, vsm.pageHiZ, vsm.pageList);

  wview.setHiZ(textureCast<const Texture2d&>(hiz.hiZ));
  wview.setGbuffer(textureCast<const Texture2d&>(gbufDiffuse), textureCast<const Texture2d&>(gbufNormal));
  wview.setSceneImages(textureCast<const Texture2d&>(sceneOpaque), textureCast<const Texture2d&>(sceneDepth), zbuffer);
  wview.setSkyIrradiance(textureCast<const Texture2d&>(sky.irradianceLut));
  wview.setWindEnabled(settings.zWindEnabled, settings.windPeriod);
  wview.setTemporalJitter(settings.taaEnabled || settings.fsrEnabled, upscale.jitterPhases);
  // the upscalers rebuild detail at the display resolution, so textures are sampled as sharp as there (AMD and NVIDIA guidance)
  wview.setMipBias(settings.fsrEnabled ? std::log2(settings.renderScale) - 1.f : 0.f);
  wview.setShadowDebug(settings.shadowDebug);
  wview.setWaterRipples(settings.waterRipples);
  wview.setWaterFoam(settings.waterFoam);
  wview.setBumpMapping(settings.bumpMapping);
  wview.setNormalMapStrength(settings.normalMapStrength);
  wview.setSmoothTextures(settings.smoothTextures);
  wview.setShadowRanges(settings.lampShadowRange, settings.sunShadowRange);
  // 100 % is about what a surface gets ten steps away from a torch
  wview.setMinBrightness(float(std::clamp(Gothic::settingsGetI("PATCHES","minBrightness"),0,100))*0.0004f);
  // [PATCHES] nightBrightness in percent: the light from all around at night, over an hour of dusk and dawn
  // halved twice, the user likes dark nights: 200 % is half of the night of the game
  const float night = float(std::clamp(Gothic::settingsGetI("PATCHES","nightBrightness"),0,200))*0.0025f;
  wview.setAmbientScale(1.f + (night-1.f)*wview.sky().isNight());
  updateCaveDark(wview, camera.originLwc());
  if(auto game = Gothic::inst().gameSession()) {
    auto& w = game->weather();
    wview.setWeather(Vec4(w.rain(), w.clouds(), w.fog(), w.flash()), w.deck());
    wview.setSeaState(w.seaState());
    wview.setSeaRich(w.seaRich());
    wview.setShower(w.showerCell(), w.showerFall());
    wview.setWetness(w.wetness(), w.puddles(), w.wetnessStrength());
    wview.setHail(w.hailCover());
    wview.setWindStorm(w.wind(), w.gustPhase());
    // the strengths are the user's choice, in percent
    auto strength = [](const char* key) { return float(std::clamp(Gothic::settingsGetI("PATCHES",key),0,200))*0.01f; };
    // over a desert neither mist on the ground nor low clouds: its deep valleys would fill with them
    const float dry = 1.f - (wview.backdrop()!=nullptr ? wview.backdrop()->dust() : 0.f);
    wview.setLowFog(w.groundFog()*strength("groundFog")*dry, w.lowClouds()*strength("lowClouds")*dry, w.lowDrift());
    wview.setSteam(w.steam()*strength("steam"));
    wview.setCloudPassage(w.front(), w.stormCell(), w.fleece()*float(std::clamp(Gothic::settingsGetI("PATCHES","fleeceClouds"),0,100))*0.01f);
    wview.setWindAll(Gothic::settingsGetI("PATCHES","windAllTrees")!=0);
    // nothing of the volumes is made under a clear sky
    sky.clouds3dActive = settings.clouds3d && sky.quality!=PathTrace && !settings.pathTraceEnabled &&
                         !shaders.cloudsMarch.isEmpty() &&
                         (w.clouds()>0 || w.deck().w>0);
    sky.cloudShadowActive = sky.clouds3dActive && settings.cloudShadowExact && w.clouds()>0 &&
                            !shaders.cloudShadow.isEmpty();
    } else {
    sky.clouds3dActive    = false;
    sky.cloudShadowActive = false;
    }
  wview.setClouds3d(sky.clouds3dActive, sky.cloudShadowActive);
  {
  auto game = Gothic::inst().gameSession();
  wview.setCloudStyle(settings.cloudsFromSky && wview.sky().cloudPicture()!=nullptr, game!=nullptr ? game->weather().stormSeed() : 0.f);
  }
  wview.setHazeStrength(hazeOfSetting());
  if(auto world = Gothic::inst().world(); world!=nullptr && Gothic::settingsGetI("PATCHES","grassBend")!=0)
    grassBend.update(*world, camera.originLwc(), world->tickCount()); else
    grassBend.clear();
  wview.setGrassBend(grassBend.point, grassBend.count);
  // nothing is tracked where neither graupel lies nor snow of the level is near
  if(auto world = Gothic::inst().world(); world!=nullptr && Gothic::settingsGetI("PATCHES","footprints")!=0 &&
     (isHailLying() || world->snowNear(camera.originLwc(), 6000.f)))
    footprints.update(*world, camera.originLwc(), world->tickCount(), Gothic::inst().gameSession()->weather().hailFall(), isHailLying()); else
    footprints.clear();
  if(auto world = Gothic::inst().world(); world!=nullptr && settings.heatHaze>0 && !camera.isInWater())
    heatHaze.update(*world, wview, camera.originLwc(), settings.heatHaze); else
    heatHaze.clear();
  {
  // windows show the flames behind them at any level, as volumes: the traced view has no sprites
  const bool volumes = settings.realFire>0 && !settings.pathTraceEnabled && Resources::device().properties().hasSamplerFormat(zBufferFormat);
  if(auto world = Gothic::inst().world(); world!=nullptr && !camera.isInWater() && (volumes || hasRealRooms()))
    realFire.update(*world, wview, camera.originLwc(), volumes ? settings.realFire : 0); else
    realFire.clear(&wview);
  }
  if(auto world = Gothic::inst().world(); world!=nullptr && !camera.isInWater())
    windowGlass.update(*world, wview, camera.originLwc(), settings.stainedGlass, settings.realWindows, hasRealRooms(), settings.innerWindows,
                       settings.windowRange*100.f); else
    windowGlass.clear();
  wview.setSunRays(settings.sunRays);
  Vec4 fadeTarget = {};
  const auto player = Gothic::inst().player();
  if(player!=nullptr && !camera.isFirstPerson() && !camera.isCutscene() && !camera.isFree()) {
    auto center = player->centerPosition();
    camera.view().project(center);
    // Keep a 90 cm faded core, followed by a 90 cm soft edge.
    fadeTarget = Vec4(center.x, center.y, center.z, 180.f);
    }
  wview.setCameraObstructionFade(settings.pathTraceEnabled ? 0.f : settings.cameraObstructionDistance, fadeTarget);

  // Caustics light the bottom around the camera: of the water it is in, or of the water right below it
  float waterLevel = SceneGlobals::NoWater;
  float waterWaves = 0;
  if(auto world = Gothic::inst().world()) {
    const auto eye   = camera.originLwc();
    const auto water = world->physic()->waterRay(eye, 2000.f);
    if(water.hasCol && (camera.isInWater() || water.wdepth<=eye.y)) {
      waterLevel = water.wdepth;
      waterWaves = water.waveAmplitude;
      }
    }
  wview.setWaterLevel(waterLevel, waterWaves);
  // no foam on and around the hero: in screen space the own body looks like a shallow shore
  Tempest::Vec4 swimmer;
  if(auto world = Gothic::inst().world()) {
    if(auto pl = world->player()) {
      const auto p = pl->centerPosition();
      swimmer = Tempest::Vec4(p.x, p.y, p.z, 140.f);
      }
    }
  wview.setSwimmer(swimmer);
  wview.setWaterCoast(settings.waterCoast, camera.originLwc());
  // [PATCHES] distantLands: known once the distant lands are built
  wview.setDust(wview.backdrop()!=nullptr ? wview.backdrop()->dust() : 0.f);
  wview.setOpenSea(settings.openSea && sky.quality!=PathTrace && !settings.pathTraceEnabled &&
                   Resources::device().properties().hasSamplerFormat(zBufferFormat));
  wview.setWaterFalls(camera.originLwc());
  }

void Renderer::resetViewport(Tempest::Size res, Tempest::Size fullRes) {
  auto& device = Resources::device();
  device.waitIdle();

  const uint32_t w = uint32_t(res.w);
  const uint32_t h = uint32_t(res.h);

  sceneLinear = device.attachment(TextureFormat::R11G11B10UF,w,h);

  zbuffer = device.zbuffer(zBufferFormat,w,h);
  if(res!=fullRes)
    zbufferUi = device.zbuffer(zBufferFormat, fullRes); else
    zbufferUi = ZBuffer();

  uint32_t pw = nextPot(w);
  uint32_t ph = nextPot(h);

  uint32_t hw = pw;
  uint32_t hh = ph;
  while(hw>64 || hh>64) {
    hw = std::max(1u, (hw+1)/2u);
    hh = std::max(1u, (hh+1)/2u);
    }

  hiz.hiZ       = device.image2d(TextureFormat::R16,  hw, hh, true);
  hiz.counter   = device.ssbo(nullptr, sizeof(uint32_t));

  sceneOpaque   = device.attachment(TextureFormat::R11G11B10UF,w,h);
  sceneDepth    = device.attachment(TextureFormat::R32F,       w,h);

  gbufDiffuse   = device.attachment(TextureFormat::RGBA8,w,h);
  gbufNormal    = device.attachment(TextureFormat::R32U, w,h);
  if(shaders.motionVectors)
    gbufVelocity = device.attachment(TextureFormat::RG16, w,h);

  ssao     = decltype(ssao)();
  epipolar = decltype(epipolar)();
  vsm      = decltype(vsm)();
  rtsm     = decltype(rtsm)();

  // volumetric sky
  sky.occlusionLut = StorageImage();

  // software renderer
  swr.outputImage = StorageImage();

  // swrt
  swrt.outputImage = StorageImage();

  resetSkyFog();
  }

void Renderer::resetShadowmap() {
  auto& device = Resources::device();

  const bool forceSm1 = (settings.giMethod==GiMethod::Probes || settings.giMethod==GiMethod::IrrC || settings.giMethod==GiMethod::Ddgi ||
                         settings.pathTraceEnabled || sky.quality==PathTrace);
  bool used[Resources::ShadowLayers] = {};
  for(int i=0; i<Resources::ShadowLayers; ++i) {
    used[i] = true;
    if(!(i==1 && forceSm1)) {
      if(settings.shadowMethod==ShadowMethod::None || settings.shadowMethod==ShadowMethod::VirtualShadowMap)
        used[i] = false; //TODO: support vsm in gi code
      if(settings.shadowMethod==ShadowMethod::SoftwareRayTracing && !(sky.quality!=None && i==1))
        used[i] = false; //TODO: support vsm in gi code
      }
    }

  // With shadows off the forward and fog shaders still sample a cleared map, which reads as lit.
  // At 1x1 the shadow views are disabled, so their visibility passes are skipped too.
  const uint32_t size = std::max(shadowMapSize(), 1u);

  // Every settings change lands here, e.g. on each step of a dragged volume slider.
  bool changed = false;
  for(int i=0; i<Resources::ShadowLayers; ++i) {
    if(used[i]==shadowMap[i].isEmpty() || (used[i] && uint32_t(shadowMap[i].w())!=size))
      changed = true;
    }
  if(!changed)
    return;

  for(auto& d:shadowTurns.drawn)
    d = false;
  Log::i("Shadow map resolution = ", settings.shadowResolution);

  for(int i=0; i<Resources::ShadowLayers; ++i)
    Resources::recycle(std::move(shadowMap[i]));
  Resources::recycle(std::move(farStatic.depth));
  farStatic.valid = false;
  for(int i=0; i<Resources::ShadowLayers; ++i) {
    if(used[i])
      shadowMap[i] = device.zbuffer(shadowFormat, size, size);
    }
  if(farStatic.enabled && used[1] && shadowMapSize()>0)
    farStatic.depth = device.zbuffer(shadowFormat, size, size);
  }

void Renderer::resetSkyFog() {
  auto& device = Resources::device();

  {
    auto q = Quality::VolumetricLQ;
    // the maps drawn for the rays in the haze alone leave the haze as it was: with them it took another look
    if(!settings.zFogRadial || settings.shadowMethod==ShadowMethod::None || settings.shadowResolution==0 || shaders.fog3dHQ.isEmpty()) {
      q = Quality::VolumetricLQ;
      } else {
      q = Quality::VolumetricHQ;
      // q = Quality::Epipolar;
      }

    if(skyPathTrace)
      q = PathTrace;

    const bool halfResolution = settings.fogHalfResolution && q!=PathTrace;
    if(sky.quality==q && sky.fogHalfResolution==halfResolution) {
      return;
      }

    sky.quality = q;
    sky.fogHalfResolution = halfResolution;
  }

  Resources::recycle(std::move(sky.fogLut3D));
  Resources::recycle(std::move(sky.fogLut3DMs));

  sky.lutIsInitialized = false;

  // Reduce only the angular sampling of the lighting volume and keep all depth steps.
  const uint32_t divisor = sky.fogHalfResolution ? 2 : 1;
  switch(sky.quality) {
    case None:
    case VolumetricLQ:
      sky.fogLut3D   = device.image3d(sky.lutRGBAFormat, 160/divisor, 90/divisor, 64);
      break;
    case VolumetricHQ:
      // Fog lighting and occlusion are decoupled.
      sky.fogLut3D   = device.image3d(sky.lutRGBFormat,  128/divisor, 64/divisor, 32);
      sky.fogLut3DMs = device.image3d(sky.lutRGBAFormat, 128/divisor, 64/divisor, 32);
      break;
    case Epipolar:
      sky.fogLut3D   = device.image3d(sky.lutRGBFormat,  128/divisor, 64/divisor, 32);
      sky.fogLut3DMs = device.image3d(sky.lutRGBAFormat, 128/divisor, 64/divisor, 32);
      break;
    case PathTrace:
      break;
    }
  if(sky.quality!=PathTrace)
    Log::i("Fog lighting volume = ", sky.fogLut3D.w(), "x", sky.fogLut3D.h(), "x", sky.fogLut3D.d());
  }

void Renderer::prepareSky(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  auto& scene   = wview.sceneGlobals();

  cmd.setDebugMarker("Sky LUT");
  if(!sky.lutIsInitialized) {
    sky.lutIsInitialized = true;

    cmd.setFramebuffer({});
    cmd.setBinding(0, sky.cloudsLut);
    cmd.setBinding(5, *wview.sky().cloudsDay()  .lay[0], Sampler::trillinear());
    cmd.setBinding(6, *wview.sky().cloudsDay()  .lay[1], Sampler::trillinear());
    cmd.setBinding(7, *wview.sky().cloudsNight().lay[0], Sampler::trillinear());
    cmd.setBinding(8, *wview.sky().cloudsNight().lay[1], Sampler::trillinear());
    cmd.setPipeline(shaders.cloudsLut);
    cmd.dispatchThreads(size_t(sky.cloudsLut.w()), size_t(sky.cloudsLut.h()));

    auto sz = Vec2(float(sky.transLut.w()), float(sky.transLut.h()));
    cmd.setFramebuffer({{sky.transLut, Tempest::Discard, Tempest::Preserve}});
    cmd.setBinding(5, *wview.sky().cloudsDay()  .lay[0], Sampler::trillinear());
    cmd.setBinding(6, *wview.sky().cloudsDay()  .lay[1], Sampler::trillinear());
    cmd.setBinding(7, *wview.sky().cloudsNight().lay[0], Sampler::trillinear());
    cmd.setBinding(8, *wview.sky().cloudsNight().lay[1], Sampler::trillinear());
    cmd.setPushData(&sz, sizeof(sz));
    cmd.setPipeline(shaders.skyTransmittance);
    cmd.draw(nullptr, 0, 3);

    sz = Vec2(float(sky.multiScatLut.w()), float(sky.multiScatLut.h()));
    cmd.setFramebuffer({{sky.multiScatLut, Tempest::Discard, Tempest::Preserve}});
    cmd.setBinding(0, sky.transLut, sky.sampler);
    cmd.setPushData(&sz, sizeof(sz));
    cmd.setPipeline(shaders.skyMultiScattering);
    cmd.draw(nullptr, 0, 3);
    }

  // before the first of the passes that ask for the sun at a place
  prepareCloudShadow(cmd, wview);

  auto sz = Vec2(float(sky.viewLut.w()), float(sky.viewLut.h()));
  cmd.setFramebuffer({{sky.viewLut, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sky.transLut,     sky.sampler);
  cmd.setBinding(2, sky.multiScatLut, sky.sampler);
  cmd.setBinding(3, sky.cloudsLut,    Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPushData(&sz, sizeof(sz));
  cmd.setPipeline(shaders.skyViewLut);
  cmd.draw(nullptr, 0, 3);

  sz = Vec2(float(sky.viewCldLut.w()), float(sky.viewCldLut.h()));
  cmd.setFramebuffer({{sky.viewCldLut, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sky.viewLut, sky.sampler);
  cmd.setBinding(2, *wview.sky().cloudsDay()  .lay[0], Sampler::trillinear());
  cmd.setBinding(3, *wview.sky().cloudsDay()  .lay[1], Sampler::trillinear());
  cmd.setBinding(4, *wview.sky().cloudsNight().lay[0], Sampler::trillinear());
  cmd.setBinding(5, *wview.sky().cloudsNight().lay[1], Sampler::trillinear());
  cmd.setBinding(6, wview.sky().cloudPicture()!=nullptr ? *wview.sky().cloudPicture() : Resources::fallbackBlack(), Sampler::trillinear());
  cmd.setPushData(&sz, sizeof(sz));
  cmd.setPipeline(shaders.skyViewCldLut);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::draw(Attachment& output, Encoder<CommandBuffer>& cmd, uint8_t fId,
                    VectorImage::Mesh& uiLayer, VectorImage::Mesh& numOverlay,
                    InventoryMenu& inventory, OverviewMenu& overview, VideoWidget& video, float hdrPeakNits) {
  // Compose the existing SDR UI at paper white, not at the display's peak brightness.
  const float paperWhite = std::min(200.f, hdrPeakNits);
  hdrPeakRatio = hdrPeakNits>0 ? hdrPeakNits/paperWhite : 0.f;
  auto& result = hdrPeakNits>0 ? usesAttachment(hdrComposite, TextureFormat::RGBA16F, output.size()) : output;
  auto wview  = Gothic::inst().worldView();
  auto camera = Gothic::inst().camera();

  if(!video.isActive() && wview!=nullptr && camera!=nullptr) {
    const auto world     = Gothic::inst().world();
    const auto gameTime  = world!=nullptr ? world->time() : gtime(8,0);
    const auto tickCount = world!=nullptr ? world->tickCount() : uint64_t();
    draw(result, cmd, fId, *wview, *camera, gameTime, tickCount);
    cmd.setFramebuffer({{result, Tempest::Preserve, Tempest::Preserve}});
    } else {
    cmd.setFramebuffer({{result, Vec4(), Tempest::Preserve}});
    }
  cmd.setDebugMarker("UI");
  uiLayer.draw(cmd);

  if(!video.isActive() && (inventory.isOpen()!=InventoryMenu::State::Closed || inventory.hasLoot() || overview.hasContent())) {
    auto& zb = (zbufferUi.isEmpty() ? zbuffer : zbufferUi);
    cmd.setFramebuffer({{result, Tempest::Preserve, Tempest::Preserve}},{zb, 1.f, Tempest::Preserve});
    cmd.setDebugMarker("Inventory");
    inventory.draw(cmd);
    overview.draw(cmd);

    cmd.setFramebuffer({{result, Tempest::Preserve, Tempest::Preserve}});
    }
  // Inventory counters, and the FPS counter outside the inventory
  cmd.setDebugMarker("Overlay");
  if(!video.isActive())
    numOverlay.draw(cmd);
  if(hdrPeakNits>0) {
    cmd.setDebugMarker("HDR output");
    cmd.setFramebuffer({{output, Tempest::Discard, Tempest::Preserve}});
    cmd.setBinding(0, hdrComposite, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setPushData(Vec2(paperWhite, hdrPeakNits));
    cmd.setPipeline(shaders.hdrOutput);
    cmd.draw(nullptr, 0, 3);
    }
  // Save thumbnails and other offscreen draws remain SDR.
  hdrPeakRatio = 0;
  }

void Renderer::dbgDraw(Tempest::Painter& p) {
  static bool dbg = false;
  if(!dbg)
    return;

  std::vector<const Texture2d*> tex;
  //tex.push_back(&textureCast(swr.outputImage));
  //tex.push_back(&textureCast(hiz.hiZ));
  //tex.push_back(&textureCast(hiz.smProj));
  //tex.push_back(&textureCast(hiz.hiZSm1));
  //tex.push_back(&textureCast(shadowMap[1]));
  //tex.push_back(&textureCast<const Texture2d&>(shadowMap[0]));
  //tex.push_back(&textureCast<const Texture2d&>(vsm.pageData));
  //tex.push_back(&textureCast<const Texture2d&>(swrt.outputImage));
  tex.push_back(&textureCast<const Texture2d&>(surf.irrImage));

  static int size = 400;
  int left = 10;
  for(auto& t:tex) {
    p.setBrush(Brush(*t,Painter::NoBlend,ClampMode::ClampToBorder));
    auto sz = Size(p.brush().w(),p.brush().h());
    if(sz.isEmpty())
      continue;
    while(sz.w<size && sz.h<size) {
      sz.w *= 2;
      sz.h *= 2;
      }
    while(sz.w>size*2 || sz.h>size*2) {
      sz.w = (sz.w+1)/2;
      sz.h = (sz.h+1)/2;
      }
    p.drawRect(left,50,sz.w,sz.h,
               0,0,p.brush().w(),p.brush().h());
    left += (sz.w+10);
    }
  }

void Renderer::draw(Attachment& result, Encoder<CommandBuffer>& cmd, uint8_t fId,
                    WorldView& wview, Camera& camera, gtime gameTime, uint64_t tickCount) {
  shaders.waitCompiler();
  // The first frames of a world compile the pipelines of its materials. A short wait, so leaving the game
  // right after loading is not mistaken for a crash.
  if(++worldFrames==120)
    shaders.confirmBindless();

  const auto res = internalResolution(result.size());
  if(res!=zbuffer.size()) {
    resetViewport(res, result.size());
    }
  upscale.jitterPhases = settings.fsrEnabled ? Fsr2::jitterPhases(res.w, result.w()) : 8;

  // the panes show rooms and streets by rays, and their light casts shadows by rays
  if(requiresRtScene() || ((hasRealRooms() || Shaders::options().doRayQuery) && !windowGlass.isEmpty()))
    wview.updateRtScene();
  wview.updateLights(gameTime);

  if(requiresLightsTree())
    prepareLightsBvh(cmd, wview);

  camera.setDeepSunShadow(settings.shadowMethod==ShadowMethod::SoftwareRayTracing);
  camera.setCoarseFarShadow(!farStatic.depth.isEmpty());
  // with traced shadows the maps serve the rays in the haze only: no edge to flicker, the rays move with the sun
  camera.setFineSunSteps(settings.shadowResolution==0 && shadowMapSize()>0 ?
                         std::clamp(Gothic::settingsGetI("PATCHES","sunRayStep"),1,20) : 0);
  {
    static constexpr uint8_t turns[] = {0, 1, 0, Resources::ShadowLayers};
    const bool ready = shadowTurns.drawn[0] && shadowTurns.drawn[1];
    for(uint8_t i=0; i<Resources::ShadowLayers; ++i)
      shadowTurns.skip[i] = camera.holdShadow(i, shadowTurns.alternate && ready && i!=turns[shadowTurns.next], wview.mainLight().dir());
    shadowTurns.next = uint8_t((shadowTurns.next+1)%std::size(turns));
  }
  updateCamera(wview, camera);
  freeUnusedImages();
  postColor = nullptr;

  static bool updFr = true;
  if(updFr){
    if(wview.mainLight().dir().y>Camera::minShadowY) {
      frustrum[SceneGlobals::V_Shadow0].make(shadowMatrix[0],shadowMap[0].w(),shadowMap[0].h());
      frustrum[SceneGlobals::V_Shadow1].make(shadowMatrix[1],shadowMap[1].w(),shadowMap[1].h());
      } else {
      frustrum[SceneGlobals::V_Shadow0].clear();
      frustrum[SceneGlobals::V_Shadow1].clear();
      }
    frustrum[SceneGlobals::V_Main].make(viewProj,zbuffer.w(),zbuffer.h());
    frustrum[SceneGlobals::V_HiZ] = frustrum[SceneGlobals::V_Main];
    frustrum[SceneGlobals::V_Vsm] = frustrum[SceneGlobals::V_Shadow1]; //TODO: remove
    wview.updateFrustrum(frustrum);
    }

  prepareUniforms(wview, camera);
  wview.preFrameUpdate(camera, tickCount, fId);
  wview.prepareGlobals(cmd,fId);

  // a slot of its own for all shaders that ask for the sun at a place (cloud_deck.glsl), for the whole frame
  if(sky.cloudShadowActive)
    cmd.setBinding(29, usesImage2d(sky.cloudShadow, TextureFormat::RGBA8, 512, 512), Sampler::bilinear()); else
    cmd.setBinding(29, Resources::fallbackBlack(), Sampler::bilinear());

  if(settings.pathTraceEnabled) {
    drawPathtrace(cmd, wview, fId);
    cmd.setDebugMarker("Tonemapping");
    drawTonemapping(result, cmd, wview);
    wview.postFrameupdate();
    return;
    }

  wview.visibilityPass(cmd, 0);
  prepareSky(cmd, wview);

  drawHiZ (cmd, wview);
  buildHiZ(cmd);

  wview.visibilityPass(cmd, 1);
  if(isLandWet() || footprints.onSnow())
    footprints.prepare(fId);
  grass.prepare(Gothic::inst().world(), camera.originLwc(), frustrum[SceneGlobals::V_Main], fId);
  drawGBuffer(cmd, fId, wview);
  drawWetSurface(cmd, wview);

  prepareCharacterCapsules(fId, camera);
  drawShadowMap(cmd, fId, wview);
  prepareEpipolar(cmd, wview);

  drawVsm(cmd, wview);
  drawSwr(cmd, wview);
  sizeRtsmScratch(fId);
  drawRtsm(cmd, wview);
  readRtsmScratch(cmd, fId, 0);
  drawRtsmOmni(cmd, wview);
  if(rtsm.omniLit)
    readRtsmScratch(cmd, fId, 1);

  drawSwRT(cmd, wview);

  prepareIrradiance(cmd, wview);
  prepareExposure(cmd, wview);
  prepareSSAO(cmd, wview);
  prepareShadowMask(cmd, wview);
  prepareFog (cmd, wview);
  prepareClouds3d(cmd, wview);
  prepareGi  (cmd, wview);
  prepareMicrorendering(cmd, wview);
  prepareSurfels(cmd, wview);
  checkHoles(cmd, wview, fId);

  cmd.setFramebuffer({{sceneLinear, Tempest::Discard, Tempest::Preserve}}, {zbuffer, Tempest::Readonly});
  drawShadowResolve(cmd, wview);
  drawAmbient(cmd, wview);
  drawLights(cmd, wview);
  windowGlass.drawLight(cmd, fId, {wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main], gbufDiffuse, gbufNormal, zbuffer,
                                   wview.sceneGlobals().originLwc, &wview.sceneGlobals().rtScene.tlas, capsules.current});
  drawSky(cmd, wview);
  drawDistantLands(cmd, wview, camera);
  drawLightTreeDbg(sceneLinear, cmd, wview);

  if(const auto& hud = hudCallbacks[size_t(HudStage::BeforeWater)]) {
    cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Preserve, Tempest::Preserve});
    hud(cmd);
    }

  stashSceneAux(cmd);
  drawWetReflection(cmd, wview);

  drawGWater(cmd, wview);
  drawOpenSea(cmd, wview, camera);

  if(windowGlass.hasFigures()) {
    const auto size = sceneLinear.size();
    usesAttachment(windowFigures.albedo,   TextureFormat::RGBA8, size);
    usesAttachment(windowFigures.normal,   TextureFormat::R32U,  size);
    usesAttachment(windowFigures.distance, TextureFormat::R32F,  size);
    usesZBuffer(windowFigures.depth, zBufferFormat, uint32_t(size.w), uint32_t(size.h));
    windowGlass.drawFigures(cmd, wview, windowFigures);
    }

  const bool flamesInPanes = hasRealRooms() && !windowGlass.isEmpty();
  if(flamesInPanes)
    prepareFire(cmd, fId);
  if(settings.lanternGlow) {
    cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Preserve, Tempest::Preserve});
    lanternGlow.draw(cmd, wview, frustrum[SceneGlobals::V_Main], camera.originLwc(), Gothic::inst().world()->tickCount());
    }
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Preserve, Tempest::Preserve});
  cmd.setDebugMarker("Sun&Moon");
  drawSunMoon(cmd, wview);
  windowGlass.drawPanes(cmd, fId, wview.sceneGlobals(), sky.viewCldLut, sky.irradianceLut, windowFigures,
                        flamesInPanes ? &fire.seen[fId] : nullptr, flamesInPanes ? &fire.noise : nullptr,
                        sceneLinear, zbuffer);
  cmd.setDebugMarker("Translucent");
  wview.drawTranslucent(cmd, fId);
  drawBeacons(cmd, wview);

  //drawHashDbg(sceneLinear, cmd, wview);
  drawProbesDbg(cmd, wview);
  drawMicrorenderingDbg(cmd, wview);
  drawProbesHitDbg(cmd);
  drawSurfelsDbg(cmd, wview);
  drawVsmDbg(cmd, wview);
  drawSwrDbg(cmd, wview);
  drawRtsmDbg(cmd, wview);
  drawRayQueryDbg(cmd, wview);
  if(const auto& hud = hudCallbacks[size_t(HudStage::AfterWater)]) {
    cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Preserve, Tempest::Preserve});
    hud(cmd);
    }

  drawFire(cmd, fId, wview);

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  drawReflections(cmd, wview, camera.isInWater());
  if(const auto& hud = hudCallbacks[size_t(HudStage::AfterReflections)])
    hud(cmd);
  cmd.setDebugMarker("Fog");
  drawFog(cmd, wview);
  drawSeaHaze(cmd, wview, camera);
  drawLandHaze(cmd, wview, camera);
  drawZoneFog(cmd, wview, camera, fId);
  drawLowFog(cmd, wview, camera);
  drawSteam(cmd, wview, camera);
  drawHeatHaze(cmd, fId, wview);
  if(auto game = Gothic::inst().gameSession(); game!=nullptr && game->weather().bolt().w>0 && !camera.isInWater()) {
    // the bolt of a flash, on top of clouds and haze and behind the land
    struct Push {
      Vec4  bolt;
      float flash = 0;
      } push;
    push.bolt  = game->weather().bolt();
    push.flash = game->weather().flash();
    cmd.setDebugMarker("Lightning");
    cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, zbuffer, Sampler::nearest());
    cmd.setPushData(push);
    cmd.setPipeline(shaders.lightning);
    cmd.draw(nullptr, 0, 3);
    }
  if(auto game = Gothic::inst().gameSession(); game!=nullptr && (game->weather().rain()>0 || game->weather().showerFall().x>0 || game->weather().showerFall().z>0) && !camera.isInWater()) {
    cmd.setDebugMarker("Rain");
    cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, zbuffer, Sampler::nearest());
    cmd.setBinding(2, wview.sceneGlobals().roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.rain);
    cmd.draw(nullptr, 0, 3);
    }
  drawUnderwater(cmd, wview, camera);
  drawTaa(cmd, wview);
  drawFsr2(cmd, fId, wview, camera, result.size());
  drawDof(cmd, camera);
  drawBloom(cmd);

  const bool sharpen = settings.sharpen>0 && !settings.taaEnabled && !settings.fsrEnabled;
  auto&      output  = sharpen ? usesAttachment(unsharpened, hdrPeakRatio>0 ? TextureFormat::RGBA16F : TextureFormat::RGBA8, result.size())
                               : result;
  if(settings.aaEnabled) {
    cmd.setDebugMarker("Tonemapping & SMAA");
    drawSMAA(output, cmd, wview);
    } else {
    cmd.setDebugMarker("Tonemapping");
    drawTonemapping(output, cmd, wview);
    }
  if(sharpen)
    drawSharpen(result, cmd);

  drawDbgCounters(cmd);
  //drawRayQueryDbg(cmd, wview);
  //drawHashDbg(result, cmd, wview);

  wview.postFrameupdate();
  }

void Renderer::drawTonemapping(Attachment& result, Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  struct Push {
    float brightness = 0;
    float contrast   = 1;
    float gamma      = 1.f/2.2f;
    float mul        = 1;
    float hdrPeak    = 0;
    float padding[3] = {};
    };

  Push p;
  p.hdrPeak = hdrPeakRatio;
  p.brightness = (settings.zVidBrightness - 0.5f)*0.1f;
  p.contrast   = std::max(1.5f - settings.zVidContrast, 0.01f);
  p.gamma      = p.gamma/std::max(2.0f*settings.zVidGamma,  0.01f);

  static float mul = 0.f;
  if(mul>0)
    p.mul = mul;

  const bool upscaled = upscale.output!=nullptr;
  auto& pso = (settings.vidResIndex==0 || upscaled) ? shaders.tonemapping : shaders.tonemappingUpscale;
  cmd.setFramebuffer({ {result, Tempest::Discard, Tempest::Preserve} });
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  // This Lanczos implementation pairs adjacent weights using bilinear sampling.
  // Keep nearest sampling at native resolution.
  const auto sampler = (settings.vidResIndex==0 || upscaled) ? Sampler::nearest(ClampMode::ClampToEdge) :
                                                             Sampler::bilinear(ClampMode::ClampToEdge);
  bindSceneColor(cmd, 1, sampler);
  cmd.setPushData(p);
  cmd.setPipeline(pso);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::bindSceneColor(Encoder<CommandBuffer>& cmd, size_t id, const Sampler& sampler) const {
  if(postColor!=nullptr)
    cmd.setBinding(id, *postColor, sampler);
  else if(upscale.output!=nullptr)
    cmd.setBinding(id, *upscale.output, sampler);
  else if(settings.taaEnabled && taa.valid)
    cmd.setBinding(id, taa.output, sampler);
  else
    cmd.setBinding(id, sceneLinear, sampler);
  }

auto Renderer::sceneColorSize() const -> Size {
  return upscale.output!=nullptr ? upscale.output->size() : sceneLinear.size();
  }

void Renderer::drawDof(Encoder<CommandBuffer>& cmd, const Camera& camera) {
  struct Push {
    Vec3  clipInfo;
    float maxRadius = 0;
    Vec2  range;
    float skipDepth = 0;
    float blend     = 1;
    } push;
  const auto size   = sceneColorSize();
  push.clipInfo     = clipInfo;
  // The tiles of the foreground search cover 16 pixels of the half resolution
  push.maxRadius    = std::min(settings.dofStrength*float(size.h), 32.f);

  const auto distance = [&camera](Vec3 pos) {
    camera.view().project(pos);
    return std::max(pos.z, 50.f);
    };
  const auto player = Gothic::inst().player();
  bool       active = settings.dof && push.maxRadius>=1.f;
  if(dof.speakers.has_value()) {
    const float a = distance(dof.speakers->first), b = distance(dof.speakers->second);
    push.range = Vec2(std::max(std::min(a,b)-50.f, 25.f), std::max(a,b)+50.f);
    }
  else if(!camera.isCutscene()) {
    active = active && settings.dofGameplay;
    // The player stays sharp together with what the camera looks at
    if(player!=nullptr && !camera.isFirstPerson() && !camera.isFree()) {
      const float pos = distance(player->centerPosition());
      push.range.x   = std::max(pos-100.f, 25.f);
      push.skipDepth = pos+100.f;
      }
    }

  if(!active) {
    dof.active = false;
    return;
    }
  const uint64_t now = Application::tickCount();
  if(dof.active)
    push.blend = 1.f - std::exp(-float(now-dof.lastTick)/200.f);
  dof.active   = true;
  dof.lastTick = now;

  const Size half    = Size((size.w+1)/2, (size.h+1)/2);
  const auto nearest = Sampler::nearest (ClampMode::ClampToEdge);
  const auto linear  = Sampler::bilinear(ClampMode::ClampToEdge);
  usesSsboInit(dof.focus, sizeof(Vec2));
  usesImage2d(dof.halfRes, TextureFormat::RGBA16F, half);
  usesImage2d(dof.tiles,   TextureFormat::R32F,    Size((half.w+15)/16, (half.h+15)/16));
  usesImage2d(dof.back,    TextureFormat::RGBA16F, half);
  usesImage2d(dof.front,   TextureFormat::RGBA16F, half);
  usesImage2d(dof.color,   TextureFormat::RGBA16F, size);

  cmd.setDebugMarker("Depth of field");
  cmd.setFramebuffer({});
  cmd.setPushData(push);

  cmd.setBinding(0, dof.focus);
  cmd.setBinding(1, zbuffer, nearest);
  cmd.setPipeline(shaders.dofFocus);
  cmd.dispatch(1);

  cmd.setBinding(0, dof.halfRes);
  bindSceneColor(cmd, 1, nearest);
  cmd.setBinding(2, zbuffer, nearest);
  cmd.setBinding(3, dof.focus);
  cmd.setPipeline(shaders.dofPrefilter);
  cmd.dispatchThreads(half);

  cmd.setBinding(0, dof.tiles);
  cmd.setBinding(1, dof.halfRes, nearest);
  cmd.setPipeline(shaders.dofTiles);
  cmd.dispatchThreads(dof.tiles.size());

  cmd.setBinding(0, dof.back);
  cmd.setBinding(1, dof.front);
  cmd.setBinding(2, dof.halfRes, nearest);
  cmd.setBinding(3, dof.tiles,   nearest);
  cmd.setPipeline(shaders.dofGather);
  cmd.dispatchThreads(half);

  cmd.setBinding(0, dof.color);
  bindSceneColor(cmd, 1, nearest);
  cmd.setBinding(2, zbuffer,     nearest);
  cmd.setBinding(3, dof.focus);
  cmd.setBinding(4, dof.halfRes, nearest);
  cmd.setBinding(5, dof.back,    nearest);
  cmd.setBinding(6, dof.front,   linear);
  cmd.setPipeline(shaders.dofApply);
  cmd.dispatchThreads(size);
  postColor = &dof.color;
  }

void Renderer::drawBloom(Encoder<CommandBuffer>& cmd) {
  if(settings.bloom<=0)
    return;

  const auto linear = Sampler::bilinear(ClampMode::ClampToEdge);
  const Size size   = sceneColorSize();
  Size       level  = size;
  size_t     count  = 0;

  cmd.setDebugMarker("Bloom");
  cmd.setFramebuffer({});
  // The coarsest level has 8 to 15 rows, so the glow is equally wide at every resolution
  while(count<std::size(bloom.down) && level.h>=16 && level.w>=16) {
    level = Size(level.w/2, level.h/2);
    cmd.setBinding(0, usesImage2d(bloom.down[count], TextureFormat::RGBA16F, level));
    if(count==0)
      bindSceneColor(cmd, 1, linear); else
      cmd.setBinding(1, bloom.down[count-1], linear);
    cmd.setPipeline(count==0 ? shaders.bloomDownFirst : shaders.bloomDown);
    cmd.dispatchThreads(level);
    ++count;
    }
  if(count==0)
    return;

  const StorageImage* glow   = &bloom.down[count-1];
  const float         spread = 0.6f;
  for(size_t i=count-1; i>0; --i) {
    auto& fine = bloom.down[i-1];
    cmd.setBinding(0, usesImage2d(bloom.up[i-1], TextureFormat::RGBA16F, fine.size()));
    cmd.setBinding(1, fine,  linear);
    cmd.setBinding(2, *glow, linear);
    cmd.setPushData(spread);
    cmd.setPipeline(shaders.bloomUp);
    cmd.dispatchThreads(fine.size());
    glow = &bloom.up[i-1];
    }

  cmd.setBinding(0, usesImage2d(bloom.color, TextureFormat::RGBA16F, size));
  bindSceneColor(cmd, 1, linear);
  cmd.setBinding(2, *glow, linear);
  cmd.setPushData(settings.bloom);
  cmd.setPipeline(shaders.bloomApply);
  cmd.dispatchThreads(size);
  postColor = &bloom.color;
  }

void Renderer::drawSharpen(Attachment& result, Encoder<CommandBuffer>& cmd) {
  cmd.setDebugMarker("Sharpen");
  cmd.setFramebuffer({{result, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, unsharpened, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPushData(settings.sharpen);
  cmd.setPipeline(shaders.sharpen);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawTaa(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  if(!settings.taaEnabled) {
    taa.valid = false;
    return;
    }
  const bool resized = taa.history[0].size()!=sceneLinear.size();
  for(auto& h:taa.history)
    usesImage2d(h, TextureFormat::RGBA16F, sceneLinear.size());
  usesImage2d(taa.output, TextureFormat::RGBA16F, sceneLinear.size());

  const uint8_t prev = taa.current;
  taa.current = uint8_t(1-taa.current);

  struct Push { uint32_t resetHistory; } push;
  push.resetHistory = (!taa.valid || resized) ? 1 : 0;

  cmd.setDebugMarker("TAA");
  cmd.setFramebuffer({});
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, taa.history[taa.current]);
  cmd.setBinding(2, sceneLinear,        Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(3, taa.history[prev],  Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(4, zbuffer,            Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(5, gbufVelocity,       Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setPushData(push);
  cmd.setPipeline(shaders.taa);
  cmd.dispatchThreads(sceneLinear.size());

  cmd.setBinding(0, taa.output);
  cmd.setBinding(1, taa.history[taa.current], Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPipeline(shaders.taaSharpen);
  cmd.dispatchThreads(sceneLinear.size());
  taa.valid = true;
  }

void Renderer::drawFsr2(Encoder<CommandBuffer>& cmd, uint8_t fId, const WorldView& wview, const Camera& camera, Size display) {
  if(!settings.fsrEnabled) {
    upscale.output = nullptr;
    return;
    }
  auto&          scene = wview.sceneGlobals();
  const uint64_t now   = Application::tickCount();
  const Vec2     j     = scene.jitter();

  Fsr2::Inputs in;
  in.color       = &sceneLinear;
  in.depth       = &zbuffer;
  in.velocity    = &gbufVelocity;
  in.display     = display;
  in.jitter      = Vec2(j.x*float(sceneLinear.w())*0.5f, j.y*float(sceneLinear.h())*0.5f);
  in.zNear       = camera.zNear();
  in.zFar        = camera.zFar();
  in.cotHalfFovY = std::abs(camera.projective().at(1,1));
  in.frameTimeMs = upscale.lastTick==0 ? 16.f : float(now-upscale.lastTick);
  in.reset       = upscale.output==nullptr;
  upscale.lastTick = now;

  const int32_t dlssArg = CommandLine::inst().dlss();
  if(dlssArg>=0 ? dlssArg>0 : settings.dlss) {
    Dlss::Inputs di;
    di.color       = in.color;
    di.depth       = in.depth;
    di.velocity    = in.velocity;
    di.display     = in.display;
    di.jitter      = in.jitter;
    di.frameTimeMs = in.frameTimeMs;
    di.reset       = in.reset;
    if(auto out = upscale.dlss.draw(cmd, scene, di)) {
      // the same contrast adaptive sharpening as TAA, FSR2 has its own
      auto& sharp = usesImage2d(upscale.sharpened, TextureFormat::RGBA16F, display);
      cmd.setDebugMarker("DLSS-sharpen");
      cmd.setFramebuffer({});
      cmd.setBinding(0, sharp);
      cmd.setBinding(1, *out, Sampler::nearest(ClampMode::ClampToEdge));
      cmd.setPipeline(shaders.taaSharpen);
      cmd.dispatchThreads(display);
      upscale.output = &sharp;
      return;
      }
    }
  upscale.output = &upscale.fsr2.draw(cmd, fId, scene, in);
  }

void Renderer::drawSMAA(Tempest::Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  if(smaa.area.isEmpty()) {
    auto& device = Resources::device();
    Pixmap area(AREATEX_WIDTH, AREATEX_HEIGHT, TextureFormat::RG8);
    std::memcpy(area.data(), areaTexBytes, AREATEX_SIZE);
    smaa.area = device.texture(area, false);

    Pixmap search(SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, TextureFormat::R8);
    std::memcpy(search.data(), searchTexBytes, SEARCHTEX_SIZE);
    smaa.search = device.texture(search, false);
    }

  // SMAA works on the tonemapped image, its thresholds expect display-encoded values
  const auto size    = sceneLinear.size();
  auto&      color   = usesAttachment(smaa.color,   hdrPeakRatio>0 ? TextureFormat::RGBA16F : TextureFormat::RGBA8, size);
  auto&      edges   = usesAttachment(smaa.edges,   TextureFormat::RG8,   size);
  auto&      weights = usesAttachment(smaa.weights, TextureFormat::RGBA8, size);
  const Vec4 metrics = Vec4(1.f/float(size.w), 1.f/float(size.h), float(size.w), float(size.h));

  drawTonemapping(color, cmd, wview);

  // the edge pass discards pixels without edges
  cmd.setFramebuffer({{edges, Vec4(), Tempest::Preserve}});
  cmd.setBinding(0, color, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPushData(metrics);
  cmd.setPipeline(shaders.smaaEdges[settings.aaPreset]);
  cmd.draw(nullptr, 0, 3);

  cmd.setFramebuffer({{weights, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, edges,       Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(1, smaa.area,   Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(2, smaa.search, Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setPushData(metrics);
  cmd.setPipeline(shaders.smaaWeights[settings.aaPreset]);
  cmd.draw(nullptr, 0, 3);

  cmd.setFramebuffer({{result, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, color,   Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(1, weights, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPushData(metrics);
  cmd.setPipeline(shaders.smaaBlend);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawFog(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  auto& scene = wview.sceneGlobals();

  switch(sky.quality) {
    case None:
    case VolumetricLQ: {
      cmd.setBinding(0, sky.fogLut3D, Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(1, sky.fogLut3D, Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(2, zbuffer, Sampler::nearest()); // NOTE: wanna here depthFetch from gles2
      cmd.setBinding(3, scene.uboGlobal[SceneGlobals::V_Main]);
      cmd.setPipeline(shaders.fog);
      break;
      }
    case VolumetricHQ: {
      cmd.setBinding(0, sky.fogLut3D,   Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(1, sky.fogLut3DMs, Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(2, zbuffer,        Sampler::nearest());
      cmd.setBinding(3, scene.uboGlobal[SceneGlobals::V_Main]);
      cmd.setBinding(4, sky.occlusionLut);
      if(settings.giMethod==GiMethod::Ddgi && settings.zCloudShadowScale && !ddgi.fog.isEmpty()) {
        cmd.setBinding(5, ddgi.fog, Sampler::bilinear(ClampMode::ClampToEdge));
        cmd.setPipeline(shaders.fog3dHQGi);
        } else {
        cmd.setPipeline(shaders.fog3dHQ);
        }
      break;
      }
    case Epipolar: {
      //cmd.setBinding(0, sky.fogLut3D,   Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
      cmd.setBinding(1, zbuffer,        Sampler::nearest());
      cmd.setBinding(2, vsm.fogDbg,     Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(3, epipolar.epipoles);
      cmd.setBinding(4, sky.fogLut3DMs, Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setPipeline(shaders.vsmFog);
      break;
      }
    case PathTrace:
      return;
    }
  cmd.draw(nullptr, 0, 3);

  if(sky.quality==VolumetricHQ && sky.sunShaftsActive) {
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, sky.sunShafts, Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.sunShafts);
    cmd.draw(nullptr, 0, 3);
    }
  if(sky.sunRaysActive) {
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, sky.sunRays, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setBinding(2, zbuffer,     Sampler::nearest());
    cmd.setPipeline(shaders.sunRays);
    cmd.draw(nullptr, 0, 3);
    }
  }

// The haze is the user's choice. Foggy weather is thick enough already
static float zoneFogStrength() {
  auto game = Gothic::inst().gameSession();
  return hazeOfSetting()*(1.f-0.7f*std::clamp(game->weather().fog(),0.f,1.f));
  }

static void adjustZoneFog(ZoneFog::Fog& fog, float k, const WorldView& wview) {
  fog.density2 *= k;
  fog.sky      *= std::min(k,1.f);
  // the fog zones of a desert: a thin pale sand, not a grey that fills its valleys
  if(const float dust = wview.backdrop()!=nullptr ? wview.backdrop()->dust() : 0.f; dust>0.f) {
    const float grey = 0.2125f*fog.color.x + 0.7154f*fog.color.y + 0.0721f*fog.color.z;
    fog.color    = fog.color + (Vec3(1.17f,1.01f,0.76f)*grey - fog.color)*dust;
    fog.density2 *= 1.f-0.85f*dust;
    fog.sky      *= 1.f-0.5f*dust;
    }
  }

// [PATCHES] localFog: the fog of the zones only where their boxes are, see zone_fog_local.frag
void Renderer::drawLocalZoneFog(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera, uint8_t fId) {
  auto&       zones = Gothic::inst().world()->zoneFog();
  const float k     = zoneFogStrength();
  if(k<=0.f)
    return;

  std::vector<ZoneFog::Box> box;
  zones.boxes(camera.originLwc(), ZoneFogMax, box);
  auto base = zones.everywhere();
  adjustZoneFog(base, k, wview);
  if(box.empty() && base.isEmpty())
    return;

  const float range = zones.colorRange();
  const float dust  = wview.backdrop()!=nullptr ? wview.backdrop()->dust() : 0.f;

  ZoneFogUbo ubo;
  ubo.base   = Vec4(base.color.x,base.color.y,base.color.z,base.density2);
  ubo.params = Vec4(base.sky, range, float(box.size()), 0);
  for(size_t i=0; i<box.size(); ++i) {
    auto& b = box[i];
    auto& z = ubo.zone[i];
    adjustZoneFog(b.fog, k, wview);
    z.centerInner = Vec4(b.center.x,b.center.y,b.center.z,b.inner);
    z.halfWeight  = Vec4(b.half.x,b.half.y,b.half.z,b.weight);
    z.color       = Vec4(b.fog.color.x,b.fog.color.y,b.fog.color.z,b.fog.density2);
    z.sky         = Vec4(b.fog.sky, b.skyDensity2*k*(1.f-0.85f*dust), 0, 0);
    }

  auto& buf = zoneFogUbo[fId];
  if(buf.isEmpty())
    buf = Resources::device().ubo(ubo); else
    buf.update(&ubo);

  cmd.setDebugMarker("Zone fog");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer, Sampler::nearest());
  cmd.setBinding(2, gbufDiffuse, Sampler::nearest());
  cmd.setBinding(3, buf);
  cmd.setPipeline(shaders.zoneFogLocal);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawZoneFog(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera, uint8_t fId) {
  auto world = Gothic::inst().world();
  auto game  = Gothic::inst().gameSession();
  if(world==nullptr || game==nullptr || camera.isInWater())
    return;

  if(Gothic::settingsGetI("PATCHES","localFog")!=0) {
    drawLocalZoneFog(cmd, wview, camera, fId);
    return;
    }

  auto fog = world->zoneFog().at(camera.originLwc());
  adjustZoneFog(fog, zoneFogStrength(), wview);
  if(fog.isEmpty())
    return;

  struct Push {
    Vec4  colorDensity2;
    float sky = 0;
    } push;
  push.colorDensity2 = Vec4(fog.color.x,fog.color.y,fog.color.z,fog.density2);
  push.sky           = fog.sky;

  cmd.setDebugMarker("Zone fog");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer, Sampler::nearest());
  cmd.setBinding(2, gbufDiffuse, Sampler::nearest());
  cmd.setPushData(push);
  cmd.setPipeline(shaders.zoneFog);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawLowFog(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  auto& scene = wview.sceneGlobals();
  if(camera.isInWater() || sky.quality==PathTrace || !scene.hasLevels() ||
     (scene.groundFog()<=0.f && scene.lowClouds()<=0.f))
    return;

  // marched at half the resolution, then laid over the picture by the depth of each pixel
  auto& half = usesAttachment(sky.lowFog, TextureFormat::RGBA16F, uint32_t(zbuffer.w()+1)/2, uint32_t(zbuffer.h()+1)/2);
  cmd.setDebugMarker("Low fog");
  cmd.setFramebuffer({{half, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer, Sampler::nearest());
  cmd.setBinding(2, scene.levelTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(3, sky.viewLut, sky.sampler);
  cmd.setPipeline(shaders.lowFog);
  cmd.draw(nullptr, 0, 3);

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setDebugMarker("Low fog apply");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer, Sampler::nearest());
  cmd.setBinding(2, textureCast<const Texture2d&>(half), Sampler::nearest());
  cmd.setPipeline(shaders.lowFogApply);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawSteam(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  auto& scene = wview.sceneGlobals();
  if(camera.isInWater() || sky.quality==PathTrace || scene.steam()<=0.f || !isLandWet())
    return;

  cmd.setDebugMarker("Steam");
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, scene.roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(2, zbuffer, Sampler::nearest());
  cmd.setBinding(3, gbufDiffuse, Sampler::nearest());
  cmd.setPipeline(shaders.steam);
  // a wisp per cell of the grid around the camera, SteamGrid of shader/sky/steam.glsl to a side
  cmd.draw(nullptr, 0, 6, 0, 80*80);
  }

void Renderer::drawHeatHaze(Encoder<CommandBuffer>& cmd, uint8_t fId, const WorldView& wview) {
  auto& src = heatHaze.sources;
  if((src.empty() && heatHaze.ground<=0) || !Resources::device().properties().hasSamplerFormat(zBufferFormat))
    return;

  // the columns read the picture as it was before any of them
  auto& scene = usesAttachment(heat.scene, TextureFormat::R11G11B10UF, sceneLinear.size());
  cmd.setDebugMarker("Heat haze");
  cmd.setFramebuffer({{scene, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, sceneLinear, Sampler::nearest());
  cmd.setPipeline(shaders.copy);
  cmd.draw(nullptr, 0, 3);

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  if(heatHaze.ground>0) {
    // the ground far away, under the columns over fires
    auto& g = wview.sceneGlobals();
    cmd.setDebugMarker("Heat of the ground");
    cmd.setBinding(0, g.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, scene,         Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setBinding(2, zbuffer,       Sampler::nearest (ClampMode::ClampToEdge));
    cmd.setBinding(3, g.roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setPushData(heatHaze.ground);
    cmd.setPipeline(shaders.heatGround);
    cmd.draw(nullptr, 0, 3);
    }
  if(src.empty())
    return;

  auto& ssbo = heat.sources[fId];
  if(ssbo.isEmpty())
    ssbo = Resources::device().ssbo(BufferHeap::Upload, Tempest::Uninitialized, HeatHaze::MaxSources*sizeof(HeatHaze::Source));
  ssbo.update(src.data(), 0, src.size()*sizeof(src[0]));
  cmd.setDebugMarker("Heat haze");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, ssbo);
  cmd.setBinding(2, scene,   Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(3, zbuffer, Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setPipeline(shaders.heatHaze);
  cmd.draw(nullptr, 0, 36, 0, src.size());
  }

void Renderer::stepFire(Encoder<CommandBuffer>& cmd, size_t id) {
  const auto& s = realFire.sim[id];
  auto&       g = fire.grid[id];

  const uint32_t w = RealFire::GridX, h = RealFire::GridY, d = RealFire::GridZ;
  for(int i=0; i<2; ++i) {
    usesImage3d(g.velocity[i], TextureFormat::RGBA16F, w, h, d);
    usesImage3d(g.heat[i],     TextureFormat::RGBA16F, w, h, d);
    usesImage3d(g.pressure[i], TextureFormat::R32F,    w, h, d);
    }
  usesImage3d(g.aux, TextureFormat::RGBA16F, w, h, d);

  struct Push {
    Vec4     shiftDt;
    Vec4     windCell;
    Vec4     source;
    Vec4     gas;
    Vec4     shape;
    Vec4     shape2;
    } push;
  const Vec3 shift = s.shift*(1.f/s.cell);
  push.shiftDt  = Vec4(shift.x, shift.y, shift.z, s.step);
  push.windCell = Vec4(s.wind.x, s.wind.y, s.wind.z, s.cell);
  push.source   = Vec4(s.source.x, s.source.y, s.source.z, s.radius);
  push.gas      = Vec4(s.buoyancy, s.cooling, s.speed, realFire.time + float(id)*17.3f);
  push.shape    = Vec4(s.reset ? 1.f : 0.f, s.confinement, s.patchy, s.spots);
  push.shape2   = Vec4(s.maxDrift, s.stir, 0, 0);

  const auto    smp = Sampler::bilinear(ClampMode::ClampToEdge);
  const uint8_t a   = g.now, b = uint8_t(1-g.now);

  cmd.setBinding(0, g.velocity[a], smp);
  cmd.setBinding(1, g.heat[a],     smp);
  cmd.setBinding(2, fire.noise,    Sampler::bilinear());
  cmd.setBinding(3, g.velocity[b]);
  cmd.setBinding(4, g.heat[b]);
  cmd.setPushData(push);
  cmd.setPipeline(shaders.fireAdvect);
  cmd.dispatchThreads(w, h, d);

  cmd.setBinding(0, g.velocity[b], smp);
  cmd.setBinding(1, g.aux);
  cmd.setPushData(push);
  cmd.setPipeline(shaders.fireCurl);
  cmd.dispatchThreads(w, h, d);

  cmd.setBinding(0, g.velocity[b], smp);
  cmd.setBinding(1, g.aux,         smp);
  cmd.setBinding(2, g.heat[b],     smp);
  cmd.setBinding(3, g.velocity[a]);
  cmd.setPushData(push);
  cmd.setPipeline(shaders.fireForce);
  cmd.dispatchThreads(w, h, d);

  cmd.setBinding(0, g.velocity[a], smp);
  cmd.setBinding(1, g.aux);
  cmd.setPushData(push);
  cmd.setPipeline(shaders.fireDiverge);
  cmd.dispatchThreads(w, h, d);

  // the pressure of the step before is a good start; an even number of rounds ends where it began
  const int rounds = 16;
  for(int i=0; i<rounds; ++i) {
    push.shape.x = (s.reset && i==0) ? 1.f : 0.f;
    cmd.setBinding(0, g.aux,             smp);
    cmd.setBinding(1, g.pressure[i%2],   smp);
    cmd.setBinding(2, g.pressure[1-i%2]);
    cmd.setPushData(push);
    cmd.setPipeline(shaders.fireJacobi);
    cmd.dispatchThreads(w, h, d);
    }

  cmd.setBinding(0, g.velocity[a], smp);
  cmd.setBinding(1, g.pressure[0], smp);
  cmd.setBinding(2, g.velocity[b]);
  cmd.setPushData(push);
  cmd.setPipeline(shaders.fireProject);
  cmd.dispatchThreads(w, h, d);
  g.now = b;
  }

// what the panes of windows need of the flames: the noise, and the list of all flames with an end mark
void Renderer::prepareFire(Encoder<CommandBuffer>& cmd, uint8_t fId) {
  auto& noise = usesImage3d(fire.noise, TextureFormat::RGBA8, 64, 64, 64);
  if(!fire.noiseReady) {
    cmd.setFramebuffer({});
    cmd.setDebugMarker("Fire noise");
    cmd.setBinding(0, noise);
    cmd.setPipeline(shaders.fireNoise);
    cmd.dispatchThreads(64, 64, 64);
    fire.noiseReady = true;
    }
  auto& ssbo = fire.seen[fId];
  if(ssbo.isEmpty())
    ssbo = Resources::device().ssbo(BufferHeap::Upload, Tempest::Uninitialized, (RealFire::MaxFlames+1)*sizeof(RealFire::Instance));
  auto& src = realFire.seen;
  const size_t count = std::min(src.size(), RealFire::MaxFlames);
  if(count>0)
    ssbo.update(src.data(), 0, count*sizeof(src[0]));
  RealFire::Instance end;
  ssbo.update(&end, count*sizeof(end), sizeof(end));
  }

void Renderer::drawFire(Encoder<CommandBuffer>& cmd, uint8_t fId, const WorldView& wview) {
  auto& src = realFire.instances;
  if(src.empty())
    return;

  cmd.setFramebuffer({});
  auto& noise = usesImage3d(fire.noise, TextureFormat::RGBA8, 64, 64, 64);
  if(!fire.noiseReady) {
    cmd.setDebugMarker("Fire noise");
    cmd.setBinding(0, noise);
    cmd.setPipeline(shaders.fireNoise);
    cmd.dispatchThreads(64, 64, 64);
    fire.noiseReady = true;
    }

  if(settings.realFire>=2) {
    cmd.setDebugMarker("Fire flow");
    for(size_t i=0; i<RealFire::MaxSims; ++i) {
      // the three textures of the march are bound whether in use or not
      usesImage3d(fire.grid[i].heat[fire.grid[i].now], TextureFormat::RGBA16F,
                  RealFire::GridX, RealFire::GridY, RealFire::GridZ);
      if(realFire.sim[i].active && realFire.sim[i].due)
        stepFire(cmd, i);
      }
    }

  auto& ssbo = fire.instances[fId];
  if(ssbo.isEmpty())
    ssbo = Resources::device().ssbo(BufferHeap::Upload, Tempest::Uninitialized, RealFire::MaxFlames*sizeof(RealFire::Instance));
  ssbo.update(src.data(), 0, src.size()*sizeof(src[0]));

  cmd.setDebugMarker("Fire");
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, ssbo);
  cmd.setBinding(2, zbuffer, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(3, noise,   Sampler::bilinear());
  for(size_t i=0; i<RealFire::MaxSims; ++i) {
    auto& g = fire.grid[i];
    // without a grid the noise stands in, no flame reads it
    cmd.setBinding(4+i, g.heat[g.now].isEmpty() ? noise : g.heat[g.now], Sampler::bilinear(ClampMode::ClampToEdge));
    }
  cmd.setPipeline(shaders.fire);
  cmd.draw(nullptr, 0, 36, 0, src.size());
  }

void Renderer::drawBeacons(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  auto world = Gothic::inst().world();
  if(world==nullptr)
    return;
  static std::vector<Fires::Beacon> list;
  world->fires().beacons(list);
  if(list.empty())
    return;

  struct Push {
    Tempest::Vec3 pos;
    float         level    = 0;
    float         fadeNear = 0;
    float         fadeFar  = 0;
    };
  // the particles of a flame end at PfxObjects::range, the glow takes over before
  const float range = PfxObjects::range();

  cmd.setDebugMarker("Beacons");
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Preserve, Tempest::Preserve});
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setPipeline(Shaders::inst().beacon);
  for(auto& i:list) {
    Push push{i.pos, i.level, 0.5f*range, 0.9f*range};
    cmd.setPushData(push);
    cmd.draw(nullptr, 0, 6);
    }
  }

void Renderer::drawSunMoon(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  drawSunMoon(cmd, wview, false);
  drawSunMoon(cmd, wview, true);
  }

void Renderer::drawSunMoon(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview, bool isSun) {
  auto& scene = wview.sceneGlobals();
  auto& sun   = wview.sky().sunLight();
  auto  m     = scene.viewProject();
  auto  d     = sun.dir();

  if(!isSun) {
    d = wview.sky().moonDirection();
    }

  auto  dx = d;
  float w  = 0;
  m.project(dx.x, dx.y, dx.z, w);

  if(dx.z<=0)
    return;

  struct Push {
    Tempest::Vec2      pos;
    Tempest::Vec2      size;
    Tempest::Vec3      sunDir;
    float              GSunIntensity = 0;
    Tempest::Matrix4x4 viewProjectInv;
    uint32_t           isSun = 0;
    float              moonPhase = 0.5f;
    float              dayMoon   = 0;
    float              toSunX    = 1; // on screen, from the moon towards the sun
    float              toSunY    = 0;
    } push;
  push.pos     = Vec2(dx.x,dx.y)/dx.z;
  push.size.x  = 2.f/float(zbuffer.w());
  push.size.y  = 2.f/float(zbuffer.h());

  const float GSunIntensity  = wview.sky().sunIntensity();
  const float GMoonIntensity = wview.sky().moonIntensity();

  const float scale          = internalResolutionScale();
  const float sunSize        = settings.sunSize  * scale;
  const float moonSize       = settings.moonSize * scale;
  const float intencity      = isSun ? 0.07f : 0.4f;

  push.size          *= isSun ? sunSize : (moonSize*0.25f);
  push.GSunIntensity  = isSun ? (GSunIntensity*intencity) : (GMoonIntensity*intencity);
  push.isSun          = isSun ? 1 : 0;
  push.moonPhase      = wview.sky().moonPhase();
  push.dayMoon        = !isSun && Gothic::settingsGetI("PATCHES","moonPhases")!=0 ? 1.f : 0.f;
  push.sunDir         = d;
  if(!isSun) {
    // the lit side of the moon faces the sun: a step from the moon along the sky towards it, as seen on screen
    const Vec3 toSun = sun.dir() - d*Vec3::dotProduct(sun.dir(),d);
    push.toSunX = push.moonPhase<0.5f ? 1.f : -1.f; // new and full moon have no side to speak of
    if(toSun.length()>0.01f) {
      auto  nx = d + Vec3::normalize(toSun)*0.01f;
      float nw = 0;
      m.project(nx.x, nx.y, nx.z, nw);
      const Vec2 step = Vec2((nx.x/nx.z - dx.x/dx.z)*float(zbuffer.w()), (nx.y/nx.z - dx.y/dx.z)*float(zbuffer.h()));
      const float len = std::sqrt(step.x*step.x + step.y*step.y);
      if(nx.z>0 && len>0) {
        push.toSunX = step.x/len;
        push.toSunY = step.y/len;
        }
      }
    }
  push.viewProjectInv = scene.viewProjectLwcInv();

  // HACK
  if(isSun) {
    float day = sun.dir().y;
    float stp = linearstep(-0.07f, 0.03f, day);
    push.GSunIntensity *= stp*stp*4.f;
    } else {
    push.GSunIntensity *= wview.sky().isNight();
    }
  // push.GSunIntensity *= exposure;

  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, isSun ? wview.sky().sunImage() : wview.sky().moonImage());
  cmd.setBinding(2, sky.transLut, sky.sampler);
  if(sky.clouds3dActive && !sky.clouds3d.isEmpty())
    cmd.setBinding(3, sky.cloudsHistory[sky.cloudsCurrent], Sampler::bilinear(ClampMode::ClampToEdge)); else
    cmd.setBinding(3, Resources::fallbackBlack(), Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPushData(push);
  cmd.setPipeline(shaders.sun);
  cmd.draw(nullptr, 0, 6);
  }

void Renderer::drawSwRT(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  if(!settings.swrtEnabled)
    return;

  const auto& scene     = wview.sceneGlobals();
  const auto& bvh       = wview.landscape().bvh();
  const auto  originLwc = scene.originLwc;
  if(bvh.isEmpty())
    return;

  if(swrt.outputImage.size()!=zbuffer.size()) {
    Resources::recycle(std::move(swrt.outputImage));
    auto& device = Resources::device();
    // swrt.outputImage = device.image2d(TextureFormat::R32U, zbuffer.size());
    swrt.outputImage = device.image2d(TextureFormat::RGBA8, zbuffer.size());
    }

  cmd.setFramebuffer({});
  cmd.setDebugMarker("Raytracing");
  //cmd.setPipeline(shaders.swRaytracing8);
  cmd.setPipeline(shaders.swRaytracing);
  cmd.setPushData(&originLwc, sizeof(originLwc));
  cmd.setBinding(0, swrt.outputImage);
  cmd.setBinding(1, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(2, gbufDiffuse);
  cmd.setBinding(3, gbufNormal);
  cmd.setBinding(4, zbuffer);
  cmd.setBinding(5, bvh);

  cmd.dispatchThreads(swrt.outputImage.size());
  }

void Renderer::stashSceneAux(Encoder<CommandBuffer>& cmd) {
  auto& device = Resources::device();
  if(!device.properties().hasSamplerFormat(zBufferFormat))
    return;
  cmd.setFramebuffer({{sceneOpaque, Tempest::Discard, Tempest::Preserve}, {sceneDepth, Tempest::Discard, Tempest::Preserve}});
  cmd.setDebugMarker("Stash scene");
  cmd.setBinding(0, sceneLinear,Sampler::nearest());
  cmd.setBinding(1, zbuffer,    Sampler::nearest());
  cmd.setPipeline(shaders.stash);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawVsmDbg(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  static bool enable = false;
  if(!enable || settings.shadowMethod!=ShadowMethod::VirtualShadowMap)
    return;

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setDebugMarker("VSM-dbg");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
  cmd.setBinding(2, gbufNormal,  Sampler::nearest());
  cmd.setBinding(3, zbuffer,     Sampler::nearest());
  cmd.setBinding(4, vsm.pageTbl);
  cmd.setBinding(6, vsm.pageData);
  cmd.setBinding(8, wview.sceneGlobals().vsmDbg);
  cmd.setPushData(&settings.vsmMipBias, sizeof(settings.vsmMipBias));
  cmd.setPipeline(shaders.vsmDbg);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawDbgCounters(Encoder<CommandBuffer>& cmd) {
  static bool enable = true;
  if(!enable)
    return;

  const bool showSurfels = settings.giMethod == GiMethod::IrrC && settings.zCloudShadowScale;
  const bool showVsm     = settings.shadowMethod == ShadowMethod::VirtualShadowMap;
  if(!showSurfels && !showVsm)
    return;

  shaders.waitCompiler();

  auto drawNumber = [&cmd](Vec2 origin, uint32_t wordOffset) {
    struct Push {
      Vec2     origin;
      uint32_t wordOffset;
      } push = {origin, wordOffset};
    cmd.setPushData(push);
    cmd.draw(nullptr, 0, 3);
    };

  const auto sz = sceneLinear.size();
  cmd.setDebugMarker("Debug counters");
  cmd.setScissor(0, 0, std::min(showVsm && showSurfels ? 200 : 100, sz.w), std::min(showVsm ? 212 : 132, sz.h));
  cmd.setPipeline(shaders.drawDbgNumber);
  if(showVsm) {
    cmd.setBinding(0, vsm.pageList);
    // VsmHeader has 16 mip counts and 16 ivec4 bounds before pageOmniCount.
    drawNumber({100, 100}, 0);             // pageCount
    drawNumber({100, 150}, 4 + 16 + 16*4); // pageOmniCount
    drawNumber({100, 200}, 1);             // meshletCount
    }
  if(showSurfels) {
    cmd.setBinding(0, surf.surfels);
    const float x = showVsm ? 200.5f : 100.5f;
    // The ambient shader used integer fragment coordinates.
    drawNumber({x, 100.5f}, 0); // SurfHeader::count
    drawNumber({x, 120.5f}, 3); // SurfHeader::added
    }
  cmd.setScissor(0, 0, sz.w, sz.h);
  }

void Renderer::drawSwrDbg(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  static bool enable = true;
  if(!enable || !settings.swrEnabled)
    return;

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setDebugMarker("SWR-dbg");
  cmd.setBinding(0, swr.outputImage);
  cmd.setBinding(1, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(2, gbufDiffuse, Sampler::nearest());
  cmd.setBinding(3, gbufNormal,  Sampler::nearest());
  cmd.setBinding(4, zbuffer,     Sampler::nearest());
  cmd.setPipeline(shaders.swRenderingDbg);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawRtsmDbg(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  static bool enable = false;
  if(!enable || settings.shadowMethod!=ShadowMethod::SoftwareRayTracing)
    return;

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setDebugMarker("RTSM-dbg");
#if 1
  cmd.setBinding(0, rtsm.dbg32);
#else
  cmd.setBinding(0, rtsm.primBins);
  cmd.setBinding(1, rtsm.posList);
  cmd.setBinding(2, rtsm.pages);
#endif
  cmd.setPipeline(shaders.rtsmDbg);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawHashDbg(Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  static bool enable = true;
  if(!enable)
    return;

  auto& scene = wview.sceneGlobals();

  struct Push {
    Vec3 originLwc;
    } push;
  push.originLwc = scene.originLwc;

  cmd.setDebugMarker("Hash-dbg");
  cmd.setPushData(push);
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(2, gbufNormal);
  cmd.setBinding(3, zbuffer);

  cmd.setFramebuffer({{result, Tempest::Preserve, Tempest::Preserve}});
  cmd.setPipeline(shaders.hashDbg);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawLightTreeDbg(Attachment& result, Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  static bool enable = false;
  if(!enable)
    return;

  auto& scene = wview.sceneGlobals();

  struct Push {
    Vec3 originLwc;
    } push;
  push.originLwc = scene.originLwc;

  cmd.setDebugMarker("LightTree-dbg");
  cmd.setPushData(push);
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gbufNormal);
  cmd.setBinding(2, zbuffer);
  cmd.setBinding(3, lightsTree.bvh);

  cmd.setFramebuffer({{result, Tempest::Preserve, Tempest::Preserve}});
  cmd.setPipeline(shaders.lightsTreeDbg);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawHiZ(Encoder<CommandBuffer>& cmd, WorldView& view) {
  cmd.setDebugMarker("HiZ-occluders");
  cmd.setFramebuffer({}, {zbuffer, 1.f, Tempest::Preserve});
  view.drawHiZ(cmd);
  }

void Renderer::buildHiZ(Tempest::Encoder<Tempest::CommandBuffer>& cmd) {
  assert(hiz.hiZ.w()<=128 && hiz.hiZ.h()<=128); // shader limitation

  cmd.setDebugMarker("HiZ-mip");
  cmd.setFramebuffer({});
  cmd.setBinding(0, zbuffer, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(1, hiz.hiZ);
  cmd.setPipeline(shaders.hiZPot);
  cmd.dispatch(size_t(hiz.hiZ.w()), size_t(hiz.hiZ.h()));

  const uint32_t maxBind = 8, mip = hiz.hiZ.mipCount();
  const auto     wgSz = shaders.hiZMip.workGroupSize();
  const int      wgW  = std::max(std::max(hiz.hiZ.w()/2, 1) / wgSz.x, 1);
  const int      wgH  = std::max(std::max(hiz.hiZ.h()/2, 1) / wgSz.y, 1);
  struct Push {
    uint32_t numGroups;
    uint32_t mip;
    } push = {};
  push.numGroups = uint32_t(wgW * wgH);
  push.mip       = mip;

  cmd.setBinding(0, hiz.counter);
  for(uint32_t i=0; i<maxBind; ++i)
    cmd.setBinding(1+i, hiz.hiZ, Sampler::nearest(), std::min(i, mip-1));
  cmd.setPushData(push);
  cmd.setPipeline(shaders.hiZMip);
  //cmd.dispatchThreads(std::max(uint32_t(hiz.hiZ.w())/2u, 1u), std::max(uint32_t(hiz.hiZ.h())/2u, 1u));
  cmd.dispatch(size_t(wgW), size_t(wgH));
  }

void Renderer::drawVsm(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  if(settings.shadowMethod!=ShadowMethod::VirtualShadowMap)
    return;

  static bool omniLights = true;
  const bool doVirtualFog = sky.quality!=VolumetricLQ && sky.quality!=PathTrace;

  auto& scene      = wview.sceneGlobals();
  auto& sceneUbo   = scene.uboGlobal[SceneGlobals::V_Main];
  auto& lightsSsbo = wview.lights().lightsSsbo();

  auto& vsmDbg   = usesImage2d(vsm.vsmDbg,   TextureFormat::R32U, zbuffer.size());
  auto& pageTbl  = usesImage3d(vsm.pageTbl,  TextureFormat::R32U, 32, 32, 16);
  auto& pageHiZ  = usesImage3d(vsm.pageHiZ,  TextureFormat::R32U, 32, 32, 16);
  auto& pageData = usesZBuffer(vsm.pageData, shadowFormat,        8192, 8192);

  auto  pageCount   = uint32_t(vsm.pageData.w()/VSM_PAGE_SIZE) * uint32_t(vsm.pageData.h()/VSM_PAGE_SIZE);
  auto& pageList    = usesSsbo(vsm.pageList,    shaders.vsmClear.sizeofBuffer(0, pageCount));
  auto& pageListTmp = usesSsbo(vsm.pageListTmp, shaders.vsmAllocPages.sizeofBuffer(3, pageCount));

  const uint32_t lightsTotal  = omniLights ? uint32_t(wview.lights().size()) : 0;
  const size_t   numOmniPages = lightsTotal*6;
  auto& pageTblOmni   = usesSsbo(vsm.pageTblOmni,   shaders.vsmClearOmni.sizeofBuffer(0, numOmniPages));
  auto& visibleLights = usesSsbo(vsm.visibleLights, shaders.vsmClearOmni.sizeofBuffer(1, lightsTotal ));

  wview.setVirtualShadowMap(true, pageData, pageTbl, pageHiZ, pageList);

  cmd.setFramebuffer({});
  cmd.setDebugMarker("VSM-pages");
  cmd.setBinding(0, pageList);
  cmd.setBinding(1, pageTbl);
  cmd.setBinding(2, pageHiZ);
  cmd.setPipeline(shaders.vsmClear);
  cmd.dispatchThreads(size_t(pageTbl.w()), size_t(pageTbl.h()), size_t(pageTbl.d()));

  if(omniLights) {
    cmd.setBinding(0, pageTblOmni);
    cmd.setBinding(1, visibleLights);
    cmd.setPipeline(shaders.vsmClearOmni);
    cmd.dispatchThreads(numOmniPages);

    struct Push { float znear; uint32_t lightsTotal; } push = {};
    push.znear       = scene.znear;
    push.lightsTotal = lightsTotal;
    cmd.setBinding(0, sceneUbo);
    cmd.setBinding(1, lightsSsbo);
    cmd.setBinding(2, visibleLights);
    cmd.setBinding(3, *scene.hiZ);
    cmd.setPushData(push);
    cmd.setPipeline(shaders.vsmCullLights);
    cmd.dispatchThreads(wview.lights().size());
    }

  {
    cmd.setBinding(0, sceneUbo);
    cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
    cmd.setBinding(2, gbufNormal,  Sampler::nearest());
    cmd.setBinding(3, zbuffer,     Sampler::nearest());
    cmd.setBinding(4, pageTbl);
    cmd.setBinding(5, pageHiZ);
    cmd.setPushData(settings.vsmMipBias);
    cmd.setPipeline(shaders.vsmMarkPages);
    cmd.dispatchThreads(zbuffer.size());
    }

  if(omniLights) {
    struct Push { Vec3 originLwc; float znear; float vsmMipBias; } push = {};
    push.originLwc  = scene.originLwc;
    push.znear      = scene.znear;
    push.vsmMipBias = settings.vsmMipBias;
    cmd.setBinding(0, sceneUbo);
    cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
    cmd.setBinding(2, gbufNormal,  Sampler::nearest());
    cmd.setBinding(3, zbuffer,     Sampler::nearest());
    cmd.setBinding(4, lightsSsbo);
    cmd.setBinding(5, visibleLights);
    cmd.setBinding(6, pageTblOmni);
    cmd.setBinding(7, vsmDbg);
    cmd.setPushData(&push, sizeof(push));
    cmd.setPipeline(shaders.vsmMarkOmniPages);
    cmd.dispatchThreads(zbuffer.size());

    cmd.setBinding(0, pageTblOmni);
    cmd.setPushData(&lightsTotal, sizeof(lightsTotal));
    cmd.setPipeline(shaders.vsmPostprocessOmni);
    cmd.dispatchThreads(wview.lights().size());
    }

  // sky&fog
  if(doVirtualFog) {
    cmd.setDebugMarker("VSM-pages-epipolar");
    cmd.setBinding(0, epipolar.epTrace);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, epipolar.epipoles);
    cmd.setBinding(3, pageTbl);
    cmd.setBinding(4, pageHiZ);
    cmd.setPipeline(shaders.vsmFogPages);
    cmd.dispatchThreads(epipolar.epTrace.size());
    }

  cmd.setDebugMarker("VSM-pages-alloc");
  if(true) {
    // clump
    cmd.setBinding(0, pageList);
    cmd.setBinding(1, pageTbl);
    cmd.setPipeline(shaders.vsmClumpPages);
    cmd.dispatchThreads(size_t(pageTbl.w()), size_t(pageTbl.h()), size_t(pageTbl.d()));
    }

  cmd.setBinding(0, pageList);
  cmd.setBinding(1, pageTbl);
  cmd.setBinding(2, pageTblOmni);
  cmd.setBinding(3, pageListTmp);
  cmd.setBinding(4, scene.vsmDbg);
  // list
  cmd.setPipeline(shaders.vsmListPages);
  if(omniLights)
    cmd.dispatch(size_t(pageTbl.d() + 1)); else
    cmd.dispatch(size_t(pageTbl.d()));

  cmd.setPipeline(shaders.vsmAllocPages);
  cmd.dispatch(1);

  // hor-merge
  cmd.setPipeline(shaders.vsmMergePages);
  cmd.dispatch(1);

  cmd.setDebugMarker("VSM-visibility");
  wview.visibilityVsm(cmd);

  cmd.setDebugMarker("VSM-rendering");
  cmd.setFramebuffer({}, {pageData, 0.f, Tempest::Preserve});
  wview.drawVsm(cmd);
  }

void Renderer::sizeRtsmScratch(uint8_t fId) {
  if(settings.shadowMethod!=ShadowMethod::SoftwareRayTracing || !rtsm.usagePending[fId])
    return;
  // this frame slot's fence has passed, the counts are ready
  uint32_t used[2] = {};
  Resources::device().readBytes(rtsm.usage[fId], used, sizeof(used));
  rtsm.usagePending[fId] = false;

  const size_t need  = size_t(std::max(used[0],used[1]))*sizeof(uint32_t);
  const size_t limit = std::min<size_t>(512*1024*1024, Resources::device().properties().ssbo.maxRange);
  if(need<=rtsm.scratchSize || rtsm.scratchSize>=limit)
    return;
  // a quarter of room on top, to not grow with every step of the camera
  const size_t step = 32*1024*1024;
  rtsm.scratchSize = std::min(limit, (need + need/4 + step-1)/step*step);
  Log::i("RTSM: shadow buffer grown to ", rtsm.scratchSize/(1024*1024), " MB, asked for ", need/(1024*1024), " MB");
  }

void Renderer::readRtsmScratch(Encoder<CommandBuffer>& cmd, uint8_t fId, uint32_t slot) {
  if(settings.shadowMethod!=ShadowMethod::SoftwareRayTracing)
    return;
#if defined(__ANDROID__)
  // reading back from the GPU crashed a Mali once, see checkHoles; the buffer stays at its first size there
  return;
#endif
  auto& b = rtsm.usage[fId];
  if(slot==0) {
    const uint32_t zero[2] = {};
    if(b.isEmpty())
      b = Resources::device().ssbo(BufferHeap::Readback, zero, sizeof(zero));
    else
      b.update(zero, 0, sizeof(zero));
    }
  cmd.setFramebuffer({});
  cmd.setPushData(&slot, sizeof(slot));
  cmd.setBinding(0, rtsm.posList);
  cmd.setBinding(1, b);
  cmd.setPipeline(shaders.rtsmUsage);
  cmd.dispatch(1);
  rtsm.usagePending[fId] = true;
  }

void Renderer::drawRtsm(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  if(settings.shadowMethod!=ShadowMethod::SoftwareRayTracing)
    return;

  const int RTSM_BIN_SIZE   = 32;
  const int RTSM_SMALL_TILE = 32;
  const int RTSM_LARGE_TILE = 128;

  const auto& shaders      = Shaders::inst();
  const auto& scene        = wview.sceneGlobals();
  const auto& clusters     = wview.clusters();
  const auto& drawCmd      = wview.drawCommands();
  const auto& buckets      = wview.drawBuckets();
  const auto& instanceSsbo = wview.instanceSsbo();
  const auto& sceneUbo     = scene.uboGlobal[SceneGlobals::V_Vsm];

  const auto largeTiles  = tileCount(scene.zbuffer->size(), RTSM_LARGE_TILE);
  const auto smallTiles  = tileCount(scene.zbuffer->size(), RTSM_SMALL_TILE);
  const auto binTiles    = tileCount(scene.zbuffer->size(), RTSM_BIN_SIZE);
  const auto maxMeshlets = drawCmd.maxMeshlets();

  // alloc resources
  auto& posList     = usesScratch(rtsm.posList,     rtsm.scratchSize);
  auto& outputImage = usesImage2d(rtsm.outputImage, TextureFormat::R8, zbuffer.size());
  auto& pages       = usesImage3d(rtsm.pages,       TextureFormat::R32U, 32, 32, 16);
  auto& meshTiles   = usesImage2d(rtsm.meshTiles,   TextureFormat::RG32U, smallTiles);
  auto& primTiles   = usesImage2d(rtsm.primTiles,   TextureFormat::RG32U, binTiles);
  auto& visList     = usesSsbo   (rtsm.visList,     shaders.rtsmClear.sizeofBuffer(1, maxMeshlets));

  auto& dbg32       = usesImage2d(rtsm.dbg32, TextureFormat::R32U, tileCount(zbuffer.size(), 32));
  auto& dbg16       = usesImage2d(rtsm.dbg16, TextureFormat::R32U, tileCount(zbuffer.size(), 16));

  cmd.setDebugMarker("RTSM-rendering");
  cmd.setFramebuffer({});

  // clear
  {
    cmd.setBinding(0, pages);
    cmd.setBinding(1, visList);
    cmd.setBinding(2, posList);

    cmd.setPipeline(shaders.rtsmClear);
    cmd.dispatchThreads(size_t(pages.w()), size_t(pages.h()), size_t(pages.d()));
  }

  // global cull
  {
    struct Push { uint32_t meshletCount; } push = {};
    push.meshletCount = uint32_t(clusters.size());
    cmd.setPushData(push);

    /*
    if(sky.quality==VolumetricHQ) {
      cmd.setBinding(0, epipolar.epTrace);
      cmd.setBinding(1, sceneUbo);
      cmd.setBinding(2, epipolar.epipoles);
      cmd.setBinding(3, pages);
      cmd.setPipeline(shaders.rtsmFogPages);
      cmd.dispatchThreads(epipolar.epTrace.size());
      }
    */

    cmd.setBinding(0, outputImage);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufDiffuse);
    cmd.setBinding(3, gbufNormal);
    cmd.setBinding(4, zbuffer);
    cmd.setBinding(5, clusters.ssbo());
    cmd.setBinding(6, visList);
    cmd.setBinding(7, pages);

    cmd.setPipeline(shaders.rtsmPages);
    cmd.dispatchThreads(scene.zbuffer->size());

    cmd.setBinding(0, pages);
    cmd.setPipeline(shaders.rtsmHiZ);
    cmd.dispatch(1);

    cmd.setBinding(7, posList);
    cmd.setPipeline(shaders.rtsmCulling);
    cmd.dispatchThreads(push.meshletCount);
  }

  // position
  {
    struct Push { Vec3 originLwc; } push = {};
    push.originLwc = scene.originLwc;

    cmd.setPushData(push);
    cmd.setBinding(0, posList);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, visList);

    cmd.setBinding(5,  clusters.ssbo());
    cmd.setBinding(6,  instanceSsbo);
    cmd.setBinding(7,  buckets.ssbo());
    cmd.setBinding(8,  buckets.ibo());
    cmd.setBinding(9,  buckets.vbo());
    cmd.setBinding(10, buckets.morphId());
    cmd.setBinding(11, buckets.morph());

    cmd.setPipeline(shaders.rtsmPosition);
    cmd.dispatchIndirect(visList,0);
  }

  // binning
  {
    cmd.setBinding(0, outputImage);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, meshTiles);
    cmd.setBinding(6, primTiles);
    cmd.setBinding(9, dbg32);

    // meshlets
    cmd.setPipeline(shaders.rtsmMeshletCull);
    cmd.dispatch(largeTiles);

    // primitives
    cmd.setPipeline(shaders.rtsmPrimCull);
    cmd.dispatch(smallTiles);
  }

  // raster
  {
    cmd.setBinding(0, outputImage);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, meshTiles);
    cmd.setBinding(6, primTiles);
    cmd.setBinding(7, buckets.textures());
    cmd.setBinding(8, Sampler::trillinear());
    cmd.setBinding(9, dbg16);

    cmd.setPipeline(shaders.rtsmRaster);
    cmd.dispatchThreads(outputImage.size());
  }
  }

void Renderer::drawRtsmOmni(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  if(settings.shadowMethod!=ShadowMethod::SoftwareRayTracing)
    return;

  static bool omniLights = true;
  if(!omniLights)
    return;

  //const uint32_t RTSM_SMALL_TILE = 32;
  const uint32_t RTSM_LIGHT_TILE = 64;

  const auto& shaders      = Shaders::inst();
  const auto& scene        = wview.sceneGlobals();
  const auto& sceneUbo     = scene.uboGlobal[SceneGlobals::V_Main];
  const auto& clusters     = wview.clusters();
  const auto& drawCmd      = wview.drawCommands();
  const auto& buckets      = wview.drawBuckets();
  const auto& instanceSsbo = wview.instanceSsbo();
  const auto& lightsSsbo   = wview.lights().lightsSsbo();
  const auto  maxMeshlets  = drawCmd.maxMeshlets();
  const auto  lightsTotal  = uint32_t(wview.lights().size());

  // with no light in view the pass would only clear the picture of the lamp light
  rtsm.omniLit = lightsTotal!=0 && wview.lights().isAnyInView(scene.frustrum[SceneGlobals::V_Main]);
  if(!rtsm.omniLit)
    return;

  // alloc resources, for omni-lights
  auto& posList        = usesScratch(rtsm.posList,        rtsm.scratchSize);
  auto& outputImageClr = usesImage2d(rtsm.outputImageClr, TextureFormat::R11G11B10UF, zbuffer.size());
  auto& omniRaw        = usesImage2d(rtsm.omniRaw,        TextureFormat::RGBA16F,     zbuffer.size());
  auto& omniBlur       = usesImage2d(rtsm.omniBlur,       TextureFormat::RGBA16F,     zbuffer.size());
  auto& omniEdges      = usesImage2d(rtsm.omniEdges,      TextureFormat::R32U,        tileCount(zbuffer.size(), 16));
  auto& lightTiles     = usesImage2d(rtsm.lightTiles,     TextureFormat::RG32U, tileCount(scene.zbuffer->size(), RTSM_LIGHT_TILE));
  auto& lightBins      = usesImage2d(rtsm.lightBins,      TextureFormat::RG32U, lightsTotal, 1u);
  auto& primTilesOmni  = usesImage2d(rtsm.primTilesOmni,  TextureFormat::R32U, tileCount(zbuffer.size(), RTSM_LIGHT_TILE));
  auto& drawTasks      = usesSsbo   (rtsm.drawTasks,      4*sizeof(uint32_t));
  auto& visList        = usesSsbo   (rtsm.visList,        shaders.rtsmClearOmni.sizeofBuffer(1, maxMeshlets));
  auto& visibleLights  = usesSsbo   (rtsm.visibleLights,  shaders.rtsmClearOmni.sizeofBuffer(2, lightsTotal));

  auto& dbg64          = usesImage2d(rtsm.dbg64, TextureFormat::R32U, tileCount(zbuffer.size(), 64));
  auto& dbg16          = usesImage2d(rtsm.dbg16, TextureFormat::R32U, tileCount(zbuffer.size(), 16));

  cmd.setDebugMarker("RTSM-rendering-omni");
  cmd.setFramebuffer({});
  // clear
  {
    struct Push { uint32_t meshletCount; } push = {};
    push.meshletCount = uint32_t(clusters.size());

    cmd.setPushData(push);
    cmd.setBinding(0, posList);
    cmd.setBinding(1, visList);
    cmd.setBinding(2, visibleLights);
    cmd.setPipeline(shaders.rtsmClearOmni);
    cmd.dispatchThreads(1);
  }

  // cull lights
  {
    struct Push { float znear; uint32_t lightsTotal; } push = {};
    push.znear       = scene.znear;
    push.lightsTotal = lightsTotal;

    cmd.setPushData(push);
    cmd.setBinding(0, sceneUbo);
    cmd.setBinding(1, lightsSsbo);
    cmd.setBinding(2, visibleLights);
    cmd.setBinding(3, visList);
    cmd.setBinding(4, hiz.hiZ);
    cmd.setBinding(5, clusters.ssbo());
    cmd.setBinding(6, posList);

    cmd.setPipeline(shaders.rtsmCullLights);
    cmd.dispatchThreads(lightsTotal);
  }

  // lights
  {
    struct Push { Vec3 originLwc; float znear; } push = {};
    push.originLwc = scene.originLwc;
    push.znear     = scene.znear;

    cmd.setPushData(push);
    cmd.setBinding(0, lightTiles);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, lightsSsbo);
    cmd.setBinding(6, visibleLights);
    //
    cmd.setBinding(9, rtsm.dbg64);

    cmd.setPipeline(shaders.rtsmLightsOmni);
    cmd.dispatch(lightTiles.size());

    cmd.setPipeline(shaders.rtsmBboxesOmni);
    cmd.dispatchThreads(zbuffer.size());

    cmd.setPipeline(shaders.rtsmCompactOmni);
    cmd.dispatch(lightTiles.size());

    cmd.setPipeline(shaders.rtsmCompactLights);
    cmd.dispatchThreads(lightsTotal);
  }

  // tasks: one per tile and light. Before the geometry, so that they and the room for a light without a shadow are
  // in the buffer however full it gets
  {
    const auto maxGroupsX = uint32_t(Resources::device().properties().compute.maxGroups.x);
    cmd.setBinding(0, lightTiles);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, lightsSsbo);
    cmd.setBinding(7, primTilesOmni);
    cmd.setBinding(8, drawTasks);
    cmd.setPipeline(shaders.rtsmTaskOmni);
    cmd.setPushData(maxGroupsX);
    cmd.dispatch(1);
  }

  // meshlet culling
  {
    struct Push { float znear; uint32_t meshletCount; } push = {};
    push.znear        = scene.znear;
    push.meshletCount = uint32_t(clusters.size());

    cmd.setPushData(push);
    cmd.setBinding(0, posList);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, rtsm.visList);
    cmd.setBinding(3, lightsSsbo);
    cmd.setBinding(4, visibleLights);
    cmd.setBinding(5, clusters.ssbo());

    cmd.setPipeline(shaders.rtsmCullingOmni);
    cmd.dispatchThreads(push.meshletCount);
  }

  // position
  {
    struct Push { Vec3 originLwc; } push = {};
    push.originLwc = scene.originLwc;

    cmd.setPushData(push);
    cmd.setBinding(0, posList);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, visList);
    //
    cmd.setBinding(5,  clusters.ssbo());
    cmd.setBinding(6,  instanceSsbo);
    cmd.setBinding(7,  buckets.ssbo());
    cmd.setBinding(8,  buckets.ibo());
    cmd.setBinding(9,  buckets.vbo());
    cmd.setBinding(10, buckets.morphId());
    cmd.setBinding(11, buckets.morph());

    cmd.setPipeline(shaders.rtsmPositionOmni);
    cmd.dispatchIndirect(visList, 0);
  }

  // per-light meshlets, primitives
  {
    struct Push { Vec3 originLwc; float znear; } push = {};
    push.originLwc = scene.originLwc;
    push.znear     = scene.znear;

    cmd.setBinding(0, sceneUbo);
    cmd.setBinding(1, lightsSsbo);
    cmd.setBinding(2, visibleLights);
    cmd.setBinding(3, lightBins);
    cmd.setBinding(4, clusters.ssbo());
    cmd.setBinding(5, posList);

    cmd.setPipeline(shaders.rtsmMeshletOmni);
    cmd.dispatchIndirect(visibleLights, 0);

    cmd.setPipeline(shaders.rtsmBackfaceOmni);
    cmd.dispatchIndirect(visibleLights, 0);
  }

  // in tile primitives
  {
    struct Push { Vec3 originLwc; float znear; } push = {};
    push.originLwc = scene.originLwc;
    push.znear     = scene.znear;
    cmd.setBinding(0, lightTiles);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, lightsSsbo);
    cmd.setBinding(6, lightBins);
    cmd.setBinding(7, primTilesOmni);
    cmd.setBinding(8, drawTasks);
    cmd.setBinding(9, dbg64);
    cmd.setBinding(10, wview.lights().insideLights());

    cmd.setPipeline(shaders.rtsmPrimOmni);
    cmd.setPushData(push);
    cmd.dispatchIndirect(drawTasks, 0);
  }

  // raster
  {
    struct Push { Vec3 originLwc; } push = {};
    push.originLwc = scene.originLwc;

    cmd.setPushData(push);
    cmd.setBinding(0, omniRaw);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, lightsSsbo);
    cmd.setBinding(6, primTilesOmni);
    cmd.setBinding(7, buckets.textures());
    cmd.setBinding(8, Sampler::trillinear());
    cmd.setBinding(9, dbg16);
    cmd.setBinding(10, omniEdges);
    cmd.setBinding(11, scene.roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));

    cmd.setPipeline(shaders.rtsmRasterOmni);
    cmd.dispatchThreads(omniRaw.size());
  }

  // soft edges of the shadows: a flame is no point
  {
    struct Push { int32_t dirX = 0, dirY = 0, last = 0; float radius = 0; } push;
    push.radius = 9.f;

    cmd.setDebugMarker("RTSM-omni-blur");
    push.dirX = 1;
    cmd.setPushData(push);
    cmd.setBinding(0, omniBlur);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, omniRaw);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, omniEdges);
    cmd.setPipeline(shaders.rtsmBlurOmni);
    cmd.dispatchThreads(omniBlur.size());

    push.dirX = 0;
    push.dirY = 1;
    push.last = 1;
    cmd.setPushData(push);
    cmd.setBinding(0, outputImageClr);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, omniBlur);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, omniEdges);
    cmd.setPipeline(shaders.rtsmBlurOmni);
    cmd.dispatchThreads(outputImageClr.size());
  }

  //TODO: swrt ?
  if(0) {
    // raster (ref)
    struct Push { Vec3 originLwc; } push = {};
    push.originLwc  = scene.originLwc;
    cmd.setPushData(push);
    cmd.setBinding(0, outputImageClr);
    cmd.setBinding(1, sceneUbo);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, posList);
    cmd.setBinding(5, lightsSsbo);
    cmd.setBinding(6, visibleLights);
    cmd.setBinding(7, lightBins);
    cmd.setBinding(9, dbg16);

    cmd.setPipeline(shaders.rtsmRenderingOmni);
    cmd.dispatchThreads(outputImageClr.size());
    }
  }

void Renderer::drawSwr(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  if(!settings.swrEnabled)
    return;

  const auto& scene        = wview.sceneGlobals();
  const auto& clusters     = wview.clusters();
  const auto& buckets      = wview.drawBuckets();
  const auto& instanceSsbo = wview.instanceSsbo();

  auto& outputImage = usesImage2d(swr.outputImage, TextureFormat::R32U, zbuffer.size());

  cmd.setFramebuffer({});
  cmd.setDebugMarker("SW-rendering");

  struct Push { uint32_t firstMeshlet; uint32_t meshletCount; float znear; } push = {};
  push.firstMeshlet = 0;
  push.meshletCount = uint32_t(clusters.size());
  push.znear        = scene.znear;

  cmd.setBinding(0, outputImage);
  cmd.setBinding(1, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(2, *scene.gbufNormals);
  cmd.setBinding(3, *scene.zbuffer);
  cmd.setBinding(4, clusters.ssbo());
  cmd.setBinding(5, buckets.ibo());
  cmd.setBinding(6, buckets.vbo());
  cmd.setBinding(7, buckets.textures());
  cmd.setBinding(8, Sampler::bilinear());

  auto* pso = &Shaders::inst().swRendering;
  switch(Shaders::options().swRenderingPreset) {
    case 1: {
      cmd.setPushData(&push, sizeof(push));
      cmd.setPipeline(*pso);
      //cmd.dispatch(10);
      cmd.dispatch(clusters.size());
      break;
      }
    case 2: {
      IVec2  tileSize = IVec2(128);
      int    tileX    = (outputImage.w()+tileSize.x-1)/tileSize.x;
      int    tileY    = (outputImage.h()+tileSize.y-1)/tileSize.y;
      cmd.setPushData(&push, sizeof(push));
      cmd.setPipeline(*pso);
      cmd.dispatch(size_t(tileX), size_t(tileY)); //outputImage.size());
      break;
      }
    case 3: {
      cmd.setBinding(9,  *scene.lights);
      cmd.setBinding(10, instanceSsbo);
      cmd.setPushData(&push, sizeof(push));
      cmd.setPipeline(*pso);
      cmd.dispatchThreads(outputImage.size());
      break;
      }
    }
  }

void Renderer::drawGBuffer(Encoder<CommandBuffer>& cmd, uint8_t fId, WorldView& view) {
  cmd.setDebugMarker("GBuffer");
  if(shaders.motionVectors) {
    // zero velocity marks pixels without geometry
    cmd.setFramebuffer({{gbufDiffuse,  Tempest::Vec4(), Tempest::Preserve},
                        {gbufNormal,   Tempest::Vec4(), Tempest::Preserve},
                        {gbufVelocity, Tempest::Vec4(), Tempest::Preserve}},
                       {zbuffer, Tempest::Preserve, Tempest::Preserve});
    } else {
    cmd.setFramebuffer({{gbufDiffuse, Tempest::Vec4(), Tempest::Preserve},
                        {gbufNormal,  Tempest::Vec4(), Tempest::Preserve}},
                       {zbuffer, Tempest::Preserve, Tempest::Preserve});
    }
  view.drawGBuffer(cmd,fId);
  grass.draw(cmd, view.sceneGlobals(), fId);
  }

void Renderer::drawGWater(Encoder<CommandBuffer>& cmd, WorldView& view) {
  static bool water = true;
  if(!water)
    return;

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve},
                      {gbufDiffuse, Vec4(0,0,0,0),     Tempest::Preserve},
                      {gbufNormal,  Vec4(0,0,0,0),     Tempest::Preserve}},
                     {zbuffer, Tempest::Preserve, Tempest::Preserve});
  // cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}},
  //                    {zbuffer, Tempest::Preserve, Tempest::Preserve});
  cmd.setDebugMarker("GWater");
  view.drawWater(cmd);
  }

void Renderer::drawDistantLands(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  backdropDrawn = false;
  // the level beyond its draw distance also without the neighbours: else the open sea shows where land was cut off
  auto* land = wview.backdrop();
  if(land==nullptr || !(settings.farView>0.f || settings.openSea) || camera.isInWater() || sky.quality==PathTrace ||
     !Resources::device().properties().hasSamplerFormat(zBufferFormat))
    return;
  if(!land->ready(settings.distantLands ? settings.distantDetail : -1, settings.distantBarrier))
    return;
  const size_t ownEnd = land->ownIndices();
  const size_t end    = land->indices().size();

  auto&       scene = wview.sceneGlobals();
  auto&       depth = usesZBuffer(backdropZ, zBufferFormat, uint32_t(zbuffer.w()), uint32_t(zbuffer.h()));
  const auto* tex   = land->textures();
  struct Push {
    float seaLevel, farView;
    // of the open sea where there is one, its level may differ from that of the level's main water; and above it by a
    // margin, or low ground of a stand-in would cut holes into the waves
    } push = {(scene.hasOpenSea() && land->hasSea() ? std::max(scene.openSeaLevel(), land->seaLevel()) : land->seaLevel()) + BackdropMesh::SeaMargin, settings.farView};

  // the level itself and its neighbours: only the latter are ever hidden
  auto draw = [&](bool color) {
    for(int part=0; part<2; ++part) {
      const size_t first = part==0 ? 0 : ownEnd, last = part==0 ? ownEnd : end;
      if(last<=first || (part==1 && farLandsHidden))
        continue;
      cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
      if(tex!=nullptr) {
        cmd.setBinding(3, *tex);
        cmd.setBinding(4, Sampler::anisotrophy());
        }
      if(color) {
        cmd.setBinding(1, zbuffer, Sampler::nearest(ClampMode::ClampToEdge));
        cmd.setBinding(2, sky.irradianceLut);
        }
      cmd.setPushData(push);
      if(color)
        cmd.setPipeline(tex!=nullptr ? shaders.backdrop : shaders.backdropPlain); else
        cmd.setPipeline(tex!=nullptr ? shaders.backdropPre : shaders.backdropPrePlain);
      cmd.draw(land->vertices(), land->indices(), first, last-first);
      }
    };

  backdropDrawn = true;
  cmd.setDebugMarker("Distant lands");
  cmd.setFramebuffer({}, {depth, 1.f, Tempest::Preserve});
  draw(false);
  // over the sky, the more of it showing through the farther
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {depth, Tempest::Readonly});
  draw(true);

  cmd.setFramebuffer({}, {zbuffer, Tempest::Preserve, Tempest::Preserve});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, depth, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPipeline(shaders.backdropDepth);
  cmd.draw(nullptr, 0, 3);
  }

bool Renderer::isOpenSeaSeen(const WorldView& wview, const Camera& camera) const {
  // from below its level there is no sea to look at, as in a mine or under water
  auto& scene = wview.sceneGlobals();
  return scene.hasOpenSea() && !camera.isInWater() && camera.originLwc().y>scene.openSeaLevel()+20.f;
  }

void Renderer::drawOpenSea(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  if(!isOpenSeaSeen(wview, camera))
    return;
  auto& scene = wview.sceneGlobals();

  cmd.setDebugMarker("Open sea");
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve},
                      {gbufDiffuse, Tempest::Preserve, Tempest::Preserve},
                      {gbufNormal,  Tempest::Preserve, Tempest::Preserve}},
                     {zbuffer, Tempest::Preserve, Tempest::Preserve});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sceneDepth, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(2, sky.irradianceLut);
  cmd.setBinding(3, scene.coastMap);
  cmd.setBinding(4, scene.hullMap);
  cmd.setPipeline(shaders.openSea);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawSeaHaze(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  if(!isOpenSeaSeen(wview, camera))
    return;
  const bool  clouds3d = sky.clouds3dActive && !sky.clouds3d.isEmpty();
  const float push     = clouds3d ? 1.f : 0.f;

  // the sky again, over the water of the sea, the more the farther (sky.frag)
  cmd.setDebugMarker("Sea haze");
  bindSky(cmd, wview);
  cmd.setBinding(11, gbufDiffuse, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(12, zbuffer,     Sampler::nearest(ClampMode::ClampToEdge));
  if(clouds3d)
    cmd.setBinding(13, sky.cloudsHistory[sky.cloudsCurrent], Sampler::bilinear(ClampMode::ClampToEdge)); else
    cmd.setBinding(13, Resources::fallbackBlack(), Sampler::nearest());
  cmd.setPushData(push);
  cmd.setPipeline(sky.quality==VolumetricLQ ? shaders.seaHaze : shaders.seaHazeSep);
  cmd.draw(nullptr, 0, 3);
  }

// [PATCHES] distantLandsHaze: land lost in the haze by its distance alone, drawn or stood in for, see far_haze.glsl
void Renderer::drawLandHaze(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  // only where there is a sky, as the distant lands
  if(wview.backdrop()==nullptr || !(settings.farView>0.f || settings.openSea) || (settings.distantHaze<=0.f && settings.farView>=1e9f) ||
     camera.isInWater() || sky.quality==PathTrace)
    return;
  struct Push {
    float hasClouds3d = 0, strength = 0, hasBackdrop = 0, mistLevel = -1e9f, farView = 1e9f;
    } push;
  // banks of low cloud lie over a sea, a desert has none
  if(wview.backdrop()->hasSea())
    push.mistLevel = wview.backdrop()->seaLevel();
  push.strength    = settings.distantHaze;
  push.farView     = settings.farView;
  push.hasBackdrop = backdropDrawn ? 1.f : 0.f;

  cmd.setDebugMarker("Land haze");
  bindSky(cmd, wview);
  cmd.setBinding(11, gbufDiffuse, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(12, zbuffer,     Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(13, Resources::fallbackBlack(), Sampler::nearest());
  if(backdropDrawn)
    cmd.setBinding(14, backdropZ, Sampler::nearest(ClampMode::ClampToEdge)); else
    cmd.setBinding(14, Resources::fallbackBlack(), Sampler::nearest());
  cmd.setPushData(push);
  cmd.setPipeline(sky.quality==VolumetricLQ ? shaders.landHaze : shaders.landHazeSep);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawReflections(Encoder<CommandBuffer>& cmd, const WorldView& wview, bool underWater) {
  // Ray tracing finds what the screen can not show: off screen from below, hidden behind lily pads from above
  const bool rayTraced = (underWater || settings.zEnvMappingEnabled) && requiresRtScene() && !shaders.waterReflectionRq.isEmpty();
  auto&      pso       = rayTraced ? shaders.waterReflectionRq :
                         settings.zEnvMappingEnabled ? shaders.waterReflectionSSR : shaders.waterReflection;
  auto&      scene     = wview.sceneGlobals();

  cmd.setDebugMarker("Reflections");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sceneOpaque, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(2, gbufDiffuse, Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(3, gbufNormal,  Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(4, zbuffer,     Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(5, sceneDepth,  Sampler::nearest (ClampMode::ClampToEdge));
  if(rayTraced) {
    cmd.setBinding(6, scene.rtScene.tlas);
    cmd.setBinding(7, Sampler::bilinear());
    cmd.setBinding(8, scene.rtScene.tex);
    cmd.setBinding(9, scene.rtScene.vbo);
    cmd.setBinding(10,scene.rtScene.ibo);
    cmd.setBinding(11,scene.rtScene.rtDesc);
    }
  cmd.setBinding(12, sky.viewCldLut, sky.sampler);
  cmd.setBinding(13, sky.irradianceLut);
  cmd.setBinding(14, *scene.shadowMap[0], Resources::shadowSampler());
  cmd.setBinding(15, *scene.shadowMap[1], Resources::shadowSampler());
  cmd.setPipeline(pso);
  if(Shaders::options().doMeshShading) {
    cmd.dispatchMeshThreads(gbufDiffuse.size());
    } else {
    cmd.draw(nullptr, 0, 3);
    }
  }

bool Renderer::isLandWet() const {
  // a dry day costs nothing: neither pass is drawn
  auto game = Gothic::inst().gameSession();
  if(game==nullptr || shaders.wetSurface.isEmpty())
    return false;
  auto& w = game->weather();
  return (w.wetnessStrength()>0 && (w.wetness()>0.002f || w.puddles()>0.002f)) || isHailLying();
  }

bool Renderer::isHailLying() const {
  auto game = Gothic::inst().gameSession();
  return game!=nullptr && !shaders.hailSurface.isEmpty() && game->weather().hailCover()>0.002f;
  }

void Renderer::drawWetSurface(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  // also darkens the footprints in snow of the level, in any weather
  if(!isLandWet() && !(footprints.onSnow() && !shaders.wetSurface.isEmpty()))
    return;
  auto& scene     = wview.sceneGlobals();
  auto  originLwc = scene.originLwc;

  cmd.setDebugMarker("Wet surfaces");
  cmd.setFramebuffer({{gbufDiffuse, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Readonly});
  cmd.setPushData(&originLwc, sizeof(originLwc));
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gbufNormal, Sampler::nearest());
  cmd.setBinding(2, zbuffer,    Sampler::nearest());
  cmd.setBinding(3, scene.roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(4, footprints.buffer());
  cmd.setPipeline(shaders.wetSurface);
  cmd.draw(nullptr, 0, 3);
  if(isHailLying()) {
    // same bindings: whitens the colours, so the grains are lit and shadowed like all else
    cmd.setPipeline(shaders.hailSurface);
    cmd.draw(nullptr, 0, 3);
    }
  }

void Renderer::drawWetReflection(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  // mirrors the picture stashSceneAux has put aside
  if(!isLandWet() || !Resources::device().properties().hasSamplerFormat(zBufferFormat))
    return;
  auto& scene = wview.sceneGlobals();
  struct Push {
    Vec3  originLwc;
    float hasSunMask = 0;
    } push;
  push.originLwc = scene.originLwc;

  cmd.setDebugMarker("Wet reflections");
  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Readonly});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sceneOpaque, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(2, gbufDiffuse, Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(3, gbufNormal,  Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(4, zbuffer,     Sampler::nearest (ClampMode::ClampToEdge));
  cmd.setBinding(5, sky.viewCldLut, sky.sampler);
  cmd.setBinding(6, scene.roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
  // where the shadows of the sun end up in a picture of their own, the highlights of the sun keep out of them
  if(shadow.directLightPso==&shaders.rtsmDirectLight && !rtsm.outputImage.isEmpty()) {
    cmd.setBinding(7, rtsm.outputImage, Sampler::nearest());
    push.hasSunMask = 1;
    }
  else if((shadow.directLightPso==&shaders.directLightMask || shadow.directLightPso==&shaders.directLightMaskRq) && !shadow.mask.isEmpty()) {
    cmd.setBinding(7, shadow.mask, Sampler::nearest());
    push.hasSunMask = 1;
    }
  else {
    cmd.setBinding(7, Resources::fallbackTexture(), Sampler::nearest());
    }
  cmd.setBinding(8, footprints.buffer());
  cmd.setPushData(push);
  cmd.setPipeline(settings.zEnvMappingEnabled ? shaders.wetReflectionSSR : shaders.wetReflection);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawUnderwater(Encoder<CommandBuffer>& cmd, const WorldView& wview, const Camera& camera) {
  // the editor draws a level without a game running in it
  if(Gothic::inst().world()==nullptr)
    return;
  const auto eye = camera.originLwc();
  auto inverse = camera.viewProj();
  inverse.inverse();
  float minY = eye.y;
  for(float x : {-1.f,1.f}) {
    for(float y : {-1.f,1.f}) {
      Vec3 near(x,y,0.f);
      inverse.project(near);
      minY = std::min(minY,near.y);
      }
    }
  // Wave crests reach up to 30 cm above the still level, the passes below decide per pixel
  const auto water = Gothic::inst().world()->physic()->waterRay(eye,eye.y-minY+30.f);
  if(!water.hasCol && !camera.isInWater())
    return;

  cmd.setDebugMarker("Underwater");
  const float waterY = water.hasCol ? water.wdepth : std::numeric_limits<float>::max();
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer);
  cmd.setBinding(2, gbufDiffuse);
  cmd.setBinding(3, sky.irradianceLut);

  cmd.setPipeline(shaders.underwaterT);
  cmd.setPushData(waterY);
  cmd.draw(nullptr, 0, 3);
  cmd.setPipeline(shaders.underwaterS);
  cmd.setPushData(waterY);
  cmd.draw(nullptr, 0, 3);

  // Seen from inside the water the image is soft and wobbles. With the camera in the surface, the pass decides per pixel
  auto& blurred = usesAttachment(underwater.blurred, TextureFormat::R11G11B10UF, uint32_t(sceneLinear.w()+3)/4, uint32_t(sceneLinear.h()+3)/4);
  cmd.setFramebuffer({{blurred, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, sceneLinear, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPipeline(shaders.underwaterDown);
  cmd.draw(nullptr, 0, 3);

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}});
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, blurred, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPushData(waterY);
  cmd.setPipeline(shaders.underwaterDistort);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawShadowMap(Encoder<CommandBuffer>& cmd, uint8_t fId, WorldView& view) {
  for(uint8_t i=0; i<Resources::ShadowLayers; ++i) {
    if(shadowMap[i].isEmpty() || shadowTurns.skip[i])
      continue;
    const bool sunUp = view.mainLight().dir().y > Camera::minShadowY;
    const bool draw  = sunUp && shadowMapSize()>0;
    if(i==1 && draw && !farStatic.depth.isEmpty()) {
      // The rotation part follows only the rounded sun direction, so it repeats exactly. The translation of the
      // snapped cascade still carries float noise from the camera position; a snap step is 2/256 of clip space.
      // Movers, items and shown or hidden objects change the static set without moving the cascade
      bool same = farStatic.valid && farStatic.revision==view.staticRevision();
      for(int c=0; c<4 && same; ++c)
        for(int r=0; r<4 && same; ++r) {
          const float a = farStatic.matrix.at(c,r), b = shadowMatrix[1].at(c,r);
          same = (c==3) ? std::abs(a-b)<1e-4f : a==b;
          }
      if(!same) {
        cmd.setDebugMarker("ShadowMap #1 static");
        view.prepareShadow(cmd, i, DrawCommands::StaticTypes);
        cmd.setFramebuffer({}, {farStatic.depth, 0.f, Tempest::Preserve});
        view.drawShadow(cmd,fId,i,DrawCommands::StaticTypes);
        farStatic.matrix   = shadowMatrix[1];
        farStatic.revision = view.staticRevision();
        farStatic.valid    = true;
        }
      cmd.setDebugMarker(string_frm("ShadowMap #",i));
      view.prepareShadow(cmd, i, uint8_t(~DrawCommands::StaticTypes));
      // every texel is written by the copy
      cmd.setFramebuffer({}, {shadowMap[i], Tempest::Discard, Tempest::Preserve});
      cmd.setBinding(0, farStatic.depth, Sampler::nearest());
      cmd.setPipeline(shaders.copyDepth);
      cmd.draw(nullptr, 0, 3);
      view.drawShadow(cmd,fId,i,uint8_t(~DrawCommands::StaticTypes));
      shadowTurns.drawn[i] = true;
      continue;
      }
    cmd.setDebugMarker(string_frm("ShadowMap #",i));
    if(draw)
      view.prepareShadow(cmd, i);
    cmd.setFramebuffer({}, {shadowMap[i], 0.f, Tempest::Preserve});
    if(draw)
      view.drawShadow(cmd,fId,i);
    shadowTurns.drawn[i] = sunUp;
    }
  }

void Renderer::drawShadowResolve(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  static bool light = true;
  if(!light)
    return;

  auto& scene = wview.sceneGlobals();
  cmd.setDebugMarker(settings.shadowMethod==ShadowMethod::VirtualShadowMap ? "DirectSunLight-VSM" : "DirectSunLight");

  auto originLwc = scene.originLwc;
  cmd.setPushData(&originLwc, sizeof(originLwc));
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
  cmd.setBinding(2, gbufNormal,  Sampler::nearest());
  cmd.setBinding(3, zbuffer,     Sampler::nearest());
  if(shadow.directLightPso==&shaders.vsmDirectLight) {
    cmd.setBinding(4, vsm.pageTbl);
    cmd.setBinding(6, vsm.pageData);
    cmd.setBinding(8, scene.vsmDbg);
    }
  else if(shadow.directLightPso==&shaders.directLightRq || shadow.directLightPso==&shaders.directLightMaskRq) {
    if(shadow.directLightPso==&shaders.directLightMaskRq) {
      cmd.setBinding(4, shadow.mask, Sampler::nearest());
      } else {
      for(size_t r=0; r<Resources::ShadowLayers; ++r) {
        if(shadowMap[r].isEmpty())
          continue;
        cmd.setBinding(4+r, shadowMap[r], Resources::shadowSampler());
        }
      }
    cmd.setBinding(6, scene.rtScene.tlas);
    cmd.setBinding(7, Sampler::bilinear());
    cmd.setBinding(8, scene.rtScene.tex);
    cmd.setBinding(9, scene.rtScene.vbo);
    cmd.setBinding(10,scene.rtScene.ibo);
    cmd.setBinding(11,scene.rtScene.rtDesc);
    }
  else if(shadow.directLightPso==&shaders.rtsmDirectLight) {
    const bool hasPointLights = rtsm.omniLit && !rtsm.outputImageClr.isEmpty();
    cmd.setBinding(4, rtsm.outputImage);
    cmd.setBinding(5, hasPointLights ? textureCast<Texture2d&>(rtsm.outputImageClr) : Resources::fallbackBlack());
    }
  else if(shadow.directLightPso==&shaders.directLightMask) {
    cmd.setBinding(4, shadow.mask, Sampler::nearest());
    }
  else if(shadow.directLightPso==&shaders.directLightSh) {
    for(size_t r=0; r<Resources::ShadowLayers; ++r) {
      if(shadowMap[r].isEmpty())
        continue;
      cmd.setBinding(4+r, shadowMap[r], Resources::shadowSampler());
      }
    }

  cmd.setPipeline(*shadow.directLightPso);
  if(settings.shadowMethod==ShadowMethod::VirtualShadowMap) {
    cmd.setPushData(settings.vsmMipBias);
    cmd.setPipeline(*shadow.directLightPso);
    }
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::prepareCharacterCapsules(uint8_t fId, const Camera& camera) {
  // must match shader/lighting/character_capsules.glsl
  struct Group {
    Vec4     sphere;
    uint32_t first = 0, count = 0, padding0 = 0, padding1 = 0;
    };
  struct Header {
    uint32_t count = 0, padding[3] = {};
    Group    groups[64];
    };
  constexpr size_t   MaxGroups   = 64;
  constexpr size_t   MaxCapsules = 2048;
  constexpr float    Reach       = 3000; // cm from the camera, torch light rarely reaches further
  constexpr uint32_t Size        = sizeof(Header) + MaxCapsules*2*sizeof(Vec4);

  Header hdr;
  capsules.bones.clear();
  if(auto world = Gothic::inst().world(); world!=nullptr && (lights.directLightPso==&shaders.lightsRq || settings.rtShadows || !windowGlass.isEmpty())) {
    const Vec3 cam = camera.originLwc();
    for(uint32_t i=0; i<world->npcCount() && hdr.count<MaxGroups; ++i) {
      const Npc* npc = world->npcById(i);
      if(npc==nullptr || (npc->position()-cam).length()>Reach)
        continue;
      const size_t first = capsules.bones.size();
      npc->shadowCapsules(capsules.bones);
      const size_t count = (capsules.bones.size()-first)/2;
      if(count==0 || capsules.bones.size()/2>MaxCapsules) {
        capsules.bones.resize(first);
        continue;
        }
      Vec3 lo = Vec3(capsules.bones[first].x, capsules.bones[first].y, capsules.bones[first].z), hi = lo;
      float maxR = 0;
      for(size_t c=first; c<capsules.bones.size(); ++c) {
        const auto& p = capsules.bones[c];
        lo = Vec3(std::min(lo.x,p.x), std::min(lo.y,p.y), std::min(lo.z,p.z));
        hi = Vec3(std::max(hi.x,p.x), std::max(hi.y,p.y), std::max(hi.z,p.z));
        maxR = std::max(maxR, p.w);
        }
      const Vec3 center = (lo+hi)*0.5f;
      auto& g  = hdr.groups[hdr.count++];
      g.sphere = Vec4(center.x, center.y, center.z, (hi-center).length() + maxR);
      g.first  = uint32_t(first/2);
      g.count  = uint32_t(count);
      }
    }

  capsules.data.resize(Size);
  std::memcpy(capsules.data.data(), &hdr, sizeof(hdr));
  std::memcpy(capsules.data.data()+sizeof(hdr), capsules.bones.data(), capsules.bones.size()*sizeof(Vec4));
  auto& buf = capsules.buf[fId];
  if(buf.byteSize()!=Size)
    buf = Resources::device().ssbo(BufferHeap::Upload, capsules.data.data(), Size); else
    buf.update(capsules.data.data(), 0, sizeof(hdr) + capsules.bones.size()*sizeof(Vec4));
  capsules.current = &buf;
  }

void Renderer::drawLights(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  static bool light = true;
  if(!light || wview.lights().size()==0)
    return;

  if(settings.shadowMethod==ShadowMethod::SoftwareRayTracing && (!rtsm.omniLit || !rtsm.outputImageClr.isEmpty()))
    return;

  auto& scene   = wview.sceneGlobals();
  cmd.setDebugMarker("Point lights");

  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
  cmd.setBinding(2, gbufNormal,  Sampler::nearest());
  cmd.setBinding(3, zbuffer,     Sampler::nearest());
  cmd.setBinding(4, wview.lights().lightsSsbo());
  if(lights.directLightPso==&shaders.lightsVsm) {
    cmd.setBinding(5, vsm.pageTblOmni);
    cmd.setBinding(6, vsm.pageData);
    }
  if(lights.directLightPso==&shaders.lightsRq) {
    cmd.setBinding(12, *capsules.current);
    cmd.setBinding(6, scene.rtScene.tlas);
    cmd.setBinding(7, Sampler::bilinear());
    cmd.setBinding(8, scene.rtScene.tex);
    cmd.setBinding(9, scene.rtScene.vbo);
    cmd.setBinding(10,scene.rtScene.ibo);
    cmd.setBinding(11,scene.rtScene.rtDesc);
    }

  auto  originLwc = scene.originLwc;
  auto& ibo       = Resources::cubeIbo();
  cmd.setPushData(&originLwc, sizeof(originLwc));
  cmd.setPipeline(*lights.directLightPso);
  cmd.draw(nullptr,ibo, 0,ibo.size(), 0,wview.lights().size());
  }

void Renderer::drawSky(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  auto& scene = wview.sceneGlobals();

  cmd.setDebugMarker("Sky");
  if(sky.quality==PathTrace) {
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, sky.transLut,     sky.sampler);
    cmd.setBinding(2, sky.multiScatLut, sky.sampler);
    cmd.setBinding(3, sky.cloudsLut,    Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setBinding(4, zbuffer, Sampler::nearest());
    cmd.setBinding(5, shadowMap[1], Resources::shadowSampler());
    cmd.setPipeline(shaders.skyPathTrace);
    cmd.draw(nullptr, 0, 3);
    return;
    }

  auto& skyShader = sky.quality==VolumetricLQ ? shaders.sky : shaders.skySep;
  bindSky(cmd, wview);
  cmd.setPipeline(skyShader);
  cmd.draw(nullptr, 0, 3);

  if(sky.clouds3dActive && !sky.clouds3d.isEmpty()) {
    cmd.setDebugMarker("Clouds");
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, sky.cloudsHistory[sky.cloudsCurrent], Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.cloudsApply);
    cmd.draw(nullptr, 0, 3);
    }
  }

void Renderer::bindSky(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  auto& scene = wview.sceneGlobals();
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sky.transLut,     sky.sampler);
  cmd.setBinding(2, sky.multiScatLut, sky.sampler);
  cmd.setBinding(3, sky.viewLut,      sky.sampler);
  cmd.setBinding(4, sky.fogLut3D,     Sampler::bilinear(ClampMode::ClampToEdge));
  if(sky.quality!=VolumetricLQ)
    cmd.setBinding(5, sky.fogLut3DMs, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(6, *wview.sky().cloudsDay()  .lay[0], Sampler::trillinear());
  cmd.setBinding(7, *wview.sky().cloudsDay()  .lay[1], Sampler::trillinear());
  cmd.setBinding(8, *wview.sky().cloudsNight().lay[0], Sampler::trillinear());
  cmd.setBinding(9, *wview.sky().cloudsNight().lay[1], Sampler::trillinear());
  cmd.setBinding(10, wview.sky().cloudPicture()!=nullptr ? *wview.sky().cloudPicture() : Resources::fallbackBlack(), Sampler::trillinear());
  }

static float halton(uint32_t i, uint32_t base) {
  float f = 1.f, r = 0.f;
  while(i>0) {
    f /= float(base);
    r += f*float(i%base);
    i /= base;
    }
  return r;
  }

// The pictures of effects that are switched off give their memory back. Not by what is in view: that changes too often
void Renderer::freeUnusedImages() {
  if(!hasRealRooms() && !windowFigures.albedo.isEmpty()) {
    Resources::recycle(std::move(windowFigures.albedo));
    Resources::recycle(std::move(windowFigures.normal));
    Resources::recycle(std::move(windowFigures.distance));
    Resources::recycle(std::move(windowFigures.depth));
    }
  if(settings.farView<=0.f && !settings.openSea && !backdropZ.isEmpty())
    Resources::recycle(std::move(backdropZ));
  if(settings.heatHaze<=0 && !heat.scene.isEmpty())
    Resources::recycle(std::move(heat.scene));
  if(settings.realFire<1 && !hasRealRooms() && !fire.noise.isEmpty()) {
    Resources::recycle(std::move(fire.noise));
    fire.noiseReady = false;
    }
  if(settings.realFire<2) {
    for(auto& g:fire.grid) {
      for(int i=0; i<2; ++i) {
        if(!g.velocity[i].isEmpty())
          Resources::recycle(std::move(g.velocity[i]));
        if(!g.heat[i].isEmpty())
          Resources::recycle(std::move(g.heat[i]));
        if(!g.pressure[i].isEmpty())
          Resources::recycle(std::move(g.pressure[i]));
        }
      if(!g.aux.isEmpty())
        Resources::recycle(std::move(g.aux));
      }
    }
  if((!settings.cloudShadowExact || !settings.clouds3d) && !sky.cloudShadow.isEmpty())
    Resources::recycle(std::move(sky.cloudShadow));
  if(!settings.lowFog && !sky.lowFog.isEmpty())
    Resources::recycle(std::move(sky.lowFog));
  if(settings.sunRays<=0) {
    if(!sky.sunRays.isEmpty()) {
      Resources::recycle(std::move(sky.sunRays));
      Resources::recycle(std::move(sky.sunRaysTmp));
      }
    if(!sky.sunShafts.isEmpty())
      Resources::recycle(std::move(sky.sunShafts));
    }
  }

void Renderer::prepareCloudNoise(Encoder<CommandBuffer>& cmd) {
  if(sky.cloudNoiseReady)
    return;
  auto& noise = usesImage3d(sky.cloudNoise, TextureFormat::RGBA8, 128, 128, 128);
  cmd.setDebugMarker("Clouds noise");
  cmd.setFramebuffer({});
  cmd.setBinding(0, noise);
  cmd.setPipeline(shaders.cloudsNoise);
  cmd.dispatchThreads(128, 128, 128);
  sky.cloudNoiseReady = true;
  }

// [PATCHES] cloudShadowExact: the map of the shadows of the clouds, a sixteenth of it per frame (cloud_shadow.comp)
void Renderer::prepareCloudShadow(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  if(!sky.cloudShadowActive) {
    sky.cloudShadowValid = false;
    return;
    }
  auto& scene = wview.sceneGlobals();
  prepareCloudNoise(cmd);

  const Vec3 sun   = wview.mainLight().dir();
  const Vec3 cam   = scene.originLwc;
  float      cover = 0, dark = 0;
  if(auto game = Gothic::inst().gameSession()) {
    cover = game->weather().clouds();
    dark  = game->weather().deck().z;
    }
  // half a degree of the sun, 100 m of the camera in one frame: sleep, a teleport, the weather set by hand
  const bool full = !sky.cloudShadowValid ||
                    Vec3::dotProduct(sun, sky.cloudShadowSun)<0.99996f ||
                    (cam-sky.cloudShadowCam).length()>10000.f ||
                    std::abs(cover-sky.cloudShadowCover)>0.03f || std::abs(dark-sky.cloudShadowDark)>0.05f;
  sky.cloudShadowValid = true;
  sky.cloudShadowSun   = sun;
  sky.cloudShadowCam   = cam;
  sky.cloudShadowCover = cover;
  sky.cloudShadowDark  = dark;

  static constexpr uint32_t Slices = 16;
  const uint32_t size  = uint32_t(sky.cloudShadow.w());
  const uint32_t rows  = full ? size : size/Slices;
  const uint32_t first = full ? 0u   : sky.cloudShadowSlice*rows;
  sky.cloudShadowSlice = uint8_t((sky.cloudShadowSlice+1)%Slices);

  cmd.setDebugMarker("Cloud shadow");
  cmd.setFramebuffer({});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sky.cloudShadow);
  cmd.setBinding(2, sky.cloudNoise, Sampler::bilinear());
  const struct { uint32_t firstRow; float soft; } push = {first, settings.cloudSoft};
  cmd.setPushData(&push, sizeof(push));
  cmd.setPipeline(shaders.cloudShadow);
  cmd.dispatchThreads(size, rows);
  }

void Renderer::prepareClouds3d(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  if(!sky.clouds3dActive) {
    sky.cloudsValid = false;
    if(!settings.clouds3d && !sky.clouds3d.isEmpty()) {
      // switched off: the memory goes back as well
      Resources::recycle(std::move(sky.clouds3d));
      for(auto& h:sky.cloudsHistory)
        Resources::recycle(std::move(h));
      Resources::recycle(std::move(sky.cloudNoise));
      Resources::recycle(std::move(sky.cloudsSkyTiles));
      sky.cloudNoiseReady = false;
      }
    return;
    }
  auto& scene = wview.sceneGlobals();
  prepareCloudNoise(cmd);

  // a third of the screen: clouds are soft, and only the sky shows them, so nothing has to be fitted to edges
  auto& target = usesAttachment(sky.clouds3d, TextureFormat::RGBA16F, uint32_t(zbuffer.w()+2)/3, uint32_t(zbuffer.h()+2)/3);
  // The march looks through another place of its pixels in every frame, Halton(2,3) over 16 frames
  struct PushMarch {
    Vec2  size;
    Vec2  jitter;
    float frame;
    float refresh;
    float coarse;
    float soft;
    } march;
  const uint32_t phase = sky.cloudsFrame%16 + 1;
  march.size   = Vec2(float(target.w()), float(target.h()));
  march.jitter = Vec2(halton(phase,2)-0.5f, halton(phase,3)-0.5f);
  march.frame  = float(sky.cloudsFrame%64);

  // gathered over the frames at twice the size of the march
  const Size size    = Size(target.w()*2, target.h()*2);
  const bool resized = sky.cloudsHistory[0].size()!=size;
  for(auto& h:sky.cloudsHistory)
    usesAttachment(h, TextureFormat::RGBA16F, size);
  // with a picture to keep, what the land hides is marched only every 16th frame
  const bool skip = settings.cloudsSkipHidden && sky.cloudsValid && !resized;
  march.refresh = skip ? float(sky.cloudsFrame%16) : -1.f;
  march.coarse  = settings.cloudsCoarse ? 1.f : 0.f;
  march.soft    = settings.cloudSoft;
  sky.cloudsFrame++;

  auto& skyTiles = usesImage2d(sky.cloudsSkyTiles, TextureFormat::R32U, tileCount(zbuffer.size(), 16));
  cmd.setDebugMarker("Clouds march");
  if(skip) {
    cmd.setFramebuffer({});
    cmd.setBinding(0, skyTiles);
    cmd.setBinding(1, zbuffer, Sampler::nearest());
    cmd.setPipeline(shaders.cloudsMask);
    cmd.dispatch(skyTiles.size());
    }

  cmd.setFramebuffer({{target, Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sky.transLut, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(2, sky.viewLut,  sky.sampler);
  cmd.setBinding(3, sky.cloudNoise, Sampler::bilinear());
  cmd.setBinding(4, skyTiles, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPushData(&march, sizeof(march));
  cmd.setPipeline(shaders.cloudsMarch);
  cmd.draw(nullptr, 0, 3);

  const uint8_t prev = sky.cloudsCurrent;
  sky.cloudsCurrent  = uint8_t(1-sky.cloudsCurrent);

  // the wind has carried the clouds on: the drift counts down in cells of 500 m and wraps at 512
  float drift = 0;
  if(auto game = Gothic::inst().gameSession())
    drift = game->weather().deck().y;
  float cells = sky.cloudsDrift - drift;
  cells -= 512.f*std::round(cells/512.f);
  sky.cloudsDrift = drift;

  struct PushResolve {
    Vec2  jitter;
    float windDelta;
    float reset;
    } resolve;
  resolve.jitter    = march.jitter;
  resolve.windDelta = cells*500.f;
  resolve.reset     = (!sky.cloudsValid || resized) ? 1.f : 0.f;

  cmd.setDebugMarker("Clouds resolve");
  cmd.setFramebuffer({{sky.cloudsHistory[sky.cloudsCurrent], Tempest::Discard, Tempest::Preserve}});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, target,                  Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(2, sky.cloudsHistory[prev], Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPushData(&resolve, sizeof(resolve));
  cmd.setPipeline(shaders.cloudsResolve);
  cmd.draw(nullptr, 0, 3);
  sky.cloudsValid = true;
  }

void Renderer::prepareSSAO(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  if(!settings.zCloudShadowScale)
    return;
  // ssao
  struct PushSsao {
    Matrix4x4 proj;
    Matrix4x4 projInv;
    } push;
  push.proj    = proj;
  push.projInv = proj;
  push.projInv.inverse();

  auto& device = Resources::device();
  const bool halfResolution = settings.ssaoHalfResolution && device.properties().hasStorageFormat(TextureFormat::RG32F);
  const auto aoSize = halfResolution ? Size((zbuffer.w()+1)/2, (zbuffer.h()+1)/2) : zbuffer.size();
  const auto aoFormat = halfResolution ? TextureFormat::RG32F : ssao.aoFormat;
  if(ssao.ssaoBuf.size()!=aoSize || ssao.ssaoBuf.format()!=aoFormat || ssao.ssaoBlur.size()!=zbuffer.size()) {
    Resources::recycle(std::move(ssao.ssaoBuf));
    Resources::recycle(std::move(ssao.ssaoBlur));
    ssao.ssaoBuf  = device.image2d(aoFormat, aoSize);
    ssao.ssaoBlur = device.image2d(ssao.aoFormat, zbuffer.size());
    }

  cmd.setFramebuffer({});
  cmd.setDebugMarker("SSAO");

  cmd.setBinding(0, ssao.ssaoBuf);
  cmd.setBinding(1, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(2, gbufDiffuse, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(3, gbufNormal,  Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setBinding(4, zbuffer,     Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPushData(&push, sizeof(push));
  cmd.setPipeline(halfResolution ? shaders.ssaoHalf : shaders.ssao);
  cmd.dispatchThreads(ssao.ssaoBuf.size());

  cmd.setDebugMarker(halfResolution ? "SSAO upsample" : "SSAO blur");
  cmd.setBinding(0, ssao.ssaoBlur);
  cmd.setBinding(1, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  if(halfResolution)
    cmd.setBinding(2, ssao.ssaoBuf, Sampler::nearest(ClampMode::ClampToEdge));
  else
    cmd.setBinding(2, ssao.ssaoBuf);
  cmd.setBinding(3, zbuffer, Sampler::nearest(ClampMode::ClampToEdge));
  cmd.setPipeline(halfResolution ? shaders.ssaoUpsample : shaders.ssaoBlur);
  cmd.dispatchThreads(ssao.ssaoBlur.size());
  }

void Renderer::prepareShadowMask(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  if(shadow.directLightPso!=&shaders.directLightMask && shadow.directLightPso!=&shaders.directLightMaskRq)
    return;
  auto& scene = wview.sceneGlobals();
  auto& mask  = usesImage2d(shadow.mask,    TextureFormat::RGBA16F, zbuffer.size());
  auto& tmp   = usesImage2d(shadow.maskTmp, TextureFormat::RGBA16F, zbuffer.size());

  if(settings.rtShadows) {
    cmd.setDebugMarker("Shadow-mask-RT");
    cmd.setFramebuffer({});
    auto originLwc = scene.originLwc;
    cmd.setPushData(&originLwc, sizeof(originLwc));
    cmd.setBinding(0,  scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1,  mask);
    cmd.setBinding(2,  gbufNormal, Sampler::nearest());
    cmd.setBinding(3,  zbuffer,    Sampler::nearest());
    cmd.setBinding(12, *capsules.current);
    cmd.setBinding(4,  shadowMap[0], Resources::shadowSampler());
    cmd.setBinding(5,  shadowMap[1], Resources::shadowSampler());
    cmd.setBinding(6,  scene.rtScene.tlas);
    cmd.setBinding(7,  Sampler::bilinear());
    cmd.setBinding(8,  scene.rtScene.tex);
    cmd.setBinding(9,  scene.rtScene.vbo);
    cmd.setBinding(10, scene.rtScene.ibo);
    cmd.setBinding(11, scene.rtScene.rtDesc);
    cmd.setPipeline(shaders.shadowMaskRt);
    cmd.dispatchThreads(mask.size());

    cmd.setDebugMarker("Shadow-blur");
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, tmp);
    cmd.setBinding(2, mask, Sampler::nearest());
    cmd.setPipeline(shaders.shadowBlurHRt);
    cmd.dispatchThreads(tmp.size());

    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, mask);
    cmd.setBinding(2, tmp, Sampler::nearest());
    cmd.setPipeline(shaders.shadowBlurVRt);
    cmd.dispatchThreads(mask.size());
    return;
    }
  auto& pen   = usesImage2d(shadow.penumbra, TextureFormat::RGBA16F, uint32_t(zbuffer.w()+1)/2, uint32_t(zbuffer.h()+1)/2);

  cmd.setDebugMarker("Shadow-mask");
  cmd.setFramebuffer({});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, pen);
  cmd.setBinding(2, gbufNormal, Sampler::nearest());
  cmd.setBinding(3, zbuffer,    Sampler::nearest());
  cmd.setBinding(4, shadowMap[0], Resources::shadowSampler());
  cmd.setBinding(5, shadowMap[1], Resources::shadowSampler());
  cmd.setPipeline(shaders.shadowPenumbra);
  cmd.dispatchThreads(pen.size());

  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, mask);
  cmd.setBinding(2, gbufNormal, Sampler::nearest());
  cmd.setBinding(3, zbuffer,    Sampler::nearest());
  cmd.setBinding(4, shadowMap[0], Resources::shadowSampler());
  cmd.setBinding(5, shadowMap[1], Resources::shadowSampler());
  cmd.setBinding(6, pen, Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setPipeline(shaders.shadowMask);
  cmd.dispatchThreads(mask.size());

  cmd.setDebugMarker("Shadow-blur");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, tmp);
  cmd.setBinding(2, mask, Sampler::nearest());
  cmd.setPipeline(shaders.shadowBlurH);
  cmd.dispatchThreads(tmp.size());

  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, mask);
  cmd.setBinding(2, tmp, Sampler::nearest());
  cmd.setPipeline(shaders.shadowBlurV);
  cmd.dispatchThreads(mask.size());
  }

void Renderer::prepareFog(Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  auto& scene  = wview.sceneGlobals();
  auto& device = Resources::device();

  if(sky.quality!=PathTrace) {
    cmd.setDebugMarker("Fog-lighting-volume");
    auto& shader = sky.quality==VolumetricLQ ? shaders.fogViewLut3d : shaders.fogViewLutSep;
    cmd.setFramebuffer({});
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, sky.transLut,     sky.sampler);
    cmd.setBinding(2, sky.multiScatLut, sky.sampler);
    cmd.setBinding(3, sky.cloudsLut,    Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setBinding(4, sky.fogLut3D,     Sampler::bilinear(ClampMode::ClampToEdge));
    if(sky.quality==VolumetricHQ || sky.quality==Epipolar)
      cmd.setBinding(5, sky.fogLut3DMs);
    cmd.setPipeline(shader);
    cmd.dispatchThreads(uint32_t(sky.fogLut3D.w()), uint32_t(sky.fogLut3D.h()));
    }

  if(settings.shadowMethod==ShadowMethod::VirtualShadowMap && !settings.pathTraceEnabled && (sky.quality==VolumetricHQ || sky.quality==Epipolar)) {
    cmd.setFramebuffer({});
    cmd.setDebugMarker("VSM-epipolar-fog");
    cmd.setBinding(0, epipolar.epTrace);
    cmd.setBinding(1, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(2, epipolar.epipoles);
    cmd.setBinding(3, vsm.pageTbl);
    cmd.setBinding(4, vsm.pageData);
    cmd.setPipeline(shaders.vsmFogShadow);
    cmd.dispatchThreads(epipolar.epTrace.size());
    }

  switch(sky.quality) {
    case None:
    case VolumetricLQ:
      break;
    case VolumetricHQ: {
      cmd.setDebugMarker("Fog-sunshaft-occlusion");
      const bool epipolarOcclusion = settings.shadowMethod==ShadowMethod::VirtualShadowMap && !settings.pathTraceEnabled;
      // 32 shadow map taps per pixel; the fog pass scales its lookup to the occlusion size
      auto occlusionSize = zbuffer.size();
      if(sky.fogHalfResolution && !epipolarOcclusion)
        occlusionSize = Size((occlusionSize.w+1)/2, (occlusionSize.h+1)/2);
      auto& occlusionLut = usesImage2d(sky.occlusionLut, TextureFormat::R32U, occlusionSize);
      if(epipolarOcclusion) {
        cmd.setFramebuffer({});
        cmd.setBinding(0, occlusionLut);
        cmd.setBinding(1, epipolar.epTrace);
        cmd.setBinding(2, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
        cmd.setBinding(3, epipolar.epipoles);
        cmd.setBinding(4, zbuffer);
        cmd.setPipeline(shaders.fogEpipolarOcclusion);
        cmd.dispatchThreads(zbuffer.size());
        } else {
        cmd.setFramebuffer({});
        cmd.setBinding(2, zbuffer, Sampler::nearest());
        cmd.setBinding(3, scene.uboGlobal[SceneGlobals::V_Main]);
        cmd.setBinding(4, occlusionLut);
        cmd.setBinding(5, shadowMap[1], Resources::shadowSampler());
        cmd.setPipeline(shaders.fogOcclusion);
        cmd.dispatchThreads(occlusionLut.size());
        }
      break;
      }
    case Epipolar:{
      // experimental
      if(vsm.fogDbg.isEmpty())
        vsm.fogDbg = device.image2d(sky.lutRGBFormat, 1024, 2*1024);
      cmd.setFramebuffer({});
      cmd.setDebugMarker("VSM-trace");
      cmd.setBinding(0, vsm.fogDbg);
      cmd.setBinding(1, epipolar.epTrace);
      cmd.setBinding(2, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
      cmd.setBinding(3, epipolar.epipoles);
      cmd.setBinding(4, zbuffer);
      cmd.setBinding(5, sky.transLut,   sky.sampler);
      cmd.setBinding(6, sky.cloudsLut,  Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setBinding(7, sky.fogLut3DMs, Sampler::bilinear(ClampMode::ClampToEdge));
      cmd.setPipeline(shaders.vsmFogTrace);
      cmd.dispatchThreads(epipolar.epTrace.size());
      break;
      }
    case PathTrace: {
      break;
      }
    }

  // the rays fade within a third of the screen from the sun, so a sun far off screen adds nothing
  sky.sunShaftsActive = false;
  if(sky.quality==VolumetricHQ && settings.sunShafts && !shaders.sunShafts.isEmpty()) {
    const Vec3 sun = wview.sky().sunLight().dir();
    Vec4 clip = Vec4(sun.x, sun.y, sun.z, 0);
    viewProj.project(clip);
    sky.sunShaftsActive = sun.y>0 && clip.w>0 && std::abs(clip.x/clip.w)<1.7f && std::abs(clip.y/clip.w)<1.7f;
    }
  if(sky.sunShaftsActive) {
    auto& shafts = usesImage2d(sky.sunShafts, TextureFormat::R16, uint32_t(zbuffer.w()+3)/4, uint32_t(zbuffer.h()+3)/4);
    cmd.setDebugMarker("Sun-shafts");
    cmd.setFramebuffer({});
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, shafts);
    cmd.setBinding(2, zbuffer, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.sunShaftsTrace);
    cmd.dispatchThreads(shafts.size());
    }

  // Rays in the near air need a shadow map of the far layer; the virtual shadow maps have none
  sky.sunRaysActive = settings.sunRays>0 && !shaders.sunRays.isEmpty() && sky.quality!=PathTrace &&
                      !shadowMap[1].isEmpty() && shadowMap[1].w()>1 && wview.mainLight().dir().y>0;
  if(sky.sunRaysActive) {
    const auto size = Size((zbuffer.w()+1)/2, (zbuffer.h()+1)/2);
    auto& rays = usesImage2d(sky.sunRays,    TextureFormat::RG32F, size);
    auto& tmp  = usesImage2d(sky.sunRaysTmp, TextureFormat::RG32F, size);
    cmd.setDebugMarker("Sun-rays");
    cmd.setFramebuffer({});
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, rays);
    cmd.setBinding(2, zbuffer,      Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setBinding(3, shadowMap[1], Resources::shadowSampler());
    cmd.setPipeline(shaders.sunRaysTrace);
    cmd.dispatchThreads(rays.size());

    cmd.setBinding(0, tmp);
    cmd.setBinding(1, rays, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.sunRaysBlurH);
    cmd.dispatchThreads(tmp.size());

    cmd.setBinding(0, rays);
    cmd.setBinding(1, tmp, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.sunRaysBlurV);
    cmd.dispatchThreads(rays.size());
    }
  }

void Renderer::prepareEpipolar(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  const bool doVolumetricFog = sky.quality!=VolumetricLQ && sky.quality!=PathTrace;
  if(!doVolumetricFog ||
     (settings.shadowMethod!=ShadowMethod::VirtualShadowMap &&
      (settings.shadowMethod!=ShadowMethod::SoftwareRayTracing || sky.quality!=Epipolar))) {
    return;
    }

  auto& scene  = wview.sceneGlobals();

  auto& epTrace      = usesImage2d(epipolar.epTrace,  TextureFormat::R16,  1024, 2*1024);
  auto& epipoles     = usesSsbo   (epipolar.epipoles, shaders.fogEpipolarVsm.sizeofBuffer(3, size_t(epipolar.epTrace.h())));
  auto& occlusionLut = usesImage2d(sky.occlusionLut, TextureFormat::R32U, zbuffer.size());

  cmd.setDebugMarker("Fog-epipolar");
  cmd.setFramebuffer({});
  cmd.setBinding(0, occlusionLut);
  cmd.setBinding(1, epTrace);
  cmd.setBinding(2, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(3, epipoles);
  cmd.setBinding(4, zbuffer);
  cmd.setPipeline(shaders.fogEpipolarVsm);
  cmd.dispatch(uint32_t(epTrace.h()));
  }

void Renderer::prepareLightsBvh(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  if(!Shaders::isLightsTreeSupported())
    return;

  struct Push {
    uint32_t numLightsPot;
    uint32_t numLights;
    } push = {};
  const uint32_t numLights = uint32_t(wview.lights().size());
  push.numLightsPot = nextPot(numLights);
  push.numLights    = numLights;

  auto& lightsSsbo = wview.lights().lightsSsbo();
  auto& bvhMorton  = usesSsbo(lightsTree.bvhMorton,   shaders.lightsBvh.sizeofBuffer(1, push.numLightsPot));
  auto& bvhAlux    = usesSsbo(lightsTree.bvhAlux,     shaders.lightsBvh.sizeofBuffer(2, numLights * 2));
  auto& ctrl       = usesSsboInit(lightsTree.bvhCtrl, shaders.lightsBvh.sizeofBuffer(3, (numLights + 31 )/32));

  const bool ltree = settings.pathTraceEnabled;
  const bool lbvh  = (settings.giMethod==GiMethod::IrrC);

  cmd.setDebugMarker("LightsTree");
  cmd.setFramebuffer({});
  cmd.setPushData(push);
  cmd.setBinding(0, lightsSsbo);
  cmd.setBinding(1, bvhMorton);
  cmd.setBinding(2, bvhAlux);
  cmd.setBinding(3, ctrl);

  cmd.setPipeline(shaders.lightsMorton);
  cmd.dispatch(1); // single pass, for simplicity

  if(ltree) {
    auto& tree = usesSsbo(lightsTree.tree, shaders.lightsTree.sizeofBuffer(4, numLights * 2));
    cmd.setBinding(4, tree);
    cmd.setPipeline(shaders.lightsTopology);
    cmd.dispatchThreads(numLights);

    cmd.setPipeline(shaders.lightsTree);
    cmd.dispatchThreads(numLights);
    }

  if(lbvh) {
    auto& bvh = usesSsbo(lightsTree.bvh, shaders.lightsBvh.sizeofBuffer(4, numLights * 2));
    cmd.setBinding(4, bvh);
    cmd.setPipeline(shaders.lightsTopology);
    cmd.dispatchThreads(numLights);

    cmd.setPipeline(shaders.lightsBvh);
    cmd.dispatchThreads(numLights);
    }
  }

void Renderer::prepareSurfels(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview) {
  static bool enable = true;
  if(!enable)
    return;

  if(settings.giMethod!=GiMethod::IrrC || !settings.zCloudShadowScale)
    return;

  const uint32_t maxSurfels = surf.maxSurfels;
  const int32_t  TileSize   = 96;
  const int32_t  LargeTile  = 128;
  const auto     binCount   = tileCount(zbuffer.size(), TileSize);

  auto& scene    = wview.sceneGlobals();
  auto& irrImage = usesImage2d (surf.irrImage, TextureFormat::RGBA16F, zbuffer.size());
  auto& surfels  = usesSsboInit(surf.surfels,  shaders.surfAlloc.sizeofBuffer(4, maxSurfels));

  auto& surfCnts = usesImage2d(surf.surfCnts, TextureFormat::R32U, binCount);
  auto& surfBins = usesImage2d(surf.surfBins, TextureFormat::R32U, binCount);
  auto& surfList = usesSsbo   (surf.surfList, 16*maxSurfels*sizeof(uint32_t));

  struct Push {
    Vec3     originLwc;
    uint32_t tileSize;
    uint32_t pass;
    } push = {};
  push.originLwc = scene.originLwc;
  push.tileSize  = uint32_t(TileSize);
  push.pass      = 0;

  cmd.setDebugMarker("Surfels");
  cmd.setFramebuffer({});

  if(surf.gbuffFree.isEmpty()) {
    auto& gbuffFree = usesSsbo(surf.gbuffFree, shaders.surfFList.sizeofBuffer(0, maxSurfels));
    cmd.setPushData(surf.gbufTilesX);
    cmd.setBinding(0, gbuffFree);
    cmd.setPipeline(shaders.surfFList);
    cmd.dispatchThreads(maxSurfels);
    }

  // prev-frame
  {
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, zbuffer);
    cmd.setBinding(2, surfels);

    cmd.setPipeline(shaders.surfUpdate);
    cmd.dispatchThreads(maxSurfels);

    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, hiz.hiZ);
    cmd.setBinding(2, zbuffer);
    cmd.setBinding(3, surfels);
    cmd.setBinding(4, surf.gbuffFree);
    cmd.setPushData(scene.znear);

    cmd.setPipeline(shaders.surfCulling);
    cmd.dispatchThreads(maxSurfels);

    cmd.setPipeline(shaders.surfCompact);
    cmd.dispatch(1);
  }

  static bool rays = true;
  if(rays) {
    surfelsTrace(cmd, wview, surfels, false);
    }

  static bool apply = true;
  if(apply) {
    surfelsBinning(cmd, wview, TileSize, false);
    surfelsApply(cmd, wview, TileSize, false);
    }

  // current-frame
  static bool alloc = true;
  if(alloc) {
    cmd.setPushData(push);
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, irrImage);
    cmd.setBinding(2, gbufNormal);
    cmd.setBinding(3, zbuffer);
    cmd.setBinding(4, surfels);
    cmd.setBinding(5, surf.gbuffFree);

    const auto tc = tileCount(zbuffer.size(), LargeTile);
    cmd.setPipeline(shaders.surfAlloc);
    cmd.dispatch(tc);
    }

  static bool gc = true;
  if(gc) {
    surfelsBinning(cmd, wview, TileSize, false);

    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(3, surfels);
    //
    cmd.setBinding(6, surfCnts);
    cmd.setBinding(7, surfBins);
    cmd.setBinding(8, surfList);

    //cmd.setPushData(push);
    //cmd.setPipeline(shaders.surfBinSort); // assist with stable GC
    //cmd.dispatch(surfBins.size());

    cmd.setPushData(push);
    cmd.setPipeline(shaders.surfDecimate);
    cmd.dispatchThreads(maxSurfels);
    }

  if(rays) {
    surfelsTrace(cmd, wview, surfels, true);
    }

  if(apply) {
    surfelsBinning(cmd, wview, TileSize, true);
    surfelsApply(cmd, wview, TileSize, true);
    }
  }

void Renderer::surfelsApply(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, int32_t tileSize, bool postPass) {
  auto& scene = wview.sceneGlobals();

  auto& irrImage  = surf.irrImage;
  auto& surfels   = surf.surfels;
  auto& surfCnts  = surf.surfCnts;
  auto& surfBins  = surf.surfBins;
  auto& surfList  = surf.surfList;

  // auto& irrImage2 = usesAttachment(surf.irrImage2, TextureFormat::RGBA16F, zbuffer.size());
  // (void)irrImage2;

  struct Push {
    Vec3     originLwc;
    uint32_t tileSize;
    uint32_t pass;
    } push = {};
  push.originLwc = scene.originLwc;
  push.tileSize  = uint32_t(tileSize);
  push.pass      = postPass ? 1 : 0;

  cmd.setPushData(push);
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, irrImage);
  cmd.setBinding(2, gbufNormal);
  cmd.setBinding(3, zbuffer);
  cmd.setBinding(4, surfels);
  //
  cmd.setBinding(6, surfCnts);
  cmd.setBinding(7, surfBins);
  cmd.setBinding(8, surfList);

  cmd.setPipeline(shaders.surfApply);
  cmd.dispatchThreads(zbuffer.size());
  }

void Renderer::surfelsBinning(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, int32_t tileSize, bool postPass) {
  const  uint32_t maxSurfels = surf.maxSurfels;

  auto& scene       = wview.sceneGlobals();
  auto& surfels     = surf.surfels;
  auto& binCtrl     = usesSsboInit(surf.surfBinsCtrl, sizeof(uint32_t));
  auto& surfCnts    = surf.surfCnts;
  auto& surfBins    = surf.surfBins;
  auto& surfList    = surf.surfList;

  struct Push {
    int32_t tileSize;
    int32_t allocPass;
    int32_t postPass;
    } push = {};
  push.tileSize = tileSize;
  push.postPass = postPass ? 1 : 0;

  cmd.setPushData(push);
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, binCtrl);
  cmd.setBinding(2, surfels);
  cmd.setBinding(3, surfCnts);
  cmd.setBinding(4, surfBins);
  cmd.setBinding(5, surfList);

  cmd.setPipeline(shaders.surfBinClear);
  cmd.dispatchThreads(surfBins.size());

  push.allocPass = 0;
  cmd.setPushData(push);
  cmd.setPipeline(shaders.surfBinPass);
  cmd.dispatchThreads(maxSurfels); //TODO: indirect

  cmd.setPipeline(shaders.surfBinAlloc);
  cmd.dispatchThreads(surfBins.size());

  push.allocPass = 1;
  cmd.setPushData(push);
  cmd.setPipeline(shaders.surfBinPass);
  cmd.dispatchThreads(maxSurfels);
  }

void Renderer::surfelsTrace(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, StorageBuffer& surfels, bool postPass) {
  static int giMethod = 0;

  auto& scene = wview.sceneGlobals();

  const Tempest::ComputePipeline* pso = &shaders.surfRaycast;
  if(giMethod==1)
    pso = &shaders.surfPathtrace;

  const uint32_t gbufX = surf.gbufTilesX * uint32_t(surf.gbufTile.x);
  const uint32_t gbufY = surf.gbufTilesY * uint32_t(surf.gbufTile.y);

  auto& gbuffDiff = usesImage2d(surf.gbuffDiff, TextureFormat::RGBA8, gbufX, gbufY);
  auto& gbuffNorm = usesImage2d(surf.gbuffNorm, TextureFormat::RGBA8, gbufX, gbufY);
  auto& gbuffHitT = usesImage2d(surf.gbuffHitT, TextureFormat::R16,   gbufX, gbufY);

  const uint32_t pass = postPass ? 1 : 0;
  cmd.setPushData(pass);
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, surfels);
  cmd.setBinding(2, sky.viewCldLut, sky.sampler);
  cmd.setBinding(3, gbuffDiff);
  cmd.setBinding(4, gbuffNorm);
  cmd.setBinding(5, gbuffHitT);
  cmd.setBinding(6, scene.rtScene.tlas);
  cmd.setBinding(7, Sampler::trillinear());
  cmd.setBinding(8, scene.rtScene.tex);
  cmd.setBinding(9, scene.rtScene.vbo);
  cmd.setBinding(10,scene.rtScene.ibo);
  cmd.setBinding(11,scene.rtScene.rtDesc);
  cmd.setBinding(12,shadowMap[1]);
  cmd.setBinding(13,lightsTree.bvh);

  cmd.setPipeline(*pso);
  const uint32_t offset = postPass ? sizeof(uint32_t) : 0;
  if(!(giMethod==0 && postPass==false)) {
    cmd.dispatchIndirect(surfels, offset);
    // cmd.dispatchThreads(maxSurfels);
    }

  if(giMethod==0) {
    cmd.setPipeline(shaders.surLighting);
    cmd.dispatchIndirect(surfels, offset);
    }
  }

void Renderer::prepareIrradiance(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  auto& scene = wview.sceneGlobals();

  cmd.setDebugMarker("Irradiance");
  cmd.setFramebuffer({});
  cmd.setBinding(0, sky.irradianceLut);
  cmd.setBinding(1, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(2, sky.viewCldLut, sky.sampler);
  cmd.setPipeline(shaders.irradiance);
  cmd.dispatch(1);
  }

void Renderer::prepareMicrorendering(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  if(settings.giMethod!=GiMethod::Microrendering)
    return;

  static bool dbgRendering = false;

  const uint32_t vbufferSize  = 512;
  const uint32_t visTileSize  = 16;
  const uint32_t tilesPerRow  = vbufferSize / visTileSize;
  const uint32_t maxAlloc     = tilesPerRow * tilesPerRow;
  const uint32_t maxProbes    = microrendering.maxProbes;
  const uint32_t gbufferSize  = microrendering.atlasDim * visTileSize;

  const auto& scene = wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main];
  const auto& bvh   = wview.landscape().bvh();
  if(bvh.isEmpty())
    return;

  auto& hashTable   = usesSsboInit(microrendering.hashTable, 2'097'152 * sizeof(uint32_t)); // 8MB
  auto& voteTable   = usesSsboInit(microrendering.voteTable,  microrendering.hashTable.byteSize());
  auto& probes      = usesSsboInit(microrendering.probes, shaders.microrendering.request.sizeofBuffer(6, maxProbes));
  auto& allocQueue  = usesSsboInit(microrendering.allocQueue, shaders.microrendering.alloc.sizeofBuffer(7, maxAlloc));
  auto& reuseBit    = usesSsboInit(microrendering.reuseBit, (maxProbes + 31) / 32 * sizeof(uint32_t));
  auto& freeList    = usesSsbo(microrendering.freeList,    shaders.microrendering.freeList.sizeofBuffer(9, maxProbes));
  auto& renderQueue =
      usesSsboInit(microrendering.renderQueue, shaders.microrendering.newProbes.sizeofBuffer(10, maxAlloc));
  auto& lightingQueue =
      usesSsbo(microrendering.lightingQueue, shaders.microrendering.lightingTask.sizeofBuffer(9, maxProbes - 1));
  auto& vbuffer     = usesImage2d(microrendering.vbuffer, TextureFormat::R32U, vbufferSize, vbufferSize);
  auto& gbufDiff    = usesImage2d(microrendering.gbufDiff, TextureFormat::RGBA8, gbufferSize, gbufferSize);
  auto& gbufNorm    = usesImage2d(microrendering.gbufNorm, TextureFormat::RGBA8, gbufferSize, gbufferSize);

  cmd.setFramebuffer({});
  cmd.setDebugMarker("GI-Init");
  {
    cmd.setBinding(0, reuseBit);
    cmd.setBinding(1, allocQueue);
    cmd.setBinding(2, freeList);
    cmd.setBinding(3, lightingQueue);
    cmd.setPipeline(shaders.microrendering.init);
    cmd.dispatchThreads(reuseBit.byteSize() / sizeof(uint32_t));
  }

  cmd.setDebugMarker("GI-Alloc");
  {
    cmd.setBinding(0, scene);
    cmd.setBinding(2, gbufNormal, Sampler::nearest());
    cmd.setBinding(3, zbuffer,    Sampler::nearest());
    cmd.setBinding(4, voteTable);
    cmd.setBinding(5, hashTable);
    cmd.setBinding(6, probes);
    cmd.setBinding(7, allocQueue);
    cmd.setBinding(8, reuseBit);
    cmd.setBinding(9, freeList);
    cmd.setBinding(10, renderQueue);

    cmd.setPipeline(shaders.microrendering.request);
    cmd.dispatchThreads(zbuffer.size());

    cmd.setPipeline(shaders.microrendering.alloc);
    cmd.dispatchThreads(voteTable.byteSize() / sizeof(uint32_t));

    cmd.setPipeline(shaders.microrendering.freeList);
    cmd.dispatchThreads(microrendering.maxProbes);

    cmd.setPushData(uint32_t(dbgRendering));
    cmd.setPipeline(shaders.microrendering.newProbes);
    cmd.dispatch(1);

    cmd.setPipeline(shaders.microrendering.clearHash);
    cmd.dispatchThreads(hashTable.byteSize() / sizeof(uint32_t));

    cmd.setPipeline(shaders.microrendering.hash);
    cmd.dispatchThreads(microrendering.maxProbes);
  }

  cmd.setDebugMarker("GI-Raycast");
  {
    cmd.setBinding(0, vbuffer);
    cmd.setBinding(1, bvh);
    cmd.setBinding(2, renderQueue);
    cmd.setPipeline(shaders.microrendering.raycast);
    cmd.dispatch(maxAlloc);
  }

  cmd.setDebugMarker("GI-Resolve");
  {
    cmd.setBinding(2, vbuffer);
    cmd.setBinding(3, gbufDiff);
    cmd.setBinding(4, gbufNorm);
    cmd.setPipeline(shaders.microrendering.resolve);
    cmd.dispatch(maxAlloc);
  }

  cmd.setDebugMarker("GI-Lighting");
  {
    cmd.setBinding(1, probes);
    cmd.setBinding(8, reuseBit);
    cmd.setBinding(9, lightingQueue);
    cmd.setPipeline(shaders.microrendering.lightingTask);
    cmd.dispatchThreads(reuseBit.byteSize() / sizeof(uint32_t));

    cmd.setBinding(0, scene);
    cmd.setBinding(2, sky.viewCldLut, sky.sampler);
    cmd.setBinding(3, gbufDiff, Sampler::nearest());
    cmd.setBinding(4, gbufNorm, Sampler::nearest());
    cmd.setBinding(5, sky.irradianceLut, Sampler::nearest());
    cmd.setPipeline(shaders.microrendering.lighting);
    cmd.dispatchIndirect(lightingQueue, 0);
  }
  }

void Renderer::prepareGi(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  if(settings.giMethod==GiMethod::Ddgi && settings.zCloudShadowScale) {
    prepareDdgi(cmd, wview);
    return;
    }
  if(settings.giMethod!=GiMethod::Probes || !settings.zCloudShadowScale) {
    return;
    }

  const bool fisrtFrame = gi.voteTable.isEmpty();

  auto& hashTable          = usesSsbo(gi.hashTable, 2'097'152*sizeof(uint32_t)); // 8MB
  auto& voteTable          = usesSsbo(gi.voteTable, gi.hashTable.byteSize());
  auto& probes             = usesSsbo(gi.probes,    gi.maxProbes*32 + 64);       // probes and header
  auto& freeList           = usesSsbo(gi.freeList,  gi.maxProbes*sizeof(uint32_t) + sizeof(int32_t));
  auto& probesGBuffDiff    = usesImage2d(gi.probesGBuffDiff,    TextureFormat::RGBA8, gi.atlasDim*16, gi.atlasDim*16); // 16x16 tile
  auto& probesGBuffNorm    = usesImage2d(gi.probesGBuffNorm,    TextureFormat::RGBA8, gi.atlasDim*16, gi.atlasDim*16);
  auto& probesGBuffRayT    = usesImage2d(gi.probesGBuffRayT,    TextureFormat::R16,   gi.atlasDim*16, gi.atlasDim*16);
  auto& probesLighting     = usesImage2d(gi.probesLighting,     TextureFormat::R11G11B10UF, gi.atlasDim*3, gi.atlasDim*2);
  auto& probesLightingPrev = usesImage2d(gi.probesLightingPrev, TextureFormat::R11G11B10UF, uint32_t(gi.probesLighting.w()), uint32_t(gi.probesLighting.h()));

  const auto&  scene   = wview.sceneGlobals();
  const size_t maxHash = hashTable.byteSize()/sizeof(uint32_t);

  cmd.setFramebuffer({});
  if(fisrtFrame) {
    cmd.setDebugMarker("GI-Init");
    cmd.setBinding(0, voteTable);
    cmd.setBinding(1, hashTable);
    cmd.setBinding(2, probes);
    cmd.setBinding(3, freeList);
    cmd.setPipeline(shaders.probeInit);
    cmd.dispatch(1);
    cmd.setPipeline(shaders.probeClearHash);
    cmd.dispatchThreads(maxHash);

    cmd.setBinding(0, probesLighting);
    cmd.setBinding(1, Resources::fallbackBlack());
    cmd.setPipeline(shaders.copyImg);
    cmd.dispatchThreads(probesLighting.size());
    }

  static bool alloc = true;
  cmd.setDebugMarker("GI-Alloc");
  cmd.setBinding(0, voteTable);
  cmd.setBinding(1, hashTable);
  cmd.setBinding(2, probes);
  cmd.setBinding(3, freeList);
  cmd.setPipeline(shaders.probeClear);
  cmd.dispatchThreads(maxHash);

  if(alloc) {
    cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
    cmd.setBinding(2, gbufNormal,  Sampler::nearest());
    cmd.setBinding(3, zbuffer,     Sampler::nearest());
    cmd.setBinding(4, voteTable);
    cmd.setBinding(5, hashTable);
    cmd.setBinding(6, probes);
    cmd.setBinding(7, freeList);
    cmd.setPipeline(shaders.probeVote);
    cmd.dispatchThreads(sceneDepth.size());

    cmd.setBinding(0, voteTable);
    cmd.setBinding(1, hashTable);
    cmd.setBinding(2, probes);
    cmd.setBinding(3, freeList);
    cmd.setPipeline(shaders.probePrune);
    cmd.dispatchThreads(gi.maxProbes);

    cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
    cmd.setBinding(2, gbufNormal,  Sampler::nearest());
    cmd.setBinding(3, zbuffer,     Sampler::nearest());
    cmd.setBinding(4, voteTable);
    cmd.setBinding(5, hashTable);
    cmd.setBinding(6, probes);
    cmd.setBinding(7, freeList);
    cmd.setPipeline(shaders.probeAlocation);
    cmd.dispatchThreads(sceneDepth.size());
    }

  cmd.setDebugMarker("GI-Trace");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, probesGBuffDiff);
  cmd.setBinding(2, probesGBuffNorm);
  cmd.setBinding(3, probesGBuffRayT);
  cmd.setBinding(4, hashTable);
  cmd.setBinding(5, probes);
  cmd.setBinding(6, scene.rtScene.tlas);
  cmd.setBinding(7, Sampler::bilinear());
  cmd.setBinding(8, scene.rtScene.tex);
  cmd.setBinding(9, scene.rtScene.vbo);
  cmd.setBinding(10,scene.rtScene.ibo);
  cmd.setBinding(11,scene.rtScene.rtDesc);
  cmd.setPipeline(shaders.probeTrace);
  cmd.dispatch(1024); // TODO: dispath indirect?

  cmd.setDebugMarker("GI-HashMap");
  cmd.setBinding(0, voteTable);
  cmd.setBinding(1, hashTable);
  cmd.setBinding(2, probes);
  cmd.setBinding(3, freeList);
  cmd.setPipeline(shaders.probeClearHash);
  cmd.dispatchThreads(maxHash);
  cmd.setPipeline(shaders.probeMakeHash);
  cmd.dispatchThreads(gi.maxProbes);

  cmd.setDebugMarker("GI-Lighting");
  cmd.setBinding(0, probesLightingPrev);
  cmd.setBinding(1, probesLighting);
  cmd.setPipeline(shaders.copyImg);
  cmd.dispatchThreads(probesLighting.size());

  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, probesLighting);
  cmd.setBinding(2, probesGBuffDiff, Sampler::nearest());
  cmd.setBinding(3, probesGBuffNorm, Sampler::nearest());
  cmd.setBinding(4, probesGBuffRayT, Sampler::nearest());
  cmd.setBinding(5, sky.viewCldLut,  sky.sampler);
  cmd.setBinding(6, shadowMap[1],    Sampler::bilinear());
  cmd.setBinding(7, probesLightingPrev, Sampler::nearest());
  cmd.setBinding(8, hashTable);
  cmd.setBinding(9, probes);
  cmd.setPipeline(shaders.probeLighting);
  cmd.dispatch(1024);
  }

void Renderer::prepareDdgi(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  // must match lighting/ddgi/ddgi_common.glsl
  const IVec3    dims     = {32,16,32};
  const uint32_t cascades = 3;
  const uint32_t count    = uint32_t(dims.x*dims.y*dims.z)*cascades;
  const uint32_t tiles   = 128;
  const float    spacing = 250;

  auto& device = Resources::device();
  auto& rays   = usesImage2d(ddgi.rays,       TextureFormat::RGBA16F, 64*tiles, count/tiles);
  auto& irr    = usesImage2d(ddgi.irradiance, TextureFormat::RGBA16F, tiles*8,  (count/tiles)*8);
  auto& dist   = usesImage2d(ddgi.distance,   TextureFormat::RGBA16F, tiles*16, (count/tiles)*16);
  auto& half   = usesImage2d(ddgi.half,       TextureFormat::RGBA16F, uint32_t(zbuffer.w()+1)/2, uint32_t(zbuffer.h()+1)/2);
  if(ddgi.probes.byteSize()!=count*sizeof(uint32_t)*8)
    ddgi.probes = device.ssbo(nullptr, count*sizeof(uint32_t)*8);

  for(uint32_t c=0; c<cascades; ++c) {
    const float s = spacing*float(1u<<(2*c));
    ddgi.push.origin[c][0] = int(std::floor(ddgi.camPos.x/s)) - dims.x/2;
    ddgi.push.origin[c][1] = int(std::floor(ddgi.camPos.y/s)) - dims.y/2;
    ddgi.push.origin[c][2] = int(std::floor(ddgi.camPos.z/s)) - dims.z/2;
    }
  ddgi.push.frame++;

  // A time skip (sleeping, the console) moves the sun at once; the slow blend would keep the old light for
  // many seconds, which the new exposure blows out. The scene uniforms see the new sun a frame later, so
  // the probes are refreshed in the three frames after the jump; push.reset counts them down from 3.
  const Vec3 sunDir = wview.sky().sunLight().dir();
  if(Vec3::dotProduct(sunDir, ddgi.sunDir) < std::cos(5.f*float(M_PI)/180.f))
    ddgi.resetFrames = 4;
  ddgi.sunDir     = sunDir;
  ddgi.push.reset = ddgi.resetFrames<4 ? ddgi.resetFrames : 0;
  if(ddgi.resetFrames>0)
    --ddgi.resetFrames;

  auto& scene = wview.sceneGlobals();
  cmd.setFramebuffer({});

  // point lights that reach the grid; hits up to a few meters outside of it still get torch light
  auto& lightList = usesSsbo(ddgi.lightList, 256*sizeof(uint32_t));
  struct LightsPush {
    Vec3     gridMin;
    uint32_t numLights = 0;
    Vec3     gridMax;
    } lp;
  const float margin = 1000;
  lp.gridMin   = Vec3(float(ddgi.push.origin[0][0]), float(ddgi.push.origin[0][1]), float(ddgi.push.origin[0][2]))*spacing - Vec3(margin);
  lp.gridMax   = lp.gridMin + Vec3(float(dims.x), float(dims.y), float(dims.z))*spacing + Vec3(2*margin);
  lp.numLights = uint32_t(wview.lights().size());
  cmd.setDebugMarker("GI-Probes-Lights");
  cmd.setBinding(0, wview.lights().lightsSsbo());
  cmd.setBinding(1, lightList);
  cmd.setPushData(lp);
  cmd.setPipeline(shaders.ddgiLightsClear);
  cmd.dispatch(1);
  cmd.setPipeline(shaders.ddgiLights);
  cmd.dispatchThreads(std::max<uint32_t>(lp.numLights, 1));

  auto& schedule = usesSsbo(ddgi.schedule, (4+count)*sizeof(uint32_t));
  cmd.setDebugMarker("GI-Probes-Schedule");
  cmd.setBinding(0, ddgi.probes);
  cmd.setBinding(1, schedule);
  cmd.setPushData(ddgi.push);
  cmd.setPipeline(shaders.ddgiScheduleClear);
  cmd.dispatch(1);
  cmd.setPipeline(shaders.ddgiSchedule);
  cmd.dispatchThreads(count);

  cmd.setDebugMarker("GI-Probes-Trace");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, rays);
  cmd.setBinding(2, ddgi.probes);
  cmd.setBinding(3, sky.viewCldLut, sky.sampler);
  cmd.setBinding(4, shadowMap[1],   Sampler::bilinear());
  cmd.setBinding(5, irr,            Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(6, scene.rtScene.tlas);
  cmd.setBinding(7, Sampler::bilinear());
  cmd.setBinding(8, scene.rtScene.tex);
  cmd.setBinding(9, scene.rtScene.vbo);
  cmd.setBinding(10,scene.rtScene.ibo);
  cmd.setBinding(11,scene.rtScene.rtDesc);
  cmd.setBinding(12,dist,           Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(13,wview.lights().lightsSsbo());
  cmd.setBinding(14,lightList);
  cmd.setBinding(15,schedule);
  cmd.setPushData(ddgi.push);
  cmd.setPipeline(shaders.ddgiTrace);
  cmd.dispatchIndirect(schedule, 0);

  // distance first: the irradiance pass marks the probes as up to date
  cmd.setDebugMarker("GI-Probes-Blend");
  cmd.setBinding(0, rays, Sampler::nearest());
  cmd.setBinding(1, dist);
  cmd.setBinding(2, ddgi.probes);
  cmd.setBinding(3, schedule);
  cmd.setPushData(ddgi.push);
  cmd.setPipeline(shaders.ddgiBlendDist);
  cmd.dispatchIndirect(schedule, 0);

  cmd.setBinding(0, rays, Sampler::nearest());
  cmd.setBinding(1, irr);
  cmd.setBinding(2, ddgi.probes);
  cmd.setBinding(3, schedule);
  cmd.setPushData(ddgi.push);
  cmd.setPipeline(shaders.ddgiBlendIrr);
  cmd.dispatchIndirect(schedule, 0);

  cmd.setDebugMarker("GI-Probes-Apply");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, half);
  cmd.setBinding(2, gbufNormal, Sampler::nearest());
  cmd.setBinding(3, zbuffer,    Sampler::nearest());
  cmd.setBinding(4, sky.irradianceLut);
  cmd.setBinding(5, irr,        Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(6, dist,       Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(7, ddgi.probes);
  cmd.setPushData(ddgi.push);
  cmd.setPipeline(shaders.ddgiApply);
  cmd.dispatchThreads(half.size());

  if(sky.quality==VolumetricHQ) {
    if(ddgi.fog.isEmpty())
      ddgi.fog = device.image3d(TextureFormat::RGBA16F, 64, 32, 32);
    cmd.setDebugMarker("GI-Probes-Fog");
    cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
    cmd.setBinding(1, ddgi.fog);
    cmd.setBinding(2, sky.irradianceLut);
    cmd.setBinding(3, irr,  Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setBinding(4, dist, Sampler::bilinear(ClampMode::ClampToEdge));
    cmd.setBinding(5, ddgi.probes);
    cmd.setPushData(ddgi.push);
    cmd.setPipeline(shaders.ddgiFog);
    cmd.dispatchThreads(uint32_t(ddgi.fog.w()), uint32_t(ddgi.fog.h()), uint32_t(ddgi.fog.d()));
    }
  }

void Renderer::prepareExposure(Encoder<CommandBuffer>& cmd, WorldView& wview) {
  auto& scene = wview.sceneGlobals();

  auto sunDir = wview.sky().sunLight().dir();
  struct Push {
    float baseL        = 0.0;
    float sunOcclusion = 1.0;
    };
  Push push;
  // the sun goes over the last hour before it sets, not within a few seconds at the horizon
  push.sunOcclusion = smoothstep(0.0f, 0.22f, sunDir.y);

  static float override = 0;
  static float add      = 1.5f;
  if(override>0)
    push.baseL = override;
  push.baseL += add;

  cmd.setDebugMarker("Exposure");
  cmd.setFramebuffer({});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, sky.viewCldLut, sky.sampler);
  cmd.setBinding(2, sky.transLut,   Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(3, sky.cloudsLut,  Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(4, sky.irradianceLut);
  cmd.setBinding(5, sky.viewLut,    sky.sampler);
  cmd.setPushData(&push, sizeof(push));
  cmd.setPipeline(shaders.skyExposure);
  cmd.dispatch(1);
  }

void Renderer::checkHoles(Encoder<CommandBuffer>& cmd, WorldView& wview, uint8_t fId) {
  // Missing world geometry shows the sky below the horizon (seen on Adreno 829). Logged so reports show where.
  // Only on Adreno: reading the counts back crashed Mali-G78 (Pixel 6a) as soon as a game started.
  static const bool adreno = std::string_view(Resources::device().properties().name).find("Adreno")!=std::string_view::npos;
  if(!adreno)
    return;
  auto& b = holes.buf[fId];
  if(holes.pending[fId]) {
    // this frame slot's fence has passed, the counts are ready
    uint32_t c[2] = {};
    Resources::device().readBytes(b, c, sizeof(c));
    holes.pending[fId] = false;
    const uint64_t now = Application::tickCount();
    if(c[1]>0 && c[0]*100>c[1] && (holes.lastLog==0 || now-holes.lastLog>10000)) {
      holes.lastLog = now;
      const auto pl = Gothic::inst().player();
      const Vec3 p  = pl ? pl->position() : Vec3();
      Log::i("Holes in the world: ", c[0]*100/c[1], "% of the screen, at ",
             int(p.x), " ", int(p.y), " ", int(p.z), " facing ", int(pl ? pl->rotation() : 0.f));
      }
    }
  if(holes.frame++%16!=0)
    return;

  const uint32_t zero[2] = {};
  if(b.isEmpty())
    b = Resources::device().ssbo(BufferHeap::Readback, zero, sizeof(zero));
  else
    b.update(zero, 0, sizeof(zero));

  auto& scene = wview.sceneGlobals();
  cmd.setDebugMarker("HoleCheck");
  cmd.setFramebuffer({});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer, Sampler::nearest());
  cmd.setBinding(2, b);
  cmd.setPipeline(shaders.skyHoleCheck);
  cmd.dispatchThreads(size_t(zbuffer.w()+3)/4, size_t(zbuffer.h()+3)/4);
  holes.pending[fId] = true;
  }

void Renderer::drawPathtrace(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& wview, uint8_t fId) {
  if(wview.sceneGlobals().rtScene.tlas.isEmpty())
    return;

  if(!Resources::device().properties().hasAttachFormat(Tempest::RGBA16F))
    return;

  static bool enable = true;
  if(!enable)
    return;

  if(!settings.pathTraceEnabled)
    return;

  if(pt.frame.size()!=sceneLinear.size()) {
    Resources::recycle(std::move(pt.frame));
    pt.frame = Resources::device().attachment(Tempest::RGBA16F, sceneLinear.size());
    }

  wview.visibilityPass(cmd, 0);
  wview.visibilityPass(cmd, 1);

  cmd.setFramebuffer({});
  prepareSky(cmd, wview);
  prepareIrradiance(cmd,wview);
  prepareExposure(cmd,wview);

  drawShadowMap(cmd,fId,wview);

  static float eps = 2.f;
  for(int i=0; i<16; ++i) {
    float a = viewProj.data()[i];
    float b = pt.mvpLast.data()[i];
    if(std::abs(a-b)>eps) {
      pt.numFrames = 0;
      break;
      }
    }

  if(pt.numFrames==0)
    pt.mvpLast = viewProj;

  struct Push {
    uint32_t numFrames;
    };
  Push push;
  push.numFrames = pt.numFrames; ++pt.numFrames;

  if(push.numFrames==0)
    cmd.setFramebuffer({{pt.frame, Vec4(0), Tempest::Preserve}}, {zbuffer, 1, Tempest::Preserve}); else
    cmd.setFramebuffer({{pt.frame, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, 1, Tempest::Preserve});
  auto& scene = wview.sceneGlobals();
  cmd.setDebugMarker("Pathtrace");
  cmd.setPushData(push);
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  //cmd.setBinding(1, zbuffer);
  cmd.setBinding(2, sky.irradianceLut);
  cmd.setBinding(3, sky.viewCldLut, sky.sampler);
  //cmd.setBinding(4, shadowMap[1], Sampler::bilinear());
  cmd.setBinding(4, Resources::fallbackBlack(), Sampler::bilinear());
  cmd.setBinding(5, lightsTree.tree);
  cmd.setBinding(6, scene.rtScene.tlas);
  cmd.setBinding(7, Sampler::trillinear());
  cmd.setBinding(8, scene.rtScene.tex);
  cmd.setBinding(9, scene.rtScene.vbo);
  cmd.setBinding(10,scene.rtScene.ibo);
  cmd.setBinding(11,scene.rtScene.rtDesc);

  cmd.setPipeline(shaders.rtPathtrace);
  cmd.draw(nullptr, 0, 3);

  cmd.setFramebuffer({{sceneLinear, Tempest::Discard, Tempest::Preserve}});
  cmd.setDebugMarker("Blit");
  cmd.setBinding(0, pt.frame, Sampler::nearest());
  cmd.setPipeline(shaders.copy);
  cmd.draw(nullptr, 0, 3);

  prepareFog(cmd,wview);

  cmd.setFramebuffer({{sceneLinear, Tempest::Discard, Tempest::Preserve}}, {zbuffer, Tempest::Readonly});
  cmd.setDebugMarker("Sky");
  drawSky(cmd,wview);
  drawSunMoon(cmd,wview);

  cmd.setDebugMarker("Fog");
  drawFog(cmd, wview);
  }

void Renderer::drawRayQueryDbg(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const WorldView& wview) {
  if(wview.sceneGlobals().rtScene.tlas.isEmpty() || shadowMap[1].isEmpty())
    return;

  static bool enable = false;
  if(!enable)
    return;

  auto& scene = wview.sceneGlobals();
  cmd.setDebugMarker("RQ-dbg");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, zbuffer);
  cmd.setBinding(2, sky.irradianceLut);
  cmd.setBinding(3, shadowMap[1], Sampler::bilinear());
  //
  cmd.setBinding(6, scene.rtScene.tlas);
  cmd.setBinding(7, Sampler::trillinear());
  cmd.setBinding(8, scene.rtScene.tex);
  cmd.setBinding(9, scene.rtScene.vbo);
  cmd.setBinding(10,scene.rtScene.ibo);
  cmd.setBinding(11,scene.rtScene.rtDesc);

  cmd.setFramebuffer({{sceneLinear, Tempest::Preserve, Tempest::Preserve}}, {zbuffer, Tempest::Readonly});
  cmd.setPipeline(shaders.rtDbg);
  cmd.draw(nullptr, 0, 3);
  }

void Renderer::drawSurfelsDbg(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  if(settings.giMethod!=GiMethod::IrrC)
    return;

  static bool enable = false;
  if(!enable)
    return;

  cmd.setDebugMarker("GI-dbg");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, surf.surfels);
  cmd.setBinding(2, gbufNormal,  Sampler::nearest());
  cmd.setBinding(3, sceneDepth,  Sampler::nearest());
  cmd.setPipeline(shaders.surfDbg);
  cmd.draw(nullptr, 0, 36, 0, surf.maxSurfels);
  }

void Renderer::drawProbesDbg(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  if(settings.giMethod!=GiMethod::Probes)
    return;

  static bool enable = false;
  if(!enable)
    return;

  cmd.setDebugMarker("GI-dbg");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gi.probesLighting);
  cmd.setBinding(2, gi.probes);
  cmd.setBinding(3, gi.hashTable);
  cmd.setPipeline(shaders.probeDbg);
  cmd.draw(nullptr, 0, 36, 0, gi.maxProbes);
  }

void Renderer::drawMicrorenderingDbg(Encoder<CommandBuffer>& cmd, const WorldView& wview) {
  if(settings.giMethod!=GiMethod::Microrendering || microrendering.probes.isEmpty())
    return;

  static bool enable = false;
  if(!enable)
    return;

  static int viewMode = 0;

  cmd.setDebugMarker("Microrendering Debug");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(3, microrendering.gbufDiff, Sampler::nearest());
  cmd.setBinding(4, sky.viewCldLut, sky.sampler);
  cmd.setBinding(6, microrendering.probes);
  cmd.setPushData(int32_t(viewMode));
  cmd.setPipeline(shaders.microrendering.probeDbg);
  cmd.draw(nullptr, 0, 36, 0, microrendering.maxProbes - 1);
  }

void Renderer::drawProbesHitDbg(Encoder<CommandBuffer>& cmd) {
  if(settings.giMethod!=GiMethod::Probes)
    return;

  static bool enable = false;
  if(!enable)
    return;

  cmd.setDebugMarker("GI-dbg");
  cmd.setBinding(1, gi.probesLighting);
  cmd.setBinding(2, gi.probesGBuffDiff);
  cmd.setBinding(3, gi.probesGBuffRayT);
  cmd.setBinding(4, gi.probes);
  cmd.setPipeline(shaders.probeHitDbg);
  cmd.draw(nullptr, 0, 36, 0, gi.maxProbes*256);
  //cmd.draw(nullptr, 0, 36, 0, 1024);
  }

void Renderer::drawAmbient(Encoder<CommandBuffer>& cmd, const WorldView& view) {
  static bool enable = true;
  if(!enable)
    return;

  cmd.setDebugMarker("AmbientLight");
  cmd.setBinding(0, view.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gbufDiffuse, Sampler::nearest());
  cmd.setBinding(2, gbufNormal,  Sampler::nearest());
  // [PATCHES] darkCaves, see lighting/cave_dark.glsl
  cmd.setBinding(10, view.sceneGlobals().roofTexture(), Sampler::bilinear(ClampMode::ClampToEdge));
  cmd.setBinding(11, zbuffer, Sampler::nearest());
  // [PATCHES] skyLight, see lighting/sky_vis.glsl
  cmd.setBinding(12, view.sceneGlobals().skyVisIndex);
  cmd.setBinding(13, view.sceneGlobals().skyVisProbes);
  cmd.setBinding(14, view.sceneGlobals().skyVisSees);
  if(settings.giMethod==GiMethod::IrrC && settings.zCloudShadowScale) {
    cmd.setBinding(3, surf.irrImage, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setBinding(4, ssao.ssaoBlur, Sampler::nearest(ClampMode::ClampToEdge)); //TODO: remove once splatting is working
    cmd.setPipeline(shaders.ambientLightSurf);
    }
  else if(settings.giMethod==GiMethod::Ddgi && settings.zCloudShadowScale) {
    cmd.setBinding(3, ddgi.half,     Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setBinding(4, ssao.ssaoBlur, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setBinding(5, zbuffer,       Sampler::nearest());
    cmd.setPipeline(shaders.ddgiAmbient);
    }
  else if(settings.giMethod==GiMethod::Probes && settings.zCloudShadowScale) {
    cmd.setBinding(3, ssao.ssaoBlur, Sampler::nearest());
    cmd.setBinding(4, zbuffer,       Sampler::nearest());
    cmd.setBinding(5, gi.hashTable);
    cmd.setBinding(6, gi.probes);
    cmd.setBinding(7, gi.probesLighting);
    cmd.setPipeline(shaders.probeAmbient);
    }
  else if(settings.giMethod == GiMethod::Microrendering && !microrendering.probes.isEmpty()) {
    cmd.setBinding(3, sky.irradianceLut);
    if(settings.zCloudShadowScale)
      cmd.setBinding(4, ssao.ssaoBlur, Sampler::nearest(ClampMode::ClampToEdge));
    else
      cmd.setBinding(4, Resources::fallbackTexture(), Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setBinding(5, microrendering.hashTable);
    cmd.setBinding(6, microrendering.probes);
    cmd.setBinding(7, zbuffer, Sampler::nearest());
    cmd.setPipeline(shaders.microrendering.finalGather);
    }
  else if(settings.zCloudShadowScale) {
    cmd.setBinding(3, sky.irradianceLut);
    cmd.setBinding(4, ssao.ssaoBlur, Sampler::nearest(ClampMode::ClampToEdge));
    cmd.setPipeline(shaders.ambientLightSsao);
    }
  else {
    cmd.setBinding(3, sky.irradianceLut);
    cmd.setPipeline(shaders.ambientLight);
    }
  cmd.draw(nullptr, 0, 3);
  }

// Whether the eye is in a cave, a mine or a crypt: under the ground, with the sky shut off on nearly all sides.
// The rooms of the level with another name are the houses, they stay as they are
static float undergroundAt(World& world, const Vec3& eye) {
  const auto room = world.roomAt(eye);
  if(!room.empty()) {
    bool cave = false;
    for(auto i:{"CAVE","DUNGEON","MINE","CEMENT","CRYPT","GRUFT","HOEHLE"})
      cave |= room.find(i)!=std::string_view::npos;
    if(!cave)
      return 0;
    }
  static const float reach = 6000;
  int shut = 0, rays = 0;
  auto look = [&](const Vec3& dir) {
    ++rays;
    shut += world.physic()->ray(eye, eye+dir*reach).hasCol ? 1 : 0;
    };
  look(Vec3(0,1,0));
  for(int i=0; i<8; ++i) {
    const float a = float(i)*float(M_PI)/4.f;
    look(Vec3(std::cos(a)*0.5f,   0.866f, std::sin(a)*0.5f));
    look(Vec3(std::cos(a)*0.866f, 0.5f,   std::sin(a)*0.866f));
    }
  return smoothstep(0.65f, 0.95f, float(shut)/float(rays));
  }

void Renderer::updateCaveDark(WorldView& wview, const Vec3& eye) {
  const float strength = float(std::clamp(Gothic::settingsGetI("PATCHES","darkCaves"),0,100))*0.01f;
  auto        world    = Gothic::inst().world();
  wview.setDarkRooms(strength);
  // [PATCHES] skyLight: the computed light of the sky takes the place of the rule below, for each surface in the
  // shader and here for the haze in front of the eye
  std::shared_ptr<const SkyVis> sky;
  if(world!=nullptr && Gothic::settingsGetI("PATCHES","skyLight")!=0)
    sky = world->skyVis();
  wview.setSkyVis(sky);
  if(sky!=nullptr) {
    float v[6] = {};
    sky->sample(eye, Vec3(0,0,0), v);
    // the mean of the six directions, next to the same on open land: (1 + albedo + 4*(0.5+0.5*albedo))/6
    const float share = (v[0]+v[1]+v[2]+v[3]+v[4]+v[5])/(3.f+3.f*sky->albedo);
    const uint64_t now = Application::tickCount();
    cave.target = 1.f - std::clamp(share, 0.f, 1.f);
    if(cave.looked==0 || now-cave.looked>1000)
      cave.now = cave.target;
    cave.looked = now;
    const float dt = cave.time==0 ? 0.f : std::min(float(now-cave.time)*0.001f, 0.1f);
    cave.time = now;
    cave.now += (cave.target-cave.now)*std::min(dt*1.5f, 1.f);
    cave.dark = cave.now;
    wview.setCaveDark(cave.dark);
    return;
    }
  if(strength<=0 || world==nullptr) {
    cave = {};
    wview.setCaveDark(0);
    return;
    }
  const uint64_t now = Application::tickCount();
  if(cave.looked==0 || now-cave.looked>=100) {
    cave.target = undergroundAt(*world, eye);
    // a loaded game or a jump of the camera starts where it is
    if(cave.looked==0 || now-cave.looked>1000)
      cave.now = cave.target;
    cave.looked = now;
    }
  const float dt = cave.time==0 ? 0.f : std::min(float(now-cave.time)*0.001f, 0.1f);
  cave.time = now;
  cave.now += (cave.target-cave.now)*std::min(dt*1.5f, 1.f);
  cave.dark = strength*cave.now;
  wview.setCaveDark(cave.dark);
  }

Tempest::Attachment Renderer::screenshoot(uint8_t frameId, Tempest::Size size) {
  auto& device = Resources::device();
  device.waitIdle();

  uint32_t w    = uint32_t(size.w);
  uint32_t h    = uint32_t(size.h);
  auto     img  = device.attachment(Tempest::TextureFormat::RGBA8,w,h);

  auto world  = Gothic::inst().world();
  auto wview  = Gothic::inst().worldView();
  auto camera = Gothic::inst().camera();
  if(world == nullptr || wview == nullptr || camera == nullptr)
    return Attachment();

  CommandBuffer cmd;
  {
  auto enc = cmd.startEncoding(device);
  draw(img, enc, frameId, *wview, *camera, world->time(), world->tickCount());
  }

  auto sync = device.submit(cmd);
  sync.wait();
  return img;

  // debug
  auto d16     = device.attachment(TextureFormat::R16,    w, h);
  auto normals = device.attachment(TextureFormat::RGBA16, w, h);

  {
  auto enc = cmd.startEncoding(device);
  enc.setFramebuffer({{normals,Tempest::Discard,Tempest::Preserve}});
  enc.setBinding(0, gbufNormal, Sampler::nearest());
  enc.setPipeline(shaders.copy);
  enc.draw(nullptr, 0, 3);

  enc.setFramebuffer({{d16,Tempest::Discard,Tempest::Preserve}});
  enc.setBinding(0,zbuffer,Sampler::nearest());
  enc.setPipeline(shaders.copy);
  enc.draw(nullptr, 0, 3);
  }
  sync = device.submit(cmd);
  sync.wait();

  auto pm  = device.readPixels(textureCast<const Texture2d&>(normals));
  pm.save("gbufNormal.png");

  pm  = device.readPixels(textureCast<const Texture2d&>(d16));
  pm.save("zbuffer.hdr");

  return img;
  }

float Renderer::internalResolutionScale() const {
  return settings.renderScale;
  }

Size Renderer::internalResolution(Tempest::Size src) const {
  return Size(std::max(1,int(float(src.w)*settings.renderScale)),
              std::max(1,int(float(src.h)*settings.renderScale)));
  }

