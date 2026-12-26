#ifndef FOAM_GLSL
#define FOAM_GLSL

#include "common.glsl"
#include "lighting/ambient.glsl"

// What foam on water looks like, for the water of the level (materials/main.frag) and the open sea beyond it
// (water/open_sea.frag). How much foam there is and where, say the shore, the breaking waves and the whitecaps
// (water/coast.glsl). Needs scene, irradiance and cloudSunLocal of the shader that includes it.

// Hashed on integers: a float hash of world coordinates rounds differently in each corner and tears the noise
uint foamSeed(ivec3 p) {
  uint seed = uint(p.x)*73856093u ^ uint(p.y)*19349663u ^ uint(p.z)*83492791u;
  return wangHash(seed);
  }

float foamHash(ivec3 p) {
  return float(foamSeed(p) & 0xFFFFu)/65535.0;
  }

vec2 foamHash2(ivec2 p) {
  const uint h = foamSeed(ivec3(p,7));
  return vec2(float(h & 0xFFFFu), float(h >> 16))/65535.0;
  }

float foamNoise(vec3 p) {
  const ivec3 i = ivec3(floor(p));
  const vec3  f = fract(p);
  const vec3  u = f*f*(3.0-2.0*f);
  const ivec2 o = ivec2(0,1);
  return mix(mix(mix(foamHash(i+o.xxx), foamHash(i+o.yxx), u.x),
                 mix(foamHash(i+o.xyx), foamHash(i+o.yyx), u.x), u.y),
             mix(mix(foamHash(i+o.xxy), foamHash(i+o.yxy), u.x),
                 mix(foamHash(i+o.xyy), foamHash(i+o.yyy), u.x), u.y), u.z);
  }

// Bubbles scattered over the water, each around a point that wanders in its grid cell (cellular noise: S. Worley,
// "A Cellular Texture Basis Function", SIGGRAPH 1996, doi:10.1145/237170.237267).
// x: distance to the middle of the nearest bubble; y: 0 half way to the next nearest, growing from there;
// z: a random number per bubble
vec3 foamBubbles(vec2 p, float time) {
  const ivec2 i  = ivec2(floor(p));
  const vec2  f  = fract(p);
  float       d1 = 8.0, d2 = 8.0, id = 0.0;
  for(int y=-1; y<=1; ++y)
    for(int x=-1; x<=1; ++x) {
      const vec2  h = foamHash2(i+ivec2(x,y));
      const vec2  c = vec2(x,y) + 0.5 + 0.45*sin(time*(0.5+h.yx) + 6.2831*h) - f;
      const float d = dot(c,c);
      if(d<d1) {
        d2 = d1;
        d1 = d;
        id = h.y;
        }
      else if(d<d2) {
        d2 = d;
        }
      }
  d1 = sqrt(d1);
  return vec3(d1, sqrt(d2)-d1, id);
  }

// How much density the foam needs to close over this spot: most in the middle of a burst bubble. Bubbles are round
// and of any size, neighbours run into one hole, and a thin wall between two of them holds a little longer.
// lod: 0 where a pixel is larger than the bubbles and only their average is left
float foamHoles(vec2 p, float time, float lod) {
  if(lod<=0.0)
    return 0.3;
  const vec3  b      = foamBubbles(p, time);
  const float radius = 0.30 + 0.45*b.z;
  const float hole   = (1.0 - smoothstep(0.25, 1.0, b.x/radius)) * (0.5 + 0.5*smoothstep(0.0, 0.10, b.y)) * (0.6 + 0.4*b.z);
  return mix(0.3, hole, lod);
  }

