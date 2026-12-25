#ifndef CLOUDS_DENSITY_GLSL
#define CLOUDS_DENSITY_GLSL

// The density of the clouds as volumes, one function for the picture of them (clouds_march.frag) and for their exact
// shadows (cloud_shadow.comp), so the two are cut from the same volumes. Method and sources: see clouds_march.frag
// (Schneider & Vos, SIGGRAPH 2015; Hillaire, SIGGRAPH 2016).
// Needs `scene`, cloud_deck.glsl and a `sampler3D cloudNoise3d` (clouds_noise.comp) in scope.

const float CloudSigma = 0.03;    // extinction inside a cloud, 1/m
const float CloudCrisp = 4.0;     // how fast a cloud gets dense behind its rim

const int   PartDeck   = 1;
const int   PartColumn = 2;
const int   PartAnvil  = 4;
const int   PartAll    = 7;

const float CloudWrap       = 512.0*CloudDeckCell; // m, Weather::tick starts the drift over after 512 cells
const float CloudCellReach  = 1.7;  // how far a storm cloud reaches from its middle, in radii
const float CloudAnvilLow   = 0.78; // where the anvil begins, in heights of the storm cloud
const float CloudAnvilDense = 0.10; // ice is thinner than water

struct CloudSample {
  float sigma;   // extinction, 1/m
  float height;  // 0 at the underside of its cloud, 1 at the top
  float depth;   // how deep the cloud is over this place, 0..1
  float ice;     // 1 in the anvil of the storm cloud, else 0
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
  // Fair weather clouds are wider than high. The cells of the field are 500 m, so a heap of half that height
  // already looks like a tower from below
  return mix(700.0, 1500.0, scene.cloudDeck.z);
  }

// The shower cloud of April weather heaps up higher than the clouds around it
float showerHeight() {
  return 1.0 + 0.7*scene.shower.w;
  }

// m above the base of the clouds
float stormTop(float grown, float size) {
  return CloudTowerDist*(tan(CloudTowerBase + cloudTowerTop(grown, size)) - tan(CloudTowerBase));
  }

float remap(float x, float low) {
  return clamp((x - low)/max(1.0 - low, 1e-3), 0.0, 1.0);
  }

// The block of noise at three sizes: lumps as large as a cloud, smaller ones on them, and the small heaps that make
// the rim of a cloud. 0..1, around one half. detail: with the small ones; the light towards the sun does without.
// size, small: how often the two larger sizes repeat in CloudWrap, the way after which the drift of the clouds
// starts over: whole numbers, or the clouds would jump there
float cloudLumps(vec3 pn, float size, float small, const bool detail) {
  const vec2 lo = textureLod(cloudNoise3d, pn*(size/CloudWrap), 0).rg;
  const vec2 hi = textureLod(cloudNoise3d, pn*(small/CloudWrap) + vec3(0.37,0.11,0.73), 0).rg;
  float fine = 0.55;
  if(detail)
    fine = textureLod(cloudNoise3d, pn*(610.0/CloudWrap), 0).b;
  return lo.r*0.36 + hi.g*0.40 + fine*0.24;
  }

// the includer may make the clouds softer; the shadow map takes the same, clouds_march.frag sets these
#if !defined(CLOUD_CRISP)
#define CLOUD_CRISP CloudCrisp
#define CLOUD_THIN  1.0
#endif

// A cloud is the part of the noise that rises above a level; the level is low in the middle of the cloud and goes
// up towards its rim and its top (cover: 1 inside, 0 outside). So the rim is made of the lumps of the noise on all
// sides, and not of a wall over an outline (Schneider & Vos, see above)
float cloudCut(float lumps, float cover) {
  return clamp(remap(lumps, 1.0 - cover)*CLOUD_CRISP, 0.0, 1.0);
  }

