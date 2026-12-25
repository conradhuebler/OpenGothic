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

// Share of the pixel that is white, 0..1. px: size of the pixel on the surface, cm. marks: see common.glsl
float hailAt(vec3 pos, vec3 normal, float px, uint marks) {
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

#endif
