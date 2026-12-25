#ifndef CLOUD_DECK_GLSL
#define CLOUD_DECK_GLSL

// The clouds of the weather: one deck over the land and the towers of a thunderstorm on the horizon, made of value
// noise (Perlin, "An Image Synthesizer", SIGGRAPH 1985, doi:10.1145/325165.325247) without any texture. The deck is one
// field in world coordinates, so the sky, the sun disc and the shadows on the ground are cut from the same clouds.
// Needs `scene` in scope; with scene.weather.y and scene.cloudDeck.w at zero nothing here changes a pixel.

const float CloudDeckHeight = 1500.0;          // m above the eye and the ground
const float CloudDeckCell   = 500.0;           // m, the largest cells of the noise
const vec2  CloudUpwind     = vec2(0.0, -1.0); // xz, where the clouds come from; Weather::tick drifts the field the other way
const vec3  CloudFlashColor = vec3(0.8, 0.85, 1.0);

// The land of the game is flat and ends, the sky is that of a round planet and its clouds stop at the horizon: past
// the end of the land the eye would see the model's own ground, a gap under the clouds. So the picture goes on below
// the horizon as it is just above it
vec3 cloudEyeView(vec3 view) {
  const float Low = 0.004;
  const float h   = length(view.xz);
  if(view.y>=Low*h)
    return view;
  return h>1e-3 ? normalize(vec3(view.x, Low*h, view.z)) : vec3(1,0,0);
  }

// Clouds under a low sun: where the sky is bright, towards the sun, they stand dark against it, their thick parts
// darkest and their thin rims glowing red; where the sky is dark they are brighter than it, lit from below; once the
// sun has left them too, a dim blue grey. color: of the cloud; sky: the sky behind it; cover: how much of that it
// hides, 0..1; extra: light that does not come from sun or sky (lightning)
vec3 cloudAtDusk(vec3 color, vec3 sky, vec3 view, float cover, float extra) {
  const float low = sunLow(scene.sunDir.y);
  if(low<=0.0)
    return color;
  const vec3  Lum   = vec3(0.2125, 0.7154, 0.0721);
  const float t     = sunSide(view, scene.sunDir);
  const float glow  = smoothstep(0.45, 0.95, t)*(1.0 - smoothstep(0.3, 0.9, view.y))*low;
  const float thick = smoothstep(0.15, 0.85, cover);
  color *= mix(vec3(1), mix(vec3(1.3, 0.85, 0.65), vec3(0.42, 0.32, 0.32), thick), glow);
  // the sun has set for the clouds as well
  const float gone  = 1.0 - smoothstep(-0.075, -0.02, scene.sunDir.y);
  color *= mix(vec3(1), vec3(0.55, 0.66, 0.92), gone);
  const float times = mix(mix(3.5, mix(1.6, 0.6, thick), glow), 1.5, gone);
  const float limit = dot(sky, Lum)*mix(20.0, times, low) + extra;
  const float lum   = dot(color, Lum);
  // drawn towards the limit rather than cut off at it, so the shading of a cloud stays
  const float over  = lum/max(limit*1.2, 1e-9);
  return color*inversesqrt(1.0 + over*over);
  }

float cloudHash(ivec2 p) {
  // the field repeats after 256 cells of an octave, which lets the drift wrap around
  const uvec2 q = uvec2(p & 255);
  uint h = q.x*73856093u ^ q.y*19349663u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)*(1.0/65535.0);
  }

float cloudNoise(vec2 p) {
  const vec2  i = floor(p);
  const vec2  f = p - i;
  const vec2  u = f*f*(3.0 - 2.0*f);
  const ivec2 c = ivec2(i);
  return mix(mix(cloudHash(c),            cloudHash(c+ivec2(1,0)), u.x),
             mix(cloudHash(c+ivec2(0,1)), cloudHash(c+ivec2(1,1)), u.x), u.y);
  }

// The shower cloud of April weather, a patch of thick cloud that drifts with the wind (Weather::showerAt), wider
// across the wind than along it, with a torn outline that travels with it. rel: meters from the camera
float showerCover(vec2 rel) {
  if(scene.shower.w<=0.0)
    return 0.0;
  const vec2  at = rel - scene.shower.xy;
  float       d  = length(at*vec2(0.65, 1.0))/max(scene.shower.z, 1.0);
  if(d>1.5)
    return 0.0;
  d += (cloudNoise(at*(1.0/420.0) + vec2(19.5, 3.5)) - 0.5)*0.7 + (cloudNoise(at*(1.0/150.0) + vec2(7.5, 27.5)) - 0.5)*0.3;
  return scene.shower.w*(1.0 - smoothstep(0.45, 1.05, d));
  }

// Round heaps with creases in between
float cloudPuff(vec2 p) {
  return abs(2.0*cloudNoise(p) - 1.0);
  }

// Density of the deck at a place of the field, around 0.5. The three octaves that also cast the shadow;
// fine: 1 nearby, towards 0 far away, where the small cells are smaller than a pixel. q: the place after the warp.
float cloudBase(vec2 p, float fine, out vec2 q) {
  p += 1.6*(vec2(cloudNoise(p*0.5 + vec2(31.5,7.25)), cloudNoise(p*0.5 + vec2(3.75,53.5))) - 0.5);
  q  = p;
  const float n = cloudNoise(p)*0.5 +
                  mix(0.5, cloudNoise(p*2.0 + vec2(17.0, 5.0)), fine)*0.25 +
                  mix(0.5, cloudNoise(p*4.0 + vec2( 9.0,41.0)), fine)*0.125;
  return n*(1.0/0.875);
  }

float cloudDetail(vec2 q) {
  return (cloudNoise(q* 8.0 + vec2( 3.0,29.0)) - 0.5)*0.10 +
         (cloudNoise(q*16.0 + vec2(13.0, 7.0)) - 0.5)*0.05 +
         (cloudNoise(q*32.0 + vec2(23.0,11.0)) - 0.5)*0.025;
  }

