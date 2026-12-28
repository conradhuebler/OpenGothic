#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_samplerless_texture_functions : enable
#extension GL_EXT_control_flow_attributes : enable
#if defined(TEXTURED)
#extension GL_EXT_nonuniform_qualifier : enable
#endif

#include "common.glsl"
#include "scene.glsl"

layout(push_constant, std430) uniform Push {
  float seaLevel;
  float farView;     // cm, nothing of the stand-ins past it: it has gone into the haze there (sky.frag)
  } push;

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inColor;
layout(location = 3) in vec2 inUv;
layout(location = 4) in flat uint inTex;
layout(location = 5) in float inRidge; // of a point of the field: above (+) or below (-) its surroundings

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

// flags of inTex, as in BackdropMesh
const uint NoTexture = 0x1FFFFFFF;
const uint Triplanar = 0x80000000;
const uint OwnLand   = 0x40000000;

// smooth value noise, 0..1
float lumps(vec2 p) {
  const vec2  i = floor(p), f = fract(p);
  const vec2  u = f*f*(3.0-2.0*f);
  const vec4  h = fract(sin(vec4(dot(i,vec2(127.1,311.7)),           dot(i+vec2(1,0),vec2(127.1,311.7)),
                                 dot(i+vec2(0,1),vec2(127.1,311.7)), dot(i+vec2(1,1),vec2(127.1,311.7))))*43758.5453);
  return mix(mix(h.x,h.y,u.x), mix(h.z,h.w,u.x), u.y);
  }

// A far land of one texture per point looks like clay: rock where it is steep, darker and greener in its hollows,
// light ridges that draw its contours, and specks of growth on the flats. `base` is the colour of its ground
vec3 relief(vec3 base, vec3 n) {
  const float steep = smoothstep(0.22, 0.55, 1.0-n.y);
  const float grey  = dot(base, vec3(0.3,0.55,0.15));
  const float sand  = smoothstep(1.12, 1.35, base.r/max(base.g,0.01)); // nothing grows green on sand
  vec3 c = base;
  // bare rock in layers, and lighter scree below it
  c = mix(c, mix(vec3(grey), base, 0.35)*vec3(1.02,0.98,0.93)*(0.72 + 0.28*lumps(vec2(inPos.x+inPos.z, inPos.y*3.0)/900.0)), steep*0.75);
  // a rock face is not of one piece: beds of lighter and darker rock that dip a little, and gullies down it
  const float strata = lumps(vec2((inPos.x-inPos.z)/5200.0, inPos.y/420.0 + 2.0*lumps(inPos.xz/3700.0)));
  const float gully  = lumps(vec2((inPos.x+inPos.z)/380.0 + 3.0*lumps(inPos.xz/2100.0), inPos.y/2600.0));
  c *= 1.0 + steep*(0.24*(strata-0.5) - 0.16*smoothstep(0.62, 0.9, gully));
  c *= 1.0 + 0.12*smoothstep(0.10, 0.22, 1.0-n.y)*(1.0-steep)*smoothstep(0.55, 0.8, lumps(inPos.xz/1500.0));
  const float hollow = clamp(-inRidge*1.6, 0.0, 1.0);
  c *= mix(vec3(1), mix(vec3(0.62,0.78,0.52), vec3(0.72), sand), hollow);
  c *= 1.0 + 0.15*clamp(inRidge*1.6, 0.0, 1.0);
  // growth: clumps of some meters, in larger stands
  const float stand = smoothstep(0.42, 0.68, lumps(inPos.xz/6500.0 + 5.0) + 0.3*hollow);
  const float clump = smoothstep(0.52, 0.70, 0.65*lumps(inPos.xz/420.0) + 0.35*lumps(inPos.xz/1300.0));
  c = mix(c, c*vec3(0.34,0.48,0.24), stand*clump*(1.0-steep)*(1.0-sand)*0.85);
  // nothing of it may shine out of its land: at most a tenth lighter than the ground it was made of
  const vec3 weight = vec3(0.2125, 0.7154, 0.0721);
  return c*min(1.0, 1.1*dot(base,weight)/max(dot(c,weight),1e-4));
  }

#if defined(TEXTURED)
layout(binding = 3) uniform texture2D textures[];
layout(binding = 4) uniform sampler   smp;