// How thick the foam lies, 0 for clear water. Foam is a froth of bubbles: thick it is a closed white mass, thinner
// it opens into a net of bubble walls with clear water in the holes, and the thinnest tears into shreds and streaks.
// cover: how much foam there is, 0 to 1. lay: a number that changes across the shore or the wave and not along it.
// at: the place on the still water (cm) of the water that is here now
float foamThickness(float cover, float lay, vec2 at, float minLength, vec3 pos) {
  if(scene.swimmer.w>0.0 && abs(pos.y - scene.swimmer.y)<250.0)
    cover *= smoothstep(scene.swimmer.w, scene.swimmer.w*1.6, length(pos.xz - scene.swimmer.xz));
  // In any case: derivatives are taken of it
  const float layW = fwidth(lay);
  if(cover<=0.01)
    return 0.0;

  const float time = float(scene.tickCount32%10000000u)*0.001;
  const vec2  q    = at*0.01;
  // Size of a pixel on the water in meters: structure finer than that would flicker, so it fades to its average
  const float pix = minLength*0.01;
  #define FOAM_LOD(freq) (1.0 - smoothstep(0.12, 0.4, pix*(freq)))

  // Where the foam has torn open. lay is the third coordinate of the noise, which draws the tears out into
  // streaks along shoreline and crest
  const vec2  drift = vec2(0.02,0.014)*time;
  const vec2  warp  = vec2(foamNoise(vec3(q*0.9 + 3.1, time*0.05)), foamNoise(vec3(q*0.9 - 7.7, time*0.05 + 5.0))) - 0.5;
  const vec3  s     = vec3(q + drift + warp*0.6, lay + time*0.05);
  const float nL = foamNoise(s*vec3(0.17,0.17,0.3)                    + 71.0) - 0.5;
  const float n0 = foamNoise(s*vec3(0.45,0.45,0.5)                    + 51.0) - 0.5;
  const float n1 = foamNoise(s*vec3(1.3,1.3,1.0))                              - 0.5;
  const float n2 = foamNoise(s*vec3(3.7,3.7,2.1) + vec3(0,0,time*0.07) + 11.0) - 0.5;
  const float n3 = foamNoise(s*vec3(9.1,9.1,4.3) - vec3(0,0,time*0.09) + 23.0) - 0.5;
  const float n4 = foamNoise(s*vec3(23.,23.,8.0) + vec3(0,0,time*0.13) + 37.0) - 0.5;
  const float tear = 0.5 + 0.30*nL*FOAM_LOD(max(0.17, layW*0.3/pix)) + 0.40*n0*FOAM_LOD(max(0.45, layW*0.5/pix)) + 0.40*n1*FOAM_LOD(max(1.3,  layW/pix)) +
                           0.28*n2*FOAM_LOD(max(3.7,  layW*2.1/pix)) + 0.20*n3*FOAM_LOD(max(9.1,  layW*4.3/pix)) +
                           0.12*n4*FOAM_LOD(max(23.0, layW*8.0/pix));
  const float dense = cover*1.3 - tear;
  if(dense<=-0.05)
    return 0.0;

  // Foam that is no longer fed opens into a net: water wells up in cells a step or two across and pushes the froth
  // to their rims, where it holds longest. Fresh foam is closed
  const vec2  pm    = q + drift + warp*1.1 + vec2(0.9*n0 + 0.5*n1, 0.5*n0 - 0.9*n1);
  const float aged  = 1.0 - smoothstep(0.78, 1.0, cover);
  const float net   = aged*max(0.95*foamHoles(pm*0.31 + 1.7, time*0.06, FOAM_LOD(0.31)),
                               0.80*foamHoles(pm*0.83 + 4.1, time*0.10, FOAM_LOD(0.83)));

  // Bubbles burst and leave holes, of three sizes; the eddies that tear the foam also push the bubbles out of line
  const vec2  p     = q + drift + warp*0.25 + vec2(0.10*n2 + 0.04*n3, 0.04*n2 - 0.10*n3);
  // Here more of the large ones, there more of the small
  // and fewer of any size in foam that is still being made
  const float large = clamp(0.6 + 1.6*n1 + 0.8*n2, 0.15, 1.0)*(1.0 - 0.45*smoothstep(0.8, 1.0, cover));
  const float lodF  = FOAM_LOD(2.3);
  // pushed out of round
  const float hole0 = foamHoles((p + vec2(0.24*n1 + 0.12*n2, 0.24*n0 - 0.12*n2))*2.3, time*0.25, lodF);
  const float hole1 = foamHoles(p*8.3  + 5.3, time*0.35, FOAM_LOD( 8.3));
  const float hole2 = foamHoles(p*21.0 + 9.1, time*0.50, FOAM_LOD(21.0));
  const float holes = max(max(large*hole0, 0.55*hole1), max(0.33*hole2, net));
  // The froth itself is heaped up of the smallest bubbles
  const float lodD  = FOAM_LOD(60.0);
  float       dome  = 0.6;
  if(lodD>0.0)
    dome = mix(dome, 1.0 - smoothstep(0.1, 0.7, foamBubbles(p*60.0 + 2.7, time*0.8).x), lodD);
  // Thick in the middle of a patch, thin where it is about to open. The froth piles up between the places where
  // the bubbles burst, in ridges and clumps, and is heaped unevenly beyond that
  const float ridge = 1.0 - 0.6*hole0 - 0.3*hole1 - 0.1*hole2;
  const float heap  = clamp(0.12 + 0.14*dome + 0.26*smoothstep(0.1, 0.9, dense) + 0.30*ridge + (0.5*n3 + 0.3*n4)*FOAM_LOD(9.1) +
                            0.40*n2*FOAM_LOD(3.7) + 0.45*n1*FOAM_LOD(1.3) + 0.40*n0*FOAM_LOD(0.45), 0.10, 1.0);
  // Where a pixel holds froth and small holes alike, the rim of the foam is a veil
  // and where it holds whole meshes of the net, what is left of the foam is their average
  const float close = smoothstep(mix(-0.35, 0.0, FOAM_LOD(0.5)), mix(0.6, 0.3, lodF), dense - holes - 0.12*(1.0 - dome)) * heap;
  // Far off, where a pixel is half a step and more, a patch has no rim to draw: it is a haze that is whitest in its
  // middle. Cut out by the tears alone it would be a flat white shape with a hard edge
  const float soft  = 0.32*smoothstep(0.15, 0.95, cover)*(0.75 + 0.5*clamp(0.5 - tear + 0.5, 0.0, 1.0));
  const float thick = mix(soft, close, FOAM_LOD(0.8));
  #undef FOAM_LOD
  return thick;
  }

