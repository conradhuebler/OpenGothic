#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(push_constant, std140) uniform PushConstant {
  vec4  color_density2; // see ZoneFog::Fog
  float sky;
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;
layout(binding = 2) uniform sampler2D seaFlags; // colours of the g-buffer

#define SEA_HAZE
#define seaDepth depth
#include "water/open_sea.glsl"

layout(location = 0) out vec4 outColor;

// Fog of the swamp or the cave around the camera, on top of the haze of the sky model
void main() {
  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const float z     = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  // from the camera: differences of places in the world jump by a pixel
  const vec4  near4 = scene.viewProjectLwcInv*vec4(ndc, 0.0, 1.0);
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, z,   1.0);
  const vec3  ray   = pos4.xyz/pos4.w - near4.xyz/near4.w;
  const float dist2 = dot(ray,ray);

  float alpha = 1.0 - exp(-push.color_density2.w*dist2);
  // The fog is a layer: less of it overhead than at the horizon
  const float up  = clamp(ray.y*inversesqrt(max(dist2,1.0)), 0.0, 1.0);
  const float sky = push.sky*mix(1.0, 0.7, up);
  if(z==1.0)
    alpha = sky; else
    // far out the sea goes over into the sky, with its fog, or a hard line would stand between the two
    alpha = mix(alpha, sky, openSeaHaze());

  // Lit by the whole sky, like the rain
  const vec3 light = (scene.ambient*3.0 + scene.sunColor*0.01)*scene.exposure;
  outColor = vec4(push.color_density2.rgb*light*alpha, alpha);
  }
