#ifndef HEAT_NOISE_GLSL
#define HEAT_NOISE_GLSL

// for the wavering of hot air (heat_haze.frag, heat_ground.frag)

// a number in 0..1 for each cell, as for the streaks of the rain (sky/rain.frag)
float hash(vec3 p) {
  const uvec3 q = uvec3(ivec3(p));
  uint        h = q.x*73856093u ^ q.y*19349663u ^ q.z*83492791u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)/65535.0;
  }

// smooth noise in -1..1
float noise(vec3 p) {
  const vec3 i = floor(p);
  const vec3 f = fract(p);
  const vec3 u = f*f*(3.0 - 2.0*f);
  return mix(mix(mix(hash(i),               hash(i + vec3(1,0,0)), u.x),
                 mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), u.x), u.y),
             mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), u.x),
                 mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), u.x), u.y), u.z)*2.0 - 1.0;
  }

#endif
