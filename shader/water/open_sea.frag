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
layout(binding = 3, std430) readonly buffer CoastBuf { uvec2 coastMap[]; };

#define COAST_MAP
#include "water/gerstner_wave.glsl"
#include "water/water_haze.glsl"
#include "water/open_sea.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"

// as the water of the level writes them (materials/main.frag)
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outDiffuse;
layout(location = 2) out uint outNormal;

// The open sea for the coast map: deep, far from any shore. Inside the map what it says, as for the water of the level
Coast openCoast(vec3 pos) {
  const Coast open = Coast(50.0, 2000.0, vec2(0), 1.0, 1.0);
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

  const Coast   coast = openCoast(pos);
  const SeaWave sea   = seaWave(coast, pos.xz, minLength);
  const float   chop  = waveAmplitude(scene.openSea.z)*seaChop(coast);
  Wave wx = wave(pos, minLength, waveIterationsHigh, chop);
  addSeaWave(wx, sea);

  vec3 refrNormal = wx.normal;
  if(scene.waterRipples>0.0) {
    const float strength = scene.waterRipples*(scene.openSea.z>0.0 ? 1.0 : 0.5)*windOnPonds(coast);
    const vec2  slope    = seaRipples(coast, pos.xz, minLength, strength);
    const vec3  level    = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(slope.x, 0, slope.y));
    refrNormal = normalize(level - vec3(slope.x, 0, slope.y)*0.5);
    }

  // Deep water: nothing comes up but the light the water itself scatters (waterShading with no bottom)
  const float f     = fresnel(reflect(view, refrNormal), refrNormal, IorWater);
  vec3        color = waterHaze()*(1.0-f);

  // Whitecaps from afar, as foamThickness and foamColor make them where bubbles are smaller than a pixel
  float foam = 0.0;
  if(scene.waterFoam>0.0) {
    const float crest = smoothstep(0.4, 0.8, (wx.offset.y-sea.height)/chop) * smoothstep(12.0, 40.0, chop) * coast.sea*coast.open;
    const float cover = clamp(max(crest*scene.waterFoam, breakerFoam(sea)), 0.0, 1.0);
    const float thick = 0.11*smoothstep(-0.1, 0.9, cover*1.3 - 0.5);
    if(cover>0.01) {
      const float lit = clamp((dot(wx.normal, scene.lightDir) + 0.4)/1.4, 0.0, 1.0);
      const vec3  sky = texelFetch(irradiance, ivec2(1,1), 0).rgb;
      const vec3  up  = (scene.ambient + sky*0.8 + NightAmbient*Fd_Lambert) * ((0.6 + 0.4*wx.normal.y)*scene.ambientScale);
      const vec3  sun = scene.lightColor * (lit * Fd_Lambert * 1.5 * cloudSunLocal(pos));
      foam  = 1.0 - exp(-8.0*thick);
      color = mix(color, (up + sun)*vec3(0.93,0.96,0.97)*scene.exposure, foam);
      }
    }

  outColor   = vec4(color, 1.0);
  outDiffuse = vec4(vec3(foam), float(1 << 3)/255.0);
  outNormal  = encodeNormal(wx.normal);

  // Held a little below the sea, so the troughs of the water of the level stay in front of it
  const vec3 under = scene.camPos + view*((scene.openSea.w-150.0-scene.camPos.y)/view.y);
  const vec4 clip  = scene.viewProject*vec4(under, 1.0);
  gl_FragDepth = clip.w>0.0 ? clamp(clip.z/clip.w, 0.0, OpenSeaFarDepth) : OpenSeaFarDepth;
  }
