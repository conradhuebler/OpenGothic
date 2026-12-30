#ifndef COAST_GLSL
#define COAST_GLSL

#include "common.glsl"

// Waves of a sea with a coast. CoastMap (common/graphics/coastmap.h) knows for the water of a level when a wave that
// comes in from the open sea gets to each place; a crest is where the clock is a whole number of periods past that
// time. So the swell runs from the open water to the land, bends around islands and headlands, turns to the shore
// and stands closer together where shallow water slows it down.

struct Coast {
  float travelTime; // to the nearest shore in seconds, below zero on land
  float depth;      // cm
  vec2  dir;        // where the waves run, shorter where they meet from two sides
  float open;       // sheltered to open sea
  float sea;        // 0 for any other water
  float arrival;    // when a wave from the open sea gets here, seconds
  float calm;       // share of the waves left next to the hulls of ships (hull.glsl)
  };

struct SeaWave {
  float height;
  vec2  slope;
  float foam;  // on the breaking crest
  float trail; // left behind it
  float shore; // how much the shore rules these waves rather than the wind
  float wash;  // foam a crest pushes up a beach, on the thin water that runs back after it
  float slap;  // white water at the foot of a shore the waves run against
  };

// Foam of waves that break on open water
struct Whitecap {
  float cover; // 0 to 1, as breakerFoam gives it
  float veil;  // share of the water that is white where the caps are too small to be seen one by one
  float thin;  // how much of a cap a pixel holds where it looks along the water, 0 to 1
  float lay;   // changes across the crests and not along them, see foamThickness
  };

// Everything below repeats after this time without a jump
const float seaPeriod      = 512.0;
const uint  seaPeriodMs    = 512000u;
const int   coastWaveCount = 96;     // in seaPeriod: a wave every 5.3 s
const vec2  seaWind        = vec2(-0.825336, -0.564642); // where the ripples move, see rippleSlopes

// Where the swell of this sea runs: from the open water to the land of the level (CoastMap::swellDir)
vec2 seaSwellDir() {
  return scene.seaSwell.xy;
  }

float seaTime() {
  return float(scene.tickCount32 % seaPeriodMs)*0.001;
  }

Coast noCoast() {
  return Coast(0.0, 0.0, vec2(0), 0.0, 0.0, 0.0, 1.0);
  }

#if defined(COAST_MAP)
#include "water/hull.glsl"

Coast unpackCoast(CoastTexel t) {
  const vec4 v = unpackSnorm4x8(t.dirOpenSea);
  const vec4 u = unpackUnorm4x8(t.dirOpenSea);
  Coast c;
  c.travelTime = float(t.timeDepth & 0xFFFFu)*0.001 - 8.0;
  c.depth      = float(t.timeDepth >> 16)*0.1 - 500.0;
  c.dir        = v.xy;
  c.open       = u.z;
  c.sea        = u.w;
  c.arrival    = t.arrival;
  c.calm       = 1.0;
  return c;
  }

Coast mixCoast(Coast a, Coast b, float k) {
  return Coast(mix(a.travelTime,b.travelTime,k), mix(a.depth,b.depth,k), mix(a.dir,b.dir,k), mix(a.open,b.open,k), mix(a.sea,b.sea,k),
               mix(a.arrival,b.arrival,k), mix(a.calm,b.calm,k));
  }

Coast coastAt(vec3 pos) {
  const vec2  p    = (pos.xz-scene.coastOrigin)*scene.coastScale - vec2(0.5);
  const ivec2 size = scene.coastSize;
  // Ponds can lie above the level of the sea
  // two cells a side: a sloping sea, the same all over (CoastMap::packOpen)
  if(size.x<2 || abs(pos.y-scene.coastLevel)>(size==ivec2(2) ? 500.0 : 200.0) || any(lessThan(p,vec2(0))) || any(greaterThanEqual(p,vec2(size-1))))
    return noCoast();
  const ivec2 i = ivec2(p);
  const vec2  f = p-vec2(i);
  const int   n = i.y*size.x + i.x;
  Coast c = mixCoast(mixCoast(unpackCoast(coastMap[n]),        unpackCoast(coastMap[n+1]),        f.x),
                     mixCoast(unpackCoast(coastMap[n+size.x]), unpackCoast(coastMap[n+size.x+1]), f.x), f.y);
  c.calm = hullCalm(pos.xz);
  return c;
  }
