#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "lighting/tonemapping.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(push_constant, std430) uniform UboPush {
  vec3  originLwc;
  float hasSunMask;
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D  sceneColor;
layout(binding = 2) uniform sampler2D  gbufDiffuse;
layout(binding = 3) uniform usampler2D gbufNormal;
layout(binding = 4) uniform sampler2D  depth;
layout(binding = 5) uniform sampler2D  skyLUT;
layout(binding = 6) uniform sampler2D  roofMap;
layout(binding = 7) uniform sampler2D  sunMask; // how much of the sun reaches the pixel, where the shadows are made that way

// rgb is added to the picture, which is first multiplied by a: a mirror hides what lies under it
layout(location = 0) out vec4 outColor;

#define HAIL_PRINT_BINDING 8
#include "lighting/hail.glsl"
#include "water/rain_rings.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"
#include "water/moon_mirror.glsl"

float intersectPlane(const vec3 pos, const vec3 dir, const vec4 plane) {
  float dist = dot(vec4(pos,1.0), plane);
  float step = -dot(plane.xyz,dir);
  if(abs(step)<=0.0)
    return 0;
  return dist/step;
  }

float intersectFrustum(const vec3 pos, const vec3 dir) {
  float ret = 0;
  for(int i=2; i<6; ++i) {
    float len = intersectPlane(pos,dir,scene.frustrum[i]);
    if(len>0 && (len<ret || ret==0))
      ret = len;
    }
  return ret;
  }

#if defined(SSR)
// What the puddle mirrors, as far as the screen shows it; the sky otherwise. The march of water/water_reflection.frag,
// shorter: a puddle is small and mostly mirrors what stands right behind it.
vec3 reflection(vec3 orig, vec3 start, vec3 refl, vec3 sky) {
  const int   Steps  = 40;
  const float rayLen = intersectFrustum(start,refl);
  if(rayLen<=0)
    return sky;

  const vec4  dest4 = scene.viewProject*vec4(start+refl*rayLen, 1.0);
  const vec3  dest  = dest4.xyz/dest4.w;
  const float off   = interleavedGradientNoise(gl_FragCoord.xy);

  for(int i=1; i<=Steps; ++i) {
    const float t   = float(i+off)/Steps;
    const vec3  pos = mix(orig,dest,t*t);
    if(pos.z>=1.0)
      break;
    const vec2  p = pos.xy*0.5+vec2(0.5);
    if(p.x<0.0 || p.x>1.0 || p.y<0.0 || p.y>1.0)
      break;
    const float smpDepth = textureLod(depth,p,0).r;
    if(smpDepth==1.0 || smpDepth>pos.z)
      continue;

    float lo = float(i-1+off)/Steps, hi = t;
    for(int k=0; k<5; ++k) {
      const float m  = 0.5*(lo+hi);
      const vec3  pm = mix(orig,dest,m*m);
      if(textureLod(depth,pm.xy*0.5+vec2(0.5),0).r <= pm.z)
        hi = m; else
        lo = m;
      }
    const vec3  ph     = mix(orig,dest,hi*hi);
    const vec2  uv     = ph.xy*0.5+vec2(0.5);
    // Screen depth has no thickness: far behind what the screen shows, the ray passes behind it
    const float sceneZ = linearDepth(textureLod(depth,uv,0).r, scene.clipInfo);
    if(linearDepth(ph.z, scene.clipInfo) - sceneZ > 25.0 + 0.02*sceneZ)
      continue;
    const float edge = min(min(uv.x, 1.0-uv.x), min(uv.y, 1.0-uv.y));
    return mix(sky, textureLod(sceneColor,uv,0).rgb, smoothstep(0.0, 0.06, edge));
    }
  return sky;
  }
#else
vec3 reflection(vec3 orig, vec3 start, vec3 refl, vec3 sky) {
  return sky;
  }
#endif

float smithG1(float cosTheta, float alpha2) {
  return 2.0*cosTheta/(cosTheta + sqrt(alpha2 + (1.0-alpha2)*cosTheta*cosTheta));
  }

