#ifndef RELIEF_BOUND_GLSL
#define RELIEF_BOUND_GLSL

// Relief and normal maps tilt the normal of a surface. Under a lamp that only grazes a wall or a step, or stands
// behind its plane, the tilted bumps took many times the light of the surface and stood out as wet looking glints.
// The normal of the surface as it is built bounds that: taken from the depth buffer, as none is stored.
// For shaders with `scene`, `gbufNormal` and `depth` declared, after scene.glsl and common.glsl

vec3 reliefPos(ivec2 at) {
  const float z   = texelFetch(depth, at, 0).x;
  const vec2  ndc = (vec2(at)+0.5)*scene.screenResInv*2.0 - vec2(1.0);
  const vec4  p   = scene.viewProjectLwcInv*vec4(ndc, z, 1.0);
  return p.xyz/p.w;
  }

// the normal without the relief; shaded itself where there is none to take away
vec3 reliefFlatNormal(ivec2 at, vec3 shaded) {
  if(scene.bumpMapping<=0.0 && scene.normalMapStrength<=0.0)
    return shaded;
  // characters are smooth over their few faces, leaves and grass have no depth to speak of
  if((texelFetch(gbufNormal, at, 0).r & (SurfaceBody | SurfaceCutout))!=0u)
    return shaded;
  const ivec2 last = textureSize(depth, 0)-ivec2(1);
  const vec3  c    = reliefPos(at);
  // of each pair of neighbours the closer one: the other may lie behind an edge
  const vec3  l    = c - reliefPos(max(at-ivec2(1,0), ivec2(0)));
  const vec3  r    = reliefPos(min(at+ivec2(1,0), last)) - c;
  const vec3  u    = c - reliefPos(max(at-ivec2(0,1), ivec2(0)));
  const vec3  d    = reliefPos(min(at+ivec2(0,1), last)) - c;
  const vec3  dx   = (dot(l,l)>0.0 && (dot(l,l)<dot(r,r) || dot(r,r)<=0.0)) ? l : r;
  const vec3  dy   = (dot(u,u)>0.0 && (dot(u,u)<dot(d,d) || dot(d,d)<=0.0)) ? u : d;
  const vec3  n    = cross(dx, dy);
  const float len  = length(n);
  if(len<=0.0)
    return shaded;
  return dot(n, shaded)<0.0 ? -n/len : n/len;
  }

// Lambert of the tilted normal, at most twice the one of the flat surface: nothing where the light is behind it
float reliefLambert(vec3 toLight, vec3 shaded, vec3 flatN) {
  return min(max(0.0, dot(toLight, shaded)), 2.0*max(0.0, dot(toLight, flatN)));
  }

#endif
