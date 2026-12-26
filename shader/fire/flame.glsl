#ifndef FLAME_GLSL
#define FLAME_GLSL

// The gas of one flame and how it glows. Shared by fire.frag and by the flames seen through windows.
// Before this file is included, `fireNoiseTex` names a sampler3D with the picture of fire_noise.comp, and
// `vec4 fireGridAt(int id, vec3 uvw)` gives what fire_sim.comp knows of the gas there (level 2).
//
// How a flame is put together (no physics is solved here, the shape is made to look like the pictures of flames):
//  * the hot gas is what lies below a field of heights over the fuel. The field has peaks that wander: the tongues.
//  * all of it is looked up through noise that rises, faster the higher up, and that pushes sideways more the higher
//    up. So wrinkles are born at the fuel, travel to the tips and tear them off as pockets that go out.
//  * the edge of the gas is sharp, as the thin sheet is in which a flame burns; inside it is even.
//  * the colour is that of glowing soot. Its hue follows Planck's law for the temperature of the gas, looked at in
//    three wavelengths; how bright is chosen by eye. The values are brighter than white where the flame is thick:
//    there the tone mapping of the game turns orange into yellow and white as a camera does, and the bloom gets its
//    light.

#include "fire/fire.glsl"

const float FlameCandle = 0.0;
const float FlameTorch  = 1.0;
const float FlameFire   = 2.0;
#ifndef FlameSmoke
#define FlameSmoke 0.22
#endif
#ifndef FlameSmokeDense
#define FlameSmokeDense 0.24
#endif
#ifndef FlameStir
#define FlameStir 0.45
#endif

vec4 flameNoise4(vec3 p) {
  const vec3 i = floor(p);
  vec3       f = fract(p);
  f = f*f*(3.0 - 2.0*f);
  return textureLod(fireNoiseTex, (i + f + 0.5)/64.0, 0.0);
  }

// Hue of a black body of temperature t (Kelvin), brightest channel 1: Planck's law at 610, 550 and 465 nm
vec3 flameHue(float t) {
  // h*c/(k*lambda) in Kelvin, and (610nm/lambda)^5
  const vec3 c2 = vec3(23587.0, 26160.0, 30942.0);
  const vec3 l5 = vec3(1.0, 1.678, 3.885);
  const vec3 e  = l5*exp((c2.r - c2)/t);
  return e;
  }

