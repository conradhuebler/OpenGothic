#version 450

#extension GL_GOOGLE_include_directive : enable

// Flames as volumes of hot gas: the ray of each pixel is walked through the box of a flame, and what glows on the way
// is added up, dimmed by the soot in front of it. The shape comes from noise that rises through a tongue of fire
// (level 1), or from the temperatures of fire_sim.comp (level 2). The picture of the noise is fire_noise.comp.

#include "scene.glsl"
#include "common.glsl"
#include "lighting/tonemapping.glsl"
#include "fire/fire.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1, std430) readonly buffer Flames {
  FireInstance flame[];
  };
layout(binding = 2) uniform sampler2D depth;
layout(binding = 3) uniform sampler3D noise;
layout(binding = 4) uniform sampler3D grid0;
layout(binding = 5) uniform sampler3D grid1;
layout(binding = 6) uniform sampler3D grid2;

layout(location = 0) in flat int fireId;
layout(location = 1) in vec3     toPoint;

layout(location = 0) out vec4 outColor;

// value noise 0..1, one value per unit
float vnoise(vec3 p) {
  const vec3 i = floor(p);
  vec3       f = fract(p);
  f = f*f*(3.0 - 2.0*f);
  return textureLod(noise, (i + f + 0.5)/64.0, 0.0).r;
  }

// colour of the glow by temperature 0..1, as seen on the screen: dull red, orange, yellow, pale
vec3 glow(float t) {
  vec3 c = mix(vec3(0.0),            vec3(0.55, 0.07, 0.01), smoothstep(0.04, 0.22, t));
  c      = mix(c,                    vec3(1.00, 0.33, 0.03), smoothstep(0.20, 0.45, t));
  c      = mix(c,                    vec3(1.00, 0.63, 0.12), smoothstep(0.45, 0.70, t));
  c      = mix(c,                    vec3(1.00, 0.90, 0.52), smoothstep(0.72, 1.00, t));
  return c;
  }

float gridTemperature(int id, vec3 uv) {
  if(any(lessThan(uv, vec3(0.0))) || any(greaterThan(uv, vec3(1.0))))
    return 0.0;
  if(id==0)
    return textureLod(grid0, uv, 0.0).r;
  if(id==1)
    return textureLod(grid1, uv, 0.0).r;
  return textureLod(grid2, uv, 0.0).r;
  }

// temperature of a flame shaped by noise, p from its foot
float proceduralTemperature(const FireInstance f, vec3 p, float time) {
  const float h = p.y/(f.height + f.lean.y);
  if(h<-0.12 || h>1.35)
    return 0.0;
  const float hc = max(h, 0.0);
  p.xz -= f.lean.xz*hc*sqrt(hc);
  // a flame that is bent over gets thicker across: else it were a thin streak
  const float bent  = min(length(f.lean.xz)/max(f.height, 1.0), 1.4);
  const float width = f.radius*sqrt(clamp(h + 0.12, 0.0, 0.32)/0.32)*(1.0 - 0.72*hc*hc)*(1.0 + 0.6*bent*min(3.0*hc, 1.0));
  // farther out than the tongues whip: nothing, and no noise to look up
  const float reach = max(width, 0.1) + 1.21*f.radius*hc;
  if(dot(p.xz, p.xz)>=reach*reach*1.7)
    return 0.0;

  const vec3  seed = vec3(f.seed*61.0, f.seed*17.0, f.seed*43.0);
  const float rise = 2.4*f.height; // cm per second
  const float cell = 0.48*f.radius;
  vec3        q    = (p - vec3(0.0, rise*time, 0.0))/vec3(cell, cell*1.7, cell) + seed;
  const float n1   = vnoise(q);
  const float n2   = vnoise(q*2.03 + vec3(11.3, -time*1.7, 4.1));
  const float n3   = vnoise(q*4.11 + vec3(2.9, -time*2.9, 17.7));
  // the sum of the octaves keeps close to the middle; spread out again
  const float n    = clamp((0.55*n1 + 0.30*n2 + 0.15*n3 - 0.5)*1.9 + 0.5, 0.0, 1.0);

  // the tongues whip from side to side, more the higher up
  const vec2  sway = vec2(vnoise(q*0.62 + vec3(31.7)), vnoise(q*0.62 + vec3(5.3, 47.9, 23.1))) - 0.5;
  p.xz += sway*f.radius*(1.7*hc*smoothstep(2.0, 9.0, f.radius) + 0.25*hc);

  // round at the foot, pointed at the top
  const float r     = length(p.xz)/max(width, 0.1);
  const float body  = 1.0 - r*r;
  // the higher up, the more the noise tears the flame apart
  // a wide fire burns denser than the thin flame of a torch
  const float wide = smoothstep(14.0, 30.0, f.radius);
  float t = body - (1.0 - n)*(1.25 - 0.25*wide + 1.5*hc) + 0.66 + 0.16*wide - 0.55*hc*hc;
  // the small flame of a candle burns calm
  const float calm = 1.0 - smoothstep(3.0, 8.0, f.radius);
  t = mix(t, 1.1*body - 0.25*(1.0 - n)*hc - 0.5*hc*hc, calm);
  t *= smoothstep(-0.12, 0.08, h)*(1.0 - smoothstep(0.85, 1.3, h));
  return clamp(t, 0.0, 1.0);
  }

