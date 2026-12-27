#ifndef SKY_VIS_GLSL
#define SKY_VIS_GLSL

// [PATCHES] skyLight: how much of the light of the sky reaches a place, computed once per level by tracing rays
// (common/graphics/skyvis.h, docs/sky-visibility.md). SkyVis::sample is the same code on the CPU, and the one the
// numbers in the docs were measured with: change both or none.

#ifndef SKY_VIS_BINDING
#define SKY_VIS_BINDING 12
#endif

// head: cells of the coarse grid (3), cells of bricks, origin (3 floats), size of a cell, albedo of the land, probes
// of the coarse grid. All zero: no data. index: 0 or 1 + number of the brick of a cell
layout(binding = SKY_VIS_BINDING,   std430) readonly buffer SkyVisIndex  { uint skyVisHead[16]; uint skyVisIndex[]; };
// a probe: six values as bytes (+x -x +y -y in the first word, +z -z in the second), then whether it counts
layout(binding = SKY_VIS_BINDING+1, std430) readonly buffer SkyVisProbes { uvec2 skyVisProbe[]; };
// per cell of a brick: the corners seen from the middle of each of its eight parts, bit part*8+corner
layout(binding = SKY_VIS_BINDING+2, std430) readonly buffer SkyVisSees   { uvec2 skyVisSees[]; };

const int   SkyVisBrick = 8;    // cells of a brick along a cell of the coarse grid
const float SkyVisBias  = 30.0; // cm a surface is looked up in front of itself

bool skyVisReady() {
  return skyVisHead[0]!=0u;
  }

// values are kept as their cube root
float skyVisDecode(uint v) {
  const float e = float(v & 0xFFu)*(1.0/255.0);
  return 1.5*e*e*e;
  }

// Light of the sky on a surface at pos that faces n, next to the same on open level land: 0 in a closed cave, 1 in
// the open, somewhat more on a slope that faces a bright hillside. 1 without data
float skyVisFactor(vec3 pos, vec3 n) {
  const ivec3 dims = ivec3(skyVisHead[0], skyVisHead[1], skyVisHead[2]);
  if(dims.x==0)
    return 1.0;
  const vec3  origin = vec3(uintBitsToFloat(skyVisHead[4]), uintBitsToFloat(skyVisHead[5]), uintBitsToFloat(skyVisHead[6]));
  const float cell   = uintBitsToFloat(skyVisHead[7]);
  const float albedo = uintBitsToFloat(skyVisHead[8]);
  const uint  coarse = skyVisHead[9];

  const vec3  g  = clamp((pos + n*SkyVisBias - origin)/cell, vec3(0), vec3(dims));
  const ivec3 c  = clamp(ivec3(floor(g)), ivec3(0), dims-ivec3(1));
  const uint  id = skyVisIndex[c.x + dims.x*(c.y + dims.y*c.z)];

  // the eight probes around the place: of the brick of the cell, or of the coarse grid
  vec3  f       = clamp(g-vec3(c), vec3(0), vec3(1));
  ivec3 b       = ivec3(0);
  float spacing = cell;
  vec3  corner  = origin + vec3(c)*cell;
  uvec2 sees    = uvec2(0xFFFFFFFFu);
  if(id!=0u) {
    const vec3 l = (g-vec3(c))*float(SkyVisBrick);
    b       = clamp(ivec3(floor(l)), ivec3(0), ivec3(SkyVisBrick-1));
    f       = clamp(l-vec3(b), vec3(0), vec3(1));
    spacing = cell/float(SkyVisBrick);
    corner += vec3(b)*spacing;
    sees    = skyVisSees[(id-1u)*uint(SkyVisBrick*SkyVisBrick*SkyVisBrick) + uint(b.x + SkyVisBrick*(b.y + SkyVisBrick*b.z))];
    }

  const vec3 n2   = n*n;
  const vec3 part = clamp(f*2.0-0.5, vec3(0), vec3(1));
  // probes that are seen from the place; all that count; all there are
  vec3 sum  = vec3(0);
  vec3 wsum = vec3(0);
  for(int i=0; i<8; ++i) {
    const ivec3 o = ivec3(i&1, (i>>1)&1, (i>>2)&1);
    uint at;
    if(id!=0u) {
      const ivec3 q = b+o;
      at = coarse + (id-1u)*729u + uint(q.x + 9*(q.y + 9*q.z));
      } else {
      const ivec3 q = c+o;
      at = uint(q.x + (dims.x+1)*(q.y + (dims.y+1)*q.z));
      }
    const uvec2 p = skyVisProbe[at];
    const vec3  e = vec3(skyVisDecode(n.x>=0.0 ? p.x : p.x>>8), skyVisDecode(n.y>=0.0 ? p.x>>16 : p.x>>24),
                         skyVisDecode(n.z>=0.0 ? p.y : p.y>>8));
    const vec3  m   = mix(vec3(1)-f, f, vec3(o));
    const float tri = m.x*m.y*m.z;
    // a probe in the rock does not count, one behind the surface counts little: it is on the far side of a wall
    const float w     = tri*float((p.y>>16) & 1u);
    const float front = clamp(dot(corner + vec3(o)*spacing - pos, n)/spacing*4.0+0.5, 0.0, 1.0);
    // what the middles of the parts of the cell see, blended to the place
    float seen = 0.0;
    for(int k=0; k<8; ++k) {
      const uint  bit = uint((k&3)*8 + i);
      const uint  set = ((k<4 ? sees.x : sees.y)>>bit) & 1u;
      const vec3  pm  = mix(vec3(1)-part, part, vec3(k&1, (k>>1)&1, (k>>2)&1));
      seen += float(set)*pm.x*pm.y*pm.z;
      }
    const vec3 ws = vec3(w*front*seen, w*(0.02+0.98*front), tri);
    sum  += dot(n2, e)*ws;
    wsum += ws;
    }
  const float light = wsum.x>1e-3 ? sum.x/wsum.x : (wsum.y>1e-4 ? sum.y/wsum.y : sum.z/max(wsum.z, 1e-6));
  // level land under an even sky: all of the sky from above, half of it and half of the land from the side
  const float open = (n2.x+n2.z)*(0.5+0.5*albedo) + n2.y*(n.y>=0.0 ? 1.0 : albedo);
  return clamp(light/max(open, 1e-3), 0.0, 1.25);
  }

#endif