#endif

// The same at the camera, for passes without the map
Coast coastAtCamera() {
  return Coast(scene.coastCamera.x, scene.coastCamera.y, scene.coastCamera.zw, scene.coastCameraOpen, scene.coastCameraSea, scene.seaSwell.z,
               scene.coastSize.x>1 ? scene.coastCameraCalm : 1.0);
  }

// Hashed on integers: a float hash of world coordinates rounds differently in each corner and tears the noise
float valueHash(ivec2 p) {
  uint seed = uint(p.x)*73856093u ^ uint(p.y)*19349663u;
  return float(wangHash(seed) & 0xFFFFu)/65535.0;
  }

float valueNoise(vec2 p) {
  const ivec2 i = ivec2(floor(p));
  const vec2  f = fract(p);
  const vec2  u = f*f*(3.0-2.0*f);
  return mix(mix(valueHash(i),            valueHash(i+ivec2(1,0)), u.x),
             mix(valueHash(i+ivec2(0,1)), valueHash(i+ivec2(1,1)), u.x), u.y);
  }

// Noise for rims: three sizes of value noise, each turned against the last, so that no side of their lattices shows.
// -0.5 to 0.5. minLength: finer ones than a pixel holds are left out
float rimNoise(vec2 pos, float minLength) {
  float sum = 0.0, size = 420.0, part = 0.48;
  for(int i=0; i<3; ++i) {
    const float fade = 1.0 - smoothstep(0.3, 0.8, minLength/size);
    if(fade<=0.0)
      break;
    sum += part*fade*(valueNoise(pos/size + vec2(float(i)*17.3))-0.5);
    pos   = vec2(pos.x*0.8 - pos.y*0.6, pos.x*0.6 + pos.y*0.8);
    size *= 0.47;
    part *= 0.68;
    }
  return sum;
  }

float coastWeight(Coast c) {
  return c.sea * smoothstep(0.35, 0.8, length(c.dir)) * (1.0 - smoothstep(8.0, 18.0, c.travelTime));
  }

// A few straight waves, repeating forever, stand out in the distance as stripes and lattices. Where they are small on
// screen they are bent and vary in height from patch to patch, both by noise fixed in the world. far: 0 nearby,
// where they keep their shape, to 1; size: of the patches in cm
vec2 waveBend(vec2 pos, float size, float far) {
  if(far<=0.0)
    return pos;
  const vec2 p = pos/size;
  const vec2 a = vec2(valueNoise(p),                  valueNoise(p + vec2(41.7, 9.2)));
  const vec2 b = vec2(valueNoise(p*2.7 + vec2(5.3)), valueNoise(p*2.7 + vec2(17.1, 63.4)));
  return pos + (a + 0.5*b - vec2(0.75))*(size*0.45*far);
  }

float wavePatch(vec2 pos, float size, float far) {
  if(far<=0.0)
    return 1.0;
  return mix(1.0, 0.3 + 1.4*valueNoise(pos/size + vec2(29.0, 3.0)), far);
  }

// The swells of the open sea: lengths in cm, heights in cm on a calm day, and how far each is turned off the
// direction they share
const vec3 swellLength = vec3(3900.0, 2600.0, 1700.0);
const vec3 swellHeight = vec3(22.0, 12.0, 8.0);
const vec3 swellTurn   = vec3(-0.12, 0.28, -0.42);

vec2 swellDir(int i) {
  const vec2  d = seaSwellDir();
  const float s = sin(swellTurn[i]), c = cos(swellTurn[i]);
  return vec2(d.x*c - d.y*s, d.x*s + d.y*c);
  }

// Radians per second, a whole number of turns in seaPeriod
float swellSpeed(int i) {
  const float k = 2.0*M_PI/swellLength[i];
  return round(sqrt(981.0*k)*seaPeriod/(2.0*M_PI)) * (2.0*M_PI/seaPeriod);
  }