// Density above which there is cloud. The field is spread about normally (sigma 0.14, measured), the logistic curve
// stands for its quantile: half of the land is covered at a cover of one half.
float cloudThreshold(float cover) {
  const float c = clamp(cover, 0.01, 0.99);
  return 0.5 - 0.075*log(c/(1.0-c));
  }

float cloudAlpha(float n, float cover) {
  const float t = cloudThreshold(cover);
  const float a = max(smoothstep(t-0.03, t+0.05, n), smoothstep(0.9, 1.0, cover));
  return a*smoothstep(0.0, 0.06, cover);
  }

// Cover at a place, rel: meters from the camera. Weather passes through in the direction of the wind: clouds come
// in as a front from where the wind comes, and when they go the clear sky comes in from there too, while the
// rest of the clouds leaves on the other side. scene.cloudOpt.w: 1 while the cover grows, -1 while it goes
float cloudCoverAt(vec2 rel) {
  const float cover = scene.weather.y;
  const float u     = clamp(dot(rel, CloudUpwind)*(1.0/6000.0), -1.0, 1.0);
  const float ret   = clamp(cover + 1.6*scene.cloudOpt.w*min(cover, 1.0-cover)*u, 0.0, 1.0);
  return mix(ret, 0.91, showerCover(rel));
  }

// Share of the sun a closed deck lets through as a beam: a thin one a trace, a rain cloud nothing. More than a few
// thousandths show as a sun shadow, because the light of the deck itself is only a tenth of a clear day or less
float cloudSunLeak() {
  const float thin = 1.0 - scene.cloudDeck.z;
  return 0.004*thin*thin;
  }

// Sun over the whole land, clouds and gaps taken together. scene.sunColor carries this already (Sky::updateLight)
float cloudSunAverage() {
  // never zero: the shaders divide by it to get the sun of a place
  return max(1.0 - scene.weather.y*(1.0 - cloudSunLeak()), 0.001);
  }

// Light thrown back by the land under the deck, next to a clear day. scene.ambient carries this already, and
// Sky::updateLight must stay the same formula
float cloudBounce() {
  return mix(1.0, 0.2*exp(-2.0*scene.cloudDeck.z), scene.weather.y);
  }

// Light of the day that still arrives under the deck, next to a clear day
float cloudDaylight() {
  return mix(1.0, 0.3*exp(-2.0*scene.cloudDeck.z), scene.weather.y);
  }

// The exact shadows ([PATCHES] cloudShadowExact, scene.cloudOpt.x == 2): a map of what gets through the clouds as
// volumes (cloud_shadow.comp). It is laid out on a level plane in the clouds, a place on the ground looks up where its
// ray towards the sun crosses that plane. The plane goes with the wind, the map does not have to for that
const int   CloudShadowSize   = 512;
const float CloudShadowTexel  = 10.0; // m, 5.12 km in all
const float CloudShadowLowSun = 0.05; // sine of the lowest sun it is made for

float cloudShadowHeight() {
  return CloudDeckHeight + 0.3*mix(700.0, 1500.0, scene.cloudDeck.z);
  }

// pos: world, cm. In the plane, m, counted on the field of the clouds
vec2 cloudShadowAt(vec3 pos) {
  const float up = max(cloudShadowHeight() - pos.y*0.01, 0.0);
  return pos.xz*0.01 + scene.lightDir.xz*(up/max(scene.lightDir.y, CloudShadowLowSun)) +
         vec2(0.0, scene.cloudDeck.y*CloudDeckCell);
  }

#if defined(CLOUD_SHADOW_MAP)
// set once for the whole frame (Renderer::draw), so it has a slot of its own
layout(binding = 29) uniform sampler2D cloudShadowMap;
#endif

// Sun at a place on the ground (world, cm): 1 in a gap, the leak under a cloud
float cloudShadowFlat(vec3 pos) {
  if(scene.weather.y<=0.0)
    return 1.0;
  // a low sun would throw the shadows of clouds from far beyond the land
  // The volumes stand on the deck height and reach up from it: the sun is cut off about three tenths of the layer
  // (700 to 1500 m, deckThickness in clouds_march.frag) above their base, not at it. From the height of the place
  const float top = CloudDeckHeight + (scene.cloudOpt.x>0.0 ? 0.3*mix(700.0, 1500.0, scene.cloudDeck.z) : 0.0);
  const vec2  rel = (pos.xz - scene.camPos.xz)*0.01 + scene.lightDir.xz*((top - pos.y*0.01)/max(scene.lightDir.y, 0.15));
  vec2        q;
  const float n   = cloudBase((scene.camPos.xz*0.01 + rel)*(1.0/CloudDeckCell) + scene.cloudDeck.xy, 1.0, q);
  // Drawn as volumes (clouds_march.frag) the clouds are smaller than the field says, the noise takes their rim
  // away. The shadow follows: with this shift it covers as much of the land as the clouds cover of the sky
  // (measured in the game at a cover of 30, 50 and 70 %: within two hundredths of the sky)
  const float rim = scene.cloudOpt.x>0.0 ? 0.05 : 0.0;
  return 1.0 - cloudAlpha(n - rim, cloudCoverAt(rel))*(1.0 - cloudSunLeak());
  }

float cloudShadow(vec3 pos) {
  if(scene.weather.y<=0.0)
    return 1.0;
#if defined(CLOUD_SHADOW_MAP)
  if(scene.cloudOpt.x>1.5) {
    const vec2  at   = cloudShadowAt(pos);
    const vec2  off  = abs(at - cloudShadowAt(scene.camPos));
    // towards the rim of the map and beyond it, the flat field
    const float flat_ = smoothstep(1900.0, 2300.0, max(off.x, off.y));
    if(flat_<1.0) {
      const float seen = textureLod(cloudShadowMap, at*(1.0/(float(CloudShadowSize)*CloudShadowTexel)), 0).r;
      const float map  = 1.0 - (1.0 - seen)*(1.0 - cloudSunLeak());
      return flat_>0.0 ? mix(map, cloudShadowFlat(pos), flat_) : map;
      }
    }
#endif
  return cloudShadowFlat(pos);
  }

