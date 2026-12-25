#ifndef HAIL_GLSL
#define HAIL_GLSL

#include "lighting/wetness.glsl"

// Graupel lying after an April shower: a thin white layer on what is under the open sky and faces up, in patches at
// first, thicker in hollows and behind what stands against the wind. Drawn from noise that is fixed to the world.

// 1 where no water stands over this place, by the water surfaces of the level (second channel of the roof map)
float hailDryLand(vec3 pos) {
  if(scene.roofMap.w<=0.0)
    return 1.0;
  const vec2 uv    = (pos.xz - scene.roofMap.xy)*scene.roofMap.z*scene.roofHeight.zw;
  const vec4 g     = textureGather(roofMap, uv, 1);
  const float water = scene.roofHeight.x + max(max(g.x, g.y), max(g.z, g.w))*scene.roofHeight.y;
  // what floats on the water, lily pads, is open water too
  return 1.0 - smoothstep(pos.y-40.0, pos.y-20.0, water);
  }

// Footprints of characters and animals, see common/graphics/footprints.h: a grid fixed to the world that wraps
// around, so each place reads one cell of it
#ifdef HAIL_PRINT_BINDING
const int PrintCells = 128;
const int PrintSlots = 6;
struct Footprint {
  vec4 place; // x, z, y (cm), yaw
  vec4 shape; // len length (cm), 0 for a free slot; time and fallen graupel when trodden; 1 for a paw
  };
layout(binding = HAIL_PRINT_BINDING, std430) readonly buffer UboPrints {
  vec4      printNow; // time (s), graupel fallen so far, cells of the grid: 0 while there are no prints
  Footprint prints[];
  };

struct Tread {
  float press; // inside a print, 0..1
  float rim;   // grains pushed up around it
  float wall;  // of the print on the side of the sun, whose shadow lies in it
  };

Tread treadAt(vec3 pos, vec3 normal, float px, uint marks) {
  Tread ret = Tread(0.0, 0.0, 0.0);
  if(printNow.z<=0.0 || (marks & (SurfaceBody|SurfaceCutout))!=0u || normal.y<0.45)
    return ret;
  // too small to be seen from afar
  const float lod = 1.0 - smoothstep(4.0, 9.0, px);
  if(lod<=0.0)
    return ret;
  const ivec2 c     = ivec2(floor(pos.xz/50.0)) & (PrintCells-1);
  const int   first = (c.y*PrintCells + c.x)*PrintSlots;
  for(int i=0; i<PrintSlots; ++i) {
    const Footprint f    = prints[first+i];
    const float     len = f.shape.x;
    if(len<=0.0)
      break;
    const vec2 d = pos.xz - f.place.xy;
    if(dot(d, d)>len*len*2.5 || abs(pos.y - f.place.z)>35.0)
      continue;
    // fades with time, in snow later, and fresh grains fill it
    const float old  = f.shape.w>1.5 ? 2.3 : 1.0;
    const float left = (1.0 - smoothstep(150.0, 210.0, (printNow.x - f.shape.y)/old))*
                       (1.0 - smoothstep(0.03, 0.35, printNow.y - f.shape.z));
    if(left<=0.0)
      continue;
    const vec2 ahead = vec2(cos(f.place.w), sin(f.place.w));
    const vec2 q     = vec2(dot(d, ahead), dot(d, vec2(-ahead.y, ahead.x)))/len;
    float e;
    if(mod(f.shape.w, 2.0)>0.5) {
      // the pad of a paw and three toes ahead of it
      e = length((q - vec2(-0.2, 0.0))/vec2(0.6, 0.7));
      e = min(e, length((q - vec2(0.68,  0.0 ))/0.3));
      e = min(e, length((q - vec2(0.45,  0.57))/0.3));
      e = min(e, length((q - vec2(0.45, -0.57))/0.3));
      } else {
      // sole and heel
      e = min(length((q - vec2( 0.3, 0.0))/vec2(0.7, 0.45)),
              length((q - vec2(-0.64, 0.0))/vec2(0.36, 0.38)));
      }
    // the edge is made of grains
    e += (wetNoise(pos.xz/2.5 + 7.0) - 0.5)*0.35;
    const float press = (1.0 - smoothstep(0.85, 1.15, e))*left*lod;
    if(press>ret.press) {
      ret.press = press;
      const vec2 sun = scene.lightDir.xz*inversesqrt(max(dot(scene.lightDir.xz, scene.lightDir.xz), 1e-4));
      ret.wall  = smoothstep(-0.2, 0.6, dot(d, sun)/(len*0.5));
      }
    ret.rim = max(ret.rim, smoothstep(1.0, 1.2, e)*(1.0 - smoothstep(1.25, 1.6, e))*left*lod);
    }
  ret.rim *= 1.0 - ret.press;
  return ret;
  }
#endif

