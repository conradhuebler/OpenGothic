#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#if defined(VIRTUAL_SHADOW)
#include "virtual_shadow/vsm_common.glsl"
#endif

#if defined(WATER)
#define COAST_MAP
#endif
#include "materials_common.glsl"
#include "water/gerstner_wave.glsl"
#include "lighting/shadow_sampling.glsl"
#include "lighting/tonemapping.glsl"
#include "lighting/ambient.glsl"

#if defined(MAT_UV) && !defined(SIMPLE_MAT) && !defined(WATER) && !defined(GHOST) && (MESH_TYPE!=T_PFX)
#define CAMERA_OBSTRUCTION_FADE
#include "camera_obstruction.glsl"
#endif

#if defined(MAT_VARYINGS)
layout(location = 0) in flat uint bucketId;
#if defined(FLAT_VARYINGS)
#if defined(MAT_UV)
layout(location = 1) in vec2 shUvInp;
#endif
#if defined(MAT_NORMAL)
layout(location = 2) in vec3 shNormalInp;
#endif
#if defined(MAT_POSITION)
layout(location = 3) in vec3 shPosInp;
#endif
#if defined(MAT_COLOR) && defined(MAT_POSITION)
layout(location = 4) in vec4 shColorInp;
#elif defined(MAT_COLOR)
layout(location = 3) in vec4 shColorInp;
#endif
Varyings shInp;
#else
layout(location = 1) in Varyings  shInp;
#endif
#endif

#if defined(VIRTUAL_SHADOW)
layout(location = 3) in flat uint vsmMipId;
#endif

#if DEBUG_DRAW
layout(location = DEBUG_DRAW_LOC) in flat uint debugId;
#endif

#if defined(GBUFFER)
layout(location = 0) out vec4 outDiffuse;
layout(location = 1) out uint outNormal;
#if defined(MOTION_VECTORS)
layout(location = 2) out vec2 outVelocity;
#endif
#elif defined(WATER)
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outDiffuse;
layout(location = 2) out uint outNormal;
#elif !defined(DEPTH_ONLY)
layout(location = 0) out vec4 outColor;
#endif

#if defined(VIRTUAL_SHADOW)
layout(push_constant, std430) uniform Push {
  uint commandId;
  } push;
#endif

#if defined(WATER) || defined(GHOST)
float unproject(float depth) {
  mat4 projInv = scene.projectInv;
  vec4 o;
  o.z = depth * projInv[2][2] + projInv[3][2];
  o.w = depth * projInv[2][3] + projInv[3][3];
  return o.z/o.w;
  }
#endif

bool isFlat() {
#if defined(GBUFFER) && defined(FLAT_NORMAL)
  {
    vec3 pos   = shInp.pos;
    vec3 dx    = dFdx(pos);
    vec3 dy    = dFdy(pos);
    vec3 flatN = (cross(dx,dy));
    if(dot(normalize(flatN),scene.lightDir)<=0.01)
      return true;
  }
#endif
  return false;
  }

float encodeHintBits() {
  const int flt  = (isFlat() ? 1 : 0) << 1;
#if defined(ATEST)
  const int atst = (1) << 2;
#else
  const int atst = (0) << 2;
#endif

#if defined(WATER)
  const int water = (gl_FrontFacing) ? 0 : (1 << 3);
#elif defined(LVL_OBJECT)
  // const int water = (bucket.envMapping>0.01 ? 1 : 0) << 3;
  const int water = (0) << 3;
#else
  const int water = (0) << 3;
#endif

  return float(flt | atst | water)/255.0;
  }

#if defined(GBUFFER)
vec3 flatNormal() {
#if defined(FLAT_NORMAL)
  vec3 pos   = shInp.pos;
  vec3 dx    = dFdx(pos);
  vec3 dy    = dFdy(pos);
  return normalize(cross(dx,dy));
#else
  return shInp.normal;
#endif
  }
#endif

#if defined(FORWARD)
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"

float lambert(const vec3 normal) {
  return clamp(dot(scene.lightDir,normal), 0.0, 1.0);
  }

float henyeyGreenstein(float cosTheta, float g) {
  //g = clamp(g, -0.99, 0.99);
  float g2 = g * g;
  float denom = 1.0 + g2 - 2.0 * g * cosTheta;
  return (1.0 - g2) / (4.0 * M_PI * pow(denom, 1.5));
  }

vec3 diffuseLight(float a) {
  vec3  norm   = normalize(shInp.normal);
#if (MESH_TYPE==T_PFX)
  vec3  view   = normalize(shInp.pos - scene.camPos);
  float light  = henyeyGreenstein(-dot(view,scene.lightDir), a*0.63);
#else
  float light  = lambert(norm);
#endif
  float shadow = calcShadow(vec4(shInp.pos,1), 0, scene, textureSm0, textureSm1);
  shadow *= cloudSunLocal(shInp.pos);

  vec3  lcolor  = scene.lightColor * light * shadow;
  vec3  ambient = scene.ambient + ambientNight(norm);
  vec3  sky     = vec3(0); // TODO: irradiance

  // Twice the ambient stands in for the light of the sky by day. By night that made webs and other thin things glow
  // next to the ground, which has it once and follows the night brightness of the player
  vec3  light3  = lcolor + (ambient + ambient*(1.0 - scene.isNight))*scene.ambientScale;

  // [PATCHES] darkCaves: neither sky nor sun reach underground, and this pass has no roof over each place to ask, so
  // the eye decides as for the haze. Without it webs shone in a black cave
  const float keep = 1.0 - scene.caveDark;
  return light3*keep + ambientLeast(vec3(1), norm, 1.0)*(1.0-keep);
  }