// Foam scatters all light that falls on it: sun and sky, by the slope of the wave and of the foam's own heaps.
// The water pass has no shadows, so the sun counts in shade too.
// rgb: colour, a: how much of the water the foam hides
// Height of the heaps of froth at a place, without its rims and holes: for the slope where a pixel is too large to
// take it from the thickness of its neighbours
float foamHeaps(vec2 q, float time, float pix) {
  const float w0 = 1.0 - smoothstep(0.12, 0.4, pix*3.7), w1 = 1.0 - smoothstep(0.12, 0.4, pix*9.1);
  const float w2 = 1.0 - smoothstep(0.12, 0.4, pix*23.0);
  float h = 0.6*foamNoise(vec3(q*1.3, time*0.05));
  if(w0>0.0)
    h += 0.3*w0*foamNoise(vec3(q*3.7, time*0.07 + 11.0));
  if(w1>0.0)
    h += 0.15*w1*foamNoise(vec3(q*9.1, time*0.09 + 23.0));
  if(w2>0.0)
    h += 0.07*w2*foamNoise(vec3(q*23.0, time*0.13 + 37.0));
  return h;
  }

// at: the place on the still water (cm) of the water that is here now, as for foamThickness
vec4 foamColor(float thick, vec3 normal, float minLength, vec3 pos, vec2 at) {
  if(normal.y<0.0)
    normal = -normal;
  // Slope of the foam's surface from its thickness in the neighbour pixels
  const vec2  q   = pos.xz*0.01;
  const vec2  qx  = dFdx(q), qy = dFdy(q);
  const float hx  = dFdx(thick), hy = dFdy(thick);
  const float det = qx.x*qy.y - qx.y*qy.x;
  vec2 slope = vec2(0);
  if(abs(det)>1e-12)
    slope = vec2(hx*qy.y - hy*qx.y, hy*qx.x - hx*qy.x)/det;
  // A hand high where it is thickest. Only up close: where bubbles are no larger than a pixel, the difference to
  // the neighbour pixel is noise and shows as a grid of dots
  const float pix  = minLength*0.01;
  const float fine = 1.0 - smoothstep(0.1, 0.6, pix);
  slope *= 0.08 * (1.0 - smoothstep(0.004, 0.012, pix));
  // From farther off the heaps themselves, each as large as it is high
  if(thick>0.0 && fine>0.0) {
    const float time = float(scene.tickCount32%10000000u)*0.001;
    const vec2  a    = at*0.01;
    const float e    = max(0.012, pix);
    const float h    = foamHeaps(a, time, pix);
    slope += vec2(foamHeaps(a + vec2(e,0), time, pix) - h, foamHeaps(a + vec2(0,e), time, pix) - h)*(0.22*fine*smoothstep(0.0, 0.3, thick)/e);
    }
  slope  = slope/max(1.0, length(slope)*0.5);
  const vec3 wave = normalize(normal/max(normal.y,0.001));
  const vec3 n    = normalize(normal/max(normal.y,0.001) - vec3(slope.x, 0, slope.y));

  // Light goes into the froth and comes out all around, so the side off the sun is not dark. The heaps
  // themselves are small and catch the light or lose it with their slope
  const float soft = clamp((dot(wave, scene.lightDir) + 0.4)/1.4, 0.0, 1.0);
  const float lit  = clamp(soft + 0.7*(dot(n, scene.lightDir) - dot(wave, scene.lightDir)), 0.0, 1.6);
  const vec3  sky  = texelFetch(irradiance, ivec2(1,1), 0).rgb;
  // by night no brighter than the player wants the night, like the land (ambientScale)
  const vec3  up   = ambientLight(vec3(0,1,0), sky) * ((0.6 + 0.4*n.y)*scene.ambientScale);
  const vec3  sun  = scene.lightColor * (lit * Fd_Lambert * 1.5 * cloudSunLocal(pos));
  // Thin foam has less to scatter with, and the hollows between the heaps get less light
  const vec3  albedo = vec3(0.93,0.96,0.97) * (0.58 + 0.47*smoothstep(0.05, 0.9, thick));
  // Wet bubbles glint
  const vec3  view  = normalize(pos - scene.camPos);
  const float glint = pow(max(dot(reflect(view, n), scene.lightDir), 0.0), 48.0) * 0.5 * fine * smoothstep(0.1, 0.5, thick);
  return vec4(((up + sun)*albedo + scene.lightColor*(glint*cloudSunLocal(pos))) * scene.exposure, 1.0 - exp(-5.0*thick));
  }

// Under foam that has just been made, the water is full of small bubbles and looks milky green. water: its colour
// without them, cover: how much foam there is (0 to 1), foam: the result of foamColor
vec3 foamAerated(vec3 water, float cover, vec4 foam) {
  const float air = 0.36*smoothstep(0.55, 1.0, cover)*(1.0-foam.a);
  return mix(water, foam.rgb*vec3(0.42,0.74,0.70), air);
  }

#endif