// The layer as it fell, without what was trodden into it
float hailLayerAt(vec3 pos, vec3 normal, float px, uint marks) {
  if(scene.hail<=0.0 || (marks & SurfaceBody)!=0u)
    return 0.0;
  // What a character carries is drawn like a thing of the world, and the patches, which stay with the world, ran over
  // it as he walked. Nothing above the feet of one takes grains (the places of GrassBend, w is 1 for the living)
  for(int i=0; i<scene.grassBendCount.x; ++i) {
    const vec4 who = scene.grassBend[i];
    const vec3 d   = pos - who.xyz;
    if(who.w>=1.0 && d.y>12.0 && d.y<230.0 && dot(d.xz,d.xz)<80.0*80.0)
      return 0.0;
    }
  const bool  plant = (marks & SurfaceCutout)!=0u;
  // the leaves of a plant catch grains however its cards stand
  const float slope = plant ? mix(0.2, 0.8, smoothstep(0.0, 0.7, abs(normal.y))) : smoothstep(0.45, 0.8, normal.y);
  if(slope<=0.0)
    return 0.0;

  // The roof map knows one height per texel: its edge lay across the ground as a sharp white border. Grains bounce
  // and drift, so ask around, at places shifted by noise, and let the layer thin out towards a roof
  const vec2  warp = (vec2(wetNoise(pos.xz/75.0), wetNoise(pos.xz/75.0 + 57.0)) - 0.5)*220.0;
  float       roof = pos.y;
  float       open = 0.4*openSky(pos.xz + warp, pos.y, 0.0, roof);
  open += 0.15*(openSky(pos.xz + warp + vec2(110.0, 40.0), pos.y, 0.0, roof) +
                openSky(pos.xz + warp + vec2(-40.0, 110.0), pos.y, 0.0, roof) +
                openSky(pos.xz + warp + vec2(-110.0, -40.0), pos.y, 0.0, roof) +
                openSky(pos.xz + warp + vec2(40.0, -110.0), pos.y, 0.0, roof));
  open *= hailDryLand(pos);
  roof  = scene.roofMap.w>0.0 ? roofHeightAt(pos.xz) : pos.y;
  if(open<=0.0)
    return 0.0;

  float shelter = 0.0;
  if(scene.roofMap.w>0.0 && abs(roof-pos.y)<60.0) {
    const float cell   = 1.5/scene.roofMap.z;
    const float around = 0.25*(roofHeightAt(pos.xz+vec2(cell,0)) + roofHeightAt(pos.xz-vec2(cell,0)) +
                               roofHeightAt(pos.xz+vec2(0,cell)) + roofHeightAt(pos.xz-vec2(0,cell)));
    // the wind blows along +z: grains come to rest behind what rises on the side it comes from
    const float upwind = roofHeightAt(pos.xz - vec2(0,cell));
    shelter = 0.2*clamp((around-roof)/30.0, -1.0, 1.0) + 0.25*clamp((upwind-roof)/80.0, 0.0, 1.0);
    }

  const vec2  q     = pos.xz + pos.y*(plant ? vec2(0.73, 0.51) : vec2(0.31, 0.17));
  const float patchy = 0.5*wetNoise(q/170.0 + 31.0) + 0.3*wetNoise(q/53.0 - 17.0) +
                       0.2*mix(wetNoise(q/14.0 + 5.0), 0.5, smoothstep(3.0, 10.0, px));
  // near a roof less has come down: the layer breaks up into patches there instead of fading as a whole
  const float cover = smoothstep(0.0, 0.5, scene.hail*0.95*mix(0.35, 1.0, open) + shelter - patchy);
  if(cover<=0.0)
    return 0.0;
  // single grains up close, their mean from afar
  // two grids turned against each other, or the lattice of the noise shows
  const float grain = 0.6*wetNoise(q/2.3) + 0.4*wetNoise(mat2(0.8,0.6,-0.6,0.8)*q/3.7 + 41.0) - 0.5;
  const float near  = clamp(cover*1.05 - 0.1 + grain*2.4*min(1.0, 1.3-cover), 0.0, 1.0);
  // a thin layer: the ground still shows through where it is closed
  return mix(near*0.85, cover*0.72, smoothstep(0.8, 2.5, px))*slope*smoothstep(0.0, 0.5, open);
  }

// Share of the pixel that is white, 0..1. px: size of the pixel on the surface, cm. marks: see common.glsl
float hailAt(vec3 pos, vec3 normal, float px, uint marks) {
  const float cover = hailLayerAt(pos, normal, px, marks);
#ifdef HAIL_PRINT_BINDING
  if(cover>0.0) {
    // trodden down, the ground shows
    const Tread t = treadAt(pos, normal, px, marks);
    return min(cover*(1.0 + 0.3*t.rim), 1.0)*(1.0 - 0.9*t.press);
    }
#endif
  return cover;
  }

#endif