vec4 dbgLambert() {
  vec3  norm = normalize(shInp.normal);
  float l    = lambert(norm);
  return vec4(l,l,l,1.0);
  }
#endif

#if defined(MAT_UV)
// coordinate of the texture, with its animation
vec2 textureUv() {
#if !defined(SIMPLE_MAT)
#if (MESH_TYPE!=T_PFX)
  ivec2 texAniMapDirPeriod = bucket[bucketId].texAniMapDirPeriod;
#else
  ivec2 texAniMapDirPeriod = ivec2(0);
#endif
  vec2 texAnim = vec2(0);
  {
    // FIXME: this not suppose to run for every-single material
    if(texAniMapDirPeriod.x!=0) {
      uint fract = scene.tickCount32 % abs(texAniMapDirPeriod.x);
      texAnim.x  = float(fract)/float(texAniMapDirPeriod.x);
      }
    if(texAniMapDirPeriod.y!=0) {
      uint fract = scene.tickCount32 % abs(texAniMapDirPeriod.y);
      texAnim.y  = float(fract)/float(texAniMapDirPeriod.y);
      }
  }
  return shInp.uv + texAnim;
#else
  return shInp.uv;
#endif
  }

#if defined(GBUFFER) && defined(MAT_UV) && !defined(ATEST) && (MESH_TYPE!=T_PFX)
#define SMOOTH_TEXTURES
#endif

#if defined(GBUFFER) && defined(MAT_UV) && !defined(ATEST) && (MESH_TYPE!=T_PFX)
// 0 where a texel covers at most a pixel, up to 1 from two pixels on, along the axis magnified most
float magnification(vec2 uv, vec2 size) {
  const float rho = min(length(dFdx(uv)*size), length(dFdy(uv)*size));
  return 1.0 - smoothstep(0.5, 1.0, rho);
  }
#endif

#if defined(SMOOTH_TEXTURES)
// Cubic B-spline filtering from four bilinear taps: C. Sigg, M. Hadwiger, "Fast Third-Order Texture Filtering",
// GPU Gems 2, chapter 20, 2005. The gradients of the surface keep mip level and anisotropy of the plain lookup.
vec4 textureBSpline(uint tId, vec2 uv, vec2 size, vec2 dx, vec2 dy) {
  const vec2 st  = uv*size - vec2(0.5);
  const vec2 i   = floor(st);
  const vec2 f   = st - i;
  const vec2 f2  = f*f;
  const vec2 f3  = f2*f;
  const vec2 w0  = (vec2(1.0) - 3.0*f + 3.0*f2 - f3)/6.0;
  const vec2 w1  = (vec2(4.0) - 6.0*f2 + 3.0*f3)/6.0;
  const vec2 w3  = f3/6.0;
  const vec2 g0  = w0 + w1;
  const vec2 g1  = vec2(1.0) - g0;
  const vec2 p0  = (i - vec2(0.5) + w1/g0)/size;
  const vec2 p1  = (i + vec2(1.5) + w3/g1)/size;

#if defined(BINDLESS)
  nonuniformEXT uint id = tId;
#else
  const         uint id = 0;
#endif
  const vec4 a = textureGrad(sampler2D(textureMain[id], samplerMain), vec2(p0.x, p0.y), dx, dy);
  const vec4 b = textureGrad(sampler2D(textureMain[id], samplerMain), vec2(p1.x, p0.y), dx, dy);
  const vec4 c = textureGrad(sampler2D(textureMain[id], samplerMain), vec2(p0.x, p1.y), dx, dy);
  const vec4 d = textureGrad(sampler2D(textureMain[id], samplerMain), vec2(p1.x, p1.y), dx, dy);
  return mix(mix(d, c, g0.x), mix(b, a, g0.x), g0.y);
  }

float grainHash(ivec2 p) {
  uint h = uint(p.x)*0x8da6b343u ^ uint(p.y)*0xd8163841u;
  h = (h ^ (h>>13u))*0x5bd1e995u;
  return float(h>>8u)/float(0xffffffu);
  }

// value noise in -1..1, repeating with the texture
float grainNoise(vec2 p, ivec2 period) {
  const vec2  i  = floor(p);
  const vec2  f  = p - i;
  const vec2  s  = f*f*(3.0 - 2.0*f);
  const ivec2 a  = ivec2(mod(i,      vec2(period)));
  const ivec2 b  = ivec2(mod(i+1.0,  vec2(period)));
  return mix(mix(grainHash(a),               grainHash(ivec2(b.x,a.y)), s.x),
             mix(grainHash(ivec2(a.x,b.y)),  grainHash(b),              s.x), s.y)*2.0 - 1.0;
  }