// x: how much gas, 0..1; y: how hot, 0..1; z: share of the blue light at the foot; w: smoke that no longer glows.
// p: cm from the foot of the flame. drift: how far the flow has carried the gas at p sideways since it left the fuel.
// soft: length of a step of the walk against the radius; the edge of the gas is no sharper than the steps can show
vec4 flameField(const FireInstance f, vec3 p, vec2 drift, float soft, float time) {
  const float H = f.height + f.lean.y;
  const float R = f.radius;
  const float h = p.y/H;
  if(h<-0.08 || h>(f.smoke>0.0 && f.kind>0.5 ? FireSmokeTop : 1.5))
    return vec4(0.0);
  const float hc = max(h, 0.0);
  p.xz -= drift;
  const float bent = min(length(f.lean.xz)/max(f.height, 1.0), 1.4);
  // nothing burns farther out than this, whatever the noise does
  const float reach = R*(2.3 + 1.3*hc)*(1.0 + 0.5*bent*min(3.0*hc, 1.0));
  if(dot(p.xz, p.xz)>reach*reach)
    return vec4(0.0);

  const vec3 seed = vec3(f.seed*61.0, f.seed*17.0, f.seed*43.0);

  if(f.kind<0.5) {
    // candle: a still drop, round below and drawn out above, that breathes and wavers a little
    const vec4  n    = flameNoise4(vec3(time*1.9, f.seed*37.0, time*0.23));
    const vec4  n2   = flameNoise4(vec3(time*7.0, f.seed*11.0, 3.7));
    const float tall = 1.0 + 0.16*(n.r - 0.5) + 0.08*(n2.r - 0.5) + (f.flicker - 1.0);
    const float y    = hc/tall;
    p.xz -= (vec2(n.g, n.b) - 0.5 + 0.35*(vec2(n2.g, n2.b) - 0.5))*R*1.6*y*y;
    // widest a quarter up
    const float up = clamp((y - 0.2)/0.8, 0.0, 1.0);
    const float w  = R*sqrt(clamp(y*5.0, 0.0, 1.0))*(1.0 - pow(up, 1.45)) + 0.02;
    const float r = length(p.xz)/w;
    const float s = (1.0 - r*r)*step(y, 1.0)*smoothstep(-0.06, 0.02, h);
    if(s<=0.0)
      return vec4(0.0);
    const float dens = smoothstep(0.0, 0.5, s);
    // dark around the wick, brightest in the upper half, blue at the foot
    const float dark = 1.0 - 0.85*(1.0 - smoothstep(0.0, 0.3, y))*smoothstep(0.75, 0.0, r);
    const float heat = clamp((0.55 + 0.45*smoothstep(0.05, 0.45, y))*dark*(1.0 - 0.35*smoothstep(0.6, 1.0, y)), 0.0, 1.0);
    const float blue = (1.0 - smoothstep(0.02, 0.22, y))*smoothstep(0.2, 0.9, r);
    return vec4(dens, heat*smoothstep(0.0, 0.14, y), blue, 0.0);
    }

  const bool  wide = f.kind>1.5;

  // the way up through the noise: stretched, and faster the higher (the gas speeds up as it rises)
  const float cell = wide ? 0.40*R : 0.46*R;
  const float rise = (wide ? 1.9 : 2.5)*f.height;        // cm per second
  const float yy   = H*pow(hc + 0.02, 0.8);
  vec3        q    = vec3(p.x, (yy - rise*time)*0.5, p.z)/cell + seed;

  // wrinkles that travel up and push sideways
  const vec4 w1 = flameNoise4(q*0.42 + vec3(0.0, 0.0, time*0.21));
  const vec4 w2 = flameNoise4(q*1.05 + vec3(17.0, time*0.4, 5.0));
  // (above the flame the smoke keeps the sway of the tips: wider, it would be a veil and no column)
  const float hs = min(hc, 1.15);
  p.xz += ((w1.xy - 0.5)*(0.25 + 1.55*hs) + (w2.xy - 0.5)*(0.10 + 0.50*hs))*R;

  // the flame breathes: rings of thick and thin run up
  const float puffHz = wide ? 2.6 : 4.3;
  const float puff   = 1.0 + (wide ? 0.10 : 0.13)*sin(6.2832*(puffHz*time - 1.15*hc + f.seed*5.0) + 2.0*w1.z);

  // wide at the fuel, drawn together above it by the air that the flame pulls in
  // the flame of a torch starts on its head, which is narrower than the flame
  const float neck = wide ? 1.0 + 0.45*exp(-hc*7.0) : mix(0.62, 1.0, smoothstep(0.0, 0.2, hc));
  const float r    = length(p.xz)/(R*puff*neck*(1.0 + 0.5*bent*min(3.0*hc, 1.0)));
  if(r>=1.25)
    return vec4(0.0);

  // heights of the tongues over the fuel; they follow the light that the flame throws
  const float flick = 1.0 + 1.6*(f.flicker - 1.0);
  float top;
  if(wide) {
    const vec4  t1 = flameNoise4(vec3(p.x/(0.62*R), time*0.55, p.z/(0.62*R)) + seed.zxy);
    const vec4  t2 = flameNoise4(vec3(p.x/(0.27*R), time*1.3,  p.z/(0.27*R)) + seed.yzx);
    const float tg = clamp(0.5 + 1.9*(t1.r - 0.5) + 0.6*(t2.r - 0.5), 0.0, 1.0);
    // a heap of logs burns lower at its rim
    top = pow(max(1.0 - r*r, 0.0), 0.9)*(0.22 + 1.05*tg*tg)*flick;
    } else {
    const vec4  t1 = flameNoise4(vec3(p.x/(0.8*R), time*1.6, p.z/(0.8*R)) + seed.zxy);
    const vec4  t2 = flameNoise4(vec3(p.x/(0.33*R), time*2.3, p.z/(0.33*R)) + seed.yzx);
    top = pow(max(1.0 - r*r, 0.0), 0.75)*(0.70 + 0.55*(t1.r - 0.5) + 0.5*(t2.r - 0.5))*(0.9 + 0.2*puff)*flick;
    }

  // a flame that the wind lays flat is not longer for it
  top /= 1.0 + 0.3*bent*bent;

  // what the wrinkles tear out and off
  const vec4  e1 = flameNoise4(q + vec3(3.1, 0.0, 7.7));
  const vec4  e2 = flameNoise4(q*2.3 + vec3(0.0, -time*1.1, 0.0));
  const vec4  e3 = flameNoise4(q*5.1 + vec3(9.0, -time*2.3, 2.0));
  // wisps finer than a step of the walk would only show as its pattern
  const float fine = clamp(1.0 - 2.5*soft, 0.0, 1.0);
  const float er = wide ? (e1.r - 0.5)*0.60 + (e2.r - 0.5)*0.30 + (e3.r - 0.5)*0.13*fine
                        : (e1.r - 0.5)*0.54 + (e2.r - 0.5)*0.34 + (e3.r - 0.5)*0.20*fine;
  const float s  = top - hc + er*((wide ? 0.30 : 0.42) + 1.25*hc);

  // Nothing ends at the box that the ray is walked through (fireBox): to its top and its sides the gas thins out
  const float inBox = (1.0 - smoothstep(1.1, 1.4, hc))*(1.0 - smoothstep(1.0, 1.25, r));
  // the edge of the gas is at least a step wide
  const float edge = 0.02 + 0.06*hc + 0.9*soft;
  const float dens = smoothstep(0.0, edge, s)*smoothstep(-0.07, 0.03, h)*inBox;

  // Smoke: where the flame ends the soot stops glowing but is still there. A veil over the tips that thins out
  // upwards, torn by the same wrinkles, so that the flame has no upper edge against the smoke of the game
  const float above = smoothstep(-(0.25 + 0.45*hc), 0.0, s)*(1.0 - smoothstep(0.0, edge, s));
  float soot  = above*smoothstep(0.3, 0.75, hc)*(1.0 - smoothstep(0.95, 1.4, hc))*(1.0 - smoothstep(0.7, 1.2, r))*
                clamp(0.2 + 1.6*e1.b*e2.b, 0.0, 1.0);
  // Where the game has smoke over the fire, its pictures give way and the smoke is part of the flame: a column that
  // starts in the tips, rises with the same wrinkles and thins out, so that fire and smoke are one thing
  if(f.smoke>0.0) {
    const float column = (1.0 - smoothstep(0.25, 0.95, r))*smoothstep(0.35, 0.9, hc)*(1.0 - smoothstep(0.95, FireSmokeTop - 0.05, hc));
    const float torn   = smoothstep(0.24, 0.58, e1.b*(0.45 + e2.b) + 0.25*(w1.b - 0.5));
    soot = max(soot, f.smoke*column*torn*(1.0 - smoothstep(0.0, edge, s)));
    }
  if(dens<=0.0)
    return vec4(0.0, 0.0, 0.0, soot);
  // hot inside, cooler to the tips and where a pocket has torn off
  float heat = clamp(0.24 + 1.9*s + 0.22*(1.0 - hc), 0.0, 1.0)*(1.0 - 0.45*smoothstep(0.55, 1.2, hc));
  // sheets of flame one behind the other: streaks, not an even glow
  const float streak = 0.40 + 1.1*e2.g*(0.5 + e1.g) + 0.3*(e3.g - 0.5);
  // above the fuel the gas has not caught fire yet
  const float foot = smoothstep(0.0, wide ? 0.10 : 0.16, hc);
  const float blue = wide ? 0.0 : 0.05*(1.0 - smoothstep(0.0, 0.12, hc))*smoothstep(0.5, 1.0, r);
  return vec4(dens*streak, heat*(0.25 + 0.75*foot), blue, soot);
  }

