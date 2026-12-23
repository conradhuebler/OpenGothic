#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable
#extension GL_EXT_control_flow_attributes : enable

#include "sky_common.glsl"
#include "scene.glsl"

// The clouds of the weather as volumes: a march through the layer the clouds are in, at a third of the screen,
// into a picture of light (rgb, per unit of sun light) and of what still shows of the sky behind (a).
//
// The layout follows two course talks: Schneider & Vos, "The Real-time Volumetric Cloudscapes of Horizon: Zero Dawn",
// SIGGRAPH 2015, Advances in Real-Time Rendering in Games (a cover map that says where clouds are, a shape that is
// cut out of Perlin-Worley noise and eaten into by finer Worley noise, turned over towards the base, a march at
// reduced size), and Hillaire, "Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite", SIGGRAPH 2016,
// Physically Based Shading in Theory and Practice (the light of a step integrated over the step, so the result does
// not depend on the step length). Light scattered many times is taken as a few copies of the single scattering with
// less extinction and a rounder phase function, after Wrenninge, Kulla & Lundqvist, "Oz: the great and volumetric",
// SIGGRAPH 2013 Talks, doi:10.1145/2504459.2504518. The phase function is the one of Henyey & Greenstein, "Diffuse
// radiation in the Galaxy", Astrophys. J. 93 (1941), 70-83.
//
// Where a cloud is comes from the same field as the flat deck (cloud_deck.glsl), so the shadows on the land, which
// are cut from that field, lie under these clouds. The storm cloud stands where the flat one is drawn.

layout(std140, push_constant) uniform Push {
  vec2 viewportSize;
  };
layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D tLUT;
layout(binding = 2) uniform sampler2D skyLUT;
layout(binding = 3) uniform sampler3D cloudNoise3d;

#include "cloud_deck.glsl"

layout(location = 0) out vec4 outColor;

const float CloudSigma = 0.035;   // extinction inside a cloud, 1/m
const float CloudFar   = 30000.0; // m, further away there is only the haze; the storm cloud is followed half as far again
const int   StepsDeck  = 56;
const int   StepsTower = 56;

struct CloudSample {
  float sigma;   // extinction, 1/m
  float height;  // 0 at the underside of its cloud, 1 at the top
  float depth;   // how deep the cloud is over this place, 0..1
  };

// The storm cloud and the ones beside it, as cloudStorm in cloud_deck.glsl places them
struct StormCell {
  vec2  at;      // m from the camera
  float grown;
  float size;
  float seed;
  };
StormCell cells[3];
int       cellCount = 0;
float     cellSeen  = 0.0;

float deckThickness() {
  return mix(1100.0, 2200.0, scene.cloudDeck.z);
  }

// m above the base of the clouds
float stormTop(float grown, float size) {
  return CloudTowerDist*(tan(CloudTowerBase + cloudTowerTop(grown, size)) - tan(CloudTowerBase));
  }

void setupCells() {
  const float tower = scene.cloudDeck.w;
  cellSeen = scene.cloudStorm.z;
  if(tower<=0.0 || cellSeen<=0.0)
    return;
  const float seed  = scene.cloudOpt.z;
  const float pick  = fract(seed*7.13);
  const int   count = pick<0.70 ? 1 : (pick<0.92 ? 2 : 3);
  const float place[3] = float[3](0.0, 0.85, -0.9);
  const float sizes[3] = float[3](1.0, 0.7, 0.55);
  for(int k=0; k<count; ++k) {
    const float grown = clamp((tower - 0.15*float(k))/(1.0 - 0.15*float(k)), 0.0, 1.0);
    if(grown<=0.0)
      continue;
    const float turn = k==0 ? 0.0 : place[k] + (fract(seed*13.7 + float(k)*0.61) - 0.5)*0.5;
    const vec2  cell = scene.cloudStorm.xy;
    cells[cellCount].at    = vec2(cell.x*cos(turn) - cell.y*sin(turn), cell.x*sin(turn) + cell.y*cos(turn))*(1.0 + 0.15*float(k));
    cells[cellCount].grown = grown;
    cells[cellCount].size  = sizes[k];
    cells[cellCount].seed  = seed + float(k);
    ++cellCount;
    }
  }