// For light that is scene.lightColor, which is the sun (by night the moon) over the whole land: the sun at this very place instead
float cloudSunLocal(vec3 pos) {
  if(scene.weather.y<=0.0)
    return 1.0;
  return cloudShadow(pos)/cloudSunAverage();
  }

// The deck along a view ray from the camera
struct CloudDeckHit {
  float tone;   // brightness of the game's cloud picture at this place, around 1; 1 without it
  bool  drawn;  // shaped by that picture
  float alpha;
  float density;
  float threshold;
  float cover;
  float dist;   // m
  vec2  at;     // in the field
  };

// With CLOUD_TEXTURE defined and a `sampler2D cloudTexture` in scope, the deck takes its ragged edges and the
// structure of its underside from a cloud picture of the game itself (SKYRAINCLOUDS, see Sky), while scene.cloudOpt.y
// is set. Where clouds are stays with the field, so the shadows on the land still lie under them.
// CLOUD_PIXEL: the angle one pixel of the target covers, for the mip level of that picture.
#if !defined(CLOUD_PIXEL)
#define CLOUD_PIXEL (scene.screenResInv.y*1.2)
#endif

CloudDeckHit cloudDeckTrace(vec3 view, const bool detail) {
  CloudDeckHit ret;
  ret.tone  = 1.0;
  ret.drawn = false;
  ret.alpha = 0.0;
  if(scene.weather.y<=0.0)
    return ret;
  // a flat deck over a round planet, so it meets the horizon instead of running to infinity
  const float b    = RPlanet*view.y;
  const float dist = -b + sqrt(b*b + 2.0*RPlanet*CloudDeckHeight + CloudDeckHeight*CloudDeckHeight);
  const vec2  rel  = view.xz*dist;
  vec2        q;
  const vec2  at   = (scene.camPos.xz*0.01 + rel)*(1.0/CloudDeckCell) + scene.cloudDeck.xy;
  float       n    = cloudBase(at, exp(-dist/9000.0), q);
#if defined(CLOUD_TEXTURE)
  if(scene.cloudOpt.y>0.0) {
    // The picture twice, 3.2 km and 1.28 km wide and laid crosswise, so that no tile shows as one. Both sizes
    // divide the 256 km after which the drift of the field wraps
    const float texel = dist*CLOUD_PIXEL/max(view.y, 0.05);
    const vec4  a     = textureLod(cloudTexture, at*(CloudDeckCell/3200.0), log2(max(texel*(512.0/3200.0), 1.0)));
    const vec4  b     = textureLod(cloudTexture, at.yx*(CloudDeckCell/1280.0) + vec2(0.37,0.11), log2(max(texel*(512.0/1280.0), 1.0)));
    // the smallest mip is the average of the picture: a mod may bring a darker or a brighter one
    const vec3  lumW  = vec3(0.2125, 0.7154, 0.0721);
    const float avg   = max(dot(textureLod(cloudTexture, vec2(0.5), 32.0).rgb, lumW), 0.05);
    const float tone  = clamp((dot(a.rgb, lumW)*0.6 + dot(b.rgb, lumW)*0.4)/avg, 0.4, 1.8);
    n += (a.a*0.6 + b.a*0.4 - 0.5)*0.45*exp(-dist/14000.0);
    ret.tone  = mix(1.0, tone, exp(-dist/20000.0));
    ret.drawn = true;
    } else
#endif
  if(detail)
    n += cloudDetail(q)*exp(-dist/5000.0);

  ret.cover     = cloudCoverAt(rel);
  ret.threshold = cloudThreshold(ret.cover);
  ret.density   = n;
  ret.dist      = dist;
  ret.at        = q;
  // far away single clouds merge into a band
  ret.alpha     = mix(cloudAlpha(n, ret.cover), smoothstep(0.15, 0.75, ret.cover), 1.0 - exp(-dist/18000.0));
  ret.alpha    *= smoothstep(-0.02, 0.0, view.y);
  return ret;
  }

float cloudTowerPuffs(vec2 p) {
  return cloudPuff(p)*0.5 + cloudPuff(p*2.1 + vec2(7.5,3.5))*0.3 + cloudPuff(p*4.3 + vec2(1.5,9.5))*0.2;
  }

// The cloud a thunderstorm grows from, over the horizon where the wind comes from. Mostly one, sometimes two or
// three (scene.cloudOpt.z, a number drawn for the storm). With scene.cloudDeck.w it goes through its stages: a small
// heap (cumulus humilis, mediocris), a tower much taller than wide with a hard, heaped top over a flat dark base
// (cumulus congestus), then the cumulonimbus whose top spreads out as an anvil over the sky.
// Drawn in angles of the sky, it is too far away to move against the land.
const float CloudTowerDist = 11000.0; // m, where the storm cloud is taken to stand; its anvil is a sheet at the height of its top
const float CloudTowerBase = 0.035;   // rad over the horizon

float cloudTowerTop(float grown, float size) {
  return size*(0.04 + 0.66*pow(grown, 1.3));
  }

