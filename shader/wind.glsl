#ifndef WIND_GLSL
#define WIND_GLSL

// Sway of trees, bushes and grass: how far the up axis of an object leans along the wind (scene.wind.xy).
// Needs `scene` in scope. amplitude: the sway of the object on a calm day, at: its place (xz, cm),
// phase: scene.wind.z, or the previous one for motion vectors.
// In the wind of the weather (scene.windStorm, 0 on a calm day) the swing is wider and faster, the plants lean with
// the wind, and gusts run over the land: bands some hundred meters apart that travel with scene.windGust.
float windSway(float amplitude, vec2 at, float phase) {
  const float along = dot(at, scene.wind.xy);
  const float calm  = cos(phase + along*0.0001);
  const float storm = scene.windStorm;
  // A negative amplitude marks a tree the world keeps still: it moves in the wind of the weather only, if asked for
  float       still = 1.0;
  if(amplitude<0.0) {
    still     = scene.windAll*smoothstep(0.1, 0.6, storm);
    amplitude = -amplitude;
    if(still<=0.0)
      return 0.0;
    }
  if(storm<=0.0)
    return amplitude*calm;

  const float across = at.x*scene.wind.y - at.y*scene.wind.x;
  const float gust   = clamp(0.5 + 0.3*sin(along*0.0004 - scene.windGust) +
                             0.2*sin(along*0.0011 + across*0.0006 - 2.0*scene.windGust), 0.0, 1.0);
  // whole multiples of the phase, which wraps around
  const float swing  = mix(calm, cos(2.0*phase + along*0.0001), min(storm, 1.0));
  // in the hardest gust of a gale five and a half times the sway of a calm day: with the 0.03 of the vegetation
  // (VisualObjects) a lean of 9 degrees at most, 4 on average
  const float a      = (1.0 + 1.5*storm*gust)*swing +
                       storm*(0.8 + 1.7*gust) +
                       storm*gust*0.5*cos(5.0*phase + along*0.0007 + across*0.0005);
  // the whole object is sheared, trunk and all: more than a sixth of its height would bend trees like grass
  return still*clamp(amplitude*a, -0.17, 0.17);
  }

#endif
