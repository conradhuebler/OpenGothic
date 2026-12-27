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
#if defined(LAND_HAZE)
  float strength;
  float hasBackdrop;
  float mistLevel;   // the sea the banks of low cloud lie on, far below without one
  float farView;     // how far stand-ins are drawn
#endif
  } push;
#include "water/open_sea.glsl"
#endif

#if defined(LAND_HAZE)
layout(binding = 14) uniform texture2D backdropDepth;
float mistShare = 0.0;
#include "sky/far_haze.glsl"

float mistLumps(vec2 p) {
  const vec2  i = floor(p), f = fract(p);
  const vec2  u = f*f*(3.0-2.0*f);
  const vec4  h = fract(sin(vec4(dot(i,vec2(127.1,311.7)),           dot(i+vec2(1,0),vec2(127.1,311.7)),
                                 dot(i+vec2(0,1),vec2(127.1,311.7)), dot(i+vec2(1,1),vec2(127.1,311.7))))*43758.5453);
  return mix(mix(h.x,h.y,u.x), mix(h.z,h.w,u.x), u.y);
  }

// Banks of low cloud over the far lands and their valleys ([PATCHES] lowClouds, and the fog of the weather): thick
// near the sea, gone some tens of meters up, so that ridges and peaks stand out of them. Nothing near the player
float farMist(vec3 ray, float dist) {
  const float amount = clamp(scene.lowFog.y + 0.5*scene.weather.z, 0.0, 1.6);
  if(amount<=0.0 || push.mistLevel<-1e8)
    return 0.0;
  const float level = push.mistLevel;
  float sum = 0.0;
  // toward the horizon the way grows without end: the banks are only read over a limited stretch of it
  dist = min(dist, 600000.0);
  // the last part of the way to the pixel: what lies in front of the far land counts too
  for(int i=0; i<16; ++i) {
    const float at  = dist*(0.5 + 0.5*(float(i)+0.5)/16.0);
    const vec3  p   = scene.camPos + ray*at;
    // from near on gradually: a short ramp would draw its own arc across the sea
    const float far = 1.0 - exp(-max(at-35000.0, 0.0)/90000.0);
    const vec2  q   = (p.xz - scene.lowFog.zw)/26000.0;
    // where the samples lie farther apart than the lumps are wide they would draw stripes: their mean instead
    const float step = dist*0.5/16.0;
    const float n    = mix(0.65*mistLumps(q) + 0.35*mistLumps(q*2.7 + 9.0), 0.5, smoothstep(7000.0, 20000.0, step));
    const float top = mix(2500.0 + 8500.0*mistLumps(q*0.6 + 4.0), 6750.0, smoothstep(12000.0, 30000.0, step));
    sum += far*smoothstep(0.30, 0.78, n)*(1.0 - smoothstep(top*0.4, top, p.y-level));
    }
  return (1.0 - exp(-sum/16.0*4.0*amount))*0.92;
  }

// How much of the horizon covers the pixel. The sea has a haze of its own (sea_haze.frag): only what the common law
// takes beyond it is added there
float landHaze() {
  const float depth = texelFetch(seaDepth, ivec2(gl_FragCoord.xy), 0).r;
  if(depth>=1.0)
    return 0.0;
  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  mid   = scene.viewProjectLwcInv*vec4(ndc, 0.5, 1.0);
  const float back  = push.hasBackdrop>0.0 ? texelFetch(backdropDepth, ivec2(gl_FragCoord.xy), 0).r : 1.0;
  const vec3  ray   = normalize(mid.xyz/mid.w);
  float       dist  = farHazeDistance(mid.xyz/mid.w, scene.clipInfo, depth, back);
  // the open sea past the far plane has its depth held there: as far as its plane, or the haze would grow thinner
  // with a shorter draw distance
  if(depth>=OpenSeaFarDepth && scene.openSea.x>0.0 && ray.y<-1e-4 && isGBufWater(texelFetch(seaFlags, ivec2(gl_FragCoord.xy), 0).a))
    dist = max(dist, (scene.openSea.y - scene.camPos.y)/ray.y);
  const float thick = 1.0 + 6.0*scene.weather.z + 2.0*scene.weather.x;
  float       haze  = farHaze(dist, thick, push.strength);
  // Where the draw distance ends, the land goes over into outlines: from a good way before it, on the drawn land as on
  // the stand-in, so there is no edge. Never less haze than by the distance alone; the sea has its own
  const float end   = scene.clipInfo.x/(scene.clipInfo.y + scene.clipInfo.z);
  if(!isGBufWater(texelFetch(seaFlags, ivec2(gl_FragCoord.xy), 0).a))
    haze = max(haze, 0.82*min(push.strength, 1.0)*smoothstep(0.55*end, 1.1*end, dist));
  // the far view ends in the haze, not at an edge
  if(depth==1.0 && back<1.0)
    haze = max(haze, smoothstep(0.6*push.farView, 0.97*push.farView, dist));
  const float sea   = openSeaHaze();
  const float land  = sea<0.999 ? clamp((haze-sea)/(1.0-sea), 0.0, 1.0) : 0.0;
  mistShare         = farMist(ray, dist);
  // over the open sea the banks thin out toward the horizon, above which there are none: no ruled edge
  if(depth>=OpenSeaFarDepth)
    mistShare *= smoothstep(0.0, 0.03, -ray.y);
  return 1.0 - (1.0-land)*(1.0-mistShare);
  }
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

