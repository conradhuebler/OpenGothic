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
    if(dot(normalize(flatN),scene.sunDir)<=0.01)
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
float lambert(const vec3 normal) {
  return clamp(dot(scene.sunDir,normal), 0.0, 1.0);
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
  float light  = henyeyGreenstein(-dot(view,scene.sunDir), a*0.63);
#else
  float light  = lambert(norm);
#endif
  float shadow = calcShadow(vec4(shInp.pos,1), 0, scene, textureSm0, textureSm1);

  vec3  lcolor  = scene.sunColor * light * shadow;
  vec3  ambient = scene.ambient + (norm.y*0.25+0.75) * NightAmbient * Fd_Lambert;
  vec3  sky     = vec3(0); // TODO: irradiance

  return (lcolor + ambient + ambient);
  }

vec4 dbgLambert() {
  vec3  norm = normalize(shInp.normal);
  float l    = lambert(norm);
  return vec4(l,l,l,1.0);
  }
#endif

#if defined(MAT_UV)
vec4 diffuseTex() {
#if !defined(SIMPLE_MAT) && (MESH_TYPE!=T_PFX)
  ivec2 texAniMapDirPeriod = bucket[bucketId].texAniMapDirPeriod;
  float alphaWeight        = bucket[bucketId].alphaWeight;
#else
  ivec2 texAniMapDirPeriod = ivec2(0);
  float alphaWeight        = 1;
#endif

#if !defined(SIMPLE_MAT)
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
  const vec2 uv = shInp.uv + texAnim;
#else
  const vec2 uv = shInp.uv;
#endif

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
void mainGBuffer(vec4 t) {
  outDiffuse.rgb = t.rgb;
  outDiffuse.a   = encodeHintBits();
#if defined(BUMP_MAPPING)
  if(scene.bumpMapping>0.0)
    outNormal    = encodeNormal(bumpNormal(normalize(shInp.normal), dot(t.rgb, vec3(0.2126, 0.7152, 0.0722)))); else
    outNormal    = encodeNormal(shInp.normal);
#else
  outNormal      = encodeNormal(shInp.normal);
#endif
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

  back *= waterCaustics(fragPos1.xyz, shInp.pos.y);
  return vec4(back,length(fragPos1.xyz - shInp.pos.xyz));
  }

// Same absorption and haze as the view from below, plus silt: from above even shallow water is a little murky
vec3 waterScatter(vec3 back, vec3 normal, float len) {
  const float murk = 0.12 + 0.4*(1.0 - exp(-len/300.0));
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
float foamHash(ivec2 p) {
  uint seed = uint(p.x)*73856093u ^ uint(p.y)*19349663u;
  return float(wangHash(seed) & 0xFFFFu)/65535.0;
  }

float foamNoise(vec2 p) {
  const ivec2 i = ivec2(floor(p));
  const vec2  f = fract(p);
  const vec2  u = f*f*(3.0-2.0*f);
  return mix(mix(foamHash(i),            foamHash(i+ivec2(1,0)), u.x),
             mix(foamHash(i+ivec2(0,1)), foamHash(i+ivec2(1,1)), u.x), u.y);
  }

// How much of the surface foam covers: where the water runs out on a shore or against anything standing in it,
// and on the crests of high waves. Thin foam tears into drifting patches.
vec3 waterBottom(vec2 fragCoord) {
  const vec2  uv    = fragCoord*scene.screenResInv;
  const float depth = textureLod(gbufferDepth, uv, 0).r;
  const vec4  pos4  = scene.viewProjectInv*vec4(uv*2.0-vec2(1.0),depth,1.0);
  return pos4.xyz/pos4.w;
  }

float waterFoam(float height, float amplitude) {
  const vec3  bottom = waterBottom(gl_FragCoord.xy);
  // Depth of the water under this point; what rises above the water tells nothing about it, so there only
  // the place where it enters the water counts
  float depth = shInp.pos.y - bottom.y;
  if(depth<-5.0)
    depth = length(bottom - shInp.pos)*3.0;

  const float time = float(scene.tickCount32%10000000u)*0.001;
  const vec2  q    = shInp.pos.xz*0.01;
  const vec2  flow = vec2(0.13,0.09)*time;
  const float gaps = 0.5*foamNoise(q*2.3 + flow) + 0.3*foamNoise(q*6.1 - flow*1.7) + 0.2*foamNoise(q*17.0 + flow*3.0);

  // Surf: bands of foam run up the shallows, the waterline itself stays white
  const float run   = smoothstep(0.3, 1.0, sin(depth*0.11 + time*1.4 + 2.0*sin(dot(q, vec2(0.21,0.13)))));
  float       surf  = 1.0 - smoothstep(0.0, 130.0, depth);
  float       edge  = 0.8*(1.0 - smoothstep(2.0, 16.0, depth));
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

  float       cover = clamp(max(shore, crest)*scene.waterFoam, 0.0, 1.0);
  if(scene.swimmer.w>0.0 && abs(shInp.pos.y - scene.swimmer.y)<250.0)
    cover *= smoothstep(scene.swimmer.w, scene.swimmer.w*1.6, length(shInp.pos.xz - scene.swimmer.xz));
  // Bubbles give the patches their grain
  const float grain = 0.75 + 0.25*foamNoise(q*53.0 - flow*5.0);
  return smoothstep(0.0, 0.25, cover*1.1 - gaps) * grain;
  }

// Foam scatters all light that falls on it. The water pass has no shadows, so the sun counts in shade too
vec3 foamColor() {
  const vec3 sky = texelFetch(irradiance, ivec2(1,1), 0).rgb;
  const vec3 up  = scene.ambient + sky*0.8 + NightAmbient*Fd_Lambert;
  const vec3 sun = scene.sunColor * max(scene.sunDir.y, 0.0) * Fd_Lambert;
  return (up + sun) * scene.exposure;
  }

void mainWater(vec4 t) {
  const float waveMaxAmplitude = bucket[bucketId].waveMaxAmplitude;

  vec3 lx = dFdx(shInp.pos), ly = dFdy(shInp.pos);
  float minLength = max(length(lx),length(ly));

  const Coast   coast = waveMaxAmplitude>0.0 ? coastAt(shInp.pos) : noCoast();
  const SeaWave sea   = seaWave(coast, shInp.pos.xz, minLength);
  const float   chop  = waveAmplitude(waveMaxAmplitude)*seaChop(coast);
  Wave wx = wave(shInp.pos, minLength, waveIterationsHigh, chop);
  addSeaWave(wx, sea);

  // The bottom is seen through all the water above it, which evens out the bend of the smallest ripples
  vec3 refrNormal = wx.normal;
  if(scene.waterRipples>0.0) {
    // Water without waves is a pond or a puddle: sheltered, so the breeze raises less
    const float strength = scene.waterRipples*(waveMaxAmplitude>0.0 ? 1.0 : 0.5);
    const vec2  slope    = seaRipples(coast, shInp.pos.xz, minLength, strength);
    const vec3  level    = wx.normal/max(wx.normal.y,0.001);
    wx.normal  = normalize(level - vec3(slope.x, 0, slope.y));
    refrNormal = normalize(level - vec3(slope.x, 0, slope.y)*0.5);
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
    foam         = waterFoam(wx.offset.y-sea.height, chop);
    // On a coast the breaking waves say where the foam lies
    foam         = max(foam*(1.0 - 0.7*sea.shore), breakerFoam(sea, shInp.pos));
    // Thin foam lets the water show through
    outColor.rgb = mix(outColor.rgb, foamColor()*(0.75 + 0.25*foam), foam*0.92);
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