// Swell of the open sea, runs to the land at the speed deep water gives each length (w*w = g*k)
void windSwell(inout SeaWave w, vec2 pos, float minLength, float strength) {
  const float time   = seaTime();
  const vec3  len    = swellLength;
  const vec3  height = swellHeight;
  // only the picture: the heights the swimmer and the mesh go by are asked for with a minLength of 0
  const float away   = smoothstep(10.0, 100.0, minLength);
  const vec2  bent   = waveBend(pos, 6000.0, away);
  strength *= wavePatch(pos, 9000.0, away);
  for(int i=0; i<3; ++i) {
    const float k     = 2.0*M_PI/len[i];
    const float fade  = 1.0 - smoothstep(0.6, 2.0, k*minLength);
    const vec2  dir   = swellDir(i);
    const float speed = swellSpeed(i);
    const float x     = dot(dir,bent)*k - time*speed;
    // Long crests that come and go
    const float a     = height[i]*strength*fade;
    w.height += a*cos(x);
    w.slope  -= dir*(a*k*sin(x));
    }
  }

// What a heavy sea has on top of the swells (seaStrength above 100 %): shorter waves in several directions that cross,
// each with the speed deep water gives its length. In cm, radians off the swell, and height over length
const int   windSeaCount    = 11;
const float windSeaLength[] = float[](1400.0, 1070.0, 830.0, 640.0, 500.0, 390.0, 300.0, 235.0, 185.0, 147.0, 118.0);
const float windSeaTurn[]   = float[](   0.55, -0.70,  0.15, -1.05,  0.95, -0.35,  1.30,  -1.40,   0.35,  -0.90,   0.75);
const float windSeaSteep    = 0.014;

void windSea(inout SeaWave w, vec2 pos, float minLength, float strength) {
  const float time  = seaTime();
  const vec2  d     = seaSwellDir();
  // they come in groups, which travel
  const vec2  drift = pos - d*(time*250.0);
  const float g0    = 0.35 + 1.3*valueNoise(drift/2300.0 + vec2(3.0, 61.0));
  const float g1    = 0.35 + 1.3*valueNoise(vec2(drift.x*0.8+drift.y*0.6, drift.y*0.8-drift.x*0.6)/1500.0);
  // far off no stripes: bent as the swells are
  const vec2  bent  = waveBend(pos, 2500.0, smoothstep(5.0, 40.0, minLength));
  const float near  = max(length(pos - scene.camPos.xz) - 3000.0, 0.0)*0.01;
  for(int i=0; i<windSeaCount; ++i) {
    const float k     = 2.0*M_PI/windSeaLength[i];
    const float fade  = 1.0 - smoothstep(0.6, 2.0, k*minLength);
    // the mesh has fewer corners far off: there these waves only shade it
    const float lift  = 1.0 - smoothstep(0.6, 2.0, k*near);
    if(fade<=0.0 && lift<=0.0)
      continue;
    const float s     = sin(windSeaTurn[i]), c = cos(windSeaTurn[i]);
    const vec2  dir   = vec2(d.x*c - d.y*s, d.x*s + d.y*c);
    const float speed = round(sqrt(981.0*k)*seaPeriod/(2.0*M_PI)) * (2.0*M_PI/seaPeriod);
    const float x     = dot(dir,bent)*k - time*speed + float(i)*2.4;
    const float a     = windSeaSteep*windSeaLength[i]*strength*((i&1)==0 ? g0 : g1);
    w.height += a*lift*cos(x);
    w.slope  -= dir*(a*fade*k*sin(x));
    }
  }

// How much of a crest has turned to white water: it starts to spill a little before the wave is as high as the
// water lets it be, so the surf is a zone and not a line
float breaking(float height, float limit) {
  return smoothstep(0.6, 1.0, height/max(limit,1.0));
  }

// How steep a wave that runs up a sloping bottom breaks: the surf similarity number slope/sqrt(H/L0) of Battjes,
// "Surf Similarity", Proc. 14th Int. Conf. Coastal Engineering (1974), 466-480, doi:10.9753/icce.v14.26. Below 0.5 the
// crest spills, up to 3.3 it plunges, above that it surges up the shore without overturning. The slope is that of an
// even beach on which a wave at sqrt(g*h) takes travelTime to the shore. 0 for spilling to 1 for plunging
float plunging(float depth, float travelTime, float height) {
  const float slope = 2.0*sqrt(depth/981.0)/max(travelTime, 0.3);
  const float deep  = 4441.0; // deep water length of the period, g*T*T/(2 pi), cm
  const float xi    = slope/sqrt(max(height, 1.0)/deep);
  return smoothstep(0.5, 1.2, xi)*(1.0 - smoothstep(3.3, 5.0, xi));
  }