// Brightness of a detail finer than the texels, which the texture does not have. Each octave comes in only where its
// cells are a few pixels wide, so it does not flicker.
float textureGrain(vec2 uv, vec2 size, float rho) {
  float ret = 0.0;
  for(int i=0; i<2; ++i) {
    const float freq = i==0 ? 1.0 : 3.0; // cells per texel
    const float amp  = i==0 ? 0.11 : 0.08;
    const float see  = smoothstep(2.0, 6.0, 1.0/max(rho*freq, 1e-6));
    if(see>0.0)
      ret += amp*see*grainNoise(uv*size*freq, ivec2(size*freq));
    }
  return 1.0 + ret;
  }
#endif

vec4 diffuseTex() {
#if !defined(SIMPLE_MAT) && (MESH_TYPE!=T_PFX)
  float alphaWeight = bucket[bucketId].alphaWeight;
#else
  float alphaWeight = 1;
#endif
  const vec2 uv = textureUv();

#if defined(BINDLESS)
  nonuniformEXT uint tId = bucketId;
#else
  const         uint tId = 0;
#endif

  vec4 tex = texture(sampler2D(textureMain[tId], samplerMain), uv, scene.mipBias);

#if defined(SMOOTH_TEXTURES)
  // walls and ground: not on characters and animals, where the grain would be dirt on the skin
  if(scene.smoothTextures>0.0 && (bucket[bucketId].flags&(BK_SKIN|BK_MORPH))==0u) {
    const vec2  size = vec2(textureSize(sampler2D(textureMain[tId], samplerMain), 0));
    const float mag  = magnification(uv, size);
    const vec2  dx   = dFdx(uv), dy = dFdy(uv); // outside of the branch, which not all pixels of a quad take
    if(mag>0.0) {
      const float rho = min(length(dx*size), length(dy*size));
      tex      = mix(tex, textureBSpline(bucketId, uv, size, dx, dy), mag);
      tex.rgb *= textureGrain(uv, size, rho);
      }
    }
#endif

#if !defined(SIMPLE_MAT)
  tex.a *= alphaWeight;
#endif

  // return vec4(1,1,1, tex.a);
  return tex;
  }
#endif

#if defined(GBUFFER) && defined(MAT_UV) && !defined(ATEST) && (MESH_TYPE!=T_PFX)
#define BUMP_MAPPING
float bumpHeight(vec2 uv) {
#if defined(BINDLESS)
  nonuniformEXT uint tId = bucketId;
#else
  const         uint tId = 0;
#endif
  return dot(texture(sampler2D(textureMain[tId], samplerMain), uv, scene.mipBias).rgb, vec3(0.2126, 0.7152, 0.0722));
  }

// inside of branches, where the gradients must be given
float bumpHeight(vec2 uv, vec2 dx, vec2 dy) {
#if defined(BINDLESS)
  nonuniformEXT uint tId = bucketId;
#else
  const         uint tId = 0;
#endif
  return dot(textureGrad(sampler2D(textureMain[tId], samplerMain), uv, dx, dy).rgb, vec3(0.2126, 0.7152, 0.0722));
  }

// Relief for textures that come without a normal map: the brightness of the texture stands in for its height,
// dark is deep. Perturbs the normal from screen-space derivatives, no tangents needed: Mikkelsen, "Bump Mapping
// Unparametrized Surfaces on the GPU", Journal of Graphics, GPU, and Game Tools 15(1), 2010,
// doi:10.1080/2151237X.2010.10390651 (listing 1 with the forward differences of listing 2).
vec3 bumpNormal(vec3 normal, float height0) {
  const vec2 ndc  = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4 pos4 = scene.viewProjectInv*vec4(ndc, gl_FragCoord.z, 1.0);
  const vec3 pos  = pos4.xyz/pos4.w;

  const vec3 sigmaS = dFdx(pos);
  const vec3 sigmaT = dFdy(pos);
  const vec2 uvS    = dFdx(shInp.uv);
  const vec2 uvT    = dFdy(shInp.uv);

  // The relief is as deep as a share of the texture's size on the surface, whatever the density of its texels
  const float cmPerUv = length(sigmaS)/max(length(uvS), 1e-6);
  // A texture stretched over meters of rock (a texel of many cm, on the mountains of CoM) has no relief in its
  // brightness: lit under a low sun it showed waves and a weave of dots from the steps of the magnified texture
#if defined(BINDLESS)
  nonuniformEXT uint sizeId = bucketId;
#else
  const         uint sizeId = 0;
#endif
  const vec2  texels  = vec2(textureSize(sampler2D(textureMain[sizeId], samplerMain), 0));
  const float cmTexel = (length(sigmaS)+length(sigmaT))/max(length(uvS*texels)+length(uvT*texels), 1e-6);
  const float depth   = 0.012*scene.bumpMapping*cmPerUv*(1.0 - smoothstep(6.0, 18.0, cmTexel));
  float dBs           = (bumpHeight(shInp.uv + uvS) - height0)*depth;
  float dBt           = (bumpHeight(shInp.uv + uvT) - height0)*depth;
  // Magnified, the differences from one pixel to the next are the slope of one texel interval, the same up to the next
  // texel and then another: the light shows hard edged blocks. Differences over the two neighbouring texels change
  // without a jump.
  if(scene.smoothTextures>0.0) {
#if defined(BINDLESS)
    nonuniformEXT uint tId = bucketId;
#else
    const         uint tId = 0;
#endif
    const vec2  size = vec2(textureSize(sampler2D(textureMain[tId], samplerMain), 0));
    const float mag  = magnification(shInp.uv, size);
    if(mag>0.0) {
      const vec2 e    = vec2(1.0)/size;
      const vec2 du   = vec2(e.x, 0), dv = vec2(0, e.y);
      const vec2 grad = vec2(bumpHeight(shInp.uv+du, uvS, uvT) - bumpHeight(shInp.uv-du, uvS, uvT),
                             bumpHeight(shInp.uv+dv, uvS, uvT) - bumpHeight(shInp.uv-dv, uvS, uvT))*(0.5*size);
      // and calmer: from so close, the full depth turns the block noise of the compressed texture into ridges
      dBs = mix(dBs, dot(grad, uvS)*depth*0.6, mag);
      dBt = mix(dBt, dot(grad, uvT)*depth*0.6, mag);
      }
    }

  const vec3  r1   = cross(sigmaT, normal);
  const vec3  r2   = cross(normal, sigmaS);
  const float det  = dot(sigmaS, r1);
  const vec3  grad = sign(det)*(dBs*r1 + dBt*r2);
  return normalize(abs(det)*normal - grad);
  }
