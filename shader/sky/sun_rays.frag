#version 450
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D rays;
layout(binding = 2) uniform sampler2D depth;

#include "sky/cloud_deck.glsl"

layout(location = 0) out vec4 outColor;

const float Strength  = 0.7;
const float Dimming   = 0.6;  // what shadowed air takes from the picture behind it, next to what lit air adds
const float SkyShare  = 0.3;  // the sky has its own glow around the sun: less is added there
const float Forward   = 0.76; // how much of the light keeps its direction (g of Henyey and Greenstein)
const float Sideways  = 0.06; // share seen from the side, next to looking into the light
const float Range     = 120.0; // m, as in sun_rays.comp
const float Veil      = 0.65;  // share of the light of open air that is not drawn
const float Unseen    = 0.3;   // strength left with the light far out of the picture
const float Falloff   = 45.0;

// Shape of the phase function of Henyey and Greenstein ("Diffuse radiation in the Galaxy", The Astrophysical
// Journal 93, 70, 1941, doi:10.1086/144246), scaled to 1 for a look straight into the light
float phase(float cosTheta) {
  const float a = (1.0-Forward)*(1.0-Forward);
  return pow(a/(1.0 + Forward*Forward - 2.0*Forward*cosTheta), 1.5);
  }

// Half resolution to full: of the four texels around, those at the depth of this pixel count (joint bilateral
// upsampling: Kopf et al., ACM Transactions on Graphics 26(3), 2007, doi:10.1145/1276377.1276497)
float raysAt(vec2 uv, float zLin) {
  const ivec2 size = textureSize(rays, 0);
  const vec2  p    = uv*vec2(size) - 0.5;
  const ivec2 p0   = ivec2(floor(p));
  const vec2  f    = p - vec2(p0);

  float sum    = 0;
  float weight = 0;
  for(int i=0; i<4; ++i) {
    const ivec2 o = ivec2(i&1, i>>1);
    const vec2  v = texelFetch(rays, clamp(p0+o, ivec2(0), size-1), 0).rg;
    const float b = (o.x==1 ? f.x : 1.0-f.x) * (o.y==1 ? f.y : 1.0-f.y);
    const float d = abs(v.g-zLin)/max(zLin, 1.0);
    const float w = b/(0.01 + d);
    sum    += v.r*w;
    weight += w;
    }
  return sum/max(weight, 1e-6);
  }

void main() {
  if(scene.underWater!=0)
    discard;

  const vec2  uv    = gl_FragCoord.xy*scene.screenResInv;
  const float z     = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  const float r     = raysAt(uv, linearDepth(z, scene.clipInfo));

  const vec4  near  = scene.viewProjectLwcInv*vec4(uv*2.0-1.0, 0, 1);
  const vec4  far   = scene.viewProjectLwcInv*vec4(uv*2.0-1.0, min(z, 0.9999), 1);
  const vec3  way   = far.xyz/far.w - near.xyz/near.w;
  const vec3  view  = normalize(way);
  // share of the weight of sun_rays.comp that lies in front of the surface, lit or not
  const float air0  = 1.0 - exp(-min(length(way)*0.01, Range)/Falloff);
  const float shape = mix(Sideways, 1.0, phase(dot(view, scene.lightDir)));

  // no rays from a light at the horizon: it has no shadows any more
  const float up    = smoothstep(0.0, 0.06, scene.lightDir.y);
  // the haze the user chose and the fog of the weather make the air thicker. hazeStrength is the cube of the slider
  const float air   = 0.5 + 0.5*pow(clamp(scene.hazeStrength, 0.0, 2.0), 1.0/3.0) + 1.5*scene.weather.z;

  // scene.lightColor is the light under the clouds over the whole land, the march has the clouds of each place
  // Lit air adds light, shadowed air takes some from what is behind it: in front of a dark wood the rays are bright,
  // in front of the bright sky the shadows are dark bands, and the open sky keeps its color
  // With the sun out of the picture the rays are weaker: what is left of them then is mostly a veil. The angle from
  // the middle of the view, fading between about 40 and 75 degrees
  const vec4  mid0 = scene.viewProjectLwcInv*vec4(0, 0, 0, 1);
  const vec4  mid1 = scene.viewProjectLwcInv*vec4(0, 0, 0.9999, 1);
  const vec3  ahead = normalize(mid1.xyz/mid1.w - mid0.xyz/mid0.w);
  const float facing = mix(Unseen, 1.0, smoothstep(0.25, 0.77, dot(ahead, scene.lightDir)));

  const float k    = shape*up*air*facing*Strength*scene.sunRays;
  // The rays are the difference between lit and shadowed air. What all the air has when nothing shadows it is only a
  // veil over the picture, looking into the sun: most of it is left out
  const float add  = max(r - Veil*air0, 0.0)*k*(z>=1.0 ? SkyShare : 1.0);
  const float take = max(air0-r, 0.0)*k*Dimming;
  outColor = vec4(scene.lightColor*(add*scene.exposure/cloudSunAverage()), min(take, 0.9));
  }
