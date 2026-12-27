#ifndef GERSTNER_WAVE_GLSL
#define GERSTNER_WAVE_GLSL

#include "common.glsl"
#include "water/coast.glsl"

const int waveIterationsHigh = 32;//43;
const int waveIterationsMid  = 16;
const int waveIterationsLow  = 10;

struct Wave {
  vec3 offset;
  vec3 normal;
  vec3 binormal;
  vec3 tangent;
  };

float waveAmplitude(float bucketWaveMaxAmplitude) {
  const float amplitudeMin = 10;
  const float amplitude    = max(amplitudeMin, bucketWaveMaxAmplitude*0.5);
  return amplitude;
  }

float waveAmplitude() {
#if defined(WATER) && !defined(BINDLESS)
  return waveAmplitude(bucket[0].waveMaxAmplitude);
#else
  return waveAmplitude(0);
#endif
  }

float gerWave(inout Wave w, vec2 d, float amplitude, vec2 pos, float speed, float frequency) {
  float x = dot(d, pos) * frequency + scene.tickCount32*0.001*speed;
  float a = amplitude;

  w.binormal += vec3(
        -d.x * d.y * (a * sin(x)),
               d.y * (a * cos(x)),
        -d.y * d.y * (a * sin(x))
        ) * frequency;
  w.tangent += vec3(
        -d.x * d.x * (a * sin(x)),
        +d.x *       (a * cos(x)),
        -d.x * d.y * (a * sin(x))
        ) * frequency;
  w.offset += vec3(d.x * (a * cos(x)),
                         (a * sin(x)),
                   d.y * (a * cos(x)));

  return a * cos(x);
  }

float expWave(inout Wave w, vec2 dir, float amplitude, vec2 pos, float speed, float frequency) {
  // Based on: https://www.shadertoy.com/view/MdXyzX
  float x    = dot(dir, pos) * frequency + scene.tickCount32*0.001*speed;

  float wave = 2.0 * (exp(sin(x) - 1.0)) * amplitude;
  float dx   = wave * cos(x);

  w.offset.y += wave;
  w.tangent  += vec3(-dir.y, dir.x,      0) * dx * frequency;
  w.binormal += vec3(     0, dir.y, -dir.x) * dx * frequency;

  return -dx;
  }

float wave(inout Wave w, vec2 dir, float amplitude, vec2 pos, float speed, float frequency) {
#if 1
  return gerWave(w,dir,amplitude,pos,speed,frequency);
#else
  return expWave(w,dir,amplitude,pos,speed,frequency);
#endif
  }

// turn: of all directions, see seaChopTurn
Wave wave(vec3 pos, float minLength, const int iterations, const float amplitude, const float turn) {
  const float dragMult = 0.48;

  float wx   = 1.0;
  float wsum = 0.0;
  for(int i=0; i<iterations; i++) {
    wsum += wx;
    wx   *= 0.8;
    }

  Wave  w;
  w.offset   = vec3(0);
  w.normal   = vec3(0,1,0);
  w.tangent  = vec3(1,0,0);
  w.binormal = vec3(0,0,1);

  float freq   = 0.6 * 0.005;
  float speed  = 2.0;
  float iter   = turn;
  float weight = 1.0;

  for(int i=0; i<iterations; i++) {
    // Waves a few pixels long fade out: cut off at full height they beat against the pixels in far stripes (moire)
    const float fade = 1.0 - smoothstep(0.5, 1.6, freq*minLength);
    if(fade<=0.0)
      break;

    vec2  dir = vec2(cos(iter), sin(iter));
    float res = wave(w, dir, fade*weight*amplitude/wsum, pos.xz, speed, freq);

    pos.xz += res * weight * dir * dragMult;

    iter   += 12.0;
    weight *= 0.8;
    freq   *= 1.18;
    speed  *= 1.07;
    }

  w.normal = normalize(cross(w.binormal,w.tangent));
  return w;
  }

Wave wave(vec3 pos, float minLength, const int iterations, const float amplitude) {
  return wave(pos, minLength, iterations, amplitude, 0.0);
  }

// The short waves of the material have fixed directions in the world, the highest of them along -x. On the sea they
// are turned so that the three highest run with the swell, to both sides of it: otherwise the wave trains one sees
// can cross the swell and its foam at any angle
float seaChopTurn(Coast c) {
  return c.sea>0.0 ? atan(-scene.seaSwell.y, -scene.seaSwell.x) + 0.52 : 0.0;
  }

// Wind ripples for shading only, too short to move the mesh: without them the surface is a mirror, since the
// waves above slope by less than a degree. A sum of directional sines around one wind direction, each moving at
// the speed deep water gives its length (w*w = g*k): Finch, "Effective Water Simulation from Physical Models",
// GPU Gems (2004), ch. 1.
const int   rippleCount = 14;
// Slope of each ripple at full strength; all together a root mean square slope of 0.1, a light breeze
// (Cox & Munk 1954, doi:10.1364/JOSA.44.000838: the mean square slope grows with the wind)
const float rippleSlope = 0.038;

// Ripples shorter than a pixel can not be drawn: they fade out and turn into roughness of the highlight instead
float rippleFade(float k, float minLength) {
  return 1.0 - smoothstep(0.6, 2.0, k*minLength);
  }

float rippleWaveNumber(int i) {
  // 3 m down to 10 cm
  return (2.0*M_PI/300.0) * pow(1.3, float(i));
  }

