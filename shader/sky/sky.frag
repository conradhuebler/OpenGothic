#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "sky_common.glsl"
#include "scene.glsl"
#include "clouds.glsl"

const uvec3 SKY_DITHER_TARGET_BITS = uvec3(11, 11, 10); // hardcoded for now -> adjust in future for HDR support or 6 bit monitors

layout(binding  = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D tLUT;
layout(binding = 2) uniform sampler2D mLUT;
layout(binding = 3) uniform sampler2D skyLUT;
layout(binding = 4) uniform sampler3D fogLut;
#if defined(SEPARABLE)
layout(binding = 5) uniform sampler3D fogLutMs;
#endif

layout(binding = 6) uniform sampler2D textureDayL0;
layout(binding = 7) uniform sampler2D textureDayL1;
layout(binding = 8) uniform sampler2D textureNightL0;
layout(binding = 9) uniform sampler2D textureNightL1;

layout(binding = 10) uniform sampler2D cloudTexture;
#define CLOUD_TEXTURE 1
#include "cloud_deck.glsl"

#if defined(SEA_HAZE)
// Drawn once more over the water of the sea, as much as the distance asks for, so that it meets the sky (open_sea.glsl)
layout(binding = 11) uniform sampler2D seaFlags;
layout(binding = 12) uniform sampler2D seaDepth;
layout(binding = 13) uniform sampler2D clouds3dLayer;
layout(push_constant, std430) uniform Push {
  float hasClouds3d;
  } push;
#include "water/open_sea.glsl"
#endif

layout(location = 0) out vec4 outColor;

vec3 inverse(vec3 pos) {
  vec4 ret = scene.viewProjectLwcInv*vec4(pos,1.0);
  return (ret.xyz/ret.w)/100.f;
  }

vec3 viewVec() {
  const vec2 uv  = gl_FragCoord.xy*scene.screenResInv;
  const vec3 pos = vec3(uv*2.0-1.0, 1.0);
  // from the camera: as the difference of two places in the world the clouds of the weather jump by a pixel
  vec4 ret = scene.viewProjectLwcInv*vec4(pos,1.0);
  return normalize(ret.xyz/ret.w);
  }

vec3 atmosphere(vec3 view, vec3 sunDir) {
  const vec3  viewPos = vec3(0.0, RPlanet + scene.plPosY, 0.0);
  return textureSkyLUT(skyLUT, viewPos, view, sunDir);
  }

// debug only
vec3 transmittance(vec3 pos0, vec3 pos1) {
  const int steps = 32;

  vec3  transmittance = vec3(1.0);
  vec3  dir  = pos1-pos0;
  float dist = length(dir);
  for(int i=1; i<=steps; ++i) {
    float t      = (float(i)/steps);
    float dt     = dist/steps;
    vec3  newPos = pos0 + t*dir + vec3(0,RPlanet,0);

    const ScatteringValues sc = scatteringValues(newPos, 0);
    transmittance *= exp(-dt*sc.extinction);
    }
  return transmittance;
  }

vec3 transmittanceAprox(in vec3 pos0, in vec3 pos1) {
  vec3 dir = pos1-pos0;

  const ScatteringValues sc0 = scatteringValues(pos0 + vec3(0,RPlanet,0), 0);
  const ScatteringValues sc1 = scatteringValues(pos1 + vec3(0,RPlanet,0), 0);

  vec3  extinction = sc1.extinction;//-extinction0;
  return exp(-length(dir)*sc0.extinction);
  }

vec3 sky(vec2 uv, vec3 sunDir) {
  const vec2 inPos  = (2.0*gl_FragCoord.xy)*scene.screenResInv - 1.0;
  return atmosphere(cloudEyeView(normalize(inverse(vec3(inPos,1.0)))), sunDir);
  }

vec3 applyClouds(vec3 skyColor) {
  const vec2 inPos = (2.0*gl_FragCoord.xy)*scene.screenResInv - 1.0;

  float night    = scene.isNight;
  vec3  plPos    = vec3(0, RPlanet + scene.plPosY, 0);
  vec3  viewDir  = cloudEyeView(normalize(inverse(vec3(inPos,1.0))));
  return applyClouds(skyColor, skyLUT, plPos, scene.sunDir, viewDir, night,
                     scene.cloudsDir.xy, scene.cloudsDir.zw,
                     textureDayL1,textureDayL0, textureNightL1,textureNightL0);
  }

void main() {
  const vec2 uv     = gl_FragCoord.xy*scene.screenResInv;
  const vec3 view   = cloudEyeView(viewVec());
  const vec3 sunDir = scene.sunDir;

#if defined(SEA_HAZE)
  const float haze = openSeaHaze();
  if(haze<0.004)
    discard;
#endif

  // accounted in additive fog later
  vec3  maxFog = textureLod(fogLut, vec3(uv, textureSize(fogLut,0).z-1), 0).rgb;
#if defined(SEPARABLE)
  maxFog += textureLod(fogLutMs, vec3(uv, textureSize(fogLut,0).z-1), 0).rgb;
#endif
  // Sky
  vec3  lum = sky(uv, sunDir) - maxFog;
  float tr  = 1.0;
  // Clouds. Those of the sky pictures end at the horizon: held there below it, they would draw down in stripes
  lum = mix(lum, applyClouds(lum), smoothstep(0.004, 0.05, viewVec().y));
  // The weather's own clouds in front of the sky and the clouds of the sky texture: the fleecy ones high up first
  lum = applyCloudFleece(lum, textureLUT(tLUT, vec3(0, RPlanet+CloudFleeceHeight, 0), vec3(sunDir.x, max(sunDir.y, 0.015), sunDir.z))*
                         (smoothstep(-0.075, -0.01, sunDir.y)*mix(0.5, 1.0, smoothstep(0.0, 0.35, sunDir.y))),
                         skyLUT, vec3(0, RPlanet + scene.plPosY, 0), view);
  lum = applyCloudDeck(lum, skyLUT, vec3(0, RPlanet + scene.plPosY, 0), view, true);
  lum = lum * scene.GSunIntensity;

  lum *= scene.exposure;
  // a darker night asked for by the player: the sky goes along, to two fifths
  lum *= mix(0.4, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
  lum += dither(gl_FragCoord.xy, SKY_DITHER_TARGET_BITS);
#if defined(SEA_HAZE)
  // as the sky ends up: with the clouds drawn as volumes (clouds_apply.frag) and what the fog pass adds to it
  if(push.hasClouds3d>0.0) {
    vec4 c = textureLod(clouds3dLayer, uv, 0);
    c.a = mix(c.a, 1.0, 0.55*(1.0 - smoothstep(-0.2, -0.04, sunDir.y)));
    lum = lum*c.a + c.rgb*(scene.GSunIntensity*scene.exposure);
    }
  lum += maxFog*(scene.GSunIntensity*scene.exposure);
  tr   = haze;
#endif
  outColor = vec4(lum, tr);
  }