// Sunlight mirrored by a surface of the given roughness, before the Fresnel factor: GGX with Smith shadowing, as in
// water/water_reflection.frag (Walter et al., EGSR 2007, doi:10.2312/EGWR/EGSR07/195-206, eq. 33 and 34)
float sunHighlight(vec3 view, vec3 normal, float alpha) {
  const float nl = dot(normal, scene.lightDir);
  const float nv = dot(normal, -view);
  if(nl<=0.0 || nv<=0.0)
    return 0.0;
  const float alpha2 = alpha*alpha;
  const float nh     = dot(normal, normalize(scene.lightDir - view));
  const float d      = nh*nh*(alpha2-1.0) + 1.0;
  return alpha2/(M_PI*d*d) * smithG1(nl, alpha2)*smithG1(nv, alpha2)/(4.0*nv);
  }

// How much of the sun reaches this pixel
float sunVisibility(ivec2 fragCoord, vec3 albedo, vec3 normal) {
  if(push.hasSunMask>0.0)
    return texelFetch(sunMask, fragCoord, 0).r;
  // No mask with these shadows: the lit picture tells. In shadow only the light of the sky is left of what the sun
  // would give this surface
  const vec3  lum   = vec3(0.2126, 0.7152, 0.0722);
  const float nl    = max(dot(normal, scene.lightDir), 0.0);
  const float full  = dot(albedo*scene.lightColor, lum)*nl*Fd_Lambert*scene.exposure;
  const float there = dot(texelFetch(sceneColor, fragCoord, 0).rgb, lum);
  return smoothstep(0.45, 0.9, there/max(full, 1e-6));
  }

// Drops hanging on wet leaves: bright points that sit still on the plant, here and there
float leafDrops(vec3 pos, float px, float wet) {
  const float lod = 1.0 - smoothstep(0.7, 2.0, px);
  if(lod<=0.0)
    return 0.0;
  const vec3  c  = pos/3.0;
  const ivec3 i  = ivec3(floor(c));
  const uint  h  = wetHash(ivec2(i.x + i.y*1933, i.z - i.y*719));
  if(float(h & 1023u)/1023.0 > 0.07*wet)
    return 0.0;
  const vec3  at = 0.3 + 0.4*vec3(float((h>>10) & 31u), float((h>>15) & 31u), float((h>>20) & 31u))/31.0;
  return (1.0 - smoothstep(0.18, 0.36, length(fract(c) - at)))*lod;
  }

// Single grains of graupel catch the sun for a moment as the eye moves: each has a face turned its own way
float hailSparkle(vec3 pos, vec3 view, vec3 normal, float px) {
  const float lod = 1.0 - smoothstep(1.0, 3.0, px);
  if(lod<=0.0)
    return 0.0;
  const vec2  q = (pos.xz + pos.y*vec2(0.31, 0.17))/2.2;
  const ivec2 i = ivec2(floor(q));
  const uint  h = wetHash(i + ivec2(911, -377));
  const vec3  tilt  = vec3(float(h & 1023u), float((h>>10) & 1023u), float((h>>20) & 1023u))/1023.0 - 0.5;
  const vec3  face  = normalize(normal + tilt*1.4);
  const float glint = pow(max(dot(reflect(view, face), scene.lightDir), 0.0), 120.0);
  return glint*(1.0 - smoothstep(0.2, 0.5, length(fract(q) - 0.5)))*lod;
  }