// Mean square slope of the ripples that minLength hides
float rippleRoughness(float minLength, float strength) {
  float lost = 0.0;
  for(int i=0; i<rippleCount; i++) {
    const float f = rippleFade(rippleWaveNumber(i), minLength);
    lost += 1.0 - f*f;
    }
  const float s = rippleSlope*strength;
  return 0.5*s*s*lost;
  }

// Slope of the ripples along x and z, for the wind turned by an angle
vec2 rippleSlopes(vec2 pos, float minLength, float strength, float turn) {
  // Wraps without a jump: every angular speed below is a multiple of 2*pi/period
  const float period = 512.0;
  const float time   = float(scene.tickCount32 % 512000u)*0.001;

  const float away = smoothstep(3.0, 20.0, minLength);
  strength *= wavePatch(pos, 1100.0, away);
  pos       = waveBend(pos, 700.0, away);

  vec2 ret = vec2(0);
  for(int i=0; i<rippleCount; i++) {
    const float k    = rippleWaveNumber(i);
    const float fade = rippleFade(k, minLength);
    if(fade<=0.0)
      break;
    const float ang   = 0.6 + 1.2*sin(float(i)*2.3 + 0.7) + turn;
    const vec2  dir   = vec2(cos(ang), sin(ang));
    const float speed = round(sqrt(981.0*k)*period/(2.0*M_PI)) * (2.0*M_PI/period);
    const float x     = dot(dir, pos)*k + time*speed + float(i)*1.9;
    const float slope = rippleSlope*strength*fade;

    ret += dir*(slope*cos(x));
    // Crests sharper than troughs, the way the Gerstner sum drags its points
    pos -= dir*(0.5*slope/k)*cos(x);
    }
  return ret;
  }

// On the sea the ripples go with the swell, and on a coast they follow the waves to the shore. Turning them point
// by point would tear them, so this blends between eight fixed directions
vec2 seaRipples(Coast c, vec2 pos, float minLength, float strength) {
  const float shore = coastWeight(c);
  if(c.sea<=0.0)
    return rippleSlopes(pos, minLength, strength, 0.0);
  if(shore<=0.0)
    return rippleSlopes(pos, minLength, strength, scene.seaSwell.w);
  const float cs   = cos(scene.seaSwell.w), sn = sin(scene.seaSwell.w);
  const vec2  wind = vec2(seaWind.x*cs - seaWind.y*sn, seaWind.x*sn + seaWind.y*cs);
  const vec2  d    = mix(wind, normalize(c.dir + vec2(1e-5)), shore) + vec2(1e-4,0);
  const float turn = atan(seaWind.x*d.y - seaWind.y*d.x, dot(seaWind,d))/(0.25*M_PI);
  const float k    = smoothstep(0.2, 0.8, fract(turn))*0.5*M_PI;
  // Waves of different directions add up like noise: the squares of the shares make one
  vec2 ret = vec2(0);
  if(cos(k)>0.01)
    ret += rippleSlopes(pos, minLength, strength*cos(k), floor(turn)*0.25*M_PI);
  if(sin(k)>0.01)
    ret += rippleSlopes(pos, minLength, strength*sin(k), (floor(turn)+1.0)*0.25*M_PI);
  return ret;
  }

void addSeaWave(inout Wave w, SeaWave sea) {
  w.offset.y += sea.height;
  const vec3 n = w.normal/max(w.normal.y,0.001) - vec3(sea.slope.x, 0, sea.slope.y);
  w.normal     = normalize(n);
  }

// The water mesh at xz: materials with waves move it the way main.tese does, still water stays at its level.
// The waves also shift the surface sideways, so find the point that lands on xz.
float waterSurfaceHeight(vec2 xz, float level, float materialAmplitude) {
  if(materialAmplitude<=0.0)
    return level;
  const Coast coast     = coastAtCamera();
  const float amplitude = waveAmplitude(materialAmplitude)*seaChop(coast);
  vec2 src = xz;
  Wave w;
  for(int i=0; i<3; ++i) {
    w   = wave(vec3(src.x, 0, src.y), 0.0, waveIterationsLow, amplitude, seaChopTurn(coast));
    src = xz - w.offset.xz;
    }
  return level + w.offset.y + seaWave(coast, src, 0.0).height;
  }

// Height of the pixel's point on the near plane above the water: the surface cuts the screen when the camera sits in it
float nearPlaneAboveWater(vec2 fragCoord, float level) {
  const vec4  pos4  = scene.viewProjectInv*vec4((fragCoord*scene.screenResInv)*2.0-vec2(1.0), 0.0, 1.0);
  const vec3  pos   = pos4.xyz/pos4.w;
  const float still = pos.y - level;
  // Waves never reach farther than their amplitude, so only a camera in the surface needs them
  if(scene.waterWaves<=0.0 || abs(still)>2.0*waveAmplitude(scene.waterWaves) + 70.0*scene.coastCameraSea*scene.seaState)
    return still;
  return pos.y - waterSurfaceHeight(pos.xz, level, scene.waterWaves);
  }

Wave wave(vec3 pos, float minLength) {
#if defined(GL_FRAGMENT_SHADER)
  const int iterations = waveIterationsHigh;
#else
  const int iterations = waveIterationsLow;
#endif

  return wave(pos,minLength,iterations,waveAmplitude());
  }

// The normals of waves a pixel only sums up can point away from the eye, as no surface that is seen does: no glitter
// there and nothing mirrored, in hard edged black patches. Turned until just seen. view: from the eye to the water
vec3 seenNormal(vec3 n, vec3 view) {
  const float least = 0.06;
  const float c     = dot(n, -view);
  return c<least ? normalize(n - view*(least-c)) : n;
  }

#endif