// The texture of the material: by the coordinates of its mesh, else laid onto the land from three sides
vec4 surface(vec3 n) {
  if((inTex & NoTexture)==NoTexture)
    return vec4(inColor,1.0);
  const uint id = nonuniformEXT(inTex & NoTexture);
  if((inTex & Triplanar)==0)
    return texture(sampler2D(textures[id],smp), inUv);
  vec3 w = pow(abs(n), vec3(4.0));
  w /= (w.x+w.y+w.z);
  // laid on from three sides, twice: close up every 9 m, and turned and seven times larger. Pushed about by noise,
  // so that no tile repeats to the eye
  const vec3 jog = vec3(lumps(inPos.xz/2300.0), lumps(inPos.zx/1900.0 + 7.0), lumps(inPos.xz/2700.0 + 13.0)) - 0.5;
  const vec3 p   = inPos/900.0 + jog*0.9;
  const vec3 q   = vec3(inPos.x*0.8 - inPos.z*0.6, inPos.y, inPos.x*0.6 + inPos.z*0.8)/6300.0;
  const vec4 fine = texture(sampler2D(textures[id],smp), p.xz)*w.y +
                    texture(sampler2D(textures[id],smp), p.xy)*w.z +
                    texture(sampler2D(textures[id],smp), p.zy)*w.x;
  const vec4 wide = texture(sampler2D(textures[id],smp), q.xz)*w.y +
                    texture(sampler2D(textures[id],smp), q.xy)*w.z +
                    texture(sampler2D(textures[id],smp), q.zy)*w.x;
  return mix(fine, wide, 0.3 + 0.4*lumps(inPos.xz/5100.0));
  }
#endif

#if !defined(DEPTH_ONLY)
layout(binding = 1) uniform sampler2D sceneDepth;
layout(binding = 2) uniform texture2D irradiance;

#include "lighting/ambient.glsl"
#include "lighting/tonemapping.glsl"
#define CLOUD_SHADOW_MAP
#include "sky/cloud_deck.glsl"

layout(location = 0) out vec4 outColor;

const float FarDepth      = 0.9999998; // as OpenSeaFarDepth: short of 1, which means sky

vec3 skyIrradiance(vec3 n) {
  const ivec3 d   = ivec3(n.x>=0 ? 1 : 0, n.y>=0 ? 1 : 0, n.z>=0 ? 1 : 0);
  const vec3  n2  = n*n;
  return texelFetch(irradiance, ivec2(0,d.x), 0).rgb*n2.x +
         texelFetch(irradiance, ivec2(1,d.y), 0).rgb*n2.y +
         texelFetch(irradiance, ivec2(2,d.z), 0).rgb*n2.z;
  }

#endif

void main() {
  const bool  ofLevel = (inTex & OwnLand)!=0;
  const float dist    = 1.0/gl_FragCoord.w;
  // the level itself only where the scene no longer draws it
  if(ofLevel && dist<scene.clipInfo.z-200.0)
    discard;
  // the sea of the level lies over what is lower
  if(inPos.y<push.seaLevel)
    discard;
  if(length(inPos.xz - scene.camPos.xz)>push.farView)
    discard;
  const vec3 n = normalize(inNormal);
#if defined(TEXTURED)
  const vec4 tex = surface(n);
  if(tex.a<0.35)
    discard; // leaves
  const vec3 base = tex.rgb;
#else
  const vec3 base = inColor;
#endif

#if !defined(DEPTH_ONLY)
  // behind what the level itself has drawn, at the depth the scene would give this distance
  const float depth = min((scene.clipInfo.x/dist - scene.clipInfo.z)/scene.clipInfo.y, FarDepth);
  if(texelFetch(sceneDepth, ivec2(gl_FragCoord.xy), 0).r<depth)
    discard;

  // broken up a little over long stretches, so a texture does not repeat to the eye
  const float grain  = 0.8 + 0.25*lumps(inPos.xz/3100.0) + 0.15*lumps((inPos.xz+inPos.yy)/1100.0);
  // the land of the field, not the trees on it
  const bool  ground = (inTex & Triplanar)!=0;
  const vec3  lit    = ground ? relief(base, n)*grain : base*grain;
  const vec3  albedo = textureAlbedo(lit*min(1.0, 0.55/max(dot(lit, vec3(0.2125, 0.7154, 0.0721)), 1e-4)));
  // its slopes a little steeper to the light than they are, so that the sun draws them
  const vec3  nl     = ground ? normalize(vec3(n.x*1.6, n.y, n.z*1.6)) : n;

  // leaves and thin faces are lit from whatever side is turned to the sun
  // the land of the scene lies in its own shadows and in the shade of its hollows; this has neither, so it takes less
  // of both lights, or it would stand bright under the same sky
  const float shade = ground ? 0.72 + 0.1*clamp(inRidge, -1.0, 1.0) : 0.8;
  const float sun   = max(dot(nl, scene.lightDir), 0.0) * min(cloudSunLocal(inPos), 1.0) * shade * (1.0 - 0.6*clamp(scene.weather.y, 0.0, 1.0));
  vec3 color = albedo*ambientLight(nl, skyIrradiance(nl))*scene.exposure*scene.ambientScale*shade;
  color += albedo*scene.lightColor*sun*Fd_Lambert*scene.exposure;
  color += ambientLeast(albedo, nl, 1.0);

  // no haze here: it lies over all land at once (sky.frag, LAND_HAZE)
  outColor = vec4(color, 1.0);
#endif
  }