#endif

#if defined(GBUFFER) && defined(MAT_UV) && (MESH_TYPE!=T_PFX)
#define NORMAL_MAPPING
layout(binding = L_Normal) uniform texture2D textureNormal[];

// Normal map of a texture pack, in the frame of the texture coordinates. The frame comes from screen-space
// derivatives, so meshes need no tangents, also with mirrored coordinates and skinning: C. Schueler, "Followup:
// Normal Mapping Without Precomputed Tangents", 2013, http://www.thetenthplanet.de/archives/1180
vec3 mappedNormal(vec3 normal) {
#if defined(BINDLESS)
  nonuniformEXT uint tId = bucketId;
#else
  const         uint tId = 0;
#endif
  vec2 xy = texture(sampler2D(textureNormal[tId], samplerMain), textureUv(), scene.mipBias).rg*2.0 - vec2(1.0);
  if((bucket[bucketId].flags&BK_NORMAL_GL)!=0u)
    xy.y = -xy.y;
  // z from x and y: two-channel maps (BC5) have nothing else
  const float z = sqrt(max(1.0-dot(xy,xy), 0.0));
  xy *= scene.normalMapStrength;

  const vec2 ndc  = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4 pos4 = scene.viewProjectInv*vec4(ndc, gl_FragCoord.z, 1.0);
  const vec3 pos  = pos4.xyz/pos4.w;

  const vec3 sigmaS = dFdx(pos);
  const vec3 sigmaT = dFdy(pos);
  const vec2 uvS    = dFdx(shInp.uv);
  const vec2 uvT    = dFdy(shInp.uv);

  const vec3  r1  = cross(sigmaT, normal);
  const vec3  r2  = cross(normal, sigmaS);
  const float det = dot(sigmaS, r1);
  const vec3  t   = r1*uvS.x + r2*uvT.x;
  const vec3  b   = r1*uvS.y + r2*uvT.y;
  const float lt  = dot(t,t);
  const float lb  = dot(b,b);
  if(lt<=0.0 || lb<=0.0)
    return normal;
  const float s = sign(det);
  return normalize(t*(s*xy.x*inversesqrt(lt)) + b*(s*xy.y*inversesqrt(lb)) + normal*z);
  }
#endif

#if defined(GBUFFER) && defined(MOTION_VECTORS)
// Screen motion since the previous frame in NDC, without jitter
vec2 motionVector() {
  const vec2 ndc = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
#if defined(MAT_PREV_CLIP)
  const vec4 prev = shInp.prevClip;
#elif defined(MAT_POSITION)
  const vec4 prev = scene.viewProjectPrev*vec4(shInp.pos,1.0);
#else
  const vec4 wpos = scene.viewProjectInv*vec4(ndc, gl_FragCoord.z, 1.0);
  const vec4 prev = scene.viewProjectPrev*vec4(wpos.xyz/wpos.w, 1.0);
#endif
  return (ndc - scene.jitter) - prev.xy/prev.w;
  }
#endif

#if defined(GBUFFER)
// for the wet and the white of the weather (lighting/wetness.glsl)
uint surfaceBits() {
  uint ret = 0;
#if defined(ATEST)
  ret |= SurfaceCutout;
#endif
#if MESH_TYPE==T_SKINING || MESH_TYPE==T_MORPH
  ret |= SurfaceBody;
#endif
#if defined(MAT_VARYINGS) && (MESH_TYPE!=T_PFX)
  if((bucket[bucketId].flags&BK_SNOW)!=0u)
    ret |= SurfaceSnow;
  // weapons and other things on a character
  if((bucket[bucketId].flags&BK_BODY)!=0u)
    ret |= SurfaceBody;
#endif
  return ret;
  }

