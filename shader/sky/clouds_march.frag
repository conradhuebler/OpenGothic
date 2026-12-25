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
// cut out of Perlin-Worley noise in all three directions with finer Worley noise at its rim, a march at reduced
// size that is gathered over the frames, see clouds_resolve.frag), and Hillaire, "Physically Based Sky, Atmosphere and Cloud Rendering in Frostbite", SIGGRAPH 2016,
// Physically Based Shading in Theory and Practice (the light of a step integrated over the step, so the result does
// not depend on the step length). Light scattered many times is taken as a few copies of the single scattering with
// less extinction and a rounder phase function, after Wrenninge, Kulla & Lundqvist, "Oz: the great and volumetric",
// SIGGRAPH 2013 Talks, doi:10.1145/2504459.2504518. The phase function is the one of Henyey & Greenstein, "Diffuse
// radiation in the Galaxy", Astrophys. J. 93 (1941), 70-83.
//
// Where a cloud is comes from the same field as the flat deck (cloud_deck.glsl), so the shadows on the land, which
// are cut from that field, lie under these clouds. The storm cloud stands where the flat one is drawn.
// With [PATCHES] cloudShadowExact the shadows are marched through these volumes instead (cloud_shadow.comp).

layout(std140, push_constant) uniform Push {
  vec2  viewportSize;
  vec2  jitter; // where in its pixel a ray goes through in this frame, -0.5..0.5 (clouds_resolve.frag)
  float frame;
  float refresh; // 0..15: the tiles hidden behind the land that are marched in this frame; <0: march everything
  float coarse;  // >0: every other step through empty air is left out
  float soft;    // [PATCHES] cloudSoft, 0..1: softer rims, less white, more of the color of the sky; 0: as before
  };
layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D tLUT;
layout(binding = 2) uniform sampler2D skyLUT;
layout(binding = 3) uniform sampler3D cloudNoise3d;
layout(binding = 4) uniform usampler2D skyTiles; // clouds_mask.comp

#include "cloud_deck.glsl"

layout(location = 0) out vec4 outColor;

const float CloudFar   = 30000.0; // m, further away there is only the haze; the storm cloud is followed half as far again
const int   StepsDeck  = 80;
const int   StepsTower = 72;
const int   StepsAnvil = 24;

// softer clouds: a slower rise behind the rim and thinner inside, see [PATCHES] cloudSoft
#define CLOUD_CRISP (mix(CloudCrisp, 2.0, soft))
#define CLOUD_THIN  (mix(1.0, 0.8, soft))
#include "clouds_density.glsl"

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

// How much of the anvil of the storm cloud is over a place (rel: m from the camera), 0..1: its outline without
// the noise that tears it
float anvilOver(vec2 rel) {
  if(cellCount==0)
    return 0.0;
  const float spread = smoothstep(0.6, 1.0, cells[0].grown);
  if(spread<=0.0)
    return 0.0;
  const vec2  r2     = rel - cells[0].at;
  const float along  = -dot(r2, CloudUpwind);
  const float across = r2.x*CloudUpwind.y - r2.y*CloudUpwind.x;
  const float ra     = length(vec2(along*(along>0.0 ? 0.75 : 1.6), across))/(1500.0 + 20000.0*spread*spread);
  return clamp((1.0 - ra)*(1.0/0.45), 0.0, 1.0)*smoothstep(0.0, 0.25, spread)*cellSeen;
  }

float henyeyGreenstein(float cosTheta, float g) {
  const float d = 1.0 + g*g - 2.0*g*cosTheta;
  return (1.0 - g*g)/(4.0*M_PI*d*sqrt(d));
  }

vec3 viewVec() {
  const vec2 uv  = (gl_FragCoord.xy + jitter)/viewportSize;
  // From the camera, not as the difference of two places in the world: next to the size of the world a ray is
  // too short for that, the clouds would jump by a pixel against the land as the camera moves
  vec4 ret = scene.viewProjectLwcInv*vec4(uv*2.0-1.0, 1.0, 1.0);
  return normalize(ret.xyz/ret.w);
  }

