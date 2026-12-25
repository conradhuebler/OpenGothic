#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(push_constant, std430) uniform UboPush {
  vec3 originLwc;
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform usampler2D gbufNormal;
layout(binding = 2) uniform sampler2D  depth;
layout(binding = 3) uniform sampler2D  roofMap;

// multiplied into the colours of the g-buffer
layout(location = 0) out vec4 outColor;

#define HAIL_PRINT_BINDING 4
#include "lighting/hail.glsl"

// Water in the pores of a rough surface sends more of the light back into it, where it is absorbed: Lekner and Dorf,
// "Why some things are darker when wet", Applied Optics 27(7), 1278-1280, 1988, doi:10.1364/AO.27.001278.
// One factor on the diffuse colour by how porous the material is, as here, is the model of S. Lagarde, "Water drop 3b -
// Physically based wet surfaces", 2013, https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/
// (0.2 for the most porous materials there). The g-buffer holds no material, so everything darkens alike, to about half.
void main() {
  const ivec2 fragCoord = ivec2(gl_FragCoord.xy);
  const float z         = texelFetch(depth, fragCoord, 0).r;
  const uint  code      = texelFetch(gbufNormal, fragCoord, 0).r;
  const vec3  normal    = decodeNormal(code);

  // from the camera: places in the world are too large numbers to tell one pixel from the next
  const vec2  ndc  = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const vec4  pos4 = scene.viewProjectLwcInv*vec4(ndc, z, 1.0);
  const vec3  rel  = pos4.xyz/pos4.w;

  // derivatives before any branch
  const float px  = min(length(dFdx(rel)), length(dFdy(rel)));
  const vec3  pos = rel + push.originLwc;

  // A footprint is pressed into the ground: darker, most under the wall on the side of the sun
  vec3       print  = vec3(1.0);
  const bool onSnow = (code & SurfaceSnow)!=0u;
  if((scene.hail>0.0 || onSnow) && z<1.0) {
    const Tread t = treadAt(pos, normal, px, code);
    if(t.press>0.0 && onSnow) {
      // deep snow: the shade in the hollow is lit by the blue of the sky
      print = mix(vec3(1.0), vec3(0.73, 0.78, 0.87)*(1.0 - 0.24*t.wall), t.press);
      }
    else if(t.press>0.0) {
      print = vec3(1.0 - t.press*(0.18 + 0.2*t.wall)*smoothstep(0.02, 0.25, hailLayerAt(pos, normal, px, code)));
      }
    // a thin shadow line along the pushed up edge
    if(onSnow)
      print *= 1.0 - 0.09*t.rim;
    }
  // a dry day with prints in snow only
  if(scene.wetness<=0.0 && scene.puddles<=0.0 && print==vec3(1.0))
    discard;

  const Wetness w = wetnessAt(pos, normal, length(rel), 0.0, code);
  if(w.wet<=0.002 && print==vec3(1.0))
    discard;

  // The colours of the g-buffer are sRGB: 0.75 there is half the light
  const float strength = min(scene.wetStrength, 2.0);
  // wet leaves and blades lose more of their pale look
  const float soaked   = isPlant(code, normal) ? 0.67 : 0.75;
  const float dark     = pow(mix(1.0, soaked, w.wet), strength)*mix(1.0, 0.92, w.puddle);
  // alpha holds the flags of the g-buffer
  outColor = vec4(dark*print, 1.0);
  }