void mainGBuffer(vec4 t) {
  outDiffuse.rgb = t.rgb;
  outDiffuse.a   = encodeHintBits();
#if defined(NORMAL_MAPPING)
  // a normal map of its own goes before the relief guessed from the brightness
  if(scene.normalMapStrength>0.0 && (bucket[bucketId].flags&BK_NORMAL_MAP)!=0u)
    outNormal    = encodeNormal(mappedNormal(normalize(shInp.normal))); else
#endif
#if defined(BUMP_MAPPING)
  if(scene.bumpMapping>0.0)
    outNormal    = encodeNormal(bumpNormal(normalize(shInp.normal), dot(t.rgb, vec3(0.2126, 0.7152, 0.0722)))); else
    outNormal    = encodeNormal(shInp.normal);
#else
  outNormal      = encodeNormal(shInp.normal);
#endif
  outNormal      = (outNormal & ~SurfaceBits) | surfaceBits();
#if defined(MOTION_VECTORS)
  outVelocity    = encodeVelocity(motionVector());
#endif
  // outNormal      = vec4(flatNormal()*0.5 + vec3(0.5), 1.0);
#if DEBUG_DRAW
  outDiffuse.rgb *= debugColor(debugId);
#endif
  }
#endif

#if defined(FORWARD)
void mainForward(vec4 t) {
  vec3  color = t.rgb;
  float alpha = t.a;

#if defined(ATEST)
  alpha = (alpha-0.5)*2.0;
#endif

  color = textureAlbedo(color.rgb);
  color *= diffuseLight(alpha);
  color *= scene.exposure;

  outColor = vec4(color,alpha);
  }
#endif

#if defined(EMISSIVE)
void mainEmissive(vec4 t) {
  vec3 color = textureEmmisive(t.rgb);
  outColor = vec4(color,t.a);
  }
#endif

#if defined(GHOST)
void mainGhost(vec4 t) {
  vec3  color  = textureAlbedo(t.rgb) * 5.0;
  vec3  normal = normalize(shInp.normal);

  normal = (scene.viewProject*vec4(normal,0.0)).xyz;

  vec2  fragCoord = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  fragCoord += normal.xy * 0.01;

  vec4 back = textureLod(sceneColor, (fragCoord*0.5+0.5), 0);

  outColor = vec4(mix(back.rgb * color, back.rgb, vec3(0.6)), t.a);
  }
#endif

#if defined(WATER)
#include "water/water_haze.glsl"
#include "lighting/caustics.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"
#include "lighting/wetness.glsl"
#include "water/rain_rings.glsl"
#include "water/flow.glsl"
#include "water/foam.glsl"

vec4 underWaterColorDepth(vec3 normal) {
  const vec2  fragCoord = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const float ior       = IorWater;
  //return vec4(0);

  const vec3  camPos = scene.camPos;
  const vec3  view   = normalize(shInp.pos - camPos);
  const vec3  refr   = refract(view, normal, ior);

  vec3        back   = texelFetch(sceneColor,   ivec2(gl_FragCoord.xy), 0).rgb;
  const float depth  = texelFetch(gbufferDepth, ivec2(gl_FragCoord.xy), 0).r;

  const float ground = unproject(depth);
  const float water  = unproject(gl_FragCoord.z);
  float       dist   = (ground-water);

  // The same bend of the ray shifts the picture less the farther the water is: without that, ripples smaller than
  // a pixel scatter the bottom into noise
  const float far = min(1.0, 2000.0/length(shInp.pos - camPos));
  const vec2  p2  = (gl_FragCoord.xy*scene.screenResInv) + normal.xz * min(dist*0.01,1.0) * 0.1 * far;

  float depth2 = textureLod(gbufferDepth, p2, 0).r;
  if(depth2>gl_FragCoord.z) {
    back   = textureLod(sceneColor, p2, 0).rgb;
    const float ground2 = unproject(depth2);
    dist = (ground2-water);
    } else {
    depth2 = depth;
    }

  vec4 fragPos1 = scene.viewProjectInv*vec4(fragCoord,depth2,1.0);
  fragPos1.xyz /= fragPos1.w;

  // Nothing below the water at all, as at the rim of the level: as deep as the open sea beyond
  if(depth2==1.0 && scene.openSea.x>0.0)
    return vec4(back, 1e7);

  back *= waterCaustics(fragPos1.xyz, shInp.pos.y);
  // The light on the bottom came down through the water above it: deep water is darker than shallow water
  if(depth2<1.0)
    back *= waterAbsorption(max(shInp.pos.y - fragPos1.y, 0.0));
  return vec4(back,length(fragPos1.xyz - shInp.pos.xyz));
  }

// Same absorption and haze as the view from below, plus silt: clear over the shallows, murky over long ways
vec3 waterScatter(vec3 back, vec3 normal, float len) {
  const float murk = 0.35*(1.0 - exp(-len/600.0));
  return mix(waterFog(back, len), waterHaze(), murk);
  }