// Behind the land nothing of the march is seen. The picture gathered over the frames must stay complete there, as the
// land moves away from the sky when the view turns: clouds_resolve.frag keeps it as it was (a<0), and every 16th
// frame each hidden tile is marched after all. Tiles are 16 pixels, those around count as well.
bool hiddenByLand() {
  if(refresh<0.0)
    return false;
  // the ray of the pixel, and the pixels of the screen it stands for
  const vec2  uv   = gl_FragCoord.xy/viewportSize;
  const ivec2 size = textureSize(skyTiles, 0);
  const ivec2 tile = ivec2(gl_FragCoord.xy*3.0)/16;
  if(((tile.x&3) + 4*(tile.y&3))==int(refresh))
    return false;
  for(int y=-1; y<=1; ++y)
    for(int x=-1; x<=1; ++x)
      if(texelFetch(skyTiles, clamp(tile + ivec2(x,y), ivec2(0), size-1), 0).x!=0u)
        return false;
  // what comes into the picture from outside has no history to keep
  vec4 far = scene.viewProjectLwcInv*vec4(uv*2.0-1.0, 1.0, 1.0);
  const vec4 prev = scene.viewProjectPrev*vec4(scene.camPos + normalize(far.xyz/far.w)*1.0e5, 1.0);
  return prev.w>0.0 && all(lessThan(abs(prev.xy/prev.w), vec2(0.95)));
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
  if(hiddenByLand()) {
    outColor.a = -1.0;
    return;
    }

  vec3 view = viewVec();
  const float height = view.y; // cloudEyeView holds view above the horizon
  // well below the horizon there is only land; just below it the clouds of the horizon go on (cloudEyeView)
  if(view.y<-0.25)
    return;
  view = cloudEyeView(view);
  setupCells();
  const bool deck = scene.weather.y>0.0;
  if(!deck && cellCount==0)
    return;

  const vec3  cam   = vec3(scene.camPos.x, max(scene.camPos.y, 0.0), scene.camPos.z)*0.01;
  const vec3  sun   = scene.sunDir;
  const float thick = scene.cloudDeck.z;

  // Where the ray is inside the round a storm cloud stands in, and where under its anvil
  const float tDeckTop = shellDistance(cam.y, view.y, CloudDeckHeight + deckThickness()*showerHeight());
  float colIn = 1e9, colOut = 0.0, anvIn = 1e9, anvOut = 0.0;
  bool  foot  = false; // the ray meets the foot of a storm cloud, in the layer of the deck
  {
  const float a = max(dot(view.xz, view.xz), 1e-6);
  for(int i=0; i<cellCount; ++i) {
    const float top   = stormTop(cells[i].grown, cells[i].size);
    const float reach = cells[i].size*(1300.0 + 1500.0*cells[i].grown)*CloudCellReach*(1.0 + 0.5*smoothstep(0.6, 1.0, cells[i].grown));
    const float b     = dot(view.xz, cells[i].at);
    const float disc  = b*b - a*(dot(cells[i].at, cells[i].at) - reach*reach);
    if(disc>0.0) {
      foot = foot || (b + sqrt(disc))/a>0.0;
      const float tin  = max((b - sqrt(disc))/a, tDeckTop);
      const float tout = min((b + sqrt(disc))/a, shellDistance(cam.y, view.y, CloudDeckHeight + max(deckThickness(), top*1.02)));
      if(tout>tin) {
        colIn  = min(colIn,  tin);
        colOut = max(colOut, tout);
        }
      }
    if(i==0 && cells[i].grown>0.6) {
      anvIn  = max(shellDistance(cam.y, view.y, CloudDeckHeight + top*CloudAnvilLow), tDeckTop);
      anvOut = min(shellDistance(cam.y, view.y, CloudDeckHeight + top*1.02), CloudFar*1.5);
      }
    }
  colOut = min(colOut, CloudFar*1.5);
  }
  const bool column = colOut>colIn;
  const bool anvil  = anvOut>anvIn;

  // light: the sun as it arrives up there, and the sky around the horizon for what comes from all sides
  // The clouds see the sun a little longer than the land below them, reddened; a low one lights them from below
  const float low      = sunLow(sun.y);
  const float towards  = sunSide(view, sun);
  const vec3  sunUp    = vec3(sun.x, max(sun.y, 0.015), sun.z);
  const vec3  redden   = mix(vec3(1), mix(vec3(0.95, 0.72, 0.68), vec3(1.0, 0.66, 0.48), towards),
                             1.0 - smoothstep(-0.03, 0.12, sun.y));
  const vec3  sunColor = textureLUT(tLUT, vec3(0, RPlanet+CloudDeckHeight, 0), sunUp)*redden*
                         (smoothstep(-0.065, -0.005, sun.y)*mix(0.6, 1.0, smoothstep(0.0, 0.3, sun.y)));
  // where the light of the sun comes from, as the march towards it sees it
  const vec3  toLight  = normalize(vec3(sun.x, sun.y - 0.22*low, sun.z));
  // seen with the sun behind the camera a cloud scatters little back, at dusk that would leave it grey
  const float lift     = mix(1.0, 1.5, low*(1.0 - towards));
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
  const vec3  under = grey*(dim*0.55);
  const vec3  over  = grey*0.55;
  // The underside of the anvil, darker with the storm. What stands under the anvil is in its shade and must not
  // be brighter than that: the sky of a storm is one dark sky, without a step between the anvil and the clouds
  // below it
  const vec3  iceUnder  = grey*(0.45*mix(1.0, 0.6, thick)*smoothstep(-0.05, 0.1, sun.y));
  const float iceHeight = cellCount>0 ? stormTop(cells[0].grown, cells[0].size)*(CloudAnvilLow + 0.05) : 0.0;

  const float cosSun = dot(view, sun);
  float phase[3];
  for(int k=0; k<3; ++k)
    phase[k] = mix(henyeyGreenstein(cosSun, 0.75*exp2(-float(k))), henyeyGreenstein(cosSun, -0.2), 0.3)*exp2(-float(k));

  const float t0 = shellDistance(cam.y, view.y, CloudDeckHeight);
  const float t1 = min(tDeckTop, CloudFar);

  // The stretches of the ray, from near to far: the layer of the deck, the anvil in front of the storm cloud,
  // the cloud itself, the anvil behind it
  float segA[4], segB[4];
  int   segN[4], segP[4];
  segA[0] = t0;                                 segB[0] = t1;                                segN[0] = StepsDeck;  segP[0] = PartDeck | PartColumn;
  segA[1] = anvIn;                              segB[1] = min(anvOut, column ? colIn : 1e9); segN[1] = StepsAnvil; segP[1] = PartAnvil;
  segA[2] = colIn;                              segB[2] = colOut;                            segN[2] = StepsTower; segP[2] = PartColumn | PartAnvil;
  segA[3] = max(anvIn, column ? colOut : 1e9);  segB[3] = anvOut;                            segN[3] = StepsAnvil; segP[3] = PartAnvil;
  if(!deck && !foot)
    segB[0] = 0.0;
  if(!anvil) {
    segB[1] = 0.0;
    segB[3] = 0.0;
    }
  if(!column)
    segB[2] = 0.0;

  // Every pixel starts at another depth in every frame, so that the steps do not show as ribs;
  // clouds_resolve.frag gathers the frames
  const float jitterT = interleavedGradientNoise(gl_FragCoord.xy + 5.588238*frame);

  vec3  light  = vec3(0);
  float trans  = 1.0;
  float tMean  = 0.0;
  float weight = 0.0;

  [[dont_unroll]]
  for(int seg=0; seg<4; ++seg) {
    const float ta    = segA[seg];
    const float tb    = segB[seg];
    const int   steps = segN[seg];
    const int   parts = segP[seg];
    if(tb<=ta)
      continue;

    const float dt    = (tb-ta)/float(steps);
    float       ms    = 0.0;
    bool        fresh = false;
    // coarse: long steps after two empty samples, one back at the next cloud (Schneider & Vos, see above; here the
    // samples stay where the fine march has them, only some are left out)
    int         empty = 0, last = -1;
    [[dont_unroll]]
    for(int i=0; i<steps; i += (coarse>0.0 && empty>=2) ? 2 : 1) {
      if(trans<0.02)
        break;
      const float t = ta + (float(i)+jitterT)*dt;
      const vec3  p = cam + view*t;
      const CloudSample s = cloudDensity(p, cam, true, exp(-t/9000.0), parts);
      if(s.sigma<=0.0) {
        fresh = false;
        last  = i;
        ++empty;
        continue;
        }
      empty = 0;
      // a cloud after a long step: what was left out before it comes first
      if(i-last>1 && last>=0) {
        i    = last;
        last = -1;
        continue;
        }
      last = i;

      // The steps are short, so that the rim of a cloud is met in every frame and does not flicker; the light
      // towards the sun changes slowly and is looked up at every other step inside a cloud
      if(!fresh) {
        // three looks further on, each over a longer stretch
        float tau = s.sigma*40.0;
        tau += cloudDensity(p + toLight* 100.0, cam, false, 1.0, PartAll).sigma* 140.0;
        tau += cloudDensity(p + toLight* 320.0, cam, false, 1.0, PartAll).sigma* 380.0;
        tau += cloudDensity(p + toLight* 950.0, cam, false, 1.0, PartAll).sigma*1000.0;
        ms = 0.0;
        for(int k=0; k<3; ++k)
          ms += phase[k]*exp(-tau*pow(0.3, float(k)));
        fresh = true;
        } else {
        fresh = false;
        }
      // light that got deep into the cloud comes out again: dark creases, bright heaps
      const float powder = 1.0 - 0.7*exp(-s.sigma*220.0);

      // lightning lights a part of the clouds from inside
      const float glow = scene.weather.w>0.0 ? smoothstep(0.35, 0.7, cloudNoise(p.xz*(0.21/CloudDeckCell) + vec2(5.5,1.5))) : 0.0;
      // in the shade of the anvil, towards the sun
      const float upP   = p.y + dot(p.xz-cam.xz, p.xz-cam.xz)*(0.5/RPlanet) - CloudDeckHeight;
      const float shade = (1.0 - s.ice)*anvilOver(p.xz - cam.xz + sun.xz*(max(iceHeight - upP, 0.0)/max(sun.y, 0.25)));
      vec3 src = sunColor*(ms*3.4*lift*powder*mix(1.0, 0.05, shade));
      vec3 sky = mix(under*(1.15 - 0.8*s.depth), over, pow(s.height, 1.2));
      sky  = mix(sky, min(sky, iceUnder*(0.75 - 0.3*s.depth)), shade);
      sky  = mix(sky, mix(iceUnder*(1.1 - 0.5*s.depth), over, smoothstep(0.9, 1.0, s.height)), s.ice);
      src += sky;
      // the shower cloud is heavy and dark, most of all from below
      src *= mix(1.0, mix(0.3, 0.8, s.height), (1.0 - s.ice)*showerCover(p.xz - cam.xz));
      src += CloudFlashColor*(0.012*scene.weather.w*(0.15 + 1.6*glow));

      const float stepTrans = exp(-s.sigma*dt);
      const float w         = trans*(1.0 - stepTrans);
      light  += src*w;
      tMean  += t*w;
      weight += w;
      trans  *= stepTrans;
      }
    }

  // Clouds are followed to CloudFar only, some degrees above the horizon. Lower down, to the end of the land, they
  // merge into a band as the flat deck does: as dense as the sky is covered, the color of the veil before far clouds
  const float band = 1.0 - smoothstep(0.035, 0.11, height);
  if(weight<=0.0 && (band<=0.0 || !deck))
    return;

  // rain and fog hide the far clouds behind a veil as bright as the light under the deck
  const float sight = mix(60000.0, 14000.0, max(scene.weather.x, scene.weather.z))*mix(1.0, 0.55, soft);
  const vec3  haze  = grey*mix(1.0, dim*0.5, scene.weather.y);
  const float clear = weight>0.0 ? exp(-(tMean/weight)/sight) : 0.0;
  light = light*clear + haze*((1.0-clear)*(1.0-trans));
  if(band>0.0 && deck) {
    const float dense  = smoothstep(0.15, 0.75, scene.weather.y);
    const vec3  behind = textureSkyLUT(skyLUT, plPos, view, sun);
    const vec3  far    = mix(behind, haze, mix(0.45, 1.0, smoothstep(0.6, 1.0, scene.weather.y)));
    light = mix(light, far*dense, band);
    trans = mix(trans, 1.0-dense, band);
    }
  if(trans<0.999) {
    const vec3 around = textureSkyLUT(skyLUT, plPos, view, sun);
    light = cloudAtDusk(light/(1.0-trans), around, view, 1.0-trans, 0.03*scene.weather.w)*(1.0-trans);
    if(soft>0.0) {
      // The softer look: thin parts turn into a veil, white tops are held down towards the brightness of the sky
      // behind, and the cloud takes its color. Lightning stays as bright as it is
      const vec3  Lum   = vec3(0.2125, 0.7154, 0.0721);
      const float cover = 1.0 - trans;
      vec3        color = light/cover;
      const float skyL  = max(dot(around, Lum), 1e-6);
      const float lum   = max(dot(color, Lum), 1e-6);
      const float over  = lum/(skyL*2.5 + 0.03*scene.weather.w);
      color *= mix(1.0, 1.0/sqrt(1.0 + over*over), soft);
      const vec3  tint  = around*(dot(color, Lum)/skyL);
      color  = mix(color, tint,   0.35*soft);
      color  = mix(color, around, 0.12*soft);
      const float seen  = cover*mix(1.0, mix(0.65, 1.0, cover), soft);
      light  = color*seen;
      trans  = 1.0 - seen;
      }
    }

  outColor = vec4(light, trans);
  }