// x: sideways from the middle of the cloud, e: over the horizon (rad). rgb: light per unit of sun light, a: cover
vec4 cloudTowerBody(vec2 dir, float x, float e, float grown, float size, float seed, vec3 grey, float flash) {
  const float top   = cloudTowerTop(grown, size);
  const float halfW = size*(0.12 + 0.11*grown);
  if(abs(x)>halfW*1.9 || e>CloudTowerBase + top*1.35)
    return vec4(0);
  const float y     = (e - CloudTowerBase)/top;
  // heaps as large as the cloud allows, welling up while it grows
  const vec2  q     = vec2(x, e)*(1.9/halfW) + vec2(seed*7.0, -grown*2.0);
  const float puff  = cloudTowerPuffs(q);
  const float lean  = 0.25*halfW*y;
  const float prof  = halfW*sqrt(clamp(1.0 - pow(clamp(y, 0.0, 2.0), 3.0), 0.0, 1.0));
  float       edge  = (prof*(0.70 + 0.60*puff) - abs(x - lean))/halfW;

  // Torn at the rim and shaded like the clouds around it: by the same cloud picture of the game, where there is one
  float tear = cloudNoise(q*3.1 + vec2(4.5,8.5));
  float rag  = tear;
  float tone = 1.0;
#if defined(CLOUD_TEXTURE)
  if(scene.cloudOpt.y>0.0) {
    const vec4  a    = textureLod(cloudTexture, vec2(x, e)*(0.55/halfW) + vec2(seed*0.31, 0.0), 0.0);
    const vec4  b    = textureLod(cloudTexture, vec2(e, x)*(1.70/halfW) + vec2(0.4, seed*0.17), 1.0);
    const vec3  lumW = vec3(0.2125, 0.7154, 0.0721);
    const float avg  = max(dot(textureLod(cloudTexture, vec2(0.5), 32.0).rgb, lumW), 0.05);
    tone = clamp((dot(a.rgb, lumW) + dot(b.rgb, lumW))*0.5/avg, 0.5, 1.6);
    tear = (a.a + b.a)*0.5;
    rag  = b.a;
    }
#endif
  edge -= (1.0 - tear)*0.22*smoothstep(0.0, 0.5, 1.0 - edge);
  // the base is level, but not a ruled line: scraps hang out of it
  const float floor_ = CloudTowerBase + halfW*(0.10*(cloudNoise(vec2(x*(9.0/halfW) + seed*3.0, seed*5.0)) - 0.5) + 0.06*(rag - 0.5));
  float alpha = smoothstep(0.0, 0.16, edge)*smoothstep(floor_-0.012*size, floor_+0.012*size, e);

  // relief: the heaps are brighter on the side of the sun, and the whole cloud with the sun behind the eye
  const float sunFlat = max(length(scene.sunDir.xz), 1e-3);
  const vec2  sun     = scene.sunDir.xz/sunFlat;
  const float side    = sun.x*CloudUpwind.y - sun.y*CloudUpwind.x;
  const float relief  = clamp(0.55 + 2.2*(puff - cloudTowerPuffs(q + vec2(0.22*side, 0.22))), 0.0, 1.0);
  const float lit     = mix(0.5, 1.0, 0.5 - 0.5*dot(dir, sun))*smoothstep(-0.05, 0.1, scene.sunDir.y);

  const vec3  bright  = grey*(2.3*lit*(0.40 + 0.60*relief)*tone);
  const vec3  dark    = grey*(mix(0.30, 0.09, grown)*tone);
  vec3 color = mix(dark, bright, smoothstep(0.02, 0.50, y + 0.25*(puff-0.5)));
  // kilometers of air in front of its foot
  color  = mix(color, grey*mix(1.0, 0.45, grown), 0.55*exp(-max(e, 0.0)/0.035));
  color += CloudFlashColor*(0.012*flash*(0.3 + 1.4*puff));

  // rain falls out of the base of the grown cloud
  const float veil = scene.weather.x*smoothstep(0.6, 1.0, grown)*(1.0 - smoothstep(0.5*halfW, 0.9*halfW, abs(x)))*
                     smoothstep(0.0, 0.01, e)*(1.0 - smoothstep(floor_-0.004, floor_+0.012, e))*0.75;
  if(veil>alpha) {
    color = grey*0.12;
    alpha = veil;
    }
  return vec4(color, alpha);
  }

// The anvil: ice that spreads out from the top of the storm cloud, towards the camera, where the wind blows it,
// and at last over the whole sky. az0: where the cloud stands, from the direction of the wind
// at: where the cloud stands, in meters from the camera
vec4 cloudAnvil(vec3 view, vec2 at, float grown, vec3 grey) {
  const float spread = smoothstep(0.6, 1.0, grown);
  if(spread<=0.0 || view.y<=0.02)
    return vec4(0);
  const float height = CloudTowerDist*tan(CloudTowerBase + cloudTowerTop(grown, 1.0)*0.93);
  const float dist   = height/view.y;
  const vec2  rel    = view.xz*dist - at;
  // the wind up there drives the ice ahead of the cloud
  const float along  = -dot(rel, CloudUpwind);
  const float across = rel.x*CloudUpwind.y - rel.y*CloudUpwind.x;
  const float radius = 1500.0 + 20000.0*spread*spread;
  const float r      = length(vec2(along*(along>0.0 ? 0.75 : 1.6), across))/radius;
  if(r>=1.0)
    return vec4(0);
  // fibres along the wind, and the structure of the game's own clouds where there is a picture of them
  float fibre = cloudNoise(vec2(across*(1.0/2500.0) + 3.5, along*(1.0/9000.0) + 1.5))*0.6 +
                cloudNoise(vec2(across*(1.0/ 700.0) + 8.5, along*(1.0/5000.0) + 2.5))*0.4;
  float tone  = 0.7 + 0.6*fibre;
#if defined(CLOUD_TEXTURE)
  if(scene.cloudOpt.y>0.0) {
    const float lod  = log2(max(dist*CLOUD_PIXEL/view.y*(512.0/3800.0), 1.0));
    const vec4  a    = textureLod(cloudTexture, vec2(across*(1.0/6000.0), along*(1.0/9000.0)), lod);
    const vec4  b    = textureLod(cloudTexture, vec2(along*(1.0/3800.0) + 0.3, across*(1.0/2600.0) + 0.6), lod);
    const vec3  lumW = vec3(0.2125, 0.7154, 0.0721);
    const float avg  = max(dot(textureLod(cloudTexture, vec2(0.5), 32.0).rgb, lumW), 0.05);
    tone  = clamp((dot(a.rgb, lumW) + dot(b.rgb, lumW))*0.5/avg, 0.5, 1.6);
    fibre = fibre*0.35 + a.a*0.40 + b.a*0.25;
    }
#endif
  // thick over the cloud, combed out into streaks towards the rim, which has no line
  const float body  = 1.0 - r;
  const float alpha = smoothstep(0.0, 0.50, body + (fibre - 0.60)*0.8*smoothstep(0.75, 0.0, body))*smoothstep(0.0, 0.12, body)*
                      smoothstep(0.02, 0.06, view.y)*exp(-dist/90000.0);
  // thin and bright at the rim, grey where it is thick
  const float lit   = smoothstep(-0.05, 0.1, scene.sunDir.y);
  const vec3  color = grey*(mix(1.9, 0.6, smoothstep(0.0, 0.7, body))*tone*mix(1.0, 0.55, scene.cloudDeck.z)*lit);
  return vec4(color, alpha);
  }