// Seen from below when the camera is under this point of the surface: with the camera in the surface,
// one screen shows the water from both sides
// mirror: the normal the reflection pass reads from the g-buffer
vec4 waterShading(vec4 t, const vec3 normal, const vec3 mirror, const bool underWater) {

  const float ior = underWater ? IorAir : IorWater;

  vec4 camPos = scene.viewProjectInv*vec4(0,0,0,1.0);
  camPos.xyz /= camPos.w;

  const vec3  view   = normalize(shInp.pos - camPos.xyz);
  const vec3  refr   = refract(view, normal, ior);
  // What is not mirrored comes out of the water. The share has to be that of the reflection pass, of the same normal:
  // with the gentler one of the refraction the two left black flecks on waves seen at a low angle
  const float f      = fresnel(reflect(view, mirror),mirror,ior);

  if(underWater) {
    // From below the surface only lets light through near the zenith (Snell's window),
    // the reflection pass adds the mirrored underwater scene for the rest
    const float fu   = 1.0 - underwaterWindow(view, normal);
    const vec3  back = texelFetch(sceneColor, ivec2(gl_FragCoord.xy), 0).rgb;
    return vec4(back*(1.0-fu), 1);
    }

  const vec4 back  = underWaterColorDepth(normal);
  const vec3 color = waterScatter(back.rgb, normal, back.a) * (1.0-f);
  // color = waterColor(color,normal) * WaterAlbedo ;
  return vec4(color,1);
  }

vec3 waterBottom(vec2 fragCoord) {
  const vec2  uv    = fragCoord*scene.screenResInv;
  const float depth = textureLod(gbufferDepth, uv, 0).r;
  // no bottom is no shore
  if(depth==1.0 && scene.openSea.x>0.0)
    return shInp.pos - vec3(0, 1e5, 0);
  const vec4  pos4  = scene.viewProjectInv*vec4(uv*2.0-vec2(1.0),depth,1.0);
  return pos4.xyz/pos4.w;
  }

// How much foam there is, 0 to 1: where the water runs out on a shore or against anything standing in it,
// and, on lakes, on the crests of high waves. open: 0 for sheltered water, 1 for the open sea; sea: 1 for the sea,
// whose whitecaps come with the wind (whitecaps in water/coast.glsl). depth: of the water here, cm.
// wash: foam a wave pushes up the beach (SeaWave), comes back as what of it lies here, on the last hand's breadth of
// water of a shore
float waterFoam(float height, float amplitude, float open, float sea, out float depth, inout float wash) {
  const vec3  bottom = waterBottom(gl_FragCoord.xy);
  // Depth of the water under this point; what rises above the water tells nothing about it, so there only
  // the place where it enters the water counts
  depth = shInp.pos.y - bottom.y;
  if(depth<-5.0)
    depth = length(bottom - shInp.pos)*3.0;

  const float time = float(scene.tickCount32%10000000u)*0.001;
  const vec2  q    = shInp.pos.xz*0.01;

  // Surf: bands of foam run up the shallows. Open coasts have a broad white waterline, a harbour or a pond
  // only a narrow fringe
  const float wob   = 5.0*foamNoise(vec3(q*0.35, time*0.07));
  const float run   = smoothstep(0.2, 1.0, sin(depth*0.11 + time*1.4 + wob));
  float       surf  = (1.0 - smoothstep(0.0, 130.0, depth))*(0.6 + 0.4*open);
  float       edge  = (0.45 + 0.45*open)*(1.0 - smoothstep(0.0, 30.0 + 30.0*open, depth));
  wash *= 1.0 - smoothstep(6.0, 40.0, depth);
  if(surf>0.0 || edge>0.0 || wash>0.0) {
    // Look a meter and a half to each side. A shore has water as shallow on at least one side; a body, a leg or a
    // post standing in the water has deeper water all around and gets no foam. A swimmer or a boat just under the
    // surface of deep water is no surf either.
    const vec2 px = clamp(150.0/vec2(length(dFdx(shInp.pos)), length(dFdy(shInp.pos))), vec2(2), vec2(700)); // wider than a swimmer on screen
    const float a0 = shInp.pos.y - waterBottom(gl_FragCoord.xy + vec2(px.x,0)).y;
    const float a1 = shInp.pos.y - waterBottom(gl_FragCoord.xy - vec2(px.x,0)).y;
    const float a2 = shInp.pos.y - waterBottom(gl_FragCoord.xy + vec2(0,px.y)).y;
    const float a3 = shInp.pos.y - waterBottom(gl_FragCoord.xy - vec2(0,px.y)).y;
    const float object = smoothstep(10.0, 40.0, min(min(a0,a1), min(a2,a3)) - max(depth,0.0));
    edge *= 1.0 - object;
    wash *= 1.0 - object;
    surf *= (1.0 - object) * (1.0 - smoothstep(150.0, 300.0, max(max(a0,a1), max(a2,a3))));
    }
  const float shore = max(edge, surf*surf*(0.2 + 0.7*run));

  // Whitecaps need waves of some height, a harbour or a pond has none
  const float crest = smoothstep(0.4, 0.8, height/amplitude) * smoothstep(12.0, 40.0, amplitude) * (1.0-sea);

  return clamp(max(shore, crest)*scene.waterFoam, 0.0, 1.0);
  }

