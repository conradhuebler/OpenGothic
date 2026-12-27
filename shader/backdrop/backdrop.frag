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
  float hidden;      // how much of all of it is not to be seen from here
  vec2  ownOrigin;   // corner of ownMap, cm
  } push;

const float Cell = 500.0; // of ownMap, as BackdropMesh::Cell

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inColor;
layout(location = 3) in vec2 inUv;
layout(location = 4) in flat uint inTex;

// per cell the height of the land of the level, far up where it has none
layout(binding = 5) uniform texture2D ownMap;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

// flags of inTex, as in BackdropMesh
const uint NoTexture = 0x1FFFFFFF;
const uint Triplanar = 0x80000000;
const uint OwnLand   = 0x40000000;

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
  const vec3 p = inPos/900.0;
  return texture(sampler2D(textures[id],smp), p.xz)*w.y +
         texture(sampler2D(textures[id],smp), p.xy)*w.z +
         texture(sampler2D(textures[id],smp), p.zy)*w.x;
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

// How far the land is lost in the haze, in cm: none up to here, then a third every so often
const float ClearDistance = 20000.0;
const float HazeDistance  = 350000.0;
const float FarDepth      = 0.9999998; // as OpenSeaFarDepth: short of 1, which means sky

vec3 skyIrradiance(vec3 n) {
  const ivec3 d   = ivec3(n.x>=0 ? 1 : 0, n.y>=0 ? 1 : 0, n.z>=0 ? 1 : 0);
  const vec3  n2  = n*n;
  return texelFetch(irradiance, ivec2(0,d.x), 0).rgb*n2.x +
         texelFetch(irradiance, ivec2(1,d.y), 0).rgb*n2.y +
         texelFetch(irradiance, ivec2(2,d.z), 0).rgb*n2.z;
  }

float noise(vec2 p) {
  const vec2  i = floor(p), f = fract(p);
  const vec2  u = f*f*(3.0-2.0*f);
  const vec4  h = fract(sin(vec4(dot(i,vec2(127.1,311.7)),           dot(i+vec2(1,0),vec2(127.1,311.7)),
                                 dot(i+vec2(0,1),vec2(127.1,311.7)), dot(i+vec2(1,1),vec2(127.1,311.7))))*43758.5453);
  return mix(mix(h.x,h.y,u.x), mix(h.z,h.w,u.x), u.y);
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
  if(!ofLevel) {
    // nothing of a neighbour stands on the land of the level itself
    const ivec2 cell = ivec2(round((inPos.xz-push.ownOrigin)/Cell));
    const ivec2 size = textureSize(ownMap,0);
    if(all(greaterThanEqual(cell,ivec2(0))) && all(lessThan(cell,size)) && inPos.y>texelFetch(ownMap,cell,0).r-100.0)
      discard;
#if defined(DEPTH_ONLY)
    if(push.hidden>0.5)
      discard;
#endif
    }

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
  const float grain  = 0.8 + 0.25*noise(inPos.xz/3100.0) + 0.15*noise((inPos.xz+inPos.yy)/1100.0);
  const vec3  albedo = textureAlbedo(base*grain);

  // leaves and thin faces are lit from whatever side is turned to the sun
  const float sun = max(dot(n, scene.lightDir), 0.0) * cloudSunLocal(inPos);
  vec3 color = albedo*ambientLight(n, skyIrradiance(n))*scene.exposure*scene.ambientScale;
  color += albedo*scene.lightColor*sun*Fd_Lambert*scene.exposure;
  color += ambientLeast(albedo, n, 1.0);

  const float away  = length(inPos.xz-scene.camPos.xz);
  const float thick = 1.0 + 6.0*scene.weather.z + 2.0*scene.weather.x;
  // the level's own land goes on from where the scene ends, so its haze starts there
  const float clear = ofLevel ? scene.clipInfo.z : ClearDistance/thick;
  const float reach = ofLevel ? 0.5*HazeDistance : HazeDistance;
  const float haze  = 1.0 - exp(-max(away - clear, 0.0)*thick/reach);
  outColor = vec4(color, (1.0-haze)*(1.0-push.hidden));
#endif
  }
