#ifndef HULL_GLSL
#define HULL_GLSL

// The hulls of ships and boats in the sea, HullMap (common/graphics/hullmap.h): no water inside them, calmer waves
// next to them. The shader that includes this declares the buffer "hullMap" (uint[])

const float hullTileSize  = 400.0;
const int   hullTileCells = 32;
const int   hullTileWords = hullTileCells*hullTileCells/8;
const int   hullHead      = 8;

// Share of the waves left at a place
float hullCalm(vec2 pos) {
  const ivec2 size = ivec2(hullMap[2], hullMap[3]);
  if(size.x<=0)
    return 1.0;
  const vec2  origin = vec2(uintBitsToFloat(hullMap[0]), uintBitsToFloat(hullMap[1]));
  const vec2  p      = (pos-origin)/hullTileSize - vec2(0.5);
  const ivec2 i      = ivec2(floor(p));
  if(any(lessThan(i,ivec2(0))) || any(greaterThanEqual(i,size-1)))
    return 1.0;
  const vec2 f = p-vec2(i);
  const int  n = hullHead + i.y*size.x + i.x;
  const vec4 c = vec4(hullMap[n]>>24, hullMap[n+1]>>24, hullMap[n+size.x]>>24, hullMap[n+size.x+1]>>24)/255.0;
  return 1.0 - mix(mix(c.x,c.y,f.x), mix(c.z,c.w,f.x), f.y);
  }

// 0 or 1: does a cell of the fine grid hide water at this height. at: in cells from the origin of the map
float hullCell(ivec2 at, ivec2 size, float above) {
  const ivec2 tile = at/hullTileCells;
  if(any(lessThan(at,ivec2(0))) || any(greaterThanEqual(tile,size)))
    return 0.0;
  const uint t = hullMap[hullHead + tile.y*size.x + tile.x] & 0xFFFFFFu;
  if(t==0u)
    return 0.0;
  const ivec2 l    = at - tile*hullTileCells;
  const int   i    = l.y*hullTileCells + l.x;
  const uint  code = (hullMap[hullHead + size.x*size.y + int(t-1u)*hullTileWords + i/8] >> ((i%8)*4)) & 0xFu;
  if(code==0u)
    return 0.0;
  // the lowest cross section of the hull that encloses the cell (hullmap.cpp): the lowest of them hides any water,
  // the higher ones only water that has risen to them, so that the sea stays under an overhanging bow
  const float from = code==1u ? -1e9 : (code==2u ? -25.0 : (code==3u ? 15.0 : 65.0));
  return above>=from ? 1.0 : 0.0;
  }

// Whether water at this point of the world lies inside a hull
bool insideHull(vec3 pos) {
  const ivec2 size = ivec2(hullMap[2], hullMap[3]);
  if(size.x<=0)
    return false;
  const float above = pos.y - uintBitsToFloat(hullMap[4]);
  if(abs(above)>400.0)
    return false;
  const vec2  origin = vec2(uintBitsToFloat(hullMap[0]), uintBitsToFloat(hullMap[1]));
  const vec2  p      = (pos.xz-origin)*(float(hullTileCells)/hullTileSize) - vec2(0.5);
  const ivec2 i      = ivec2(floor(p));
  const vec2  f      = p-vec2(i);
  // smooth between the cells: the rim of a hull is no stair
  const float a = mix(hullCell(i,            size, above), hullCell(i+ivec2(1,0), size, above), f.x);
  const float b = mix(hullCell(i+ivec2(0,1), size, above), hullCell(i+ivec2(1,1), size, above), f.x);
  return mix(a,b,f.y)>0.5;
  }

#endif