// rgb: light per unit of sun light, a: cover. grey: light of the sky around the horizon.
// The anvil is high above everything; the cloud itself stands at some distance, behind the near clouds of the deck
// and in front of the far ones (range, m)
void cloudStorm(vec3 view, vec3 grey, float flash, out vec4 anvil, out vec4 ret, out float range) {
  anvil = vec4(0);
  ret   = vec4(0);
  range = CloudTowerDist;
  const float tower = scene.cloudDeck.w;
  if(tower<=0.0 || view.y<=-0.01)
    return;
  const float flat_ = max(length(view.xz), 1e-6);
  const vec2  dir   = view.xz/flat_;
  const float az    = atan(dir.x*CloudUpwind.y - dir.y*CloudUpwind.x, dot(dir, CloudUpwind));
  const float el    = atan(view.y, flat_);

  // Where the storm cloud stands, in meters from the camera: any side of the sky, drawn for the storm, and from
  // there it goes with the wind (Weather). It keeps its true size: nearer it stands higher in the sky, and close
  // by there is no outline left to see, only its anvil and the deck overhead. It never shrinks back into the
  // horizon: scene.cloudStorm.z fades it out when it has left or dissolves
  const vec2  cell  = scene.cloudStorm.xy;
  const float seen  = scene.cloudStorm.z;
  if(seen<=0.0)
    return;
  range = max(length(cell), 1.0);

  const float seed  = scene.cloudOpt.z;
  const float pick  = fract(seed*7.13);
  const int   count = pick<0.70 ? 1 : (pick<0.92 ? 2 : 3);
  const float place[3] = float[3](0.0, 0.85, -0.9);
  const float sizes[3] = float[3](1.0, 0.7, 0.55);

  for(int k=count-1; k>=0; --k) {
    // the others come later and stay smaller
    const float grown = clamp((tower - 0.15*float(k))/(1.0 - 0.15*float(k)), 0.0, 1.0);
    if(grown<=0.0)
      continue;
    // the others stand to the sides of the first, as seen from the camera
    const float turn  = k==0 ? 0.0 : place[k] + (fract(seed*13.7 + float(k)*0.61) - 0.5)*0.5;
    const vec2  at    = vec2(cell.x*cos(turn) - cell.y*sin(turn), cell.x*sin(turn) + cell.y*cos(turn))*(1.0 + 0.15*float(k));
    const float far = max(length(at), 1.0);
    if(k==0) {
      anvil    = cloudAnvil(view, at, grown, grey);
      anvil.a *= seen;
      }
    const vec2  to   = at/far;
    const float x    = atan(to.x*dir.y - to.y*dir.x, dot(to, dir));
    const float away = far/CloudTowerDist;
    vec4 body = cloudTowerBody(dir, x*away, el*away, grown, sizes[k], seed + float(k), grey, flash);
    body.a *= seen*smoothstep(3000.0, 6000.0, far);
    ret = vec4(mix(ret.rgb, body.rgb, body.a), ret.a + body.a*(1.0-ret.a));
    }
  }

vec4 cloudTower(vec3 view, vec3 grey, float flash) {
  vec4  anvil, body;
  float range;
  cloudStorm(view, grey, flash, anvil, body, range);
  return vec4(mix(anvil.rgb, body.rgb, body.a), anvil.a + body.a*(1.0-anvil.a));
  }

// Fleecy clouds (altocumulus): a thin sheet of small heaps high above the deck, in fields that pass over on some
// fair days (scene.cloudStorm.w, from Weather). At that height a cloud of some hundred meters is a few degrees
// wide and has no sides to look at, so it is drawn as a sheet of varying thickness and not as a volume: at the
// full size of the picture, and the same in every frame.
// The heaps are points strewn over a grid, each with its own size, whose surroundings add up where they overlap
// (after Worley, "A Cellular Texture Basis Function", SIGGRAPH 1996, doi:10.1145/237170.237267, and Blinn,
// "A Generalization of Algebraic Surface Drawing", ACM Trans. Graph. 1 (1982), 235-256, doi:10.1145/357306.357310);
// where they stand and how many of them is drawn from value noise (Perlin, see above).
const float CloudFleeceHeight = 4200.0; // m

// period: after how many cells the noise repeats, a power of two. The drift of the clouds starts over after
// 256 km (Weather::tick), which every size used here divides
float fleeceHash(ivec2 p, int period) {
  const uvec2 q = uvec2(p & (period-1));
  uint h = q.x*0x8da6b343u ^ q.y*0xd8163841u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)*(1.0/65535.0);
  }

float fleeceNoise(vec2 p, int period) {
  const vec2  i = floor(p);
  const vec2  f = p - i;
  const vec2  u = f*f*(3.0 - 2.0*f);
  const ivec2 c = ivec2(i);
  return mix(mix(fleeceHash(c,            period), fleeceHash(c+ivec2(1,0), period), u.x),
             mix(fleeceHash(c+ivec2(0,1), period), fleeceHash(c+ivec2(1,1), period), u.x), u.y);
  }