// detail: with the fine noise that eats into the rim; the light towards the sun does without. fine: see cloudBase
// parts: which clouds are asked for (PartDeck, PartColumn, PartAnvil)
CloudSample cloudDensity(vec3 p, vec3 cam, const bool detail, float fine, const int parts) {
  CloudSample ret;
  const vec2  rel = p.xz - cam.xz;
  const float alt = p.y + dot(rel,rel)*(0.5/RPlanet);
  const float up  = alt - CloudDeckHeight;
  // the noise goes with the wind like the field
  const vec3  pn  = vec3(p.x, alt, p.z + scene.cloudDeck.y*CloudDeckCell);

  float d = 0.0;
  ret.height = 0.0;
  ret.depth  = 0.0;
  ret.ice    = 0.0;
  if((parts & PartDeck)!=0 && scene.weather.y>0.0 && up>0.0 && up<deckThickness()*showerHeight()) {
    const float cover  = cloudCoverAt(rel);
    // heaps while the sky is open, a layer once it is closed
    const float layer  = smoothstep(0.6, 1.0, cover);
    const float shower = 1.0 + 0.7*showerCover(rel);
    // no cloud of the deck reaches higher than this here (top below, with m = 1): spare the field above it
    const bool  under  = cover>0.0 && up<deckThickness()*mix(0.80, 0.60, layer)*shower;
    // Where a cloud is says the field of the flat deck, which also casts the shadows
    vec2        q;
    const float n     = under ? cloudBase(p.xz*(1.0/CloudDeckCell) + scene.cloudDeck.xy, fine, q) : 0.0;
    const float thr   = cloudThreshold(cover);
    const float m     = under ? clamp((n - (thr - 0.03))*(1.0/0.20), 0.0, 1.0) : 0.0;
    if(m>0.0) {
      // a small cloud stays low, a large one heaps up
      const float top   = deckThickness()*mix(0.30 + 0.50*m, 0.60, layer)*shower;
      const float y     = up/top;
      if(y<1.0) {
        // narrower with the height: a dome over a level base
        const float dome = 1.0 - y*y*mix(1.0, 0.6, layer);
        // the rim of the field is where the noise makes the outline; further in the cloud is whole
        const float c    = mix((0.15 + 0.85*smoothstep(0.0, 0.45, m))*(0.72 + 0.28*m), 1.0, layer)*dome*smoothstep(0.0, 0.06, cover);
        const float in3 = remap(cloudLumps(pn, 111.0, 300.0, detail), 1.0 - c);
        // the base is level under the middle of a heap and drawn up between the heaps
        const float base = min(220.0, 0.4*top)*(1.0 - smoothstep(0.0, 0.9, in3));
        d          = clamp(in3*CLOUD_CRISP, 0.0, 1.0)*clamp((up - base)/min(90.0, 0.25*top), 0.0, 1.0);
        ret.height = y;
        // deep in the field and deep in the lumps: the creases of the underside are darker than its heaps
        ret.depth  = 0.3*smoothstep(thr, thr+0.30, n) + 0.7*smoothstep(0.05, 0.85, in3);
        }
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
    float dt    = 0.0;
    float inner = 1.0; // 1 in the creases of the underside, 0 on its heaps
    float ice   = 0.0;
    const float spread = smoothstep(0.6, 1.0, grown);
    if((parts & PartColumn)!=0 && r<radius*CloudCellReach*(1.0 + 0.5*spread)) {
      // the column: bulging, a little narrower in the middle, round at the top; under the ceiling it runs out
      // into the anvil
      const float yc   = clamp(y, 0.0, 1.0);
      const float y2   = yc*yc;
      const float wide = radius*(1.0 - 0.22*sin(yc*M_PI)*grown)*sqrt(clamp(1.0 - y2*y2*y2, 0.0, 1.0))*
                         (1.0 + 0.5*spread*smoothstep(0.65, 0.9, yc));
      const float c    = clamp((wide*1.35 - r)/(radius*0.9), 0.0, 1.0);
      if(c>0.0)
        dt = cloudCut(cloudLumps(pn + vec3(cells[i].seed*977.0), mix(98.0, 49.0, grown), mix(266.0, 133.0, grown), detail), c)*clamp(up*(1.0/90.0), 0.0, 1.0);
      }
    if((parts & PartAnvil)!=0 && i==0 && spread>0.0 && y>CloudAnvilLow) {
      // the anvil: a sheet of ice under the ceiling, driven ahead of the cloud by the wind up there
      const float along  = -dot(r2, CloudUpwind);
      const float across = r2.x*CloudUpwind.y - r2.y*CloudUpwind.x;
      const float ra     = length(vec2(along*(along>0.0 ? 0.75 : 1.6), across))/(1500.0 + 20000.0*spread*spread);
      if(ra<1.5) {
        // combed out along the wind, thick over the cloud and torn towards the rim; pouches hang out of its
        // underside (mammatus)
        const float fibre = textureLod(cloudNoise3d, vec3(across*(1.0/9000.0), alt*(1.0/3000.0), along*(1.0/26000.0)), 0).g;
        const float comb  = textureLod(cloudNoise3d, vec3(across*(1.0/2600.0), alt*(1.0/2000.0), along*(1.0/14000.0)), 0).g;
        const float pouch = textureLod(cloudNoise3d, vec3(across, 0.0, along)*(1.0/3200.0) + vec3(0.0,0.37,0.0), 0).g;
        const float low   = CloudAnvilLow + 0.02 + 0.07*(1.0 - smoothstep(0.25, 0.75, pouch));
        const float slab  = clamp((y - low)*(1.0/0.03), 0.0, 1.0)*clamp((1.0 - y)*(1.0/0.05), 0.0, 1.0);
        const float sheet = clamp((1.0 - ra*(0.7 + 0.6*fibre))*(1.0/0.45), 0.0, 1.0)*slab;
        if(sheet>0.0) {
          const float da = cloudCut(cloudLumps(pn, 39.0, 105.0, detail), 0.15 + 0.85*sheet)*CloudAnvilDense*(0.35 + 1.3*comb);
          if(da>dt) {
            dt    = da;
            inner = 1.0 - smoothstep(0.25, 0.75, pouch);
            ice   = 1.0;
            }
          }
        }
      }
    dt *= cellSeen;
    if(dt>d) {
      d          = dt;
      ret.height = clamp(y, 0.0, 1.0);
      ret.depth  = inner;
      ret.ice    = ice;
      }
    }

  ret.sigma = d*CloudSigma*CLOUD_THIN*mix(1.0, 1.8, scene.cloudDeck.z);
  return ret;
  }

#endif
