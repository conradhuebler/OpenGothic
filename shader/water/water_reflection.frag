#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_samplerless_texture_functions : enable

#include "lighting/rt/rt_common.glsl"
#include "lighting/tonemapping.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(location = 0) out vec4 outColor;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

#include "gerstner_wave.glsl"

layout(binding = 1) uniform sampler2D  sceneColor;
layout(binding = 2) uniform sampler2D  gbufDiffuse;
layout(binding = 3) uniform usampler2D gbufNormal;
layout(binding = 4) uniform sampler2D  gbufDepth;
layout(binding = 5) uniform sampler2D  zbuffer;

// 6 to 11 belong to the ray-traced scene
layout(binding = 12) uniform sampler2D skyLUT;
layout(binding = 13) uniform texture2D irradiance;
layout(binding = 14) uniform sampler2D textureSm0;
layout(binding = 15) uniform sampler2D textureSm1;

#include "lighting/shadow_sampling.glsl"

#include "water/water_haze.glsl"
#include "water/open_sea.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"
#include "water/moon_mirror.glsl"

// Set per pixel in main: whether the camera looks at this water from below
bool underWater = false;
// Set in main: the ripple turns the mirrored ray down, into the next wave. Such a ray still finds a hull or a post
// close by, but no far shore: that would be dark specks on open water
bool intoWave = false;
// Set in main: the sky along the mirrored ray without sun and moon, what far land fades into
vec3 mirrorAir = vec3(0);
#include "lighting/caustics.glsl"

#if defined(RAY_QUERY)
vec3 skyIrradiance(vec3 n) {
  const ivec3 d = ivec3(n.x>=0 ? 1 : 0, n.y>=0 ? 1 : 0, n.z>=0 ? 1 : 0);
  n = n*n;
  return texelFetch(irradiance, ivec2(0,d.x), 0).rgb * n.x +
         texelFetch(irradiance, ivec2(1,d.y), 0).rgb * n.y +
         texelFetch(irradiance, ivec2(2,d.z), 0).rgb * n.z;
  }

bool isSunBlocked(vec3 pos) {
  rayQueryEXT rayQuery;
  rayQueryInitializeEXT(rayQuery, topLevelAS, RayFlagsShadow, CM_ShadowCaster, pos, 5.0, scene.lightDir, 5000*100);
  rayQueryProceedShadow(rayQuery);
  return rayQueryGetIntersectionTypeEXT(rayQuery, true)!=gl_RayQueryCommittedIntersectionNoneEXT;
  }

// The part of the mirror the screen can not show: trace the scene and light the hit the way the ambient and sun passes do
vec3 traceReflection(vec3 start, vec3 dir, vec3 sky) {
  // Under water the haze hides everything farther than 50 m; above it the far shore is mirrored too
  const float maxDist    = underWater ? 5000.0 : (intoWave ? 2000.0 : 100000.0);

  rayQueryEXT rayQuery;
  rayQueryInitializeEXT(rayQuery, topLevelAS, gl_RayFlagsCullBackFacingTrianglesEXT | gl_RayFlagsSkipAABBEXT, CM_ShadowCaster,
                        start, 1.0, dir, maxDist);
  rayQueryProceedAlphaTest(rayQuery);
  if(rayQueryGetIntersectionTypeEXT(rayQuery, true)==gl_RayQueryCommittedIntersectionNoneEXT)
    return underWater ? waterHaze() : sky;

  const float   rayT  = rayQueryGetIntersectionTEXT(rayQuery, true);
  const HitDesc hit   = pullCommitedHitDesc(rayQuery);
  const uint    id    = hit.instanceId;
  const uvec3   index = pullTrinagleIds(id, hit.primitiveId);
  const vec3    b     = hit.baryCoord;

  const vec2 uv = b.x*pullTexcoord(id,index.x) + b.y*pullTexcoord(id,index.y) + b.z*pullTexcoord(id,index.z);
  vec3       nr = b.x*pullNormal  (id,index.x) + b.y*pullNormal  (id,index.y) + b.z*pullNormal  (id,index.z);
  nr = normalize(mat3x3(rayQueryGetIntersectionObjectToWorldEXT(rayQuery, true))*nr);

  // Coarser with distance: the full texture of a far cliff is noise in a mirror that moves
  const float lod    = clamp(log2(rayT/500.0), 0.0, 6.0);
  const vec3  albedo = textureAlbedo(textureLod(sampler2D(textures[nonuniformEXT(id)], smp), uv, lod).rgb);
  const vec3 pos    = start + dir*rayT;

  float sun = max(dot(nr, scene.lightDir), 0.0);
  if(sun>0.0 && isSunBlocked(pos + nr*2.0))
    sun = 0.0;

  const vec3 ambient = ambientLight(nr, skyIrradiance(nr))*scene.ambientScale;
  const vec3 lit     = albedo*(scene.lightColor*(sun*Fd_Lambert*cloudSunLocal(pos))*waterCaustics(pos, scene.waterLevel) + ambient)*scene.exposure;
  // Far land fades into the air, roughly as the haze does with what is seen directly
  return underWater ? waterFog(lit, rayT) : mix(mirrorAir, lit, exp(-rayT/30000.0));
  }