float remap(float x, float low) {
  return clamp((x - low)/max(1.0 - low, 1e-3), 0.0, 1.0);
  }

// detail: with the fine noise that eats into the rim; the light towards the sun does without. fine: see cloudBase
CloudSample cloudDensity(vec3 p, vec3 cam, const bool detail, float fine) {
  CloudSample ret;
  const vec2  rel = p.xz - cam.xz;
  const float alt = p.y + dot(rel,rel)*(0.5/RPlanet);
  const float up  = alt - CloudDeckHeight;
  // the noise goes with the wind like the field
  const vec3  pn  = vec3(p.x, alt, p.z + scene.cloudDeck.y*CloudDeckCell);

  float d = 0.0;
  ret.height = 0.0;
  ret.depth  = 0.0;
  if(scene.weather.y>0.0 && up>0.0 && up<deckThickness()*1.3) {
    // A heap is as high as it is wide: its top rises like a dome from its rim, which is where the field of the
    // flat deck says a cloud begins. The lumps of the noise sit on the dome, they do not cut it
    vec2        q;
    const float n     = cloudBase(p.xz*(1.0/CloudDeckCell) + scene.cloudDeck.xy, fine, q);
    const float cover = cloudCoverAt(rel);
    const float thr   = cloudThreshold(cover);
    if(cloudAlpha(n, cover)>0.0) {
      const float m     = clamp((n - (thr - 0.03))*(1.0/0.25), 0.0, 1.0);
      // heaps while the sky is open, a layer once it is closed
      const float layer = smoothstep(0.6, 1.0, cover);
      const vec2  pw    = textureLod(cloudNoise3d, pn*(1.0/1700.0), 0).rg;
      const float h     = deckThickness()*mix(0.85, 0.55, layer)*sqrt(m)*(0.55 + 0.9*pw.r);
      d          = remap(clamp((h - up)*(1.0/260.0), 0.0, 1.0)*clamp(up*(1.0/60.0), 0.0, 1.0), (1.0 - pw.g)*0.45);
      ret.height = clamp(up/max(h, 1.0), 0.0, 1.0);
      ret.depth  = smoothstep(thr, thr+0.30, n);
      }
    }

  for(int i=0; i<cellCount; ++i) {
    const float grown  = cells[i].grown;
    const float top    = stormTop(grown, cells[i].size);
    const vec2  r2     = rel - cells[i].at;
    const float y      = up/top;
    if(y<=0.0 || y>=1.02)
      continue;
    const float radius = cells[i].size*(1300.0 + 1500.0*grown);
    const float r      = length(r2);
    float dt = 0.0;
    if(r<radius*2.2) {
      // the column: bulging, a little narrower in the middle, round at the top
      const float yc   = clamp(y, 0.0, 1.0);
      const vec2  pw   = textureLod(cloudNoise3d, pn*(1.0/5200.0) + vec3(cells[i].seed), 0).rg;
      const float wide = radius*(1.0 - 0.25*sin(yc*M_PI)*grown)*sqrt(clamp(1.0 - yc*yc*yc, 0.0, 1.0));
      dt = remap(clamp((wide*(0.55 + 0.9*pw.r) - r)/(radius*0.25), 0.0, 1.0)*clamp(y*50.0, 0.0, 1.0), (1.0 - pw.g)*0.5);
      }
    const float spread = smoothstep(0.6, 1.0, grown);
    if(i==0 && spread>0.0 && y>0.78) {
      // the anvil: a sheet of ice under the ceiling, driven ahead of the cloud by the wind up there
      const float along  = -dot(r2, CloudUpwind);
      const float across = r2.x*CloudUpwind.y - r2.y*CloudUpwind.x;
      const float ra     = length(vec2(along*(along>0.0 ? 0.75 : 1.6), across))/(1500.0 + 20000.0*spread*spread);
      if(ra<1.5) {
        const float ya    = (y - 0.90)*10.0;
        const float fibre = textureLod(cloudNoise3d, vec3(across*(1.0/9000.0), alt*(1.0/3000.0), along*(1.0/26000.0)), 0).g;
        const float sheet = clamp((1.0 - ra*(0.7 + 0.6*fibre))*(1.0/0.3), 0.0, 1.0)*clamp(1.0 - ya*ya, 0.0, 1.0);
        dt = max(dt, remap(sheet, (1.0 - fibre)*0.6)*0.22);
        }
      }
    dt *= cellSeen;
    if(dt>d) {
      d          = dt;
      ret.height = clamp(y, 0.0, 1.0);
      ret.depth  = 1.0;
      }
    }

  if(detail && d>0.0) {
    // wisps hanging down at the base, heaps welling up above it
    float hi = textureLod(cloudNoise3d, pn*(1.0/330.0), 0).b;
    hi = mix(1.0 - hi, hi, clamp(ret.height*4.0, 0.0, 1.0));
    d  = remap(d, hi*0.32*(1.0 - d*0.5));
    }

  ret.sigma = d*CloudSigma*mix(1.0, 1.8, scene.cloudDeck.z);
  return ret;
  }