// Heaps of every size up to a cell, some cells without one. x: 0 between them, around 1 in the middle of a heap,
// more where several run into each other; yz: how x changes along p
vec3 fleeceHeaps(vec2 p) {
  const vec2  i = floor(p);
  const vec2  f = p - i;
  const ivec2 c = ivec2(i);
  vec3 ret = vec3(0);
  for(int y=-1; y<=1; ++y)
    for(int x=-1; x<=1; ++x) {
      const ivec2 cell = c + ivec2(x,y);
      const float h1   = fleeceHash(cell, 256);
      const float h2   = fleeceHash(cell + ivec2(57,113), 256);
      const float h3   = fract(h1*61.7 + h2*23.3);
      if(h3<0.12)
        continue;
      const vec2  d    = vec2(x,y) + vec2(h1,h2) - f;
      const float r    = 0.35 + 0.65*fract(h3*7.3);
      const float k    = max(1.0 - dot(d,d)/(r*r), 0.0);
      ret += vec3(k*k*k, d*(6.0*k*k/(r*r)));
      }
  return ret;
  }

// What changes slowly over the sheet: how much cloud there is at a place, where the heaps are, and how small
struct FleeceField {
  vec2  at;     // km, after the warp
  float amount; // 0: no cloud, around 0.4: single heaps, 1 and more: a closed sheet of them
  float small;  // 0: large heaps, 1: small ones
  };

// q: place in the sheet, km. grain: what a pixel covers of it, km
FleeceField fleeceField(vec2 q, float grain) {
  FleeceField ret;
  ret.at     = q;
  ret.amount = 0.0;
  ret.small  = 0.0;
  // fields some ten kilometers wide; a day has few or many of them
  const float field = fleeceNoise(q*(1.0/8.0) + vec2(11.5, 4.5), 32)*0.5 +
                      fleeceNoise(q*(1.0/4.0) + vec2(3.5, 17.5), 64)*0.3 +
                      fleeceNoise(q*(1.0/2.0) + vec2(27.5, 9.5), 128)*0.2;
  const float low   = mix(0.66, 0.36, scene.cloudStorm.w);
  const float cover = smoothstep(low, low+0.26, field);
  if(cover<=0.0)
    return ret;
  // nothing stands in a row: the places are pushed about, far by large eddies and a little by small ones
  const vec2 bend = vec2(fleeceNoise(q*0.5 + vec2(31.5, 7.25), 128), fleeceNoise(q*0.5 + vec2(3.75, 53.5), 128)) - 0.5;
  const vec2 curl = vec2(fleeceNoise(q*2.0 + vec2(5.5, 41.5), 256),  fleeceNoise(q*2.0 + vec2(19.5, 13.5), 256)) - 0.5;
  ret.at = q + 0.5*bend + 0.08*curl;
  // thicker and thinner places of one and of half a kilometer
  const float lump  = fleeceNoise(ret.at + vec2(7.5, 1.5), 256)*0.6 + fleeceNoise(ret.at*2.0 + vec2(13.5, 22.5), 256)*0.4;
  // in parts of a field the heaps stand in waves across the wind (undulatus), 1.28 km from crest to crest
  const float wavy  = smoothstep(0.45, 0.7, fleeceNoise(q*(1.0/4.0) + vec2(41.5, 30.5), 64));
  const float phase = (ret.at.y + 0.8*bend.x)*(6.2831853/1.28);
  const float wave  = mix(0.5, 0.5 + 0.5*sin(phase), 1.0 - smoothstep(0.25, 0.6, grain/1.28));
  ret.amount = cover*(0.50 + 1.0*lump)*mix(1.0, 0.6 + 0.6*wave, 0.8*wavy);
  ret.small  = smoothstep(0.35, 0.65, fleeceNoise(q*(1.0/2.0) + vec2(8.5, 37.5), 128));
  return ret;
  }

// Thickness of the sheet at a place, 0 for none, around 1 in a thick heap. at: km; along: the way the view goes
// over the sheet. lee: the thickness a few steps towards the sun (sun: that way, km), from the slope of the heaps
float fleeceThickness(const FleeceField f, vec2 at, float grain, vec2 along, vec2 sun, out float lee) {
  // no heap is round
  at += (vec2(fleeceNoise(at*6.0 + vec2(1.5, 7.5), 256), fleeceNoise(at*6.0 + vec2(9.5, 3.5), 256)) - 0.5)*
        (0.05*(1.0 - smoothstep(0.03, 0.09, grain)));
  // ragged at the rim
  const float rag   = (fleeceNoise(at*16.0 + vec2(2.5, 6.5), 256) - 0.5)*(1.0 - smoothstep(0.02, 0.06, grain)) +
                      (fleeceNoise(at*40.0 + vec2(9.5, 4.5), 256) - 0.5)*(1.0 - smoothstep(0.008, 0.025, grain))*0.5;
  // Where there is less cloud there are fewer heaps and thinner ones, in patches: a heap comes and goes as a
  // whole and does not shrink to a dot. Where there is much, the gaps between them fill up
  const float part  = fleeceNoise(at*3.0 + vec2(4.5, 8.5), 256);
  const float there = smoothstep(0.25, 0.55, f.amount + (part - 0.5)*0.7);
  const float level = rag*0.5 - 0.12 + max(f.amount - 0.9, 0.0)*0.6;
  // Towards the horizon a pixel covers a strip of the sheet that is as long as a heap: the sheet is looked at in
  // three places of the strip there, one alone would show stripes
  const int   taps  = grain>0.03 ? 3 : 1;
  float ret = 0.0;
  lee = 0.0;
  for(int i=0; i<taps; ++i) {
    const vec2 p = at + along*(grain*(float(i) - 0.5*float(taps-1))/float(taps));
    // heaps of 100 to 250 m and of half that: one to five degrees of the sky, the apparent width the cloud atlas
    // gives for the elements of altocumulus (WMO, International Cloud Atlas, "Altocumulus (Ac)",
    // https://cloudatlas.wmo.int/en/altocumulus-ac.html)
    vec3 heaps = vec3(0);
    if(f.small<1.0)
      heaps += fleeceHeaps(p*4.0)*vec3(1.0, 4.0, 4.0)*(1.0 - f.small);
    if(f.small>0.0)
      heaps += fleeceHeaps(p*7.0 + vec2(3.7, 9.1))*vec3(1.0, 7.0, 7.0)*f.small;
    const float v = heaps.x*0.9 + level;
    ret += max(v, 0.0);
    lee += max(v + 0.9*dot(heaps.yz, sun), 0.0);
    }
  lee *= there/float(taps);
  return ret*there/float(taps);
  }