#endif

// What a mirror ray shows when the screen has nothing for it
vec3 reflectionMiss(vec3 start, vec3 refl, vec3 sky) {
#if defined(RAY_QUERY)
  return traceReflection(start, refl, sky);
#else
  return sky;
#endif
  }

float intersectPlane(const vec3 pos, const vec3 dir, const vec4 plane) {
  float dist = dot(vec4(pos,1.0), plane);
  float step = -dot(plane.xyz,dir);
  if(abs(step)<=0.0)
    return 0;
  return dist/step;
  }

float intersectFrustum(const vec3 pos, const vec3 dir) {
  float ret = 0;
  for(int i=0; i<6; ++i) {
    // skip left and right planes to hide some SSR artifacts
    if(i==0 || i==1)
      continue;
    float len = intersectPlane(pos,dir,scene.frustrum[i]);
    if(len>0 && (len<ret || ret==0))
      ret = len;
    }
  return ret;
  }

vec3 sunBloom(vec3 refl) {
  const float sunSolidAngle  = 0.53*M_PI/180.0;
  const float minSunCosTheta = cos(sunSolidAngle);

  float cosTheta = dot(refl, scene.sunDir);
  if(cosTheta >= minSunCosTheta)
    return vec3(1.0);
  float offset = minSunCosTheta - cosTheta;
  float gaussianBloom = exp(-offset*50000.0)*0.5;
  float invBloom = 1.0/(0.02 + offset*300.0)*0.01;
  return vec3(gaussianBloom+invBloom);
  }

float smithG1(float cosTheta, float alpha2) {
  return 2.0*cosTheta/(cosTheta + sqrt(alpha2 + (1.0-alpha2)*cosTheta*cosTheta));
  }

// Sunlight mirrored by the ripples, before the Fresnel factor. GGX distribution and Smith shadowing: Walter et al.,
// "Microfacet Models for Refraction through Rough Surfaces", EGSR 2007, doi:10.2312/EGWR/EGSR07/195-206 (eq. 33, 34).
// The ripples a pixel can not show widen the highlight (alpha^2 is twice their mean square slope, as for Beckmann):
// that is what stretches the glitter into a path toward the horizon.
vec3 sunGlitter(vec3 pos, vec3 view, vec3 normal, float visible) {
  const vec3  light = scene.lightDir;
  const float nl    = dot(normal, light);
  const float nv    = dot(normal, -view);
  if(nl<=0.0 || nv<=0.0)
    return vec3(0);

  // the size of the pixel on the water from its ray, for the same reason as the ray itself (main)
  const float minLength = distance(pos, scene.camPos)*max(length(dFdx(view)), length(dFdy(view)))/max(abs(view.y), 0.002);
  // The sun is a disc and the surface is never perfectly smooth: on still water this shows as a round spot
  const float alpha2    = 0.015*0.015 + 2.0*rippleRoughness(minLength, scene.waterRipples);

  const float nh = dot(normal, normalize(light - view));
  const float d  = nh*nh*(alpha2-1.0) + 1.0;
  const float D  = alpha2/(M_PI*d*d);
  const float G  = smithG1(nl, alpha2)*smithG1(nv, alpha2);

  return scene.lightColor*(D*G/(4.0*nv) * visible * scene.waterRipples);
  }