float henyeyGreenstein(float cosTheta, float g) {
  const float d = 1.0 + g*g - 2.0*g*cosTheta;
  return (1.0 - g*g)/(4.0*M_PI*d*sqrt(d));
  }

vec3 viewVec() {
  const vec2 uv  = gl_FragCoord.xy/viewportSize;
  vec4 ret = scene.viewProjectInv*vec4(uv*2.0-1.0, 1.0, 1.0);
  return normalize(ret.xyz/ret.w - scene.camPos);
  }

// Distance along the view to the height hgt over the ground, from a camera below it
float shellDistance(float camY, float viewY, float hgt) {
  const float r = RPlanet + camY;
  const float b = r*viewY;
  const float c = r*r - (RPlanet+hgt)*(RPlanet+hgt);
  return -b + sqrt(max(b*b - c, 0.0));
  }

void main() {
  outColor = vec4(0,0,0,1);

  const vec3 view = viewVec();
  if(view.y<-0.01)
    return;
  setupCells();
  const bool deck = scene.weather.y>0.0;
  if(!deck && cellCount==0)
    return;

  const vec3  cam   = vec3(scene.camPos.x, max(scene.camPos.y, 0.0), scene.camPos.z)*0.01;
  const vec3  sun   = scene.sunDir;
  const float thick = scene.cloudDeck.z;

  // Does this ray come near a storm cloud at all? Only then the layer above the deck is marched
  float stormTopAll = 0.0;
  bool  stormRay    = false;
  {
  const vec2 flat_ = view.xz/max(length(view.xz), 1e-4);
  for(int i=0; i<cellCount; ++i) {
    stormTopAll = max(stormTopAll, stormTop(cells[i].grown, cells[i].size));
    const float side  = abs(cells[i].at.x*flat_.y - cells[i].at.y*flat_.x);
    const float ahead = dot(cells[i].at, flat_);
    const float reach = cells[i].size*(1300.0 + 1500.0*cells[i].grown)*2.2;
    if((side<reach && ahead>-reach) || length(cells[i].at)<reach || (i==0 && cells[i].grown>0.6))
      stormRay = true;
    }
  }

  // light: the sun as it arrives up there, and the sky around the horizon for what comes from all sides
  const vec3  sunColor = textureLUT(tLUT, vec3(0, RPlanet+CloudDeckHeight, 0), sun)*smoothstep(-0.02, 0.05, sun.y);
  const vec2  side     = abs(view.x)+abs(view.z)>1e-4 ? view.xz : vec2(1,0);
  const vec3  plPos    = vec3(0, RPlanet + scene.plPosY, 0);
  vec3 amb = vec3(0);
  amb += textureSkyLUT(skyLUT, plPos, vec3( side.x, 0.0, side.y), sun);
  amb += textureSkyLUT(skyLUT, plPos, vec3(-side.x, 0.0, side.y), sun);
  amb += textureSkyLUT(skyLUT, plPos, vec3(-side.x, 0.0,-side.y), sun);
  amb += textureSkyLUT(skyLUT, plPos, vec3( side.x, 0.0,-side.y), sun);
  amb *= 0.25;
  const vec3  grey  = mix(amb, vec3(dot(amb, vec3(0.2125, 0.7154, 0.0721))), 0.75);
  // the underside is as bright as the flat deck, which is what lights the land (applyCloudDeck)
  const float dim   = 0.5*exp(-2.0*thick*smoothstep(0.3, 0.9, scene.weather.y));
  const vec3  under = grey*(dim*0.68);
  const vec3  over  = grey*0.55;

  const float cosSun = dot(view, sun);
  float phase[3];
  for(int k=0; k<3; ++k)
    phase[k] = mix(henyeyGreenstein(cosSun, 0.75*exp2(-float(k))), henyeyGreenstein(cosSun, -0.2), 0.3)*exp2(-float(k));

  const float t0 = shellDistance(cam.y, view.y, CloudDeckHeight);
  const float t1 = min(shellDistance(cam.y, view.y, CloudDeckHeight + deckThickness()), CloudFar);
  const float t2 = min(shellDistance(cam.y, view.y, CloudDeckHeight + max(deckThickness(), stormTopAll*1.02)), CloudFar*1.5);

  // Every pixel starts at another depth, so that the steps do not show as ribs; clouds_apply.frag smooths the grain
  const float jitter = interleavedGradientNoise(gl_FragCoord.xy);

  vec3  light  = vec3(0);
  float trans  = 1.0;
  float tMean  = 0.0;
  float weight = 0.0;

  [[dont_unroll]]
  for(int seg=0; seg<2; ++seg) {
    const float ta    = seg==0 ? t0 : t1;
    const float tb    = seg==0 ? t1 : t2;
    const int   steps = seg==0 ? StepsDeck : StepsTower;
    if(tb<=ta || ta>=CloudFar*1.5)
      continue;
    if(seg==0 && !deck && !stormRay)
      continue;
    if(seg==1 && !stormRay)
      continue;

    const float dt = (tb-ta)/float(steps);
    [[dont_unroll]]
    for(int i=0; i<steps; ++i) {
      if(trans<0.02)
        break;
      const float t = ta + (float(i)+jitter)*dt;
      const vec3  p = cam + view*t;
      const CloudSample s = cloudDensity(p, cam, true, exp(-t/9000.0));
      if(s.sigma<=0.0)
        continue;

      // towards the sun: three looks further on, each over a longer stretch
      float tau = s.sigma*60.0;
      tau += cloudDensity(p + sun* 150.0, cam, false, 1.0).sigma* 220.0;
      tau += cloudDensity(p + sun* 500.0, cam, false, 1.0).sigma* 600.0;
      tau += cloudDensity(p + sun*1500.0, cam, false, 1.0).sigma*1800.0;

      float ms = 0.0;
      for(int k=0; k<3; ++k)
        ms += phase[k]*exp(-tau*pow(0.3, float(k)));
      // light that got deep into the cloud comes out again: dark creases, bright heaps
      const float powder = 1.0 - 0.7*exp(-s.sigma*220.0);

      // lightning lights a part of the clouds from inside
      const float glow = smoothstep(0.35, 0.7, cloudNoise(p.xz*(0.21/CloudDeckCell) + vec2(5.5,1.5)));
      vec3 src = sunColor*(ms*3.4*powder);
      src += mix(under*(1.0 - 0.5*s.depth), over, pow(s.height, 1.2));
      src += CloudFlashColor*(0.012*scene.weather.w*(0.15 + 1.6*glow));

      const float stepTrans = exp(-s.sigma*dt);
      const float w         = trans*(1.0 - stepTrans);
      light  += src*w;
      tMean  += t*w;
      weight += w;
      trans  *= stepTrans;
      }
    }

  if(weight<=0.0)
    return;

  // rain and fog hide the far clouds behind a veil as bright as the light under the deck
  const float sight = mix(60000.0, 14000.0, max(scene.weather.x, scene.weather.z));
  const vec3  haze  = grey*mix(1.0, dim*0.5, scene.weather.y);
  const float clear = exp(-(tMean/weight)/sight);
  light = light*clear + haze*((1.0-clear)*(1.0-trans));

  outColor = vec4(light, trans);
  }
