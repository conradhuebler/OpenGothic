#ifndef DOF_COMMON_GLSL
#define DOF_COMMON_GLSL

#include "common.glsl"

layout(push_constant, std430) uniform Push {
  vec3  clipInfo;
  float maxRadius; // pixels of the full image
  vec2  range;     // distances to keep sharp, 0: autofocus
  float skipDepth; // autofocus looks behind the player
  float blend;
  } push;

const float DofReference = 200.0; // cm, focused here the horizon has the full blur

// Signed radius of the circle of confusion in pixels: behind the focus positive, in front of it negative.
// Thin lens model of M. Potmesil, I. Chakravarty, "A lens and aperture camera model for synthetic image generation",
// SIGGRAPH 1981, https://doi.org/10.1145/800224.806818, with a range of distances in focus instead of one
float circleOfConfusion(float depth, vec2 invFocus) {
  const float invZ  = 1.0/linearDepth(depth, push.clipInfo);
  const float back  = max(invFocus.y - invZ, 0.0);
  const float front = max(invZ - invFocus.x, 0.0);
  return clamp((back-front)*DofReference, -1.0, 1.0)*push.maxRadius;
  }

// Even distribution on the unit disc: H. Vogel, "A better way to construct the sunflower head",
// Math. Biosci. 44 (1979) 179-189, https://doi.org/10.1016/0025-5564(79)90080-4
vec2 sunflower(int i, int count) {
  const float r   = sqrt((float(i)+0.5)/float(count));
  const float phi = float(i)*2.39996323;
  return r*vec2(cos(phi), sin(phi));
  }

#endif
