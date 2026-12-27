#ifndef CAVE_DARK_GLSL
#define CAVE_DARK_GLSL

// [PATCHES] darkCaves: takes away the light from all around underground. It comes from the sky: the probes of the
// indirect light know nothing of the rock over a cave. Lamps, fires and torches are drawn by other passes.
// For the fragment shaders of that light, after scene.glsl, common.glsl and tonemapping.glsl
#include "lighting/ambient.glsl"
#include "lighting/sky_vis.glsl"

layout(binding = 10) uniform sampler2D caveRoof;  // RoofMap: the highest surface of the level over each place
layout(binding = 11) uniform texture2D caveDepth;

// how much of a place lies under the ground: 1 with metres of rock over it
float caveUnder(vec3 pos) {
  const vec2  uv   = (pos.xz - scene.roofMap.xy)*scene.roofMap.z*scene.roofHeight.zw;
  const float roof = scene.roofHeight.x + textureLod(caveRoof, uv, 0).r*scene.roofHeight.y;
  return smoothstep(200.0, 500.0, roof - pos.y);
  }

// [PATCHES] skyLight: the share of the light of the sky that reaches the surface of this fragment, 1 without data
float skyLight(vec3 norm) {
  if(!skyVisReady())
    return 1.0;
  const float z    = texelFetch(caveDepth, ivec2(gl_FragCoord.xy), 0).x;
  const vec4  wpos = scene.viewProjectInv*vec4(gl_FragCoord.xy*scene.screenResInv*2.0-vec2(1), z, 1);
  return skyVisFactor(wpos.xyz/wpos.w, norm);
  }

// Below this share of the sky a place counts as closed. On the ways into the caves of Velaya the light falls to a
// half every 2 m; it is at this share 10 to 15 m in (docs/sky-visibility.md)
const float SkyLightClosed = 0.02;

// [PATCHES] darkCaves with skyLight, for light that the probes of the indirect light have gathered: where the sky
// does not reach, that much of it is taken back, the smallest light the player asked for stays. sky: skyLight()
vec3 skyDarken(vec3 color, vec3 albedo, vec3 norm, float ao, float sky) {
  if(!skyVisReady() || scene.darkRooms<=0.0)
    return color;
  const float keep  = 1.0 - scene.darkRooms*(1.0 - smoothstep(0.0, SkyLightClosed, sky));
  const vec3  least = ambientLeast(albedo, norm, ao);
  return color*keep + least*(1.0-keep);
  }

// color with its light from all around, taken back underground; the smallest light the player asked for stays
vec3 caveDarken(vec3 color, vec3 albedo, vec3 norm, float ao) {
  // with the computed light of the sky this rule has no work left
  if(scene.caveDark<=0.0 || skyVisReady())
    return color;
  const float z    = texelFetch(caveDepth, ivec2(gl_FragCoord.xy), 0).x;
  const vec4  wpos = scene.viewProjectInv*vec4(gl_FragCoord.xy*scene.screenResInv*2.0-vec2(1), z, 1);
  // a step off the surface: the face of a cliff is not under the ground it carries
  const vec3  pos  = wpos.xyz/wpos.w + norm*100.0;

  // the places around count too, so that the light of the entrance fades out over some metres
  float cover = caveUnder(pos);
  for(int i=0; i<8; ++i) {
    const float a = float(i)*0.785398;
    const float r = (i&1)==0 ? 400.0 : 900.0;
    cover += caveUnder(pos + vec3(cos(a), 0, sin(a))*r);
    }
  cover /= 9.0;
  // daylight reaches some way in: a place with open sky in part of its surroundings keeps most of it
  cover = smoothstep(0.2, 1.0, cover);

  const float keep = 1.0 - scene.caveDark*cover;
  const vec3  least = ambientLeast(albedo, norm, ao);
  return color*keep + least*(1.0-keep);
  }

#endif