// Waves in shallow water: they slow down to sqrt(g*h), grow by Green's law (height ~ h^-1/4), get sharp crests and
// break when they are about 0.78 as high as the water is deep: McCowan, "On the highest wave of permanent type",
// Phil. Mag. 38 (1894), 351-358, doi:10.1080/14786449408620643. Green, "On the Motion of Waves in a variable canal of
// small depth and width" (1838), reprinted in doi:10.1017/CBO9781107325074.007
void coastWaves(inout SeaWave w, Coast c, vec2 pos, float minLength, float strength) {
  const float depth  = max(c.depth, 0.0);
  // Neighboring parts of a crest do not arrive at the same moment
  const float bend   = 0.45*valueNoise(pos*0.00025) + 0.12*valueNoise(pos*0.0009 + vec2(17.0));
  const float period = seaPeriod/float(coastWaveCount);
  const float x      = (seaTime() - c.arrival)/period + bend;
  // 0 on the crest, up to 1 on the way out to the next one
  const float phase  = fract(x);
  const int   id     = int(floor(x + 0.5));
  const int   wrapId = ((id % coastWaveCount) + coastWaveCount) % coastWaveCount;
  const int   nextId = ((int(floor(x)) % coastWaveCount) + coastWaveCount) % coastWaveCount;

  // No two crests are alike and none is equally high all along the shore
  const float set    = 0.45 + 0.55*valueNoise(pos*0.0007 + vec2(wrapId*7.31, wrapId*3.77));
  const float green  = 46.0*strength*pow(400.0/clamp(depth,40.0,400.0), 0.25);
  // what is left of a wave where the water ends, the height it runs up the beach with: no more in the heaviest sea
  // than a foot, or low shores and islets go under
  const float limit  = 0.78*depth*0.6 + 9.0*min(strength, 3.0);
  const float beach  = smoothstep(-90.0, -10.0, c.depth);
  const float height = min(green*set, limit)*beach;
  const float level  = 0.35*min(green*0.7, limit)*beach;

  const float speed  = sqrt(981.0*clamp(c.depth, 20.0, 500.0));
  const float k      = 2.0*M_PI/(period*speed);
  const float fade   = 1.0 - smoothstep(0.6, 2.0, k*minLength);

  // How far this crest is on its way to breaking here. Not every crest goes over in the same way: along stretches of
  // some ten meters it does with more force, next to them it only spills
  const float ratio  = green*set/max(limit,1.0);
  const float gate   = smoothstep(0.35, 0.65, valueNoise(pos*0.0009 + vec2(wrapId*5.17, wrapId*9.31)));
  const float plunge = plunging(depth, c.travelTime, height)*gate*beach;
  const float lean   = smoothstep(0.35, 0.9, ratio)*(0.45 + 0.55*gate)*smoothstep(0.0, 60.0, c.depth);
  const float broke  = smoothstep(0.85, 1.2, ratio);

  // Crests get narrow where the water gets shallow; zero in the trough, where one wave hands over to the next
  const float sharp  = mix(4.5, 1.0, smoothstep(40.0, 400.0, depth));
  const float a      = 2.0*M_PI*phase;
  const float low    = exp(-2.0*sharp);
  // The crest leans forward: its front, ahead in time, gets steep and its back long. The angle is warped in two steps
  // that keep crest and trough where they are
  const float s1     = 0.8*lean, s2 = 0.75*plunge*lean;
  const float a1     = a  - s1*sin(a )*sin(a );
  const float a2     = a1 - s2*sin(a1)*sin(a1);
  float       crest  = (exp(sharp*(cos(a2)-1.0)) - low)/(1.0 - low);
  float       dcrest = -sharp*sin(a2)*exp(sharp*(cos(a2)-1.0))/(1.0 - low)*(1.0 - s1*sin(2.0*a))*(1.0 - s2*sin(2.0*a1));
  // On the last meter the water runs up fast and drains slowly
  const float swashW = 1.0 - smoothstep(20.0, 90.0, c.depth);
  if(swashW>0.0) {
    const float back  = exp(-3.0*phase), end = smoothstep(0.35, 0.5, phase);
    const float run   = back*(1.0 - end);
    const float t     = clamp((phase-0.82)/0.18, 0.0, 1.0);
    const float rise  = t*t*(3.0-2.0*t);
    float       drun  = -3.0*run;
    if(phase>0.35 && phase<0.5) {
      const float u = (phase-0.35)/0.15;
      drun -= back*6.0*u*(1.0-u)/0.15;
      }
    const float swash  = max(run, rise);
    const float dswash = (run>rise ? drun : 6.0*t*(1.0-t)/0.18)/(2.0*M_PI);
    crest  = mix(crest,  swash,  swashW);
    dcrest = mix(dcrest, dswash, swashW);
    }

  // A plunging crest loses much of its height as it falls
  const float standing = height*(1.0 - 0.3*broke*plunge);
  w.height += (standing*crest - level)*fade;
  // The phase falls along dir, the way the waves run
  w.slope  -= normalize(c.dir + vec2(1e-5))*(standing*fade*dcrest*k);

  // White water starts on the front of the breaking crest and stays behind it as a carpet that tears.
  // The front of the white water is no straight line: it runs ahead in tongues
  const float xf      = x + 0.08*(valueNoise(pos*0.004) - 0.5) + 0.035*(valueNoise(pos*0.013 + vec2(5.0)) - 0.5);
  const float phaseF  = fract(xf);
  const int   foamId  = ((int(floor(xf)) % coastWaveCount) + coastWaveCount) % coastWaveCount;
  // ragged: a threshold on the coarse noise alone draws the sides of its lattice
  const float carpet  = 0.45 + 0.55*valueNoise(pos*0.0007 + vec2(foamId*7.31, foamId*3.77)) + 0.2*rimNoise(pos + vec2(19.0), minLength);
  const float wet     = smoothstep(-60.0, 0.0, c.depth);
  w.foam  = (smoothstep(0.90, 0.975, phaseF)*breaking(green*set, limit)*(0.6 + 0.4*set) +
             (1.0-smoothstep(0.0, 0.07, phaseF))*step(phaseF,0.5)*breaking(green*carpet, limit)*(0.6 + 0.4*carpet)) * wet;
  // Where a crest plunges it turns white at its lip first, then the water it throws ahead of itself covers the
  // whole front down into the trough
  const float lip    = gate*plunge*smoothstep(0.65, 0.85, ratio)*max(smoothstep(0.93, 0.98, phaseF), 1.0 - smoothstep(0.02, 0.07, phaseF));
  // Torn: it falls in heaps and tongues, not as one slab along the shore
  const float fall   = phaseF + 0.14*(valueNoise(pos*0.0028 + vec2(foamId*3.1, 0.0)) - 0.5);
  const float impact = broke*plunge*max(smoothstep(0.84, 0.93, fall)*step(0.5, phaseF), 1.0 - smoothstep(0.0, 0.1, phaseF))*
                       (0.35 + 0.55*valueNoise(pos*0.006 + vec2(seaTime()*1.7, 0.0)));
  w.foam  = max(w.foam, min(max(lip, impact), 1.0)*wet);
  w.trail = exp(-2.6*phaseF)*breaking(green*carpet, limit)*(0.6 + 0.4*carpet)*wet;
  // Against a shore the wave slaps and leaves white water at its foot until the next one comes: at rocks and quays,
  // where the water is deep to the last step and nothing breaks before
  w.slap  = (1.0 - smoothstep(0.25, 1.3, c.travelTime))*exp(-2.2*phaseF)*(0.5 + 0.5*carpet)*min(strength*0.5, 1.0)*wet;
  // Whether it broke or not, a wave that runs out on a beach leaves a seam of foam that thins as the water runs back
  w.wash  = exp(-1.6*phaseF)*(0.5 + 0.5*carpet)*min(strength, 1.0);
  }