// Distance along the view to the sheet, m
float cloudFleeceDistance(vec3 view) {
  const float b = RPlanet*view.y;
  return -b + sqrt(b*b + 2.0*RPlanet*CloudFleeceHeight + CloudFleeceHeight*CloudFleeceHeight);
  }

// rgb: light per unit of sun light, a: cover. sunColor: the sun as it arrives at that height; grey: light of the
// sky around the horizon
vec4 cloudFleece(vec3 view, vec3 sunColor, vec3 grey) {
  if(scene.cloudStorm.w<=0.0 || view.y<=0.0)
    return vec4(0);
  const float dist  = cloudFleeceDistance(view);
  // the air in front: far fields fade into the sky
  const float clear = exp(-dist/50000.0)*smoothstep(0.0, 0.03, view.y);
  if(clear<0.01)
    return vec4(0);
  const vec2  q     = (scene.camPos.xz*0.01 + view.xz*dist)*0.001 + vec2(0.0, scene.cloudDeck.y*(CloudDeckCell*0.001));
  // the sheet is seen at a slant: a pixel covers a long strip of it towards the horizon
  const float slant = 1.0/sqrt(view.y*view.y + 2.0*CloudFleeceHeight/RPlanet);
  const float grain = dist*0.001*CLOUD_PIXEL*slant;

  const FleeceField f = fleeceField(q, grain);
  if(f.amount<=0.0)
    return vec4(0);

  // Heaps smaller than a pixel would glitter: there the sheet is what its heaps come to on average
  const float fine  = 1.0 - smoothstep(0.07, 0.18, grain);
  const float even  = smoothstep(0.35, 1.15, f.amount);
  float thick = 0.45*even, lee = thick;
  if(fine>0.0) {
    // a little way towards the sun: light that comes through a thick heap leaves its neighbour grey
    const vec2 sun   = scene.sunDir.xz*(0.05/max(length(scene.sunDir.xz), 1e-3));
    const vec2 along = view.xz/max(length(view.xz), 1e-3);
    float l = 0.0;
    thick = mix(thick, fleeceThickness(f, f.at, grain, along, sun, l), fine);
    lee   = mix(lee, l, fine);
    }
  if(thick<=0.0)
    return vec4(0);

  // more cloud in the way at a slant, the gaps close towards the horizon. The rim of a heap is a veil that sets
  // in softly
  const float alpha = 1.0 - exp(-thick*thick/(thick + 0.2)*3.2*min(slant, 2.5));
  // seen from below: thin parts shine white and let the sky through, thick ones are grey in the middle; around
  // the sun the thin parts glow. A low sun lights the underside itself
  const float low    = 1.0 - smoothstep(0.0, 0.3, scene.sunDir.y);
  const float pass   = mix(exp(-2.2*(0.5*thick + 0.5*lee)), 0.6, 0.6*low);
  const float toSun  = clamp(dot(view, scene.sunDir), 0.0, 1.0);
  const float silver = toSun*toSun*toSun*toSun*toSun*toSun;
  const vec3  color  = sunColor*((0.05 + 0.27*pass)*(1.0 + 2.5*silver*pass)) +
                       grey*(0.45 - 0.2*smoothstep(0.2, 1.0, thick));
  return vec4(color, alpha*clear);
  }

// The fleecy clouds in front of the sky. They are the highest clouds, everything else is drawn in front of them
vec3 applyCloudFleece(vec3 skyColor, vec3 sunColor, in sampler2D skyLUT, vec3 plPos, vec3 view) {
  if(scene.cloudStorm.w<=0.0 || view.y<=0.0)
    return skyColor;
  const vec2 side = abs(view.x)+abs(view.z)>1e-4 ? view.xz : vec2(1,0);
  vec3 amb = vec3(0);
  amb += textureSkyLUT(skyLUT, plPos, vec3( side.x, 0.0, side.y), scene.sunDir);
  amb += textureSkyLUT(skyLUT, plPos, vec3(-side.x, 0.0, side.y), scene.sunDir);
  amb += textureSkyLUT(skyLUT, plPos, vec3(-side.x, 0.0,-side.y), scene.sunDir);
  amb += textureSkyLUT(skyLUT, plPos, vec3( side.x, 0.0,-side.y), scene.sunDir);
  amb *= 0.25;
  const vec3 grey = mix(amb, vec3(dot(amb, vec3(0.2125, 0.7154, 0.0721))), 0.75);
  vec4 c          = cloudFleece(view, sunColor, grey);
  // high as they are they catch the sun longest, but away from the sunset only a pale tone of it
  const float pale = 0.7*sunLow(scene.sunDir.y)*(1.0 - smoothstep(0.5, 0.9, sunSide(view, scene.sunDir)));
  c.rgb = mix(c.rgb, vec3(dot(c.rgb, vec3(0.2125, 0.7154, 0.0721))), pale);
  return mix(skyColor, cloudAtDusk(c.rgb, skyColor, view, 0.5*c.a, 0.0), c.a);
  }

