#ifndef FLOW_GLSL
#define FLOW_GLSL

#include "water/gerstner_wave.glsl"

// Water that shows where it goes: ripples that drift with a moving texture, and the inflow of waterfalls into still water

// Velocity of the texture over the surface, cm/s. From how position and texture coordinate change across the screen:
// pos = tangent*u + bitangent*v, and the animation moves the picture by -1/period per millisecond
vec3 textureFlow(vec3 pos, vec2 uv, ivec2 period) {
  const vec3  px = dFdx(pos), py = dFdy(pos);
  const vec2  ux = dFdx(uv),  uy = dFdy(uv);
  const float det = ux.x*uy.y - ux.y*uy.x;
  if(period==ivec2(0) || abs(det)<1e-14)
    return vec3(0);
  const vec3 t = (px*uy.y - py*ux.y)/det;
  const vec3 b = (py*ux.x - px*uy.x)/det;
  vec2 v = vec2(0);
  if(period.x!=0)
    v.x = -1000.0/float(period.x);
  if(period.y!=0)
    v.y = -1000.0/float(period.y);
  return t*v.x + b*v.y;
  }

// The ripples of rippleSlopes, gathered around one direction and carried along it
vec2 driftRipples(vec2 pos, float minLength, float strength, float turn) {
  const float period = 512.0;
  const float time   = float(scene.tickCount32 % 512000u)*0.001;
  const float drift  = 90.0; // cm/s, the same everywhere: a speed that varies would tear the pattern apart
  const vec2  flow   = vec2(seaWind.x*cos(turn) - seaWind.y*sin(turn), seaWind.x*sin(turn) + seaWind.y*cos(turn));

  vec2 ret = vec2(0);
  for(int i=0; i<rippleCount; i++) {
    const float k    = rippleWaveNumber(i);
    const float fade = rippleFade(k, minLength);
    if(fade<=0.0)
      break;
    const float ang   = 0.6 + 1.2*sin(float(i)*2.3 + 0.7) + turn;
    const vec2  dir   = vec2(cos(ang), sin(ang));
    const float own   = 0.35*sqrt(981.0*k) + k*drift*max(dot(-dir, flow), 0.0);
    const float speed = round(own*period/(2.0*M_PI)) * (2.0*M_PI/period);
    const float x     = dot(dir, pos)*k + time*speed + float(i)*1.9;
    const float slope = rippleSlope*strength*fade;

    ret += dir*(slope*cos(x));
    pos -= dir*(0.5*slope/k)*cos(x);
    }
  return ret;
  }

// Turning the ripples point by point would tear them, so this blends between eight fixed directions, as seaRipples does
vec2 flowRipples(vec2 flow, vec2 pos, float minLength, float strength) {
  const vec2  d    = normalize(flow);
  const float turn = atan(seaWind.x*d.y - seaWind.y*d.x, dot(seaWind,d))/(0.25*M_PI);
  const float k    = smoothstep(0.2, 0.8, fract(turn))*0.5*M_PI;
  vec2 ret = vec2(0);
  if(cos(k)>0.01)
    ret += driftRipples(pos, minLength, strength*cos(k), floor(turn)*0.25*M_PI);
  if(sin(k)>0.01)
    ret += driftRipples(pos, minLength, strength*sin(k), (floor(turn)+1.0)*0.25*M_PI);
  return ret;
  }

struct Inflow {
  vec2  slope; // of the rings that spread from the foot of a fall
  float churn; // of the water right under it, 0..1
  float foam;  // 0..1
  float lay;   // distance from the foot, for the streaks of the foam
  };

Inflow waterInflow(vec3 pos, float minLength) {
  Inflow ret  = Inflow(vec2(0), 0.0, 0.0, 0.0);
  const float time = float(scene.tickCount32 % 512000u)*0.001;
  for(int i=0; i<6; ++i) {
    const vec4 f = scene.waterFalls[i];
    if(f.w<=0.0 || abs(pos.y-f.y)>40.0)
      continue;
    const vec2  d    = pos.xz - f.xz;
    const float dist = length(d);
    if(dist>=f.w)
      continue;
    const vec2  dir  = d/max(dist, 1.0);
    // Rings on moving water are no true circles
    const float r    = dist + 90.0*(valueNoise(pos.xz*0.008) - 0.5) + 35.0*(valueNoise(pos.xz*0.025) - 0.5);
    const float fade = (1.0 - dist/f.w)*(1.0 - dist/f.w);

    const vec3 len   = vec3(170.0, 97.0, 53.0);
    const vec3 slope = vec3(0.14, 0.11, 0.08);
    for(int j=0; j<3; ++j) {
      const float k     = 2.0*M_PI/len[j];
      const float speed = round(sqrt(981.0*k)*512.0/(2.0*M_PI)) * (2.0*M_PI/512.0);
      const float part  = 0.3 + 1.4*valueNoise(pos.xz*0.006 + vec2(j*17.0));
      ret.slope += dir*(slope[j]*part*fade*rippleFade(k, minLength)*cos(k*r - speed*time + float(j)*2.1));
      }

    const float churn = 1.0 - smoothstep(0.1*f.w, 0.45*f.w, r);
    const float foam  = 1.0 - smoothstep(0.05*f.w, 0.3*f.w, r);
    if(foam>=ret.foam)
      ret.lay = r*0.035 - time*0.6;
    ret.churn = max(ret.churn, churn);
    ret.foam  = max(ret.foam,  foam);
    }
  return ret;
  }

#endif