#if defined(LAND_HAZE)
  const float haze = landHaze();
  if(haze<0.004)
    discard;
#elif defined(SEA_HAZE)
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
#if defined(LAND_HAZE)
  // the haze has the colour of the sky low over the horizon in that direction, without the clouds behind the land
  const vec3 flatView = normalize(vec3(view.x, max(view.y, 0.0)*0.2 + 0.012, view.z));
  vec3  lum = atmosphere(flatView, sunDir) - maxFog;
  float tr  = 1.0;
  lum = applyCloudDeck(lum, skyLUT, vec3(0, RPlanet + scene.plPosY, 0), flatView, false);
#else
  vec3  lum = sky(uv, sunDir) - maxFog;
  float tr  = 1.0;
  // Clouds. Those of the sky pictures end at the horizon: held there below it, they would draw down in stripes
  lum = mix(lum, applyClouds(lum), smoothstep(0.004, 0.05, viewVec().y));
  // The weather's own clouds in front of the sky and the clouds of the sky texture: the fleecy ones high up first
  lum = applyCloudFleece(lum, textureLUT(tLUT, vec3(0, RPlanet+CloudFleeceHeight, 0), vec3(sunDir.x, max(sunDir.y, 0.015), sunDir.z))*
                         (smoothstep(-0.075, -0.01, sunDir.y)*mix(0.5, 1.0, smoothstep(0.0, 0.35, sunDir.y))),
                         skyLUT, vec3(0, RPlanet + scene.plPosY, 0), view);
  lum = applyCloudDeck(lum, skyLUT, vec3(0, RPlanet + scene.plPosY, 0), view, true);
#endif
  lum = lum * scene.GSunIntensity;

  lum *= scene.exposure;
  // a darker night asked for by the player: the sky goes along, to two fifths
  lum *= mix(0.4, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
  lum += dither(gl_FragCoord.xy, SKY_DITHER_TARGET_BITS);
  // Dust scatters all colours much alike and forward (Mie), and keeps to the ground: over a desert the haze and the
  // sky low over the horizon go from blue to a pale sandy grey, overhead the sky stays. The same for the sky, the far
  // sea and the far land, or a seam of colour would stand between them
  const float dusty = scene.dust*(1.0 - smoothstep(0.0, 0.3, view.y));
  lum = mix(lum, vec3(dot(lum, vec3(0.2125, 0.7154, 0.0721)))*vec3(1.17, 1.01, 0.76), 0.75*dusty);
#if defined(LAND_HAZE)
  lum += mix(maxFog, vec3(dot(maxFog, vec3(0.2125, 0.7154, 0.0721)))*vec3(1.17, 1.01, 0.76), 0.75*dusty)*(scene.GSunIntensity*scene.exposure);
  // the banks are whiter than the haze, as cloud is
  lum *= 1.0 + 0.06*mistShare/max(haze,0.01);
  tr   = haze;
#elif defined(SEA_HAZE)
  // as the sky ends up: with the clouds drawn as volumes (clouds_apply.frag) and what the fog pass adds to it
  if(push.hasClouds3d>0.0) {
    vec4 c = textureLod(clouds3dLayer, uv, 0);
    c.a = mix(c.a, 1.0, 0.55*(1.0 - smoothstep(-0.2, -0.04, sunDir.y)));
    lum = lum*c.a + c.rgb*(scene.GSunIntensity*scene.exposure);
    }
  lum += mix(maxFog, vec3(dot(maxFog, vec3(0.2125, 0.7154, 0.0721)))*vec3(1.17, 1.01, 0.76), 0.75*dusty)*(scene.GSunIntensity*scene.exposure);
  tr   = haze;
#endif
  outColor = vec4(lum, tr);
  }