// How much of the direct light reaches this place of the water: none behind a mountain or in the shadow of a cloud
float lightVisible(vec3 pos, vec3 normal) {
  // far water gets no shadow of land: seen flat, the shadows stood in the glitter in blocks
  const float far = smoothstep(3000.0, 6000.0, distance(pos.xz, scene.camPos.xz));
  if(far>=1.0)
    return cloudSunLocal(pos);
#if defined(RAY_QUERY)
  const float shadow = isSunBlocked(pos + normal*2.0) ? 0.0 : 1.0;
#else
  // Reads as lit when the shadows are not made with shadow maps
  const float shadow = calcShadow(vec4(pos,1), 0, scene, textureSm0, textureSm1);
#endif
  return mix(shadow, 1.0, far) * cloudSunLocal(pos);
  }

vec3 ssr(vec3 orig, vec3 start, vec3 refl, const float depth, vec3 sky) {
#if defined(RAY_QUERY)
  const bool  traced        = true;
#else
  const bool  traced        = false;
#endif
  const int   SSR_STEPS     = 64;
  const int   SSR_OCCLUSION = 50;
  const float ZBias         = 0.0;

  const float rayLen = intersectFrustum(start,refl);
  // return vec3(rayLen*0.01);
  if(rayLen<=0)
    return reflectionMiss(start, refl, sky);

  const vec4  dest4 = scene.viewProject*vec4(start+refl*rayLen, 1.0);
  const vec3  dest  = dest4.xyz/dest4.w;
  const float off   = interleavedGradientNoise(gl_FragCoord.xy);

  vec2  uv       = orig.xy*0.5+vec2(0.5);
  vec2  uvAlt    = uv;
  bool  found    = false;
  int   occluded = 0;
  float hitLen   = 0;
  // The first thing the ray passed behind, a better guess than the sky when nothing is found after it
  vec2  uvBehind = vec2(-1);

  for(int i=1; i<=SSR_STEPS; ++i) {
    const float t   = (float(i+off)/SSR_STEPS);
    const vec3  pos = mix(orig,dest,t*t);
    if(pos.z>=1.0)
      break;

    const vec2  p        = pos.xy*0.5+vec2(0.5);
    // Past the edge of the screen there is nothing to read: the last row of pixels stretched over the water tears
    // the mirror apart. Without rays that is still better than a hole in it, above the water
    if((traced || underWater) && (p.x<0.0 || p.x>1.0 || p.y<0.0 || p.y>1.0))
      break;
    const float smpDepth = textureLod(zbuffer,p,0).r + ZBias;
    if(smpDepth==1.0)
      continue;

    if(smpDepth > pos.z)
      continue; // futher away, than expected

    vec4  hit4   = scene.viewProjectInv*vec4(pos.xy,smpDepth,1.0);
    vec3  hit    = /*normalize*/(hit4.xyz/hit4.w - start);
    float angCos = dot(hit,refl);

    if(angCos<0.0) {
      // screen-space data is occluded
      occluded++;
      uvAlt = p;
      continue;
      }

    // Bisect between the last step in front of the scene and this one: coarse steps leave stairs and stripes in the reflection
    float lo = float(i-1+off)/SSR_STEPS, hi = t;
    for(int k=0; k<6; ++k) {
      const float m  = 0.5*(lo+hi);
      const vec3  pm = mix(orig,dest,m*m);
      if(textureLod(zbuffer,pm.xy*0.5+vec2(0.5),0).r + ZBias <= pm.z)
        hi = m; else
        lo = m;
      }
    const vec3 ph = mix(orig,dest,hi*hi);

    // Screen depth has no thickness: far behind what the screen shows, the ray passes behind it, as over a lily pad lying on the water
    const float sceneZ = linearDepth(textureLod(zbuffer,ph.xy*0.5+vec2(0.5),0).r + ZBias, scene.clipInfo);
    if(linearDepth(ph.z, scene.clipInfo) - sceneZ > 25.0 + 0.02*sceneZ) {
      if(uvBehind.x<0.0)
        uvBehind = ph.xy*0.5+vec2(0.5);
      continue;
      }

    uv     = ph.xy*0.5+vec2(0.5);
    found  = true;
    hitLen = length(hit);
    break;
    }

  // return sky;
  // Under water the miss goes to the traced or hazy fallback instead
  if(!found && uvBehind.x>=0.0 && !underWater) {
#if defined(RAY_QUERY)
    // Behind it is what the ray really hits, often the shore under the lily pads
    return traceReflection(start, refl, sky);
#else
    uv    = uvBehind;
    found = true;
#endif
    }
  if(!found)
    uv = uvAlt;

  // The colour read is that of the scene without its water: a ray that hits water, as the back of the next wave, would
  // show the dark ground under it, in flat black flecks. Water mirrored in water is little else than the sky
  if(found && !underWater && isGBufWater(textureLod(gbufDiffuse,uv,0).a))
    return reflectionMiss(start, refl, sky);

  const vec3  reflection = textureLod(sceneColor,uv,0).rgb;
  const float edge       = (traced || underWater) ? min(min(uv.x, 1.0-uv.x), min(uv.y, 1.0-uv.y)) : uv.y;
  const float att        = smoothstep(0, underWater ? 0.04 : (traced ? 0.06 : 0.1), edge);

  if(found) {
    // From below the mirrored ray runs through water too
    const vec3 c = underWater ? waterFog(reflection, hitLen) : reflection;
    if(att>=1.0)
      return c;
    return mix(reflectionMiss(start, refl, sky),c,att);
    }

  // Shoreline occlusion only makes sense above the water, and a ray finds what is there instead of guessing
  if(occluded>SSR_OCCLUSION && !underWater && !traced) {
    const float z  = texelFetch(zbuffer, ivec2(gl_FragCoord.xy), 0).r;

    const vec3 zs = projectiveUnproject(scene.projectInv, vec3(orig.xy, z    ));
    const vec3 zb = projectiveUnproject(scene.projectInv, vec3(orig.xy, depth));

    float h = length(zs - zb)*0.1;
    // float h = 1;
    h = 0.1 + 0.9*smoothstep(0, 0.25, h*0.005);
    return sky*h;
    //return vec3(h);
    }

  return reflectionMiss(start, refl, sky);
  }

