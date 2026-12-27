#version 460
#extension GL_ARB_separate_shader_objects       : enable
#extension GL_GOOGLE_include_directive          : enable
#extension GL_EXT_samplerless_texture_functions : enable


#include "lighting/tonemapping.glsl"
#include "lighting/purkinje_shift.glsl"
#include "scene.glsl"
#include "common.glsl"

layout(binding  = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding  = 1) uniform texture2D  gbufDiffuse;
layout(binding  = 2) uniform usampler2D gbufNormal;
#if defined(SURFEL_GI)
layout(binding  = 3) uniform sampler2D  surfGi;
#else
layout(binding  = 3) uniform texture2D  irradiance;
#endif
#if defined(SSAO)
layout(binding  = 4) uniform sampler2D  ssao;
#endif

#if defined(MICRORENDERING)
vec3 skyIrradiance(vec3 n);
#include "lighting/microrendering/final_gather.glsl"
#endif

#include "lighting/cave_dark.glsl"

layout(location = 0) out vec4 outColor;

vec2 uv = gl_FragCoord.xy*scene.screenResInv;

#if defined(SSAO)
float textureSsao() { return textureLod(ssao, uv, 0).r; }
#else
float textureSsao() { return 1; }
#endif

#if !defined(SURFEL_GI)
vec3 skyIrradiance(vec3 n) {
  ivec3 d;
  d.x = n.x>=0 ? 1 : 0;
  d.y = n.y>=0 ? 1 : 0;
  d.z = n.z>=0 ? 1 : 0;

  n = n*n;

  vec3 ret = vec3(0);
  ret += texelFetch(irradiance, ivec2(0,d.x), 0).rgb * n.x;
  ret += texelFetch(irradiance, ivec2(1,d.y), 0).rgb * n.y;
  ret += texelFetch(irradiance, ivec2(2,d.z), 0).rgb * n.z;

  return ret;
  }
#endif

float grayscale(vec3 color) {
  return dot(color, vec3(0.2125, 0.7154, 0.0721));
  }

vec3 luminance(ivec2 fragCoord, vec3 norm) {
#if defined(SURFEL_GI)
  vec3 ambient = textureLod(surfGi, uv, 0).rgb;
  return ambient;
#else
  vec3 ambient = scene.ambient;
#if defined(MICRORENDERING)
  vec3 indirect = finalGather(fragCoord, norm);
#else
  vec3 indirect = skyIrradiance(norm);
#endif

#if defined(MICRORENDERING)
  // [PATCHES] darkCaves: the flat light of the sky does not reach into a closed room
  const float room = probeRoomLight(gatherOpen, scene.darkRooms);
#else
  const float room = 1;
#endif
  vec3 ret  = vec3(0);
  ret += ambient*room;
  ret += indirect*0.8;
  ret += ambientNight(norm) * room;
  return ret;
#endif
  }

void main() {
  const ivec2 fragCoord = ivec2(gl_FragCoord.xy);

  const vec3  diff = texelFetch(gbufDiffuse, fragCoord, 0).rgb;
  const vec3  norm = normalFetch(gbufNormal, fragCoord);

  // const vec3  linear = vec3(1);
  const vec3  linear = textureAlbedo(diff);
  const float ao     = textureSsao();

  vec3 color = linear;
  color *= luminance(fragCoord, norm);
#if defined(SURFEL_GI)
  //NOTE: pre-exposed already
  color *= ao;
#else
  color *= ao;
  color *= scene.exposure;
#if !defined(MICRORENDERING)
  // [PATCHES] skyLight: all of this light comes from the sky, at first hand or thrown back by the land
  color *= skyLight(norm);
#endif
#endif
  color *= scene.ambientScale;
  // a setting of the player: nights and cellars never get darker than this
  color += ambientLeast(linear, norm, ao);

  color = caveDarken(color, linear, norm, ao);

  outColor = vec4(color, 1);
  // outColor = vec4(vec3(ao), 0);
  // outColor = vec4(linear, 0);
  // outColor = vec4(srgbEncode(linear), 0);
  }
