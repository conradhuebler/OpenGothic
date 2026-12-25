#ifndef OPEN_SEA_GLSL
#define OPEN_SEA_GLSL

// The sea beyond the level. A level ends, its sea with it, and past that edge the eye saw the model of the sky below
// the horizon. open_sea.frag puts water there, into the same targets as the water of the level, so that the mirror,
// fog and rain passes treat both alike. sky.frag (SEA_HAZE) then fades all of the far sea into the sky.

// Water past the far plane has its depth held here: short of 1, which means sky to the passes that follow
const float OpenSeaFarDepth = 0.9999998;

// How far the sea is lost in the haze towards the horizon, in cm: none up to here, then a third every so often
const float OpenSeaClearDistance = 100000.0;
const float OpenSeaHazeDistance  = 700000.0;

#if defined(SEA_HAZE)
// For the pixel: how much of the sky covers it, 0 for anything but the water of the sea. Expects `scene`, seaFlags
// (colours of the g-buffer) and seaDepth
float openSeaHaze() {
  if(scene.openSea.x<=0.0 || !isGBufWater(texelFetch(seaFlags, ivec2(gl_FragCoord.xy), 0).a))
    return 0.0;

  const float depth = texelFetch(seaDepth, ivec2(gl_FragCoord.xy), 0).r;
  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  pos4  = scene.viewProjectInv*vec4(ndc, depth, 1.0);
  const vec3  pos   = pos4.xyz/pos4.w;
  // the direction as open_sea.frag has it: out of two places in the world the first row below the horizon rounds to
  // above it, and stays a dark line
  const vec4  dir4  = scene.viewProjectLwcInv*vec4(ndc, 1.0, 1.0);
  const vec3  view  = normalize(dir4.xyz/dir4.w);
  if(view.y>=0.0)
    return 0.0;
  // ponds and lakes lie higher than the sea
  if(depth<OpenSeaFarDepth && abs(pos.y-scene.openSea.y)>300.0 + 2.0*(scene.openSea.y-scene.openSea.w))
    return 0.0;

  const float dist  = length(view.xz)*(scene.openSea.y-scene.camPos.y)/view.y;
  const float thick = 1.0 + 6.0*scene.weather.z + 2.0*scene.weather.x;
  const float haze  = 1.0 - exp(-max(dist - OpenSeaClearDistance/thick, 0.0)*thick/OpenSeaHazeDistance);
  // the last pixels below the horizon give way to the sky altogether, or the line would be hard from a low eye
  return max(haze, 1.0 - smoothstep(0.0, 0.0015, -view.y));
  }
#endif

#endif