#if defined(SSR)
vec3 reflection(vec3 orig, vec3 start, vec3 refl, const float depth, vec3 sky) {
  return ssr(orig,start,refl,depth,sky);
  }
#else
vec3 reflection(vec3 orig, vec3 start, vec3 refl, const float depth, vec3 sky) {
  return sky;
  }
#endif

// Far water shows no single ray of the sky: the waves a pixel holds tilt the mirror by some degrees to all sides.
// With an open sea the water reaches to the horizon, where single rays of the coarse sky picture came out as dark
// patches and blocks
vec3 roughSky(vec3 refl) {
  const vec2  flat2 = normalize(refl.xz + vec2(1e-5, 0));
  const vec2  side  = vec2(-flat2.y, flat2.x);
  const float len   = length(refl.xz);
  vec3 sum = vec3(0);
  for(int i=0; i<12; ++i) {
    const float a   = float(i)*2.4; // golden angle
    const float r   = sqrt((float(i)+0.5)/12.0);
    const vec2  xz  = flat2*len + side*(0.09*r*cos(a));
    const vec3  dir = normalize(vec3(xz.x, max(refl.y + 0.06 + 0.07*r*sin(a), 0.01), xz.y));
    sum += textureSkyLUT(skyLUT, vec3(0,RPlanet,0), dir, scene.sunDir);
    }
  return sum/12.0;
  }