void main() {
  const ivec2 fragCoord = ivec2(gl_FragCoord.xy);
  const float z         = texelFetch(depth, fragCoord, 0).r;
  const uint  code      = texelFetch(gbufNormal, fragCoord, 0).r;
  vec3        normal    = decodeNormal(code);
  const bool  plant     = isPlant(code, normal);

  // from the camera: places in the world are too large numbers to tell one pixel from the next
  const vec2  ndc  = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  pos4 = scene.viewProjectLwcInv*vec4(ndc, z, 1.0);
  const vec3  rel  = pos4.xyz/pos4.w;
  const vec3  pos  = rel + push.originLwc;
  const float dist = length(rel);
  // in any case: derivatives are taken of it
  const float minLength = max(length(dFdx(rel)), length(dFdy(rel)));

  // Bright in a texture is taken to be high, as for the relief of materials/main.frag: the water stands in the
  // joints between the stones first
  const vec3    diff = texelFetch(gbufDiffuse, fragCoord, 0).rgb;
  const Wetness w    = wetnessAt(pos, normal, dist, clamp((dot(diff, vec3(0.2126, 0.7152, 0.0722))-0.3)*4.0, -1.0, 1.0), code);
  const float px      = min(length(dFdx(rel)), length(dFdy(rel)));
  const float grains  = hailAt(pos, normal, px, code)*(1.0 - w.puddle);
  if(w.wet<=0.002 && grains<=0.002)
    discard;

  const vec3  view     = normalize(pos - scene.camPos);
  const float strength = min(scene.wetStrength, 2.0);
  const vec3  albedo   = textureAlbedo(diff);
  // a leaf has two sides, the one seen is meant
  if(plant && dot(normal, view)>0.0)
    normal = -normal;
  float       sun      = 0.0;
  if(dot(normal, scene.lightDir)>0.0 || w.puddle>0.0)
    sun = sunVisibility(fragCoord, albedo, normal)*cloudSunLocal(pos);

  vec3  color = vec3(0);
  float keep  = 1.0;

  if(w.puddle>0.0) {
    // Standing water lies level, whatever the ground under it does
    const float time  = float(scene.tickCount32 % 1000000u)*0.001;
    const vec2  slope = rainRings(pos.xz, minLength, scene.weather.x, time);
    const vec3  n     = normalize(vec3(-slope.x, 1.0, -slope.y));
    vec3        refl  = reflect(view, n);
    if(refl.y<0.02)
      refl = normalize(vec3(refl.x, 0.02, refl.z));

    const float f   = fresnel(refl, n, IorWater);
    vec3        sky = textureSkyLUT(skyLUT, vec3(0,RPlanet,0), refl, scene.sunDir)*scene.GSunIntensity;
    // Still water shows the sun as a round spot, not as a wide gleam
    sky += scene.lightColor*(sunHighlight(view, n, 0.015)*sun);
    // the sky in the wet ground goes with the night brightness, as the sky in the sea does
    sky *= scene.exposure*scene.ambientScale;
    sky += moonMirrored(refl, min(sun, 1.0))*scene.exposure;

    const vec3 mirror = reflection(vec3(ndc, z), pos, refl, sky);
    const float part  = f*w.puddle*min(strength, 1.0);
    color += mirror*WaterAlbedo*part;
    keep  -= part;
    // Seen from above water hardly mirrors, and yet the rings of the drops show: their steep flanks catch the sky
    color += sky*WaterAlbedo*(0.15*min(length(slope), 1.0)*w.puddle);
    }

  const float film = w.wet*(1.0-w.puddle)*(1.0-grains)*min(strength, 1.5);
  if(film>0.0) {
    // A film of water on a rough surface: a mirror too, but one that smears the sky and is never as bright
    // at a flat angle as still water
    const float nv   = max(dot(normal, -view), 0.0);
    // ragged leaves never make a mirror at a flat angle
    const float f    = min(0.02 + 0.98*pow(1.0-nv, 5.0), plant ? 0.2 : 1.0);
    vec3        refl = reflect(view, normal);
    // the ground does not mirror what lies below the horizon
    const float up   = smoothstep(-0.1, 0.25, refl.y);
    refl = normalize(mix(normal, refl, 0.6));
    refl = normalize(vec3(refl.x, max(refl.y, 0.05), refl.z));
    vec3 light = textureSkyLUT(skyLUT, vec3(0,RPlanet,0), refl, scene.sunDir)*(scene.GSunIntensity*0.35*up*scene.ambientScale);
    light += scene.lightColor*(sunHighlight(view, normal, plant ? 0.2 : 0.32)*sun);
    color += light*(f*film*scene.exposure);
    if(plant) {
      const float drop = leafDrops(pos, px, film);
      if(drop>0.0) {
        const vec3 sky = textureSkyLUT(skyLUT, vec3(0,RPlanet,0), vec3(0,1,0), scene.sunDir)*(scene.GSunIntensity*scene.ambientScale);
        color += (sky*0.15 + scene.lightColor*(0.05*sun))*(drop*scene.exposure);
        }
      }
    }

  if(grains>0.05 && sun>0.0)
    color += scene.lightColor*(hailSparkle(pos, view, normal, px)*grains*sun*scene.exposure);

  outColor = vec4(color, keep);
  }
