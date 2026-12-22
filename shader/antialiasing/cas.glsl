#ifndef CAS_GLSL
#define CAS_GLSL

// HDR compressed into 0..1, so the contrast limits below apply
vec3 casCompress(vec3 c) { return c/(1.0 + max(c.r, max(c.g, c.b))); }
vec3 casExpand  (vec3 c) { return c/max(1.0 - max(c.r, max(c.g, c.b)), 1e-4); }

// After AMD FidelityFX Contrast Adaptive Sharpening, https://gpuopen.com/fidelityfx-cas/:
// less sharpening where the neighborhood already has strong contrast
vec3 casSharpen(sampler2D src, ivec2 at, float sharpness) {
  const ivec2 last = textureSize(src, 0)-1;
  const vec3  c = casCompress(texelFetch(src, at, 0).rgb);
  const vec3  n = casCompress(texelFetch(src, clamp(at+ivec2( 0,-1), ivec2(0), last), 0).rgb);
  const vec3  s = casCompress(texelFetch(src, clamp(at+ivec2( 0, 1), ivec2(0), last), 0).rgb);
  const vec3  w = casCompress(texelFetch(src, clamp(at+ivec2(-1, 0), ivec2(0), last), 0).rgb);
  const vec3  e = casCompress(texelFetch(src, clamp(at+ivec2( 1, 0), ivec2(0), last), 0).rgb);

  const vec3 mn  = min(c, min(min(n, s), min(w, e)));
  const vec3 mx  = max(c, max(max(n, s), max(w, e)));
  const vec3 amp = sqrt(clamp(min(mn, 1.0-mx)/max(mx, 1e-4), 0.0, 1.0));
  const vec3 wgt = -amp/mix(8.0, 5.0, sharpness);
  const vec3 ret = clamp((c + (n+s+w+e)*wgt)/(1.0 + 4.0*wgt), 0.0, 0.999);
  return casExpand(ret);
  }

#endif