void main() {
  const FireInstance f   = flame[fireId];
  const vec3         dir = normalize(toPoint);
  const vec3         cam = scene.camPos;

  vec3 lo, hi;
  fireBox(f, lo, hi);
  const vec3  inv = 1.0/dir;
  const vec3  a   = (lo - cam)*inv;
  const vec3  b   = (hi - cam)*inv;
  const vec3  mn  = min(a, b);
  const vec3  mx  = max(a, b);
  float       t0  = max(max(mn.x, mn.y), max(mn.z, 5.0));
  float       t1  = min(min(mx.x, mx.y), mx.z);
  if(t1<=t0)
    discard;

  // up to what stands in the way: the linear depth grows with the distance along the ray
  const float zs   = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  const vec4  ref  = scene.viewProject*vec4(cam + dir*1000.0, 1.0);
  const float zRef = linearDepth(ref.z/ref.w, scene.clipInfo);
  if(zs<1.0)
    t1 = min(t1, linearDepth(zs, scene.clipInfo)*1000.0/max(zRef, 1.0));
  if(t1<=t0)
    discard;

  // as many steps as the flame has pixels to show for
  const float pixels = abs(scene.project[1][1])*0.5*float(scene.screenRes.y)*f.height/max(t0, 50.0);
  const int   steps  = int(clamp(pixels*0.2, 18.0, f.sim>=0 ? 40.0 : 32.0));
  const float ds     = (t1 - t0)/float(steps);
  const float jitter = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  const float time   = float(scene.tickCount32 % 1048576u)*0.001;

  // In a strong wind and on the move the coarse grid thins a flame out: then the noise keeps it whole
  float noisy = 1.0;
  if(f.sim>=0)
    noisy = 1.0 - f.simMix*(1.0 - 0.9*smoothstep(0.3, 0.9, length(f.lean.xz)/max(f.height, 1.0)));

  // per cm of the way through the flame, so that a thick fire is not only brighter
  const float unit = 1.0/max(f.radius, 2.0);
  vec3  sum   = vec3(0.0);
  float light = 1.0; // that gets through
  for(int i=0; i<steps; ++i) {
    const vec3 at = cam + dir*(t0 + ds*(float(i) + jitter));
    const vec3 p  = at - f.pos;
    float temp = 0.0;
    if(noisy>0.0)
      temp = proceduralTemperature(f, p, time)*noisy;
    if(f.sim>=0 && f.simMix>0.0) {
      // the wide flame of a camp fire narrows to the top, which the coarse grid alone does not show
      const float hn  = clamp(p.y/f.height, 0.0, 1.0);
      float       env = 1.0;
      if(f.radius>20.0) {
        const float r = length(p.xz - f.lean.xz*hn)/(f.radius*max(1.25 - 0.8*p.y/f.height, 0.2));
        env = 1.0 - smoothstep(0.7, 1.25, r);
        }
      float g = 0.0;
      if(env>0.0) {
        // detail below the cells of the grid: looked up a little aside, and torn by finer noise
        const vec3 q    = (p - vec3(0.0, 1.8*f.height*time, 0.0))/(2.2*f.cell);
        const vec3 warp = vec3(vnoise(q + 7.1), vnoise(q*1.7 + 19.3), vnoise(q + 41.7)) - 0.5;
        g = gridTemperature(f.sim, (at + warp*(f.cell*(1.0 + 3.5*hn)) - f.boxMin)/(vec3(FireGrid)*f.cell));
        if(g>0.02)
          g = (g*(0.45 + 1.1*vnoise(q*2.3 + 3.3)) - 0.07)*env;
        }
      temp = max(temp, clamp(g*1.4, 0.0, 1.0)*f.simMix);
      }
    if(temp<=0.04)
      continue;
    const float d = smoothstep(0.04, 0.5, temp)*ds*unit;
    sum   += light*glow(temp)*d*1.15;
    light *= exp(-d*0.6);
    if(light<0.05)
      break;
    }

  if(light>0.999)
    discard;
  // full colour is reached softly, as the sum of many sprites does
  const vec3 seen = 1.0 - exp(-sum*1.05);
  outColor = vec4(textureEmmisive(min(seen, vec3(0.97)))*f.intensity, (1.0 - light)*0.6*f.intensity);
  }