SeaWave seaWave(Coast c, vec2 pos, float minLength) {
  SeaWave w = SeaWave(0.0, vec2(0), 0.0, 0.0, 0.0, 0.0, 0.0);
  if(c.sea<=0.0)
    return w;
  w.shore = coastWeight(c);
  const float strength = c.sea*c.open*scene.seaState;
  if(w.shore<1.0)
    windSwell(w, pos, minLength, strength*(1.0-w.shore)*smoothstep(0.0, 300.0, c.depth));
  if(w.shore>0.0) {
    SeaWave s = SeaWave(0.0, vec2(0), 0.0, 0.0, 0.0, 0.0, 0.0);
    coastWaves(s, c, pos, minLength, max(strength, 0.15*c.sea*scene.seaState));
    w.height += s.height*w.shore;
    w.slope  += s.slope *w.shore;
    w.foam    = max(w.foam,  s.foam *w.shore);
    w.trail   = max(w.trail, s.trail*w.shore);
    w.wash    = s.wash*w.shore;
    w.slap    = s.slap*w.shore;
    }
  if(scene.seaRich>0.0)
    windSea(w, pos, minLength, scene.seaRich*c.sea*c.open*smoothstep(50.0, 300.0, c.depth)*(1.0-0.5*w.shore));
  // next to the hull of a ship
  w.height *= c.calm;
  w.slope  *= c.calm;
  w.foam   *= c.calm;
  w.trail  *= c.calm;
  return w;
  }

