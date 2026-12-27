#ifndef FAR_HAZE_GLSL
#define FAR_HAZE_GLSL

// [PATCHES] distantLandsHaze: one law for all land seen afar, that of the level itself, its stand-in beyond the draw
// distance and the neighbouring lands: by the distance only, so no step shows where one ends and the next begins, and
// nearing a land brings out more of it. None up to FarHazeClear; then, without weather and with strength 1:
// 800 m 23 %, 1.25 km 48 %, 2 km 70 %, 3 km 83 %, 5 km 92 %
const float FarHazeClear = 40000.0;  // cm
const float FarHazeHalf  = 90000.0;  // cm past it, where half is lost

// `thick`: 1, more in rain and fog; `strength`: of the setting, 0 for no haze
float farHaze(float dist, float thick, float strength) {
  const float x = max(dist - FarHazeClear/thick, 0.0)*thick/FarHazeHalf;
  const float p = x*sqrt(x);
  return 1.0 - pow(1.0/(1.0+p), max(strength, 0.0));
  }

// The distant lands have a depth buffer of their own with no far end: depth = 1 - FarHazeBackNear/view depth
const float FarHazeBackNear = 1000.0;

// Distance to what a pixel shows. `point` is the place behind the pixel at depth 0.5, from the camera; `sceneDepth` of
// the scene and `backDepth` of the distant lands (1 without them). Past the far plane the scene can not tell how far
// a distant land is: their own buffer does
float farHazeDistance(vec3 point, vec3 clipInfo, float sceneDepth, float backDepth) {
  float viewDepth = clipInfo.x/(clipInfo.y*sceneDepth + clipInfo.z);
  if(backDepth<1.0) {
    const float back = FarHazeBackNear/(1.0-backDepth);
    // as backdrop_depth.frag wrote it into the scene; something of the scene in front of it is nearer
    const float written = clamp((clipInfo.x/back - clipInfo.z)/clipInfo.y, 0.0, 0.9999998);
    if(sceneDepth>=written-4e-7)
      viewDepth = back;
    }
  return viewDepth*length(point)/(clipInfo.x/(clipInfo.y*0.5 + clipInfo.z));
  }

#endif