void mainWater(vec4 t) {
  const float waveMaxAmplitude = bucket[bucketId].waveMaxAmplitude;

  vec3 lx = dFdx(shInp.pos), ly = dFdy(shInp.pos);
  float minLength = max(length(lx),length(ly));

  // still water lying 50 to 100 cm above the sea is a sheet of the sea itself (CoastMap): foam and whitecaps run on
  const float   above = shInp.pos.y - scene.coastLevel;
  const Coast   coast = waveMaxAmplitude>0.0 || (above>50.0 && above<100.0 && scene.coastSize.x>1) ? coastAt(shInp.pos) : noCoast();
  const SeaWave sea   = seaWave(coast, shInp.pos.xz, minLength);
  // Water with a moving texture flows: its ripples go with it and not with the wind
  const vec3    flow     = textureFlow(shInp.pos, shInp.uv, bucket[bucketId].texAniMapDirPeriod);
  const float   speed    = length(flow);
  const float   flowing  = smoothstep(3.0, 15.0, speed);
  const float   chop     = waveAmplitude(waveMaxAmplitude)*mix(seaChop(coast), 0.6, flowing);
  Wave wx = wave(shInp.pos, minLength, waveIterationsHigh, chop, seaChopTurn(coast));
  addSeaWave(wx, sea);

  // The bottom is seen through all the water above it, which evens out the bend of the smallest ripples
  vec3 refrNormal = wx.normal;
  if(scene.waterRipples>0.0) {
    // Water without waves is a pond or a puddle: sheltered, so the breeze raises less
    const float strength = scene.waterRipples*(waveMaxAmplitude>0.0 ? 1.0 : 0.5)*windOnPonds(coast);
    vec2 slope = vec2(0);
    if(flowing<1.0)
      slope = seaRipples(coast, shInp.pos.xz, minLength, strength*(1.0-flowing));
    // Where the water falls almost straight down there is no way to drift on the ground plane
    const float drift = flowing*smoothstep(0.3, 0.6, length(flow.xz)/max(speed, 0.001));
    if(drift>0.0)
      slope += flowRipples(flow.xz, shInp.pos.xz, minLength, scene.waterRipples*drift);
    const vec3  level    = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(slope.x, 0, slope.y));
    refrNormal = normalize(level - vec3(slope.x, 0, slope.y)*0.5);
    }

  // Still water where a waterfall ends in it
  Inflow inflow = Inflow(vec2(0), 0.0, 0.0, 0.0);
  if(flowing<=0.0)
    inflow = waterInflow(shInp.pos, minLength);
  if(scene.waterRipples>0.0 && (inflow.churn>0.0 || inflow.slope!=vec2(0))) {
    vec2 slope = inflow.slope;
    if(inflow.churn>0.0)
      slope += rippleSlopes(shInp.pos.xz, minLength, 1.8*inflow.churn, 2.3) +
               rippleSlopes(shInp.pos.xz, minLength, 1.8*inflow.churn, -1.1);
    slope *= min(scene.waterRipples, 1.0);
    const vec3 level = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(slope.x, 0, slope.y));
    refrNormal = normalize(refrNormal/max(refrNormal.y,0.001) - vec3(slope.x, 0, slope.y)*0.8);
    }

  if(scene.weather.x>0.0) {
    // Raindrops leave rings, but not on water under a roof or in a cave
    float       roof = 0.0;
    const float open = openSky(shInp.pos.xz, shInp.pos.y, 0.0, roof);
    const vec2 rings = rainRings(shInp.pos.xz, minLength, scene.weather.x*open, float(scene.tickCount32 % 1000000u)*0.001);
    const vec3 level = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(rings.x, 0, rings.y));
    refrNormal = normalize(refrNormal/max(refrNormal.y,0.001) - vec3(rings.x, 0, rings.y)*0.5);
    }

  {
    const vec3 eye = normalize(shInp.pos - scene.camPos);
    if(eye.y<0.0 && shInp.pos.y<scene.camPos.y) {
      // the sign is turned below for front faces, the waves' own normal points up
      wx.normal  = seenNormal(wx.normal,  eye);
      refrNormal = seenNormal(refrNormal, eye);
      }
    }

  if(gl_FrontFacing) {
    // BROKEN: water mesh is two sided
    wx.normal  = -wx.normal;
    refrNormal = -refrNormal;
    }
  // Where this pixel's view starts: on the near plane, a little in front of the eye. With the camera in the surface
  // the eye can be under the water while the view starts above it
  const vec4 nearPos   = scene.viewProjectInv*vec4((gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0), 0.0, 1.0);
  // A crest higher than the eye is still seen from above: from below is only what shows its underside, by the
  // slope of the drawn surface itself, not of its ripples
  vec3 face = cross(lx, ly);
  if(face.y<0.0)
    face = -face;
  const bool fromBelow = nearPos.y/nearPos.w < shInp.pos.y && dot(shInp.pos - nearPos.xyz/nearPos.w, face) > 0.0;
  if(fromBelow) {
    // Keep the normal up and the ripples gentle, so the edge of the window does not shred
    wx.normal = normalize(mix(wx.normal*sign(wx.normal.y), vec3(0,1,0), 0.4));
    }

  outColor       = waterShading(t,fromBelow ? wx.normal : refrNormal,wx.normal,fromBelow);
  float foam = 0.0;
  if(scene.waterFoam>0.0 && !fromBelow) {
    float       depth = 0.0;
    float       wash  = sea.wash;
    float       cover = waterFoam(wx.offset.y-sea.height, chop, coast.sea*coast.open, coast.sea, depth, wash);
    // On a coast the breaking waves say where the foam lies
    // The little waves of sheltered water break without much white
    cover             = max(cover*(1.0 - 0.7*sea.shore), breakerFoam(sea)*(0.25 + 0.75*coast.open));
    // and what they push up the beach lies on the last hand's breadth of water
    cover             = max(cover, 0.9*wash*min(scene.waterFoam, 1.0));
    // Streaks follow the lines of equal depth, and the wave crests where the coast map knows them
    float       lay   = mix(min(depth, 300.0), clamp(coast.depth, 0.0, 300.0), coast.sea)*0.035 + wx.offset.y*0.015 + coast.travelTime*coast.sea*2.5;
    // and on open water the wind
    const float    foamLen = foamLength(lx, ly);
    const Whitecap cap     = whitecaps(coast, shInp.pos.xz, minLength, foamLen, sea.shore);
    float          thin    = 1.0;
    if(cap.cover*scene.waterFoam>cover) {
      cover = min(cap.cover*scene.waterFoam, 1.0);
      lay   = cap.lay;
      thin  = cap.thin;
      }
    if(inflow.foam>0.0) {
      cover = max(cover, 0.75*inflow.foam*min(scene.waterFoam, 1.0));
      lay   = inflow.lay;
      }
    // Foam lies on the water and goes where the water goes: sideways with the chop, to the shore and back
    // under the crests that run there
    vec2 at = shInp.pos.xz;
    if(waveMaxAmplitude>0.0)
      at -= wx.offset.xz + normalize(coast.dir + vec2(1e-5))*(sea.height*sea.shore*1.5);
    const float thick = foamThickness(cover, lay, at, foamLen, shInp.pos);
    const vec4  fcol  = foamColor(thick, wx.normal, foamLen, shInp.pos, at);
    // The holes in the foam stay clear water, bottom and mirror image untouched
    foam         = max(fcol.a*thin, cap.veil*min(scene.waterFoam, 1.0));
    outColor.rgb = foamAerated(outColor.rgb, cover*thin, fcol);
    outColor.rgb = mix(outColor.rgb, fcol.rgb, foam);
    }
  // The reflection pass mirrors less where foam lies
  outDiffuse.rgb = vec3(foam);
  outDiffuse.a   = encodeHintBits();
  outNormal      = encodeNormal(wx.normal);

  // no sea inside the hull of a ship or boat (water/hull.glsl)
  if(insideHull(shInp.pos))
    discard;
  }
