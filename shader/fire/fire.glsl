#ifndef FIRE_GLSL
#define FIRE_GLSL

// Flames as volumes, see common/graphics/realfire.h
struct FireInstance {
  vec3  pos;       // foot of the flame
  float radius;    // cm
  vec3  lean;      // shift of the tip by wind and motion, cm
  float height;    // cm
  vec3  boxMin;    // of the grid of a simulated flame
  float cell;      // cm
  float intensity;
  float seed;
  int   sim;       // grid of the flame, -1 for none
  float simMix;    // 0: noise, 1: grid
  float kind;      // 0: candle, 1: torch, 2: fire of logs
  float flicker;   // brightness of the light of the flame against its mean, about 1
  float smoke;     // 0..1: the flame has smoke of the game above it, which is drawn as part of the flame
  float pad1;
  };

const ivec3 FireGrid      = ivec3(40, 56, 40); // as RealFire::GridX, GridY, GridZ
const int   FireMaxFlames = 48;                // as RealFire::MaxFlames
const float FireSmokeTop  = 2.3;               // the smoke over a flame ends at that many times its height
const float FireFarthest  = 4500.0;            // cm from the camera, as RealFire has it for fires of logs

// box around what the ray march of a flame looks at
void fireBox(const FireInstance f, out vec3 lo, out vec3 hi) {
  const bool  candle = f.kind<0.5;
  const float bent   = min(length(f.lean.xz)/max(f.height, 1.0), 1.4);
  const bool  grid   = f.sim>=0 && f.simMix>0.0;
  // the flow of level 2 stirs a fire of logs by this much at most; a torch it carries anywhere in its grid
  const float stir   = (grid && f.kind>1.5) ? 0.9*f.radius : 0.0;
  const float r0     = (candle ? 1.3 : 2.3)*f.radius + stir;                  // at the foot
  // with smoke the walk goes on above the flame, as far as flameField has any
  const bool  smoke  = !candle && f.smoke>0.0;
  const float r1     = (candle ? 1.6 : (smoke ? 3.4 : 2.7))*f.radius*(1.0 + 0.5*bent) + stir; // where the tips whip
  const float top    = (candle ? 1.25 : (smoke ? FireSmokeTop : 1.45))*(f.height + max(f.lean.y, 0.0));
  vec3 tip = f.lean*(smoke ? 3.5 : 1.75);
  if(grid && f.kind<1.5) {
    // the flow may carry the gas anywhere in its grid, but hardly farther than this
    const float w = 1.4*f.height;
    lo = max(f.boxMin,                         f.pos + vec3(-w, -0.08*f.height, -w));
    hi = min(f.boxMin + vec3(FireGrid)*f.cell, f.pos + vec3( w,  top,            w));
    return;
    }
  lo = f.pos + vec3(min(tip.x - r1, -r0), -0.08*f.height, min(tip.z - r1, -r0));
  hi = f.pos + vec3(max(tip.x + r1,  r0),  top,           max(tip.z + r1,  r0));
  }

#endif
