#ifndef HEAT_HAZE_GLSL
#define HEAT_HAZE_GLSL

// Hot air over fires, see common/graphics/heathaze.h. Needs `scene` in scope.
struct HeatSource {
  vec3  pos;
  float radius;
  float height;
  float amplitude;
  float exposure;
  float speed;
  };

const float HeatWiden = 2.2; // the column is that much wider at its top than at its foot

// Speed of the wind at a place, cm per second: a breath on a calm day, gusts in a gale (scene.windStorm, as the
// trees have them in wind.glsl). The same in PfxBucket::windAt for the flames.
float heatWind(vec3 at) {
  const float storm = min(scene.windStorm, 1.5);
  const float gust  = clamp(0.5 + 0.3*sin(at.z*0.0004 - scene.windGust) +
                            0.2*sin(at.z*0.0011 + at.x*0.0006 - 2.0*scene.windGust), 0.0, 1.0);
  return 8.0 + 110.0*storm*(0.4 + 1.2*gust);
  }

// How far the column leans per cm of height: the air rises with `speed` and drifts with the wind, along +z
vec2 heatLean(vec3 at, float exposure, float speed) {
  return vec2(0.0, min(exposure*heatWind(at)/speed, 1.2));
  }

#endif
