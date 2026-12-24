#ifndef MOON_MIRROR_GLSL
#define MOON_MIRROR_GLSL

// Expects `scene` to be declared before the include.

// Light of the moon's disc along the mirrored view ray, before exposure. A disc of about two degrees, which the
// waves draw out into a path of light. visible: how much of the direct light reaches the mirror; that says something
// about the moon only while the moon is that light
vec3 moonMirrored(vec3 refl, float visible) {
  if(scene.moonMirror.w<=0.0)
    return vec3(0);
  if(dot(scene.lightDir, scene.moonMirror.xyz)<0.99)
    visible = 1.0;
  const float disc = smoothstep(cos(radians(1.4)), cos(radians(0.9)), dot(normalize(refl), scene.moonMirror.xyz));
  return vec3(0.85,0.9,1.0)*(disc*2.0*scene.moonMirror.w*(1.0 - 0.9*scene.weather.y)*visible);
  }

#endif