// Wind over the sea in m/s, as far as the weather and the state of the sea tell it: too little for whitecaps on a
// calm day, 20 in a gale
float seaWindSpeed() {
  return 2.0 + 8.5*max(scene.seaState - 1.0, 0.0) + 10.0*clamp(scene.windStorm, 0.0, 1.0);
  }

// Share of the sea that whitecaps cover at a wind speed (m/s, 10 m above the water): Monahan & O'Muircheartaigh,
// "Optimal Power-Law Description of Oceanic Whitecap Coverage Dependence on Wind Speed", J. Phys. Oceanogr. 10
// (1980), 2094-2099, doi:10.1175/1520-0485(1980)010<2094:OPLDOO>2.0.CO;2
float whitecapShare(float wind) {
  return 3.84e-6*pow(wind, 3.41);
  }

// Where one crest breaks on its way over the open sea: over a stretch of the crest some ten or twenty meters wide,
// for a second or two. What it leaves is a band of foam along the crest, wider than deep.
// at: the place in cells of 40 m along the crest (x) and 20 m the way it runs (y), each with
// one such stretch at most; chance: that a cell has one; ragged: noise for the rim.
// 1 in the middle of the stretch, falling to 0 at its sides
float breakingSpot(vec2 at, int crest, float chance, float ragged) {
  const ivec2 cell = ivec2(floor(at));
  const vec2  f    = at-vec2(cell);
  uint        seed = uint(cell.x)*73856093u ^ uint(cell.y)*19349663u ^ uint(crest)*83492791u;
  const uint  h    = wangHash(seed);
  const vec4  r    = vec4(h & 0xFFu, (h>>8) & 0xFFu, (h>>16) & 0xFFu, h>>24)/255.0;
  if(r.x>=chance)
    return 0.0;
  const float len   = mix(0.35, 0.85, r.y);
  const float width = mix(0.30, 0.80, r.z);
  const float t     = (f.y - (1.0-len)*r.w)/len;
  if(t<=0.0 || t>=1.0)
    return 0.0;
  const float mid   = 0.5 + (1.0-width)*(fract(r.w*7.0 + r.y*3.0) - 0.5);
  const float reach = 0.5*width*pow(sin(M_PI*t), 0.5);
  const float d     = abs(f.x-mid)/max(reach, 1e-3) + ragged;
  // It ends before its cell does, on a ragged line: cut off at the side of the cell it would be a rectangle
  const float side = min(min(f.x, 1.0-f.x), min(f.y, 1.0-f.y)) - 0.12*ragged;
  return (1.0 - smoothstep(0.35, 1.0, d))*smoothstep(0.0, 0.16, side);
  }


// Whitecaps: in wind the crests of the open sea break here and there. A crest that passes through a patch of the
// water breaks for as long as it is in it and leaves the foam behind, which stays where it is and thins out within
// seconds. Which patches, differs from crest to crest. In a gale the wind draws the foam out into long streaks.
// minLength: the longer side of a pixel on the water, foamLength: see foamLength()
// Of the far whitecaps: white dashes along the crests, at places of their own (noise, no lattice). w: along the wind's
// grid of the sea, moving with it
float capDash(vec2 w, vec2 wdir, float thr, float rough) {
  const vec2  q = vec2(dot(w,vec2(-wdir.y,wdir.x))/1500.0, dot(w,wdir)/550.0);
  const float n = 0.6*valueNoise(q) + 0.4*valueNoise(vec2(q.x*0.8+q.y*0.6, q.y*0.8-q.x*0.6)*2.3 + vec2(19.0)) + rough;
  return smoothstep(thr, thr+0.12, n);
  }