// How much of what is behind the clouds shows in this direction: the sun disc, the moon
float cloudSkyVisibility(vec3 view) {
  view = cloudEyeView(view);
  // drawn as volumes, the clouds come as a picture: the shader looks there (sun.frag)
  // thin as they are, the fleecy clouds let a pale sun through
  const float fleece = 1.0 - 0.85*cloudFleece(view, vec3(0), vec3(0)).a;
  if((scene.weather.y<=0.0 && scene.cloudDeck.w<=0.0) || scene.cloudOpt.x>0.0)
    return fleece;
  const float deck  = cloudDeckTrace(view, true).alpha;
  const float tower = cloudTower(view, vec3(0), 0.0).a;
  return (1.0-deck)*(1.0-tower)*fleece;
  }

// The sky with the weather's clouds in front. skyColor: the clear sky per unit of sun light, light: the sky at the
// horizon to the four sides, summed up, which is what lights a cloud from below and around.
// eye: the sky as it is seen, with the small cells and the lightning. Without, for the sky that lights the land:
// there the small cells would only flicker, and the exposure must not answer a flash by darkening the picture
vec3 applyCloudDeck(vec3 skyColor, vec3 light, vec3 view, const bool eye) {
  if(scene.weather.y<=0.0 && scene.cloudDeck.w<=0.0)
    return skyColor;

  const float thick = scene.cloudDeck.z;
  const vec3  sun   = scene.sunDir;
  const vec3  amb   = light*0.25;
  const float lum   = dot(amb, vec3(0.2125, 0.7154, 0.0721));

  // below the horizon the sky model shows land under a clear sun
  vec3 ret = skyColor*mix(1.0, cloudDaylight(), 1.0 - smoothstep(-0.05, 0.0, view.y));

  // drawn as volumes, the clouds are put in front of the sky by clouds_apply.frag. What lights the land keeps the
  // flat deck: it is cut from the same field
  if(eye && scene.cloudOpt.x>0.0)
    return ret;

  const float flash = eye ? scene.weather.w : 0.0;
  vec4  anvil, tower;
  float range;
  cloudStorm(view, mix(amb, vec3(lum), 0.6), flash, anvil, tower, range);
  ret = mix(ret, anvil.rgb, anvil.a);

  const CloudDeckHit hit = cloudDeckTrace(view, eye);
  if(hit.alpha<=0.0)
    return mix(ret, tower.rgb, tower.a);

  const vec3  grey  = mix(amb, vec3(lum), 0.75);
  // the underside: a closed deck is as bright as the light that gets through it, less under its thick parts,
  // and brighter towards the zenith (as the CIE overcast sky is)
  // open clouds are not dark, whatever is brewing: the deck darkens as it closes
  // the shower cloud is darker than the clouds around it
  const float local = max(thick, 0.9*showerCover(view.xz*hit.dist));
  const float dim   = 0.5*exp(-2.0*local*smoothstep(0.3, 0.9, hit.cover));
  const float depth = smoothstep(hit.threshold, hit.threshold+0.30, hit.density);
  // while the deck is open the sun reaches the flanks of the clouds
  const float sunny = (1.0 - smoothstep(0.55, 1.0, hit.cover))*(1.0 - 0.7*local)*smoothstep(0.0, 0.1, sun.y);
  // with the cloud picture of the game its brightness draws the underside, without it only how deep the cloud is
  const float shade = hit.drawn ? (1.0 - 0.35*depth)*hit.tone : (1.0 - 0.6*depth);
  const vec3  under = grey*(dim*shade*(0.62 + 0.38*clamp(view.y, 0.0, 1.0))*mix(1.0, 2.8, sunny));
  const float rim   = (1.0 - smoothstep(hit.threshold, hit.threshold+0.22, hit.density))*sunny;
  const float toSun = clamp(dot(view, sun), 0.0, 1.0);
  const vec3  edge  = grey*((1.25 + 1.6*toSun*toSun*toSun*toSun)*hit.tone);
  vec3 color = mix(under, edge, rim);

  // rain and fog hide the far clouds behind a veil as bright as the light under the deck
  const float sight = mix(60000.0, 14000.0, max(scene.weather.x, scene.weather.z));
  const vec3  haze  = grey*mix(1.0, dim*0.5, hit.cover);
  const float clear = exp(-hit.dist/sight);
  color = mix(haze, color, clear);

  // Clouds in front of the anvil stand in its shade and are no brighter than its underside: the sky of a storm
  // is one dark sky, without a step between the anvil and the clouds below it
  color = mix(color, min(color, anvil.rgb*0.85), anvil.a);

  if(eye)
    color = cloudAtDusk(color, skyColor, view, hit.alpha, 0.0);

  // lightning lights a part of the deck from inside
  const float glow  = smoothstep(0.35, 0.7, cloudNoise(hit.at*0.21 + vec2(5.5,1.5)));
  color += CloudFlashColor*(0.012*flash*(0.15 + 1.6*glow*(0.5 + hit.density))*clear);

  // the storm cloud stands among the clouds of the deck: in front of the far ones, behind the near ones
  if(hit.dist>range)
    return mix(mix(ret, color, hit.alpha), tower.rgb, tower.a);
  return mix(mix(ret, tower.rgb, tower.a), color, hit.alpha);
  }

vec3 applyCloudDeck(vec3 skyColor, in sampler2D skyLUT, vec3 plPos, vec3 view, const bool eye) {
  if(scene.weather.y<=0.0 && scene.cloudDeck.w<=0.0)
    return skyColor;
  vec3 light = vec3(0);
  // straight up there is no side to look to
  const vec2 side = abs(view.x)+abs(view.z)>1e-4 ? view.xz : vec2(1,0);
  light += textureSkyLUT(skyLUT, plPos, vec3( side.x, 0.0, side.y), scene.sunDir);
  light += textureSkyLUT(skyLUT, plPos, vec3(-side.x, 0.0, side.y), scene.sunDir);
  light += textureSkyLUT(skyLUT, plPos, vec3(-side.x, 0.0,-side.y), scene.sunDir);
  light += textureSkyLUT(skyLUT, plPos, vec3( side.x, 0.0,-side.y), scene.sunDir);
  return applyCloudDeck(skyColor, light, view, eye);
  }

#endif
