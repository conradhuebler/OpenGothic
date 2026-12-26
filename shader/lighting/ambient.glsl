#ifndef AMBIENT_GLSL
#define AMBIENT_GLSL

// The light from all around, written down once. It has three parts: what the land throws back (scene.ambient), the
// sky over the surface, and the blue of the night. For shaders that have `scene` (scene.glsl) and common.glsl
// before the include. Values are not exposed yet; the night brightness of the player (scene.ambientScale) is applied
// by the caller, after its indirect light if it has any.

// a surface gets more of it from above than from below
float ambientFacing(vec3 n) {
  return n.y*0.25+0.75;
  }

// the blue of the night
vec3 ambientNight(vec3 n) {
  return ambientFacing(n) * NightAmbient * Fd_Lambert;
  }

// all three parts, with the irradiance of the sky on the side of n
vec3 ambientLight(vec3 n, vec3 skyIrradiance) {
  return scene.ambient + skyIrradiance*0.8 + ambientNight(n);
  }

// [PATCHES] minBrightness: the light every surface gets at least, whatever the exposure
vec3 ambientLeast(vec3 albedo, vec3 n, float ao) {
  return albedo*ao*ambientFacing(n)*scene.minBrightness;
  }

#endif