Whitecap whitecaps(Coast c, vec2 pos, float minLength, float foamLength, float shore) {
  Whitecap ret = Whitecap(0.0, 0.0, 0.0, 1.0);
  const float wind  = seaWindSpeed();
  // None in sheltered water: in a bay, and in the lee of land, where the map leaves a third of the sea (CoastMap::pack).
  // In the shallows the surf does the breaking
  // In a gale the wind tears the crests over deep water near a shore as well, not the surf alone
  const float gale  = smoothstep(12.0, 25.0, wind);
  const float where = c.sea*smoothstep(0.45, 0.8, c.open)*(1.0-shore*(1.0-0.6*gale))*smoothstep(100.0, 350.0, c.depth);
  // The paper counts what is white at a glance; the patches here also hold foam that has thinned to a net
  const float share = min(4.0*whitecapShare(wind), 0.6)*where;
  if(share<0.0005)
    return ret;
  const vec2  wdir  = seaSwellDir();
  // From far off and from high up single caps are not to be told apart: they go over into an even tint of the water
  const float away  = length(vec3(pos.x, scene.coastLevel, pos.y) - scene.camPos);
  const float afar  = smoothstep(10000.0, 40000.0, away);
  // wind comes in gusts, hundreds of meters wide, that travel: more caps in them than between
  const vec2  blown = pos - wdir*(seaTime()*900.0);
  const float gust  = 0.25 + 1.5*smoothstep(0.25, 0.75, 0.65*valueNoise(blown/23000.0) + 0.35*valueNoise(blown/7100.0 + vec2(13.0)));
  // the cells of the caps are a lattice: pushed about by noise, or seen from above it stands as a grid
  const vec2  shift = vec2(valueNoise(pos/8300.0 + vec2(71.0)), valueNoise(pos/8300.0 + vec2(17.0))) - 0.5;
  const vec2  stray = vec2(valueNoise(pos/2900.0 + vec2(43.0)), valueNoise(pos/2900.0 + vec2(97.0))) - 0.5;
  const vec2  moved = pos + shift*9000.0 + stray*2600.0;
  // the foam a crest leaves lies along it
  ret.lay = dot(pos, wdir)/250.0;

  const float time = seaTime();
  // Caps smaller than a pixel: what is left is how white the sea is on average
  const float seen = 1.0 - smoothstep(250.0, 800.0, foamLength);
  // Farther off the caps still stand out as white dashes along the crests, thicker in a gust, at places of their own
  // (noise, no lattice); where a pixel can't hold a dash either, only their mean is left
  float far = 0.0;
  if(afar>0.0) {
    const vec2  w    = pos - wdir*(seaTime()*500.0) + stray*1800.0;
    // Seen from low down the crests stand before the troughs behind them: what is white on them covers the water as
    // high as a crest is, up to where the ray clears it, and more of what is seen is white
    const float high = max(scene.camPos.y - scene.coastLevel, 100.0);
    const float flat_ = 1.0 - smoothstep(0.02, 0.15, high/away);
    const vec2  back = normalize(scene.camPos.xz - pos + vec2(1e-3))*min(80.0*away/high, 2500.0);
    const float thr  = 0.80 - 0.22*min(share*gust, 0.6) - 0.05*flat_;
    // torn rims and an uneven middle, as far as a pixel can show it
    const float rough = 0.3*rimNoise(w, foamLength);
    const float dash = max(capDash(w,wdir,thr,rough), max(0.8*capDash(w+back*0.5,wdir,thr,rough), 0.6*capDash(w+back,wdir,thr,rough)))*
                       clamp(0.8 + 1.4*rimNoise(w*2.7 + vec2(911.0), foamLength*2.7), 0.0, 1.0);
    const float held = 1.0 - smoothstep(800.0, 5000.0, foamLength);
    far = mix(0.25*min(share*gust, 0.6), 0.9*dash, held);
    }
  ret.veil = mix(0.4*share*(1.0-seen), far, afar);
  // Seen flat across the water a pixel is far longer than a cap: it shows as a dash
  ret.thin = clamp(1500.0/max(minLength, 1.0), 0.45, 1.0);
  if(seen>0.0) {
    // The rim of the foam is no straight line, neither along the crest nor at its sides
    const float jag   = 0.07*(valueNoise(pos*0.004) - 0.5) + 0.03*(valueNoise(pos*0.013 + vec2(5.0)) - 0.5);
    const float ragged = 0.5*(valueNoise(pos*0.0045 + vec2(31.0)) - 0.5) + 0.25*(valueNoise(pos*0.012 + vec2(57.0)) - 0.5) +
                         0.6*rimNoise(pos, minLength);
    // neither the sides of the cells nor the crest where the foam starts are ruled lines
    const float front  = rimNoise(pos*1.6 + vec2(53.0), minLength*1.6);
    const vec2  torn   = vec2(rimNoise(pos + vec2(131.0), minLength), front);
    float cover = 0.0;
    // on the longest swell and on the shortest
    for(int i=0; i<3; i+=2) {
      const vec2  dir    = swellDir(i);
      const float speed  = swellSpeed(i);
      const float period = 2.0*M_PI/speed;
      const float count  = round(seaPeriod/period);
      // Whole numbers when a crest passes. These are the crests of windSwell, but straight: it bends them by how
      // far away they are seen, and foam that moved with every step of the camera would be worse than foam that
      // lies a little off its crest in the distance
      const float x      = (time*speed - dot(dir,pos)*(2.0*M_PI/swellLength[i]))/(2.0*M_PI) + jag;
      const float id     = floor(x);
      const float phase  = x-id;
      const vec2  cell   = vec2(dot(moved, vec2(-dir.y,dir.x))/4000.0, dot(moved,dir)/2000.0) + vec2(float(i)*31.7);
      for(int n=0; n<3; ++n) {
        const float crest = mod(id-float(n), count);
        const float age   = (phase+float(n))*period + 0.9*front;
        // closed white where the crest has just broken; behind it the foam opens into a net within seconds,
        // tears into shreds and is gone after ten
        const float life  = smoothstep(0.0, 0.45, age)*mix(0.62, 1.0, exp(-max(age-0.6, 0.0)/2.5))*(1.0 - 0.45*smoothstep(3.0, 10.0, age))*(1.0 - smoothstep(8.5, 10.0, age));
        cover = max(cover, life*breakingSpot(cell + torn*0.3, int(crest) + i*977, min(share*gust, 0.75), ragged));
        }
      }
    ret.cover = cover*seen*(1.0-afar);
    }

  // Streaks along the wind from a strong breeze on
  const float streak = clamp((wind-12.0)/8.0, 0.0, 1.0)*where;
  if(streak>0.0) {
    const float lod = 1.0 - smoothstep(120.0, 400.0, foamLength);
    if(lod>0.0) {
      // not ruled with a ruler: they wander sideways and break off
      const vec2  w = pos + vec2(-wdir.y,wdir.x)*(700.0*(valueNoise(pos*0.0011 + vec2(3.0)) - 0.5));
      const vec2  q = vec2(dot(w, vec2(-wdir.y,wdir.x))/230.0, dot(w,wdir)/1900.0);
      const float n = 0.6*valueNoise(q) + 0.4*valueNoise(q*vec2(2.3,2.9) + vec2(19.0)) + 0.3*rimNoise(w, foamLength);
      ret.cover = max(ret.cover, 0.6*streak*lod*(1.0-afar)*smoothstep(0.64 - 0.10*streak, 0.80, n));
      }
    ret.veil += 0.06*streak*(1.0-lod);
    }
  return ret;
  }