// Light of the gas per cm of the way and what it takes from the light behind. v as flameField gives it
vec4 flameGlow(const FireInstance f, vec4 v) {
  const float kelvin = mix(1000.0, 1850.0, v.y);
  const float bright = v.y*v.y*(0.35 + 0.65*v.y);
  vec3 c = flameHue(kelvin)*bright*3.0;
  // the blue of the gas that burns clean at the foot
  c += vec3(0.05, 0.16, 0.6)*v.z*0.7;
  // soot holds light back where it glows; the gas at the foot and the cool tips are clear
  // the smoke only dims what is behind it, and shows a little of the glow below
  return vec4(c*v.x + vec3(0.030, 0.012, 0.004)*v.w, v.x*0.5*smoothstep(0.15, 0.6, v.y) + (f.smoke>0.0 ? FlameSmokeDense : FlameSmoke)*v.w);
  }

// Walks the ray from t0 to t1 (cm from `cam` along `dir`) through flame f. rgb: light to be added,
// a: part of the light behind that the soot holds back
vec4 flameMarch(const FireInstance f, vec3 cam, vec3 dir, float t0, float t1, int steps, float jitter, float time) {
  steps = clamp(steps, 1, 96); // never more, whatever the caller worked out
  const float ds   = (t1 - t0)/float(steps);
  const bool  grid = f.sim>=0 && f.simMix>0.0;
  const vec3  gridInv = 1.0/(vec3(FireGrid)*max(f.cell, 0.01));
  // a thin flame is as bright as a thick one, it is only smaller
  const float unit = 1.0/max(f.radius, 1.0);
  vec3  sum   = vec3(0.0);
  float light = 1.0;
  for(int i=0; i<steps; ++i) {
    // shifted by less than a step from pixel to pixel: enough against bands, and the pattern of it stays faint
    const vec3 at = cam + dir*(t0 + ds*(float(i) + 0.5 + 0.7*(jitter - 0.5)));
    const vec3 p  = at - f.pos;
    // bent by the wind and by its own motion: by the rule of level 1, or as the flow of level 2 has carried the gas
    const float hc = max(p.y/(f.height + f.lean.y), 0.0);
    vec2  drift = f.lean.xz*hc*sqrt(hc);
    float gas   = 1.0;
    if(grid) {
      const vec4 g = fireGridAt(f.sim, (at - f.boxMin)*gridInv);
      if(f.kind>1.5) {
        // a fire of logs stays where it is, and its grid knows no wind: the flow only stirs what the rule has bent
        // not farther than the box of the walk reaches (fireBox)
        const vec2  d   = g.yz*(FlameStir*f.simMix);
        const float far = length(d);
        drift += far>0.9*f.radius ? d*(0.9*f.radius/far) : d;
        } else {
        drift = mix(drift, g.yz, f.simMix);
        // no flame in air that the hot gas has not reached
        gas   = mix(1.0, smoothstep(0.003, 0.03, g.x), f.simMix);
        if(gas<=0.0)
          continue;
        }
      }
    vec4 v = flameField(f, p, drift, ds*unit, time);
    v.x *= gas;
    v.w *= gas;
    if(v.x<=0.0 && v.w<=0.0)
      continue;
    const vec4  g = flameGlow(f, v);
    const float d = ds*unit;
    sum   += light*g.rgb*d;
    light *= exp(-g.a*d);
    }
  return vec4(sum*(f.intensity*f.flicker), (1.0 - light)*f.intensity);
  }

#endif
