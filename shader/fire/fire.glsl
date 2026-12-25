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
  };

const ivec3 FireGrid = ivec3(40, 56, 40); // as RealFire::GridX, GridY, GridZ

// box around what the ray march of a flame looks at
void fireBox(const FireInstance f, out vec3 lo, out vec3 hi) {
  const float r    = 1.8*f.radius;
  const vec3  tip  = f.lean;
  lo = f.pos + vec3(min(tip.x, 0.0) - r, -0.15*f.height,                    min(tip.z, 0.0) - r);
  hi = f.pos + vec3(max(tip.x, 0.0) + r, 1.4*f.height + max(tip.y, 0.0),    max(tip.z, 0.0) + r);
  if(f.sim>=0 && f.simMix>0.0) {
    // the part of the grid a flame gets into: the rest only takes time
    const float w    = 2.6*f.radius;
    const vec3  from = f.pos + vec3(min(tip.x, 0.0) - w, -0.3*f.height, min(tip.z, 0.0) - w);
    const vec3  to   = f.pos + vec3(max(tip.x, 0.0) + w,  2.0*f.height, max(tip.z, 0.0) + w);
    lo = min(lo, max(f.boxMin, from));
    hi = max(hi, min(f.boxMin + vec3(FireGrid)*f.cell, to));
    }
  }

#endif