// The size of a pixel on the water that the foam goes by, from its two sides (cm). Seen flat across the water a
// pixel is many times longer than wide. By the long side alone all foam would be an even veil from a few steps away,
// by the short one it would flicker
float foamLength(vec3 dx, vec3 dy) {
  const float a = length(dx), b = length(dy);
  return max(sqrt(a*b), max(a,b)/6.0);
  }

// How much foam the breaking waves make, 0 to 1: most on the crest, less in what it leaves behind.
// What that foam looks like is the business of the water shader (foamThickness in materials/main.frag)
float breakerFoam(SeaWave w) {
  return clamp(max(max(w.foam*1.3, w.slap), min(pow(w.trail, 0.6)*0.9, 0.8))*scene.waterFoam, 0.0, 1.0);
  }

// Share of the aimless chop that is left between waves with a direction
// Lakes and ponds follow the wind of the weather: half as high as the level sets them on a calm day, twice in a gale.
// The sea has its own state (seaState)
float windOnPonds(Coast c) {
  return mix(0.5 + 1.5*clamp(scene.windStorm, 0.0, 1.0), 1.0, c.sea);
  }

float seaChop(Coast c) {
  return (1.0 - 0.6*c.sea*c.open)*windOnPonds(c)*c.calm;
  }

#endif
