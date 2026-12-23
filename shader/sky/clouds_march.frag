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
// SIGGRAPH 2015, Advances in Real-Time Rendering in Games (a cover map that says where clouds are, a height profile,
// Worley noise that eats into the edges, a march at reduced size), and Hillaire, "Physically Based Sky, Atmosphere and
// Cloud Rendering in Frostbite", SIGGRAPH 2016, Physically Based Shading in Theory and Practice (the light of a step
// integrated over the step, so the result does not depend on the step length). Light scattered many times is taken
// as a few copies of the single scattering with less extinction and a rounder phase function, after Wrenninge, Kulla &
// Lundqvist, "Oz: the great and volumetric", SIGGRAPH 2013 Talks, doi:10.1145/2504459.2504518. The phase function is
// the one of Henyey & Greenstein, "Diffuse radiation in the Galaxy", Astrophys. J. 93 (1941), 70-83.
//
// Where a cloud is comes from the same field as the flat deck (cloud_deck.glsl), so the shadows on the land, which
// are cut from that field, lie under these clouds.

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

const float CloudSigma   = 0.02;    // extinction inside a cloud, 1/m
const float CloudFar     = 45000.0; // m, further away there is only the haze
const int   StepsDeck    = 48;
const int   StepsTower   = 48;

struct CloudSample {
  float sigma;   // extinction, 1/m
  float height;  // 0 at the underside of its cloud, 1 at the top
  float depth;   // how deep the cloud is over this place, 0..1
  float tall;    // m, how high the cloud is
  };

float deckThickness() {
  return mix(900.0, 2200.0, scene.cloudDeck.z);
  }

float towerTop() {
  return 9000.0*scene.cloudDeck.w;
  }

// Where the towers of a thunderstorm stand: heaps in a sector on the side the wind comes from, some ten to thirty
// kilometers away. The sector goes with the camera, the heaps are fixed to the land.
float towerSignal(vec2 rel, vec2 at) {
  const float u    = dot(rel, CloudUpwind);
  const float v    = rel.x*CloudUpwind.y - rel.y*CloudUpwind.x;
  const float side = v/max(u*1.1, 1.0);
  const float zone = smoothstep(7000.0, 12000.0, u)*(1.0 - smoothstep(24000.0, 32000.0, u))*exp(-side*side);
  if(zone<=0.001)
    return 0.0;
  const float heaps = cloudNoise(at*(1.0/3500.0) + vec2(11.5,4.5))*0.7 + cloudNoise(at*(1.0/1500.0) + vec2(2.5,8.5))*0.3;
  return zone*smoothstep(0.35, 0.75, heaps);
  }