void main() {
  const vec2  fragCoord = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  diff      = texelFetch(gbufDiffuse, ivec2(gl_FragCoord.xy), 0);

  if(!isGBufWater(diff.a))
    discard;


  const float depth   = texelFetch (gbufDepth,  ivec2(gl_FragCoord.xy), 0).r;
  const vec3  normal  = normalFetch(gbufNormal, ivec2(gl_FragCoord.xy));

  const vec4  start4  = scene.viewProjectInv*vec4(fragCoord.x, fragCoord.y, depth, 1.0);
  const vec3  start   = start4.xyz/start4.w;

  const vec4  scr     = vec4(fragCoord.x, fragCoord.y, depth, 1.0);
  const vec3  camPos  = scene.camPos;

  // Per pixel: with the camera in the surface, one screen shows the water from both sides
  // From where the pixel's view starts on the near plane, as in the water shader
  const vec4 nearPos = scene.viewProjectInv*vec4(fragCoord.x, fragCoord.y, 0.0, 1.0);
  underWater = nearPos.y/nearPos.w < start.y;
  // A crest higher than the eye is still seen from above. Over or in water the surface at the eye says which side
  // the eye is on; elsewhere the slope of the wave has to do
  if(underWater) {
    if(scene.waterLevel>-1e8)
      underWater = nearPlaneAboveWater(gl_FragCoord.xy, scene.waterLevel)<0.0; else
      underWater = dot(start - nearPos.xyz/nearPos.w, normal.y<0.0 ? -normal : normal)>0.0;
    }
  const float ior     = (underWater ? IorAir : IorWater);

  // The ray of the pixel, not the way to the place out of the depth buffer: far off that place is steps beside the ray,
  // and the sharp glitter of the sun stood there in black blocks
  const vec4  ray     = scene.viewProjectLwcInv*vec4(fragCoord.x, fragCoord.y, 1.0, 1.0);
  const vec3  view    = normalize(ray.xyz/ray.w);
        vec3  refl    = reflect(view, normal);
  // before the ray is bent up: the share the water shader left for it (main.frag, open_sea.frag)
  const float share   = underWater ? 0.0 : fresnel(refl,normal,ior);
  if(refl.y<0 && !underWater) {
    intoWave = true;
    refl.y = 0;
    refl   = normalize(refl);
    }

  // Open sea past the far plane has its depth held just before it (open_sea.frag): the highlight needs the real place
  vec3 spot = start;
  if(scene.openSea.x>0.0 && depth>=OpenSeaFarDepth && view.y<0.0)
    spot = camPos + view*((scene.openSea.y-camPos.y)/view.y);

  // From below, total internal reflection depends on the incoming view ray
  const float f = underWater ? 1.0-underwaterWindow(view,normal) : share;
  if(f<=0.0001)
    discard;

  // Rays that find nothing on screen mirror open water, which fades to the haze like any distant water
  vec3 sky = waterHaze();
  if(!underWater) {
    sky = vec3(0);
    float visible = lightVisible(start, normal);
    // Over kilometers of open sea the shadows of the clouds cut hard holes into the sheen of the sun
    if(scene.openSea.x>0.0)
      visible = mix(visible, 1.0, smoothstep(60000.0, 250000.0, length(spot.xz - camPos.xz)));
    vec3 mirrored = textureSkyLUT(skyLUT, vec3(0,RPlanet,0), refl, scene.sunDir);
    if(scene.openSea.x>0.0) {
      const float far = smoothstep(20000.0, 120000.0, length(spot.xz - camPos.xz));
      if(far>0.0)
        mirrored = mix(mirrored, roughSky(refl), far);
      }
    sky += mirrored * scene.GSunIntensity;
    // by night the water mirrors the sky no brighter than the player wants the night
    const float night = mix(1.0, clamp(scene.ambientScale, 0.0, 1.0), scene.isNight);
    mirrorAir = sky*scene.exposure*night;
    if(scene.waterRipples>0.0)
      sky += sunGlitter(spot, view, normal, visible)*smoothstep(0.0, 0.04, scene.lightDir.y);
    else
      sky += sunBloom(refl) * scene.sunColor * min(visible, 1.0)*smoothstep(-0.005, 0.03, scene.sunDir.y);
    sky *= scene.exposure;
    // The moon is a thing of its own
    sky *= night;
    sky += moonMirrored(refl, min(visible, 1.0))*scene.exposure;
    }

  // Total internal reflection loses nothing, only a reflection above the water takes the water's tint
  vec3 r = reflection(scr.xyz/scr.w,start,refl,depth,sky) * (underWater ? vec3(1) : WaterAlbedo) * f;
  // Foam is rough, it covers the mirror
  r *= 1.0 - diff.r;
  // vec3  r = reflection(scr,start,refl,depth,sky);

  outColor = vec4(r, 0.0);
  //outColor = vec4(sky, 0.0);
  //outColor = vec4(normal, 0.0);
  }
