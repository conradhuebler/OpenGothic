#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_samplerless_texture_functions : enable
#extension GL_EXT_control_flow_attributes : enable

#include "common.glsl"
#include "scene.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D sceneDepth; // of the land, without water
layout(binding = 2) uniform texture2D irradiance;
layout(binding = 3, std430) readonly buffer CoastBuf { CoastTexel coastMap[]; };
layout(binding = 4, std430) readonly buffer HullBuf { uint hullMap[]; };

#define COAST_MAP
#include "water/gerstner_wave.glsl"
#include "water/water_haze.glsl"
#include "water/open_sea.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"
#include "water/foam.glsl"
#include "water/rain_rings.glsl"

// as the water of the level writes them (materials/main.frag)
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outDiffuse;
layout(location = 2) out uint outNormal;

// The open sea for the coast map: deep, far from any shore. Inside the map what it says, as for the water of the level
Coast openCoast(vec3 pos) {
  const Coast open = Coast(50.0, 2000.0, vec2(0), 1.0, 1.0, 0.0, 1.0);
  if(scene.coastSize.x<2)
    return noCoast();
  const Coast c = coastAt(pos);
  return mixCoast(open, c, c.sea);
  }

void main() {
  const vec2  ndc  = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  dir4 = scene.viewProjectLwcInv*vec4(ndc, 1.0, 1.0);
  const vec3  view = normalize(dir4.xyz/dir4.w);
  // the plane of the sea; above the horizon there is none (dist is kept finite for the derivatives of the neighbours)
  const float dist = (scene.openSea.y-scene.camPos.y)/min(view.y, -1e-5);
  const vec3  pos  = scene.camPos + view*dist;

  const vec3  lx = dFdx(pos), ly = dFdy(pos);
  const float minLength = max(length(lx), length(ly));

  if(view.y>=0.0 || texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r<1.0)
    discard;
  if(insideHull(pos))
    discard;
  // a desert with a bay: inland of it there is no sea
  if(scene.openSeaSide.xy!=vec2(0) && dot(pos.xz, scene.openSeaSide.xy)<scene.openSeaSide.z)
    discard;

  const Coast   coast = openCoast(pos);
  const SeaWave sea   = seaWave(coast, pos.xz, minLength);
  const float   chop  = waveAmplitude(scene.openSea.z)*seaChop(coast);
  Wave wx = wave(pos, minLength, waveIterationsHigh, chop, seaChopTurn(coast));
  addSeaWave(wx, sea);

  vec3 refrNormal = wx.normal;
  if(scene.waterRipples>0.0) {
    const float strength = scene.waterRipples*(scene.openSea.z>0.0 ? 1.0 : 0.5)*windOnPonds(coast);
    const vec2  slope    = seaRipples(coast, pos.xz, minLength, strength);
    const vec3  level    = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(slope.x, 0, slope.y));
    refrNormal = normalize(level - vec3(slope.x, 0, slope.y)*0.5);
    }

  // rain rings as on the water of the level
  if(scene.weather.x>0.0) {
    const vec2 rings = rainRings(pos.xz, minLength, scene.weather.x, float(scene.tickCount32 % 1000000u)*0.001);
    const vec3 level = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(rings.x, 0, rings.y));
    refrNormal = normalize(refrNormal/max(refrNormal.y,0.001) - vec3(rings.x, 0, rings.y)*0.5);
    }

  wx.normal  = seenNormal(wx.normal,  view);
  refrNormal = seenNormal(refrNormal, view);

  // Deep water: nothing comes up but the light the water itself scatters (waterShading with no bottom)
  const float f     = fresnel(reflect(view, wx.normal), wx.normal, IorWater);
  vec3        color = waterHaze()*(1.0-f);

  // Foam as on the water of the level: the whitecaps of the wind, and the surf where the coast map reaches out here
  float foam = 0.0;
  if(scene.waterFoam>0.0) {
    const float    foamLen = foamLength(lx, ly);
    const Whitecap cap     = whitecaps(coast, pos.xz, minLength, foamLen, sea.shore);
    float          cover   = breakerFoam(sea)*(0.25 + 0.75*coast.open);
    float          lay     = coast.travelTime*2.5;
    float          thin    = 1.0;
    if(cap.cover*scene.waterFoam>cover) {
      cover = min(cap.cover*scene.waterFoam, 1.0);
      lay   = cap.lay;
      thin  = cap.thin;
      }
    const float veil = cap.veil*min(scene.waterFoam, 1.0);
    // not only where there is foam: both take derivatives across the screen
    const float thick = foamThickness(cover, lay, pos.xz - wx.offset.xz, foamLen, pos);
    const vec4  fcol  = foamColor(thick, wx.normal, foamLen, pos, pos.xz - wx.offset.xz);
    foam  = max(fcol.a*thin, veil);
    color = foamAerated(color, cover*thin, fcol);
    color = mix(color, fcol.rgb, foam);
    }

  outColor   = vec4(color, 1.0);
  outDiffuse = vec4(vec3(foam), float(1 << 3)/255.0);
  outNormal  = encodeNormal(wx.normal);

  // Held a little below the sea, so the troughs of the water of the level stay in front of it
  const vec3 under = scene.camPos + view*((scene.openSea.w-150.0-scene.camPos.y)/view.y);
  const vec4 clip  = scene.viewProject*vec4(under, 1.0);
  gl_FragDepth = clip.w>0.0 ? clamp(clip.z/clip.w, 0.0, OpenSeaFarDepth) : OpenSeaFarDepth;
  }
