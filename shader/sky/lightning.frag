#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

// A bolt of lightning: a jagged channel with branches, from the clouds to the ground or from cloud to cloud.
// No geometry: the channel lies in a plane that faces the camera (or, between clouds, in the height of their
// underside), and every pixel asks how far its view ray passes from it there. The jags are noise with straight
// pieces in several sizes, which is what the midpoint displacement of Fournier, Fussell & Carpenter ("Computer
// Rendering of Stochastic Models", Commun. ACM 25 (1982), doi:10.1145/358523.358553) gives for a line.

layout(push_constant, std430) uniform UboPush {
  vec4  bolt;   // where it strikes, from the camera (x, z in cm), its seed, kind: 1 to the ground, 2 cloud to cloud
  float flash;  // the strike right now, 1 fading to 0
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;

layout(location = 0) out vec4 outColor;

const float CloudBase = 150000.0; // cm above the camera, where the flat deck is drawn

float hash(float p) {
  uint h = uint(int(p*8191.0)) * 747796405u + 2891336453u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)/65535.0;
  }

// straight pieces between random points
float jag(float x, float seed) {
  const float i = floor(x);
  return mix(hash(i*0.37 + seed), hash((i+1.0)*0.37 + seed), x-i) - 0.5;
  }

// Sideways offset of the channel at u (0..1 along it), as a share of its length
float channel(float u, float seed) {
  return jag(u*4.0, seed)*0.12 + jag(u*9.0, seed+3.1)*0.06 + jag(u*21.0, seed+7.7)*0.028 + jag(u*47.0, seed+11.3)*0.012;
  }

// Light of a thread at distance d, as wide as w
float thread(float d, float w) {
  return smoothstep(w, 0.0, d) + 0.25*exp(-d/(5.0*w)) + 0.02*exp(-d/(18.0*w));
  }

void main() {
  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const float z     = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  // from the camera: differences of places in the world jump by a pixel
  const vec4  far4  = scene.viewProjectLwcInv*vec4(ndc, 1.0, 1.0);
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, z,   1.0);
  const vec3  dir   = normalize(far4.xyz/far4.w);
  const float solid = z<1.0 ? length(pos4.xyz/pos4.w) : 1e12;

  const float seed  = push.bolt.z;
  const vec3  at    = vec3(push.bolt.x, 0, push.bolt.y); // from the camera
  const float away  = max(length(at.xz), 1.0);

  float t, u, s, len;
  if(push.bolt.w<1.5) {
    // to the ground: a plane through the place of the strike that faces the camera
    const vec3  n     = vec3(at.x, 0, at.z)/away;
    const float along = dot(dir, n);
    if(along<=1e-4)
      discard;
    t   = away/along;
    const vec3 hit = dir*t - at;
    // from well below the eye, where the land hides the foot wherever it really is, up into the clouds
    const float bottom = -30000.0;
    len = CloudBase - bottom;
    u   = (hit.y - bottom)/len;
    s   = dot(hit, vec3(-n.z, 0, n.x));
    } else {
    // from cloud to cloud: in the height of the underside, seen from below
    if(dir.y<=0.02)
      discard;
    t   = (CloudBase*0.93)/dir.y;
    const vec3  hit  = dir*t - vec3(at.x, CloudBase*0.93, at.z);
    const float turn = hash(seed+5.5)*6.2831853;
    const vec2  axis = vec2(cos(turn), sin(turn));
    len = 150000.0 + 200000.0*hash(seed+9.1);
    u   = dot(hit.xz, axis)/len + 0.5;
    s   = dot(hit.xz, vec2(-axis.y, axis.x));
    }
  if(u<0.0 || u>1.0 || t>=solid)
    discard;

  // never thinner than a pixel and a half, however far away
  const float w = max(45.0, t*scene.screenResInv.y*1.1);
  float light = thread(abs(s - channel(u, seed)*len), w);
  // the top of the channel is inside the cloud
  light *= push.bolt.w<1.5 ? 1.0 - smoothstep(0.93, 1.0, u) : smoothstep(0.0, 0.08, u)*(1.0 - smoothstep(0.92, 1.0, u));

  // branches leave the channel downwards and fade out
  for(int i=0; i<5; ++i) {
    const float k     = seed + float(i)*1.7;
    const float from  = 0.30 + 0.60*hash(k+0.3);
    const float reach = 0.10 + 0.22*hash(k+0.9);
    const float down  = from - u;
    if(down<0.0 || down>reach)
      continue;
    const float sideways = (hash(k+1.3)<0.5 ? -1.0 : 1.0)*(0.35 + 0.5*hash(k+2.1));
    const float sb       = channel(from, seed) + down*sideways + (channel(u, k+20.0) - channel(from, k+20.0))*0.7;
    light += thread(abs(s - sb*len), w*0.6)*0.45*(1.0 - down/reach);
    }

  // rain and haze in between
  light *= exp(-t/900000.0);
  if(light<=0.001)
    discard;

  // far brighter than anything else in the picture, at any exposure, so that it blooms
  const float power = clamp(scene.GSunIntensity*0.5*scene.exposure, 6.0, 40.0)*push.flash;
  outColor = vec4(vec3(0.75,0.82,1.0)*(light*power), 0.0);
  }