#endif

void main() {
#if defined(FLAT_VARYINGS)
#if defined(MAT_UV)
  shInp.uv     = shUvInp;
#endif
#if defined(MAT_NORMAL)
  shInp.normal = shNormalInp;
#endif
#if defined(MAT_POSITION)
  shInp.pos    = shPosInp;
#endif
#if defined(MAT_COLOR)
  shInp.color  = shColorInp;
#endif
#endif
#if defined(MAT_UV)
  vec4 t = diffuseTex();
#  if defined(ATEST)
  if(t.a<0.5)
    discard;
#  endif
#endif

#if defined(MAT_COLOR)
  t *= shInp.color;
#endif

#if defined(CAMERA_OBSTRUCTION_FADE)
  float cameraVisibility = 1.0;
  if(scene.cameraFadeFar2>0.0 && (bucket[bucketId].flags&BK_CAMERA_FADE)!=0u) {
#  if defined(DEPTH_ONLY)
    // Hi-Z must not hide geometry behind fading leaves.
    // Shadow views disable camera fading in their scene uniforms.
    discard;
#  else
    cameraVisibility = cameraObstructionVisibility(gl_FragCoord.xy,gl_FragCoord.z);
#    if defined(ATEST)
    if(cameraVisibility<cameraObstructionThreshold(ivec2(gl_FragCoord.xy)))
      discard;
#    endif
#  endif
    }
#endif

#if defined(GBUFFER)
  mainGBuffer(t);
#elif defined(WATER)
  mainWater(t);
#elif defined(FORWARD) && !defined(DEPTH_ONLY)
  mainForward(t);
#elif defined(EMISSIVE) && !defined(DEPTH_ONLY)
  mainEmissive(t);
#elif defined(GHOST) && !defined(DEPTH_ONLY)
  mainGhost(t);
#endif

#if defined(CAMERA_OBSTRUCTION_FADE) && !defined(DEPTH_ONLY) && !defined(GBUFFER)
  // Multiplicative webs need the blend mode's neutral color, not just zero alpha.
  if((bucket[bucketId].flags&BK_FADE_MULTIPLY)!=0u)
    outColor.rgb = mix(vec3(0.5),outColor.rgb,cameraVisibility);
  else
    outColor.a *= cameraVisibility;
#endif

#if DEBUG_DRAW && !defined(GBUFFER) && !defined(DEPTH_ONLY)
  outColor   = vec4(debugColor(debugId),1.0);
#endif

  //outColor = vec4(inZ.xyz/inZ.w,1.0);
  //outColor = vec4(vec3(inPos.xyz)/1000.0,1.0);
  //outColor = vec4(vec3(shMap),1.0);
  //outColor = vec4(vec3(calcLight()),1.0);
  //outColor = vec4(vec3(calcShadow()),1.0);
  //vec3 shPos0  = (shInp.shadowPos[0].xyz)/shInp.shadowPos[0].w;
  //outColor   = vec4(vec3(shPos0.xy,0),1.0);
  //outColor = dbgLambert();
  }
