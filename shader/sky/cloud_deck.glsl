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

// Cover at a place, rel: meters from the camera. A storm closes the sky as a front from where the wind comes
float cloudCoverAt(vec2 rel) {
  const float cover = scene.weather.y;
  const float u     = clamp(dot(rel, CloudUpwind)*(1.0/6000.0), -1.0, 1.0);
  return clamp(cover + 1.6*scene.cloudDeck.w*min(cover, 1.0-cover)*u, 0.0, 1.0);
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

// Sun at a place on the ground (world, cm): 1 in a gap, the leak under a cloud
float cloudShadow(vec3 pos) {
  if(scene.weather.y<=0.0)
    return 1.0;
  // a low sun would throw the shadows of clouds from far beyond the land
  const vec2  rel = (pos.xz - scene.camPos.xz)*0.01 + scene.sunDir.xz*(CloudDeckHeight/max(scene.sunDir.y, 0.15));
  vec2        q;
  const float n   = cloudBase((scene.camPos.xz*0.01 + rel)*(1.0/CloudDeckCell) + scene.cloudDeck.xy, 1.0, q);
  return 1.0 - cloudAlpha(n, cloudCoverAt(rel))*(1.0 - cloudSunLeak());
  }

// For light that is scene.sunColor, which is the sun over the whole land: the sun at this very place instead
float cloudSunLocal(vec3 pos) {
  if(scene.weather.y<=0.0)
    return 1.0;
  return cloudShadow(pos)/cloudSunAverage();
  }

// The deck along a view ray from the camera
struct CloudDeckHit {
  float alpha;
  float density;
  float threshold;
  float cover;
  float dist;   // m
  vec2  at;     // in the field
  };

CloudDeckHit cloudDeckTrace(vec3 view, const bool detail) {
  CloudDeckHit ret;
  ret.alpha = 0.0;
  if(scene.weather.y<=0.0)
    return ret;
  // a flat deck over a round planet, so it meets the horizon instead of running to infinity
  const float b    = RPlanet*view.y;
  const float dist = -b + sqrt(b*b + 2.0*RPlanet*CloudDeckHeight + CloudDeckHeight*CloudDeckHeight);
  const vec2  rel  = view.xz*dist;
  vec2        q;
  float       n    = cloudBase((scene.camPos.xz*0.01 + rel)*(1.0/CloudDeckCell) + scene.cloudDeck.xy, exp(-dist/9000.0), q);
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

// Towers of a thunderstorm over the horizon where the wind comes from: a wall of round heads that grows with
// scene.cloudDeck.w. Drawn in angles of the sky, they are too far away to move against the land.
// rgb: light per unit of sun light, a: cover. grey: light of the sky around the horizon
vec4 cloudTower(vec3 view, vec3 grey, float flash) {
  const float tower = scene.cloudDeck.w;
  if(tower<=0.0 || view.y<=-0.01)
    return vec4(0);
  const float flat_ = max(length(view.xz), 1e-6);
  const vec2  dir   = view.xz/flat_;
  const float az    = atan(dir.x*CloudUpwind.y - dir.y*CloudUpwind.x, dot(dir, CloudUpwind));
  const float el    = atan(view.y, flat_);

  const float sigma = mix(0.45, 1.0, tower);
  const float env   = max(exp(-az*az/(2.0*sigma*sigma)) - 0.03, 0.0);
  const float top   = tower*0.50*env*(0.45 + cloudNoise(vec2(az*1.9 + 40.5, 3.5)));
  if(top<=0.0 || el>top*1.6)
    return vec4(0);

  // the same puffs in every direction, welling up while the tower grows
  const vec2  q     = vec2(az*5.0, el*5.0 - tower*1.6);
  const float b     = cloudTowerPuffs(q);
  const float edge  = 1.0 - el/max(top, 1e-3) + (b - 0.45);
  const float alpha = smoothstep(0.0, 0.12, edge)*smoothstep(-0.01, 0.01, el)*smoothstep(0.0, 0.02, top);
  if(alpha<=0.0)
    return vec4(0);

  // relief: the heads are brighter on the side of the sun
  const float sunFlat = max(length(scene.sunDir.xz), 1e-3);
  const vec2  sun     = scene.sunDir.xz/sunFlat;
  const float side    = sun.x*CloudUpwind.y - sun.y*CloudUpwind.x;
  const float relief  = clamp(0.55 + 2.2*(b - cloudTowerPuffs(q + vec2(0.22*side, 0.22))), 0.0, 1.0);
  // lit from the front with the sun behind the eye
  const float front   = 0.5 - 0.5*dot(dir, sun);
  const float lit     = mix(0.5, 1.0, front)*smoothstep(-0.05, 0.1, scene.sunDir.y);
  const float h       = clamp(el/max(top*1.3, 1e-3), 0.0, 1.0);

  const vec3  bright  = grey*(2.8*lit*(0.35 + 0.65*relief));
  const vec3  dark    = grey*mix(0.30, 0.07, tower);
  vec3 color = mix(dark, bright, smoothstep(0.1, 0.55, h + 0.25*(b-0.5)));
  color += CloudFlashColor*(0.012*flash*(0.3 + 1.4*b));
  return vec4(color, alpha);
  }

// How much of what is behind the clouds shows in this direction: the sun disc, the moon
float cloudSkyVisibility(vec3 view) {
  // drawn as volumes, the clouds come as a picture: the shader looks there (sun.frag)
  if((scene.weather.y<=0.0 && scene.cloudDeck.w<=0.0) || scene.cloudOpt.x>0.0)
    return 1.0;
  const float deck  = cloudDeckTrace(view, true).alpha;
  const float tower = cloudTower(view, vec3(0), 0.0).a;
  return (1.0-deck)*(1.0-tower);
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
  const vec4  tower = cloudTower(view, mix(amb, vec3(lum), 0.6), flash);
  ret = mix(ret, tower.rgb, tower.a);

  const CloudDeckHit hit = cloudDeckTrace(view, eye);
  if(hit.alpha<=0.0)
    return ret;

  const vec3  grey  = mix(amb, vec3(lum), 0.75);
  // the underside: a closed deck is as bright as the light that gets through it, less under its thick parts,
  // and brighter towards the zenith (as the CIE overcast sky is)
  const float dim   = 0.5*exp(-2.0*thick);
  const float depth = smoothstep(hit.threshold, hit.threshold+0.30, hit.density);
  // while the deck is open the sun reaches the flanks of the clouds
  const float sunny = (1.0 - smoothstep(0.55, 1.0, hit.cover))*(1.0 - 0.7*thick)*smoothstep(0.0, 0.1, sun.y);
  const vec3  under = grey*(dim*(1.0 - 0.6*depth)*(0.62 + 0.38*clamp(view.y, 0.0, 1.0))*mix(1.0, 2.8, sunny));
  const float rim   = (1.0 - smoothstep(hit.threshold, hit.threshold+0.22, hit.density))*sunny;
  const float toSun = clamp(dot(view, sun), 0.0, 1.0);
  const vec3  edge  = grey*(1.25 + 1.6*toSun*toSun*toSun*toSun);
  vec3 color = mix(under, edge, rim);

  // lightning lights a part of the deck from inside
  const float glow  = smoothstep(0.35, 0.7, cloudNoise(hit.at*0.21 + vec2(5.5,1.5)));
  color += CloudFlashColor*(0.012*flash*(0.15 + 1.6*glow*(0.5 + hit.density)));

  // rain and fog hide the far clouds behind a veil as bright as the light under the deck
  const float sight = mix(60000.0, 14000.0, max(scene.weather.x, scene.weather.z));
  const vec3  haze  = grey*mix(1.0, dim*0.5, hit.cover);
  color = mix(haze, color, exp(-hit.dist/sight));

  return mix(ret, color, hit.alpha);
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
