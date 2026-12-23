#ifndef RAIN_RINGS_GLSL
#define RAIN_RINGS_GLSL

// Rings of raindrops on still water: every cell of a grid on the water has one drop at a time, at a new place each
// time, whose ring runs outward and flattens before it reaches the next cell. Returns the slope of the water (x, z).

uint rainRingHash(ivec3 p) {
  uint h = uint(p.x)*73856093u ^ uint(p.y)*19349663u ^ uint(p.z)*83492791u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return h;
  }

// p: place on the water in cells. rain: 0..1, how many of the cells have a drop
vec2 rainRingLayer(vec2 p, float time, float rain) {
  const ivec2 cell  = ivec2(floor(p));
  const vec2  f     = p - vec2(cell);
  const uint  h0    = rainRingHash(ivec3(cell, 0));
  // drops do not fall in step: every cell has its own clock
  const float clock = time*(1.5 + 0.8*float(h0 & 255u)/255.0) + float((h0 >> 8) & 1023u)/1023.0*8.0;
  const float life  = fract(clock);
  const uint  h     = rainRingHash(ivec3(cell, 1 + int(floor(clock))));
  if(float(h & 1023u)/1023.0 > rain)
    return vec2(0);

  const vec2  at   = 0.3 + 0.4*vec2(float((h >> 10) & 1023u), float((h >> 20) & 1023u))/1023.0;
  const vec2  d    = f - at;
  const float dist = max(length(d), 1e-4);
  // the ring: one crest with a trough on either side, at most 0.3 cells from its middle
  const float x    = (dist - 0.3*life)/0.035;
  const float env  = exp(-x*x)*(1.0-life)*(1.0-life)*smoothstep(0.0, 0.06, life);
  return (d/dist)*(env*sin(x*2.2));
  }

// pos: on the water, cm. minLength: size of a pixel on the water, cm. rain: 0..1
vec2 rainRings(vec2 pos, float minLength, float rain, float time) {
  // rings are a few centimeters wide: nothing is left of them where a pixel is larger
  const float lod = 1.0 - smoothstep(1.2, 3.5, minLength);
  if(rain<=0.0 || lod<=0.0)
    return vec2(0);
  const float many = clamp(rain*1.2, 0.0, 1.0);
  return (rainRingLayer(pos/17.0, time, many) + rainRingLayer(pos.yx/26.0 + 37.3, time*0.83, many).yx)*(0.8*lod);
  }

#endif
