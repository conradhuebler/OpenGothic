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
  vec3  ambient = scene.ambient + (norm.y*0.25+0.75) * NightAmbient * Fd_Lambert;
  vec3  sky     = vec3(0); // TODO: irradiance

  // Twice the ambient stands in for the light of the sky by day. By night that made webs and other thin things glow
  // next to the ground, which has it once and follows the night brightness of the player
  return lcolor + (ambient + ambient*(1.0 - scene.isNight))*scene.ambientScale;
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
  const float depth   = 0.012*scene.bumpMapping*cmPerUv;
  const float dBs     = (bumpHeight(shInp.uv + uvS) - height0)*depth;
  const float dBt     = (bumpHeight(shInp.uv + uvT) - height0)*depth;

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
vec4 waterShading(vec4 t, const vec3 normal, const bool underWater) {

  const float ior = underWater ? IorAir : IorWater;

  vec4 camPos = scene.viewProjectInv*vec4(0,0,0,1.0);
  camPos.xyz /= camPos.w;

  const vec3  view   = normalize(shInp.pos - camPos.xyz);
  const vec3  refr   = refract(view, normal, ior);
        vec3  refl   = reflect(view, normal);

  const float f      = fresnel(refl,normal,ior);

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

// Hashed on integers: a float hash of world coordinates rounds differently in each corner and tears the noise
uint foamSeed(ivec3 p) {
  uint seed = uint(p.x)*73856093u ^ uint(p.y)*19349663u ^ uint(p.z)*83492791u;
  return wangHash(seed);
  }

float foamHash(ivec3 p) {
  return float(foamSeed(p) & 0xFFFFu)/65535.0;
  }

vec2 foamHash2(ivec2 p) {
  const uint h = foamSeed(ivec3(p,7));
  return vec2(float(h & 0xFFFFu), float(h >> 16))/65535.0;
  }

float foamNoise(vec3 p) {
  const ivec3 i = ivec3(floor(p));
  const vec3  f = fract(p);
  const vec3  u = f*f*(3.0-2.0*f);
  const ivec2 o = ivec2(0,1);
  return mix(mix(mix(foamHash(i+o.xxx), foamHash(i+o.yxx), u.x),
                 mix(foamHash(i+o.xyx), foamHash(i+o.yyx), u.x), u.y),
             mix(mix(foamHash(i+o.xxy), foamHash(i+o.yxy), u.x),
                 mix(foamHash(i+o.xyy), foamHash(i+o.yyy), u.x), u.y), u.z);
  }

// Bubbles scattered over the water, each around a point that wanders in its grid cell (cellular noise: S. Worley,
// "A Cellular Texture Basis Function", SIGGRAPH 1996, doi:10.1145/237170.237267).
// x: distance to the middle of the nearest bubble; y: 0 half way to the next nearest, growing from there;
// z: a random number per bubble
vec3 foamBubbles(vec2 p, float time) {
  const ivec2 i  = ivec2(floor(p));
  const vec2  f  = fract(p);
  float       d1 = 8.0, d2 = 8.0, id = 0.0;
  for(int y=-1; y<=1; ++y)
    for(int x=-1; x<=1; ++x) {
      const vec2  h = foamHash2(i+ivec2(x,y));
      const vec2  c = vec2(x,y) + 0.5 + 0.45*sin(time*(0.5+h.yx) + 6.2831*h) - f;
      const float d = dot(c,c);
      if(d<d1) {
        d2 = d1;
        d1 = d;
        id = h.y;
        }
      else if(d<d2) {
        d2 = d;
        }
      }
  d1 = sqrt(d1);
  return vec3(d1, sqrt(d2)-d1, id);
  }

// How much density the foam needs to close over this spot: most in the middle of a burst bubble. Bubbles are round
// and of any size, neighbours run into one hole, and a thin wall between two of them holds a little longer.
// lod: 0 where a pixel is larger than the bubbles and only their average is left
float foamHoles(vec2 p, float time, float lod) {
  if(lod<=0.0)
    return 0.3;
  const vec3  b      = foamBubbles(p, time);
  const float radius = 0.30 + 0.45*b.z;
  const float hole   = (1.0 - smoothstep(0.25, 1.0, b.x/radius)) * (0.5 + 0.5*smoothstep(0.0, 0.10, b.y)) * (0.6 + 0.4*b.z);
  return mix(0.3, hole, lod);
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
// and on the crests of high waves. open: 0 for sheltered water, 1 for the open sea. depth: of the water here, cm
float waterFoam(float height, float amplitude, float open, out float depth) {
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
  if(surf>0.0 || edge>0.0) {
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
    surf *= (1.0 - object) * (1.0 - smoothstep(150.0, 300.0, max(max(a0,a1), max(a2,a3))));
    }
  const float shore = max(edge, surf*surf*(0.2 + 0.7*run));

  // Whitecaps need waves of some height, a harbour or a pond has none
  const float crest = smoothstep(0.4, 0.8, height/amplitude) * smoothstep(12.0, 40.0, amplitude);

  return clamp(max(shore, crest)*scene.waterFoam, 0.0, 1.0);
  }

// How thick the foam lies, 0 for clear water. Foam is a froth of bubbles: thick it is a closed white mass, thinner
// it opens into a net of bubble walls with clear water in the holes, and the thinnest tears into shreds and streaks.
// cover: how much foam there is, 0 to 1. lay: a number that changes across the shore or the wave and not along it.
// at: the place on the still water (cm) of the water that is here now
float foamThickness(float cover, float lay, vec2 at, float minLength) {
  if(scene.swimmer.w>0.0 && abs(shInp.pos.y - scene.swimmer.y)<250.0)
    cover *= smoothstep(scene.swimmer.w, scene.swimmer.w*1.6, length(shInp.pos.xz - scene.swimmer.xz));
  // In any case: derivatives are taken of it
  const float layW = fwidth(lay);
  if(cover<=0.01)
    return 0.0;

  const float time = float(scene.tickCount32%10000000u)*0.001;
  const vec2  q    = at*0.01;
  // Size of a pixel on the water in meters: structure finer than that would flicker, so it fades to its average
  const float pix = minLength*0.01;
  #define FOAM_LOD(freq) (1.0 - smoothstep(0.12, 0.4, pix*(freq)))

  // Where the foam has torn open. lay is the third coordinate of the noise, which draws the tears out into
  // streaks along shoreline and crest
  const vec2  drift = vec2(0.02,0.014)*time;
  const vec2  warp  = vec2(foamNoise(vec3(q*0.9 + 3.1, time*0.05)), foamNoise(vec3(q*0.9 - 7.7, time*0.05 + 5.0))) - 0.5;
  const vec3  s     = vec3(q + drift + warp*0.6, lay + time*0.05);
  const float nL = foamNoise(s*vec3(0.17,0.17,0.3)                    + 71.0) - 0.5;
  const float n0 = foamNoise(s*vec3(0.45,0.45,0.5)                    + 51.0) - 0.5;
  const float n1 = foamNoise(s*vec3(1.3,1.3,1.0))                              - 0.5;
  const float n2 = foamNoise(s*vec3(3.7,3.7,2.1) + vec3(0,0,time*0.07) + 11.0) - 0.5;
  const float n3 = foamNoise(s*vec3(9.1,9.1,4.3) - vec3(0,0,time*0.09) + 23.0) - 0.5;
  const float n4 = foamNoise(s*vec3(23.,23.,8.0) + vec3(0,0,time*0.13) + 37.0) - 0.5;
  const float tear = 0.5 + 0.30*nL*FOAM_LOD(max(0.17, layW*0.3/pix)) + 0.40*n0*FOAM_LOD(max(0.45, layW*0.5/pix)) + 0.40*n1*FOAM_LOD(max(1.3,  layW/pix)) +
                           0.28*n2*FOAM_LOD(max(3.7,  layW*2.1/pix)) + 0.20*n3*FOAM_LOD(max(9.1,  layW*4.3/pix)) +
                           0.12*n4*FOAM_LOD(max(23.0, layW*8.0/pix));
  const float dense = cover*1.3 - tear;
  if(dense<=-0.05)
    return 0.0;

  // Bubbles burst and leave holes, of three sizes; the eddies that tear the foam also push the bubbles out of line
  const vec2  p     = q + drift + warp*0.25 + vec2(0.10*n2 + 0.04*n3, 0.04*n2 - 0.10*n3);
  // Here more of the large ones, there more of the small
  const float large = clamp(0.6 + 1.6*n1 + 0.8*n2, 0.15, 1.0);
  const float holes = max(max(large*foamHoles(p*2.3,       time*0.25, FOAM_LOD( 2.3)),
                              0.55*foamHoles(p*8.3  + 5.3, time*0.35, FOAM_LOD( 8.3))),
                              0.33*foamHoles(p*21.0 + 9.1, time*0.50, FOAM_LOD(21.0)));
  // The froth itself is heaped up of the smallest bubbles
  const float lodD  = FOAM_LOD(60.0);
  float       dome  = 0.6;
  if(lodD>0.0)
    dome = mix(dome, 1.0 - smoothstep(0.1, 0.7, foamBubbles(p*60.0 + 2.7, time*0.8).x), lodD);
  // Thick in the middle of a patch, thin where it is about to open
  // and heaped unevenly
  const float heap  = clamp(0.40 + 0.20*dome + 0.25*smoothstep(0.1, 0.9, dense) + (0.5*n3 + 0.3*n4)*FOAM_LOD(9.1), 0.15, 1.0);
  const float near  = smoothstep(0.0, 0.3, dense - holes - 0.12*(1.0 - dome)) * heap;
  // From afar a pixel holds froth and holes alike: a veil that is the whiter the more foam there is
  const float far   = 0.11*smoothstep(-0.1, 0.9, dense);
  const float thick = mix(far, near, FOAM_LOD(2.3));
  #undef FOAM_LOD
  return thick;
  }

// Foam scatters all light that falls on it: sun and sky, by the slope of the wave and of the foam's own heaps.
// The water pass has no shadows, so the sun counts in shade too.
// rgb: colour, a: how much of the water the foam hides
vec4 foamColor(float thick, vec3 normal, float minLength) {
  if(normal.y<0.0)
    normal = -normal;
  // Slope of the foam's surface from its thickness in the neighbour pixels
  const vec2  q   = shInp.pos.xz*0.01;
  const vec2  qx  = dFdx(q), qy = dFdy(q);
  const float hx  = dFdx(thick), hy = dFdy(thick);
  const float det = qx.x*qy.y - qx.y*qy.x;
  vec2 slope = vec2(0);
  if(abs(det)>1e-12)
    slope = vec2(hx*qy.y - hy*qx.y, hy*qx.x - hx*qy.x)/det;
  // A few centimeters high; nothing left of it where a pixel covers more than a bubble
  slope *= 0.08 * (1.0 - smoothstep(0.01, 0.08, minLength*0.01));
  slope  = slope/max(1.0, length(slope)*0.5);
  const vec3 n = normalize(normal/max(normal.y,0.001) - vec3(slope.x, 0, slope.y));

  // Light goes into the froth and comes out all around, so the side off the sun is not dark
  const float lit = clamp((dot(n, scene.lightDir) + 0.4)/1.4, 0.0, 1.0);
  const vec3  sky = texelFetch(irradiance, ivec2(1,1), 0).rgb;
  // by night no brighter than the player wants the night, like the land (ambientScale)
  const vec3  up  = (scene.ambient + sky*0.8 + NightAmbient*Fd_Lambert) * ((0.6 + 0.4*n.y)*scene.ambientScale);
  const vec3  sun = scene.lightColor * (lit * Fd_Lambert * 1.5 * cloudSunLocal(shInp.pos));
  // Thin foam has less to scatter with, and the hollows between the heaps get less light
  const vec3  albedo = vec3(0.93,0.96,0.97) * (0.82 + 0.18*smoothstep(0.0, 0.8, thick));
  return vec4((up + sun) * albedo * scene.exposure, 1.0 - exp(-8.0*thick));
  }

void mainWater(vec4 t) {
  const float waveMaxAmplitude = bucket[bucketId].waveMaxAmplitude;

  vec3 lx = dFdx(shInp.pos), ly = dFdy(shInp.pos);
  float minLength = max(length(lx),length(ly));

  const Coast   coast = waveMaxAmplitude>0.0 ? coastAt(shInp.pos) : noCoast();
  const SeaWave sea   = seaWave(coast, shInp.pos.xz, minLength);
  // Water with a moving texture flows: its ripples go with it and not with the wind
  const vec3    flow     = textureFlow(shInp.pos, shInp.uv, bucket[bucketId].texAniMapDirPeriod);
  const float   speed    = length(flow);
  const float   flowing  = smoothstep(3.0, 15.0, speed);
  const float   chop     = waveAmplitude(waveMaxAmplitude)*mix(seaChop(coast), 0.6, flowing);
  Wave wx = wave(shInp.pos, minLength, waveIterationsHigh, chop);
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

  if(gl_FrontFacing) {
    // BROKEN: water mesh is two sided
    wx.normal  = -wx.normal;
    refrNormal = -refrNormal;
    }
  // Where this pixel's view starts: on the near plane, a little in front of the eye. With the camera in the surface
  // the eye can be under the water while the view starts above it
  const vec4 nearPos   = scene.viewProjectInv*vec4((gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0), 0.0, 1.0);
  const bool fromBelow = nearPos.y/nearPos.w < shInp.pos.y;
  if(fromBelow) {
    // Keep the normal up and the ripples gentle, so the edge of the window does not shred
    wx.normal = normalize(mix(wx.normal*sign(wx.normal.y), vec3(0,1,0), 0.4));
    }

  outColor       = waterShading(t,fromBelow ? wx.normal : refrNormal,fromBelow);
  float foam = 0.0;
  if(scene.waterFoam>0.0 && !fromBelow) {
    float       depth = 0.0;
    float       cover = waterFoam(wx.offset.y-sea.height, chop, coast.sea*coast.open, depth);
    // On a coast the breaking waves say where the foam lies
    // The little waves of sheltered water break without much white
    cover             = max(cover*(1.0 - 0.7*sea.shore), breakerFoam(sea)*(0.45 + 0.55*coast.open));
    // Streaks follow the lines of equal depth, and the wave crests where the coast map knows them
    float       lay   = min(depth, 300.0)*0.035 + wx.offset.y*0.015 + coast.travelTime*coast.sea*2.5;
    if(inflow.foam>0.0) {
      cover = max(cover, 0.75*inflow.foam*min(scene.waterFoam, 1.0));
      lay   = inflow.lay;
      }
    // Foam lies on the water and goes where the water goes: sideways with the chop, to the shore and back
    // under the crests that run there
    vec2 at = shInp.pos.xz;
    if(waveMaxAmplitude>0.0)
      at -= wx.offset.xz + normalize(coast.dir + vec2(1e-5))*(sea.height*sea.shore*1.5);
    const float thick = foamThickness(cover, lay, at, minLength);
    const vec4  fcol  = foamColor(thick, wx.normal, minLength);
    // The holes in the foam stay clear water, bottom and mirror image untouched
    foam         = fcol.a;
    outColor.rgb = mix(outColor.rgb, fcol.rgb, foam);
    }
  // The reflection pass mirrors less where foam lies
  outDiffuse.rgb = vec3(foam);
  outDiffuse.a   = encodeHintBits();
  outNormal      = encodeNormal(wx.normal);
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