// erode: with the noise that eats into the edges; the light towards the sun does without. fine: see cloudBase
CloudSample cloudDensity(vec3 p, vec3 cam, const bool erode, float fine, const bool towers) {
  CloudSample ret;
  const vec2  rel   = p.xz - cam.xz;
  const float alt   = p.y + dot(rel,rel)*(0.5/RPlanet);
  // the noise goes with the wind like the field; the sizes below divide the 256 km after which the drift wraps
  const vec3  pn    = vec3(p.x, alt, p.z + scene.cloudDeck.y*CloudDeckCell);

  float d = 0.0;
  ret.height = 0.0;
  ret.depth  = 0.0;
  ret.tall   = deckThickness();
  if(scene.weather.y>0.0) {
    // the deck: the field of the flat clouds says where a cloud is and how high it heaps up
    vec2        q;
    const float n     = cloudBase(p.xz*(1.0/CloudDeckCell) + scene.cloudDeck.xy, fine, q);
    const float cover = cloudCoverAt(rel);
    const float thr   = cloudThreshold(cover);
    ret.depth  = smoothstep(thr, thr+0.30, n);
    ret.tall   = deckThickness()*(0.3 + 0.7*ret.depth);
    const float hf    = (alt - CloudDeckHeight)/ret.tall;
    if(hf>0.0 && hf<1.0) {
      d = cloudAlpha(n, cover)*clamp(hf*(1.0/0.08), 0.0, 1.0)*(1.0 - smoothstep(0.45, 1.0, hf));
      if(erode && d>0.0) {
        const vec2 e = textureLod(cloudNoise3d, pn*(1.0/1000.0), 0).rg;
        d = clamp(d*1.7 - e.r*0.8 - e.g*0.25*(1.0-d), 0.0, 1.0);
        }
      }
    ret.height = clamp(hf, 0.0, 1.0);
    }

  if(towers) {
    // columns of heaps, narrower towards the top and spreading out again under it
    const float tw = towerSignal(rel, p.xz);
    const float y  = (alt - CloudDeckHeight)/towerTop();
    if(tw>0.01 && y>0.0 && y<1.0) {
      const float need = mix(0.10, 0.50, pow(y, 1.5)) - 0.28*smoothstep(0.78, 0.95, y);
      const float puff = textureLod(cloudNoise3d, pn*(1.0/6400.0), 0).r;
      float dt = clamp((tw - need)*(1.5/0.15) + (puff - 0.5)*2.2, 0.0, 1.0);
      dt *= smoothstep(0.0, 0.03, y)*(1.0 - smoothstep(0.93, 1.0, y));
      if(erode && dt>0.0)
        dt = clamp(dt*1.6 - textureLod(cloudNoise3d, pn*(1.0/1280.0), 0).r*0.5, 0.0, 1.0);
      if(dt>d) {
        d          = dt;
        ret.height = y;
        ret.tall   = towerTop();
        ret.depth  = 1.0;
        }
      }
    }

  ret.sigma = d*CloudSigma*mix(1.0, 2.0, scene.cloudDeck.z);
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

  const bool  deck   = scene.weather.y>0.0;
  const bool  towers = scene.cloudDeck.w>0.0;
  const vec3  view   = viewVec();
  if((!deck && !towers) || view.y<-0.01)
    return;

  const vec3  cam    = vec3(scene.camPos.x, max(scene.camPos.y, 0.0), scene.camPos.z)*0.01;
  const vec3  sun    = scene.sunDir;
  const float thick  = scene.cloudDeck.z;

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
  const float dim   = 0.5*exp(-2.0*thick);
  const vec3  under = grey*(dim*0.68);
  const vec3  over  = grey*0.6;

  const float cosSun = dot(view, sun);
  float phase[3];
  for(int k=0; k<3; ++k)
    phase[k] = mix(henyeyGreenstein(cosSun, 0.75*exp2(-float(k))), henyeyGreenstein(cosSun, -0.2), 0.3)*exp2(-float(k));

  const float t0 = shellDistance(cam.y, view.y, CloudDeckHeight);
  const float t1 = min(shellDistance(cam.y, view.y, CloudDeckHeight + deckThickness()), CloudFar);
  const float t2 = min(shellDistance(cam.y, view.y, CloudDeckHeight + max(deckThickness(), towerTop())), CloudFar*1.2);
  // the towers stand in one part of the sky only
  const bool  towerRay = towers && dot(view.xz, CloudUpwind)>0.15*length(view.xz);

  const float jitter = interleavedGradientNoise(gl_FragCoord.xy);
  const float sunY   = max(sun.y, 0.2);

  vec3  light  = vec3(0);
  float trans  = 1.0;
  float tMean  = 0.0;
  float weight = 0.0;

  [[dont_unroll]]
  for(int seg=0; seg<2; ++seg) {
    const float ta    = seg==0 ? t0 : t1;
    const float tb    = seg==0 ? t1 : t2;
    const int   steps = seg==0 ? StepsDeck : StepsTower;
    if(tb<=ta || ta>=CloudFar)
      continue;
    if(seg==0 && !deck && !towerRay)
      continue;
    if(seg==1 && !towerRay)
      continue;

    const float dt = (tb-ta)/float(steps);
    [[dont_unroll]]
    for(int i=0; i<steps; ++i) {
      if(trans<0.01)
        break;
      const float t = ta + (float(i)+jitter)*dt;
      const vec3  p = cam + view*t;
      const CloudSample s = cloudDensity(p, cam, true, exp(-t/9000.0), towerRay);
      if(s.sigma<=0.0)
        continue;

      // towards the sun: two looks further on, and what is left of this cloud above the point
      float tau = s.sigma*120.0 + s.sigma*(1.0-s.height)*min(s.tall, 1500.0)*0.3/sunY;
      tau += cloudDensity(p + sun* 350.0, cam, false, 1.0, towerRay).sigma* 500.0;
      tau += cloudDensity(p + sun*1200.0, cam, false, 1.0, towerRay).sigma*1100.0;

      float ms = 0.0;
      for(int k=0; k<3; ++k)
        ms += phase[k]*exp(-tau*pow(0.35, float(k)));

      // lightning lights a part of the clouds from inside
      const float glow = smoothstep(0.35, 0.7, cloudNoise(p.xz*(0.21/CloudDeckCell) + vec2(5.5,1.5)));
      vec3 src = sunColor*(ms*2.8);
      src += mix(under*(1.0 - 0.6*s.depth), over, pow(s.height, 1.5));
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
