#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

// Grass and flowers of the engine (common/graphics/grass.h): every instance is a tuft of blades or a few flowers,
// their vertices are made up here.

#include "scene.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

struct Clump {
  float x, y, z;
  uint  color; // rgb of the ground, height in cm
  uint  info;  // seed 16 bit, rank 8 bit, species of a flower 8 bit
  uint  slope; // x and z of the normal of the ground
  };

layout(binding = 1, std430) readonly buffer Clumps {
  Clump clump[];
  };

layout(push_constant, std430) uniform UboPush {
  float range;
  uint  kind;  // 0 grass, 1 flowers, 2 herbs; 3 flowers and 4 herbs far off, as specks of colour
  float thin;  // [PATCHES] grassThinning, 1 as tuned
  float grow;  // 0 to 1: plants of the tile from the rank `from` on grow in, see grass.cpp
  float from;
  } push;

#include "wind.glsl"

layout(location = 0) out vec3 outColor;
layout(location = 1) out vec3 outNormal;
#if defined(MOTION_VECTORS)
layout(location = 2) out vec4 outPrevClip;
#endif

const uint  BladeVertices = 9u;
const uint  HeadVertices  = 72u;
const uint  StemVertices  = 438u;
const uint  NettleVertices = 804u;
const uint  DandyVertices  = 222u;
const float Pi2 = 6.2831853;

float rnd(inout uint s) {
  s = s*747796405u + 2891336453u;
  uint w = ((s >> ((s >> 28u) + 4u)) ^ s)*277803737u;
  return float((w >> 22u) ^ w)*(1.0/4294967296.0);
  }

vec2 turn(float a) {
  return vec2(cos(a), sin(a));
  }

// share of the plants still drawn at a horizontal distance as tuned, keepAt of grass.cpp without thinning and fading
float baseAt(float d) {
  float k = mix(1.0, 0.35, smoothstep(1200.0, 3000.0, d));
  return k*mix(1.0, 0.4, smoothstep(3000.0, 7000.0, d));
  }

// A part of a plant that only the nearer ones have. Each grows at a distance of its own between `near` and `far`,
// over `len`, so that no front of denser meadow walks ahead of the eye
float detail(float dist, uint seed, uint part, float near, float far, float len) {
  uint  h   = seed*193u + part;
  const float end = mix(near, far, rnd(h));
  return smoothstep(0.0, 1.0, (end - dist)/len);
  }

// Far off a head of a flower is a speck of its colour, facing the eye. It is as large as the head, but at least some
// pixels wide, so that it does not flicker; grown that way it takes more of the colour of the ground, so the meadow is
// not painted over
void speck(uint corner, vec3 at, float size, float there, vec3 petal, vec3 ground, out vec3 world, out vec3 color, out vec3 normal) {
  const vec3  view  = at - scene.camPos;
  const float len   = max(length(view), 1.0);
  const float pixel = len/max(abs(scene.project[1][1])*0.5*float(scene.screenRes.y), 1.0);
  const vec3  right = normalize(vec3(-view.z, 0.0, view.x));
  const vec3  up    = normalize(cross(right, view/len));
  // a head lies flat: seen at a shallow angle it is a narrow strip, a little more than that by its cup
  const float high  = clamp(1.3*abs(view.y)/len + 0.25, 0.3, 1.0);
  const vec2  want  = vec2(1.4, 1.2*high)*min(size, 8.0);
  // the least width comes in with the plant, and its colour out of the ground: else a dot of full size pops up
  const vec2  have  = max(max(want, vec2(1.6*pixel*there)), vec2(0.001));
  const vec2  c[6]  = vec2[6](vec2(-0.5,0.0), vec2(0.0,-0.5), vec2(0.5,0.0), vec2(-0.5,0.0), vec2(0.5,0.0), vec2(0.0,0.5));
  world  = at + right*(c[corner].x*have.x*1.25) + up*(c[corner].y*have.y*1.25);
  color  = mix(ground*1.2, petal, clamp((want.x*want.y)/(have.x*have.y), 0.4, 0.85)*there);
  normal = normalize(vec3(0.0, 1.0, 0.0) - vec3(view.x, 0.0, view.z)*(0.5/len));
  }

// The wind of wind.glsl on a plant much smaller than a bush: a lean with the gusts and a swing of its own
vec3 sway(vec2 at, float height, float t, float own, float phase) {
  const vec2  dir   = scene.wind.xy;
  const float storm = scene.windStorm;
  const float along = dot(at, dir);
  const float across= at.x*dir.y - at.y*dir.x;
  const float gust  = clamp(0.5 + 0.3*sin(along*0.0004 - scene.windGust + 1.5*own) +
                            0.2*sin(along*0.0011 + across*0.0006 - 2.0*scene.windGust), 0.0, 1.0);
  // ripples that run over the meadow on a calm day already
  float a = 0.05 + 0.07*cos(phase + along*0.006 + 2.0*own) + 0.03*cos(2.0*phase + across*0.011);
  a += storm*(0.15 + 0.45*gust + 0.12*cos(5.0*phase + Pi2*own));
  const vec2 off = dir*(min(a, 0.75)*height*t*t);
  return vec3(off.x, -dot(off,off)/max(2.0*height, 1.0), off.y);
  }

// what moves a point of a plant, standing still at world
vec3 moved(vec3 root, vec3 world, float height, float t, float own, bool prev) {
  const float phase = prev ? scene.wind.w : scene.wind.z;
  vec3 ret  = sway(root.xz, height, t, own, phase);
  vec3 push_ = bendOffset(0.0, vec3(0, height*t, 0), world, prev);
  // a blade moves no farther than it is long
  const float l = length(push_.xz);
  push_.xz *= min(1.0, 0.8*height*t/max(l, 0.001));
  push_.y   = max(push_.y, -0.75*height*t);
  return ret + push_;
  }

void main() {
  const Clump c    = clump[gl_InstanceIndex];
  const vec3  pos  = vec3(c.x, c.y, c.z);
  const float dist = length(pos.xz - scene.camPos.xz);
  const float rank = float((c.info >> 16u) & 0xFFu)/256.0;
  const float base = baseAt(dist);
  // flowers and the yellow herbs stay farther than the grass: far off they cost little
  const bool  blooms = push.kind==1u || push.kind>=3u || (push.kind==2u && (c.info >> 24u)!=1u);
  const float thin   = blooms ? push.thin*0.6 : push.thin;
  const float kept   = pow(base, thin);
  // Every plant grows in over a long way of its own, by its rank: the last of a thinned share
  float       fade = clamp((kept*1.3 - rank)/(0.3*min(1.0, pow(base, thin-1.0))), 0.0, 1.0);
  // and towards the view distance, from 60 to 100 % of it, a fifth of it each
  fade *= smoothstep(0.0, 1.0, (push.range*(1.0 - 0.2*rank) - dist)/(0.2*push.range));
  if(rank>=push.from)
    fade *= smoothstep(0.0, 1.0, push.grow);
  // thinned more than usual, what is left stands wider and a little taller for the rest
  const float wider = min(pow(base, -0.5*max(thin-1.0, 0.0)), 2.5);

  const vec2  slope  = unpackSnorm2x16(c.slope);
  const float slopeY = sqrt(max(1.0 - dot(slope,slope), 0.25));
  const vec3  ground = vec3(uvec3(c.color, c.color >> 8u, c.color >> 16u) & 0xFFu)/255.0;
  const float tall   = float(c.color >> 24u);
  const uint  seed   = c.info & 0xFFFFu;
  const uint  vert   = uint(gl_VertexIndex);

  // 0 for a whole flower, 1 for its speck; every plant changes over at a distance of its own, as speckStart of grass.cpp
  float far_ = 0.0;
  if(blooms && push.thin>0.0) {
    uint        h  = seed*389u + 7u;
    const float at = max(3000.0/push.thin, 1600.0)*(1.0 + 0.35*rnd(h));
    far_ = smoothstep(at-200.0, at+200.0, dist);
    }
  const float whole = sqrt(1.0 - far_);

  vec3  world  = pos;
  vec3  color  = ground;
  vec3  normal = vec3(0,1,0);
  vec3  root   = pos;
  float height = 0.0;
  float t      = 0.0;
  float own    = 0.0;

  if(push.kind==0u) {
    const uint blade = vert/BladeVertices;
    const uint k     = vert%BladeVertices;
    uint  s  = seed*16u + blade;
    own      = rnd(s);
    // the further, the fewer and wider blades
    if(blade>=6u)
      fade *= detail(dist, seed, blade, 2000.0, 3600.0, 1000.0);
    else if(blade>=3u)
      fade *= detail(dist, seed, blade, 4500.0, 6500.0, 1200.0);
    // graupel lies down the grass
    height = tall*(0.7 + 0.7*rnd(s))*fade*(1.0 - 0.35*scene.hail)*min(sqrt(wider), 1.3);

    const vec2 at = turn(Pi2*rnd(s))*(20.0*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - 1.5, at.y);

    const vec2  face  = turn(Pi2*rnd(s));
    const vec2  side  = vec2(-face.y, face.x);
    const float lean  = 0.15 + 0.55*rnd(s);
    const float width = (0.95 + 0.8*rnd(s))*(1.0 + 2.8*smoothstep(1000.0, 6000.0, dist))*min(fade*2.0, 1.0)*wider;

    const float along[9]  = float[9](0.0, 0.0, 0.55,  0.55, 0.0, 0.55,  0.55, 0.55, 1.0);
    const float across[9] = float[9](-1.0, 1.0, -1.0, -1.0, 1.0, 1.0,  -1.0, 1.0, 0.0);
    t = along[k];
    const vec2 off = face*(lean*height*t*t) + side*(across[k]*width*(1.0 - 0.45*t));
    world  = root + vec3(off.x, height*t*(1.0 - 0.25*lean*t), off.y);
    // near to straight up, as the ground is lit; slanted enough to count as a plant to the weather
    normal = normalize(vec3(face.x*0.55, 1.0, face.y*0.55));

    // of the colour of the ground, lighter and greener towards the tip
    vec3 tip = mix(ground*vec3(1.6, 1.7, 1.35), vec3(0.42, 0.46, 0.17), 0.3);
    color = mix(ground*0.9, tip, t)*(0.85 + 0.3*rnd(s));
    if(rnd(s)<0.08)
      color = mix(color, vec3(0.47, 0.40, 0.21), 0.6*t);
    }
  else if(push.kind==1u || push.kind==3u) {
    const bool dot_ = push.kind==3u;
    const uint head = dot_ ? vert/6u : vert/HeadVertices;
    const uint k    = dot_ ? 6u + vert%6u : vert%HeadVertices;
    const uint kind = c.info >> 24u;
    uint  s  = seed*4u + head;
    own      = rnd(s);
    if(head>0u && (rnd(s) > (head==1u ? 0.7 : 0.4)))
      fade = 0.0;
    if(head>0u)
      fade *= detail(dist, seed, head, 2000.0, 3600.0, 1000.0);
    height = tall*(0.8 + 0.35*rnd(s))*fade*(1.0 - 0.3*scene.hail);

    const vec2 at = turn(Pi2*rnd(s))*(13.0*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - 1.0, at.y);
    const vec2  nod  = turn(Pi2*rnd(s))*(0.3*rnd(s));
    const float spin = Pi2*rnd(s);
    const vec3  up   = normalize(vec3(nod.x, 1.0, nod.y));
    const vec3  ax   = normalize(cross(up, vec3(0,0,1)));
    const vec3  az   = cross(ax, up);
    const vec3  top  = root + vec3(nod.x*height*0.6, height, nod.y*height*0.6);

    float size  = 4.3;
    vec3  petal = vec3(0.80, 0.79, 0.72);
    vec3  heart = vec3(0.74, 0.57, 0.12);
    if(kind==1u) {        // poppy
      size  = 6.2;
      petal = vec3(0.63, 0.15, 0.08);
      heart = vec3(0.10, 0.07, 0.07);
      }
    else if(kind==2u) {   // cornflower
      size  = 4.4;
      petal = vec3(0.26, 0.33, 0.64);
      heart = vec3(0.19, 0.15, 0.37);
      }
    else if(kind==3u) {   // buttercup
      size  = 3.4;
      petal = vec3(0.78, 0.63, 0.10);
      heart = vec3(0.60, 0.43, 0.06);
      }
    else if(kind==4u) {   // bellflower
      size  = 3.5;
      petal = vec3(0.40, 0.30, 0.58);
      heart = petal*0.8;
      }
    else if(kind==5u) {   // red clover
      size  = 2.8;
      petal = vec3(0.60, 0.23, 0.42);
      }
    else if(kind==6u) {   // white clover
      size  = 2.3;
      petal = vec3(0.78, 0.78, 0.68);
      }
    else if(kind==7u) {   // yarrow
      size  = 5.0;
      petal = vec3(0.74, 0.73, 0.63);
      heart = vec3(0.62, 0.60, 0.44);
      }
    else if(kind==8u) {   // lady's smock
      size  = 2.9;
      petal = vec3(0.68, 0.55, 0.74);
      heart = vec3(0.62, 0.62, 0.30);
      }
    size *= (0.8 + 0.4*own)*min(fade*1.5, 1.0)*(1.0 + 1.4*smoothstep(900.0, 4000.0, dist))*min(sqrt(wider), 1.5);
    const bool clover = kind==5u || kind==6u;
    // white and yellow must not shine in the night brightness of the player
    const float night = mix(0.6, 1.0, clamp(scene.ambientScale, 0.0, 1.0));

    if(dot_) {
      t = 1.0;
      if(far_<=0.001)
        height = 0.0;
      speck(k-6u, top + vec3(0, kind==4u ? -size*0.8 : size*0.3, 0), size*sqrt(far_), min(fade*1.5, 1.0), petal*night, ground, world, color, normal);
      }
    else if(k<6u) {
      // the stem
      const float along[6]  = float[6](0.0, 0.0, 1.0, 1.0, 0.0, 1.0);
      const float across[6] = float[6](-1.0, 1.0, -1.0, -1.0, 1.0, 1.0);
      t = along[k];
      const vec2 face = turn(spin);
      world  = mix(root, top, t) + vec3(face.x, 0, face.y)*(across[k]*0.35*whole*min(fade*2.0, 1.0)*(1.0 + smoothstep(1000.0, 4000.0, dist)));
      normal = normalize(vec3(face.y*0.55, 1.0, -face.x*0.55));
      color  = mix(ground*0.9, mix(ground*1.4, vec3(0.30, 0.36, 0.13), 0.5), t);
      } else {
      t = 1.0;
      // shy of rain and night
      const float shut = clamp(max(scene.weather.x*1.5, scene.isNight*0.8), 0.0, 1.0);
      size *= whole;

      uint  corner = 0u;
      uint  i      = 0u;
      float radius = 0.0;
      float lift   = 0.0;
      float angle  = spin;
      if(k<54u) {
        // the petals, a fan of 16 around the middle
        i      = (k-6u)/3u;
        corner = (k-6u)%3u;
        if(corner!=0u) {
          const uint  r    = (i + corner - 1u)%16u;
          const float a    = float(r)*(Pi2/16.0);
          const bool  even = (r & 1u)==0u;
          angle = spin + a;
          if(kind==0u) {
            radius = even ? 1.0 : 0.4;
            lift   = 0.12;
            }
          else if(kind==1u) {
            radius = 0.7 + 0.3*abs(cos(2.0*a));
            lift   = 0.5;
            }
          else if(kind==2u) {
            radius = even ? 1.0 : 0.45;
            lift   = even ? 0.4 : 0.12;
            }
          else if(kind==3u) {
            radius = 0.65 + 0.35*abs(cos(2.5*a));
            lift   = 0.55;
            }
          else if(kind==4u) {
            radius = even ? 0.95 : 0.7;
            lift   = even ? -1.5 : -1.2;
            }
          else if(clover) {
            // a round head of many small flowers
            radius = even ? 1.0 : 0.78;
            lift   = -0.1;
            }
          else if(kind==7u) {
            radius = even ? 1.0 : 0.76;
            lift   = 0.06;
            }
          else {
            radius = 0.3 + 0.7*abs(cos(2.0*a));
            lift   = 0.18;
            }
          }
        else if(clover) {
          lift = 0.95;
          }
        color = petal*(corner==0u ? (clover ? 1.1 : 0.72) : (clover ? 0.82 : 1.0));
        } else {
        // the middle
        i      = (k-54u)/3u;
        corner = (k-54u)%3u;
        if(corner!=0u && kind!=4u) {
          angle  = spin + float((i + corner - 1u)%6u)*(Pi2/6.0);
          radius = kind==7u ? 0.6 : 0.32;
          }
        lift  = kind==4u ? 0.0 : (corner==0u ? 0.3 : 0.16);
        color = heart;
        }
      // a bell hangs from the bent end of its stem
      if(kind!=4u && !clover) {
        radius *= 1.0 - 0.4*shut;
        lift   += 0.7*shut*radius;
        }
      const vec2 r = turn(angle);
      world  = top + (ax*r.x + az*r.y)*(radius*size) + up*(lift*size);
      if(kind==4u)
        world += vec3(nod.x, -0.2, nod.y)*(size*1.5);
      normal = normalize(vec3(r.x*0.55, 1.0, r.y*0.55));
      color *= night;
      // the clovers have their leaf of three on the stalk in place of a middle
      if(clover && k>=54u) {
        const uint  id  = (k-54u)/6u;
        const uint  q   = (k-54u)%6u;
        const float u[6] = float[6](0.0, 0.62, 1.0, 0.0, 1.0, 0.62);
        const float w[6] = float[6](0.0, 1.0, 0.0, 0.0, 0.0, -1.0);
        const vec2  d    = turn(spin + float(id)*(Pi2/3.0));
        const vec3  from = mix(root, top, 0.45);
        const float len  = 3.4*whole*min(fade*2.0, 1.0);
        world  = from + vec3(d.x, 0, d.y)*(u[q]*len) + vec3(-d.y, 0, d.x)*(w[q]*0.62*len) + vec3(0, 0.3*u[q]*len, 0);
        normal = normalize(vec3(d.x*0.4, 1.0, d.y*0.4));
        color  = vec3(0.27, 0.40, 0.14)*(u[q]>0.5 && u[q]<0.9 ? 1.15 : 1.0);
        }
      }
    if(!dot_ && far_>=0.999)
      height = 0.0;
    }

  if(push.kind==4u) {
    // the heads of St John's wort and dandelion, far off; placed as below
    const uint species = c.info >> 24u;
    const bool dandy   = species==2u;
    const uint stem    = vert/6u;
    uint  s  = seed*4u + stem;
    own      = rnd(s);
    if(stem>0u)
      fade *= detail(dist, seed, stem, 1500.0, 3000.0, 900.0);
    height = tall*(0.75 + 0.35*rnd(s))*fade*(1.0 - 0.25*scene.hail);
    const float reach = stem==0u ? (dandy ? 4.0 : 8.0) : (dandy ? 14.0 : 24.0);
    const vec2  at    = turn(Pi2*rnd(s))*(reach*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - (dandy ? 0.3 : 1.5), at.y);
    const vec2  nod   = turn(Pi2*rnd(s))*((dandy ? 0.25 : 0.09)*rnd(s));
    rnd(s);
    const float seeds = rnd(s);
    if(dandy && stem>0u && seeds>0.75)
      height = 0.0;
    const vec3  top   = root + vec3(nod.x*height, height, nod.y*height);
    const float night = mix(0.6, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
    // a dandelion head or the whole cluster of a wort
    const bool  clock = dandy && seeds<0.22;
    const float size  = (dandy ? 3.1 : 5.5)*min(fade*2.0, 1.0)*(1.0 + 0.9*smoothstep(900.0, 4000.0, dist));
    const vec3  petal = clock ? vec3(0.72, 0.72, 0.68) : (dandy ? vec3(0.93, 0.66, 0.03) : vec3(0.88, 0.74, 0.08));
    speck(vert%6u, top + vec3(0, 1.0, 0), size*sqrt(far_), min(fade*2.0, 1.0), petal*night, ground, world, color, normal);
    t = 1.0;
    if(far_<=0.001)
      height = 0.0;
    }

  if(push.kind==2u) {
    // Stinging nettle (species 1): a single square stem with pairs of large heart shaped, sharply toothed leaves that
    // droop, each pair crosswise to the next, pale flower tassels in the axils. St John's wort (species 0): a tall
    // stem with many small opposite leaves, branched at the top into a flat cluster of small five pointed stars with
    // long stamens. Dandelion (species 2): a rosette of jagged leaves on the ground and bare stalks with one dense
    // head each, some gone to seed
    const uint species = c.info >> 24u;
    const bool nettle  = species==1u;
    const bool dandy   = species==2u;
    const uint size_   = nettle ? NettleVertices : (dandy ? DandyVertices : StemVertices);
    const uint stem    = vert/size_;
    const uint k       = vert%size_;
    uint  s  = seed*4u + stem;
    own      = rnd(s);
    if(stem>0u)
      fade *= nettle ? detail(dist, seed, stem, 2200.0, 3600.0, 1000.0) : detail(dist, seed, stem, 1500.0, 3000.0, 900.0);
    height = tall*(nettle ? 0.8 + 0.25*rnd(s) : 0.75 + 0.35*rnd(s))*fade*(1.0 - 0.25*scene.hail);

    const float reach = stem==0u ? (dandy ? 4.0 : 8.0) : (dandy ? 14.0 : (nettle ? 20.0 : 24.0));
    const vec2  at    = turn(Pi2*rnd(s))*(reach*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - (dandy ? 0.3 : 1.5), at.y);
    const vec2  nod   = turn(Pi2*rnd(s))*((dandy ? 0.25 : 0.09)*rnd(s));
    const float spin  = Pi2*rnd(s);
    const float seeds = rnd(s);
    const vec3  top   = root + vec3(nod.x*height, height, nod.y*height);
    const float open_ = min(fade*2.0, 1.0)*whole;
    const float thick = 1.0 + smoothstep(1500.0, 5000.0, dist);
    const float night = mix(0.6, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
    // a second or third stalk of a dandelion only sometimes
    if(dandy && stem>0u && seeds>0.75)
      height = 0.0;

    const float along_[6]  = float[6](0.0, 0.0, 1.0, 1.0, 0.0, 1.0);
    const float across_[6] = float[6](-1.0, 1.0, -1.0, -1.0, 1.0, 1.0);
    world  = root;
    normal = vec3(0,1,0);
    if(k<6u || (nettle && k<12u)) {
      // the stalk; of the nettle two crossed faces in two shades, which reads as its square stem
      const bool second = k>=6u;
      const vec2 face   = turn(spin + (second ? Pi2*0.25 : 0.0));
      const float wide  = nettle ? 0.6 : (dandy ? 0.32 : 0.6);
      world  = mix(root, top, along_[k%6u]) + vec3(face.x, 0, face.y)*(across_[k%6u]*wide*(1.0 - 0.4*along_[k%6u])*open_*thick);
      normal = normalize(vec3(face.y*0.55, 1.0, -face.x*0.55));
      color  = nettle ? vec3(0.27, 0.35, 0.15)*(second ? 0.75 : 1.1) : (dandy ? vec3(0.42, 0.40, 0.19) : vec3(0.37, 0.29, 0.13));
      }
    else if(nettle) {
      if(k<732u) {
        // 10 leaves, 3 pieces along each half, two teeth on each piece
        const uint  id    = (k-12u)/72u;
        const uint  j     = (k-12u)%72u;
        const uint  pair  = id/2u;
        const uint  seg   = j/12u;
        const uint  half_ = seg/3u;
        const uint  part  = seg%3u;
        const uint  q     = j%12u;
        const float a     = spin + float(pair)*(Pi2*0.25) + float(id%2u)*(Pi2*0.5);
        const vec2  dir   = turn(a);
        const float grown[5] = float[5](0.85, 1.0, 0.92, 0.68, 0.38);
        const float size  = grown[pair]*(0.9 + 0.2*own)*clamp(tall/60.0, 0.75, 1.2);
        const float len   = 14.0*size*open_;
        const float wide  = 6.6*size*open_*(half_==0u ? -1.0 : 1.0);
        const vec3  from  = mix(root, top, 0.14 + 0.205*float(pair));
        // the outline of a heart: broad just behind the stalk of the leaf, drawn out to a point
        const float at_u[4] = float[4](-0.04, 0.30, 0.64, 1.0);
        const float at_w[4] = float[4](0.55, 0.82, 0.48, 0.0);
        const float um[4]   = float[4](0.06, 0.30, 0.64, 1.0);
        float u = 0.0, w = 0.0;
        const float u0 = at_u[part], u1 = at_u[part+1u];
        const float w0 = at_w[part], w1 = at_w[part+1u];
        if(q==0u)      { u = um[part]; }
        else if(q==1u) { u = u0; w = w0; }
        else if(q==2u) { u = um[part+1u]; }
        else if(q==3u) { u = um[part+1u]; }
        else if(q==4u) { u = u0; w = w0; }
        else if(q==5u) { u = u1; w = w1; }
        else {
          // a tooth from the edge, leaning to the tip
          const uint  n  = (q-6u)/3u;
          const uint  p  = (q-6u)%3u;
          const float t0 = float(n)*0.5, t1 = t0 + 0.5;
          if(p==0u)      { u = mix(u0,u1,t0); w = mix(w0,w1,t0); }
          else if(p==2u) { u = mix(u0,u1,t1); w = mix(w0,w1,t1); }
          else           { u = mix(u0,u1,t1+0.12); w = mix(w0,w1,t0+0.1) + 0.24*(1.0-0.5*max(u0,0.0)); }
          }
        u = min(u, 1.04);
        const float out_ = 1.6 + u*len;
        const float lift = len*(0.16*u - 0.50*u*u) + abs(w)*abs(wide)*0.22;
        world  = from + vec3(dir.x, 0, dir.y)*out_ + vec3(-dir.y, 0, dir.x)*(w*wide) + vec3(0, max(lift, 1.0 - (from.y - root.y)), 0);
        normal = normalize(vec3(dir.x*0.4 - dir.y*sign(w)*0.3, 1.0, dir.y*0.4 + dir.x*sign(w)*0.3));
        // midrib pale, the two halves in slightly different shades, older leaves darker
        color  = (w==0.0 ? vec3(0.30, 0.38, 0.18) : vec3(0.17, 0.26, 0.11)*(half_==0u ? 0.9 : 1.08))*(0.88 + 0.06*float(pair));
        }
      else if(k<804u) {
        // tassels of tiny flowers hang from the axils between the leaves
        const uint  id   = (k-732u)/6u;
        const uint  q    = (k-732u)%6u;
        const uint  node = id/4u;
        const float a    = spin + float(node+1u)*(Pi2*0.25) + float(id%4u)*(Pi2*0.25) + 0.6;
        const vec2  d    = turn(a);
        const vec3  from = mix(root, top, 0.345 + 0.205*float(node));
        const float u    = along_[q];
        const float len  = (4.5 + 2.0*fract(float(id)*0.618))*open_;
        world  = from + vec3(d.x, 0, d.y)*(0.5 + 2.8*u*open_) - vec3(0, len*u*u, 0) +
                 vec3(-d.y, 0, d.x)*(across_[q]*0.3*open_*thick);
        normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
        color  = vec3(0.52, 0.56, 0.32);
        }
      }
    else if(dandy) {
      const vec3 head = top + vec3(0, 0.3, 0);
      // the seed clock is a ball
      const bool clock = seeds<0.22;
      if(k<114u) {
        // 6 leaves flat in a rosette, teeth pointing back to the root
        if(stem==0u) {
          const uint  id   = (k-6u)/18u;
          const uint  j    = (k-6u)%18u;
          const uint  seg  = j/6u;
          const uint  side = (j%6u)/3u;
          const uint  q    = j%3u;
          const float a    = spin + float(id)*(Pi2/6.0) + 0.4*sin(float(id)*7.0 + spin*3.0);
          const vec2  d    = turn(a);
          const float len  = 16.0*(0.75 + 0.35*fract(float(id)*0.618 + own))*open_;
          float u = float(seg)/3.0, w = 0.0;
          if(q==1u) {
            u += 0.05;
            w  = (seg==2u ? 0.20 : 0.24 - 0.02*float(1u-seg))*(side==0u ? -1.0 : 1.0);
            }
          else if(q==2u) {
            u = float(seg+1u)/3.0;
            }
          const float lift = 1.5 + 8.0*u*(1.0-0.75*u);
          world  = root + vec3(d.x, 0, d.y)*(u*len) + vec3(-d.y, 0, d.x)*(w*len) + vec3(0, lift*open_, 0);
          normal = normalize(vec3(d.x*0.2, 1.0, d.y*0.2));
          color  = vec3(0.29, 0.45, 0.11)*(w==0.0 ? 1.2 : 1.0);
          }
        }
      else if(height>0.0 && !clock && k<198u) {
        // many thin rays in two layers, the inner one raised
        const uint  i     = (k-114u)/3u;
        const uint  q     = (k-114u)%3u;
        const bool  inner = i>=16u;
        const float n     = inner ? 12.0 : 16.0;
        const float a     = spin + (float(inner ? i-16u : i) + (q==1u ? -0.62 : (q==2u ? 0.62 : 0.0)))*(Pi2/n);
        const float R     = (inner ? 2.1 : 3.1)*open_*(1.0 + 1.2*smoothstep(900.0, 4000.0, dist));
        const float shut  = clamp(max(scene.weather.x*1.5, scene.isNight*0.8), 0.0, 1.0);
        const vec2  d     = turn(a);
        const float r     = q==0u ? 0.0 : R*(1.0 - 0.55*shut);
        const float up_   = q==0u ? (inner ? 0.9 : 0.0) : (inner ? 1.1 : 0.25) + 2.2*shut;
        world  = head + vec3(d.x*r, up_, d.y*r);
        normal = normalize(vec3(d.x*0.4, 1.0, d.y*0.4));
        color  = vec3(0.93, 0.66, 0.03)*(q==0u ? 0.78 : (inner ? 1.08 : 1.0))*night;
        }
      else if(height>0.0 && clock) {
        // 36 fine stalks with their little parachutes, spread over a ball
        const uint  i = (k-114u)/3u;
        const uint  q = (k-114u)%3u;
        if(i<36u) {
          const float y  = 1.0 - (float(i)+0.5)/18.0;
          const float rr = sqrt(max(1.0-y*y, 0.0));
          const vec3  d  = vec3(cos(float(i)*2.39996 + spin)*rr, y, sin(float(i)*2.39996 + spin)*rr);
          const vec3  e  = normalize(cross(d, vec3(0.31, 0.52, 0.79)));
          const float R  = 3.0*open_*(1.0 + 1.0*smoothstep(900.0, 4000.0, dist));
          world  = head + vec3(0, R*0.6, 0) + d*(q==0u ? 0.3 : R) + e*(q==0u ? 0.0 : (q==1u ? -0.42 : 0.42));
          normal = normalize(vec3(d.x*0.4, 1.0, d.z*0.4));
          color  = (q==0u ? vec3(0.45, 0.43, 0.34) : vec3(0.80, 0.80, 0.76))*night;
          }
        }
      }
    else {
      const vec3 ax = vec3(cos(spin), 0, sin(spin));
      const vec3 az = vec3(-ax.z, 0, ax.x);
      // four branches spread the cluster flat
      const vec3 tips[5] = vec3[5](top + ax*(7.0*open_), top + az*(6.0*open_) - vec3(0, 0.8, 0),
                                   top - ax*(6.5*open_) + vec3(0, 0.6, 0), top - az*(7.5*open_),
                                   top + vec3(0, 1.8, 0));
      if(k<30u) {
        const uint  b = (k-6u)/6u;
        const uint  q = (k-6u)%6u;
        const vec3  side = (b%2u)==0u ? az : ax;
        world  = mix(mix(root, top, 0.66 + 0.04*float(b)), tips[b], along_[q]) + side*(across_[q]*0.28*open_*thick);
        color  = vec3(0.34, 0.31, 0.12);
        }
      else if(k<114u) {
        // 14 small oval leaves, opposite along the stem
        const uint  id = (k-30u)/6u;
        const uint  q  = (k-30u)%6u;
        const float a  = spin + float(id/2u)*(Pi2*0.25) + float(id%2u)*(Pi2*0.5);
        const vec2  d  = turn(a);
        const float u[6] = float[6](0.0, 0.5, 1.0, 0.0, 1.0, 0.5);
        const float w[6] = float[6](0.0, 1.0, 0.0, 0.0, 0.0, -1.0);
        const vec3  from = mix(root, top, 0.14 + 0.095*float(id/2u));
        world  = from + vec3(d.x, 0, d.y)*(u[q]*5.4*open_) + vec3(-d.y, 0, d.x)*(w[q]*1.7*open_) + vec3(0, u[q]*2.6, 0);
        normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
        color  = vec3(0.28, 0.38, 0.17);
        }
      else if(k<414u) {
        // 10 stars: 5 narrow petals with gaps between them, 5 stamens that reach beyond and above them
        const uint  id = (k-114u)/30u;
        const uint  j  = (k-114u)%30u;
        const uint  i  = (j%15u)/3u;
        const uint  q  = j%3u;
        const float a  = spin*3.0 + float(id)*2.4;
        const vec3  mid = tips[id%5u] + vec3(cos(a), 0, sin(a))*(2.4*open_) + vec3(0, 0.6*sin(a*2.0), 0);
        const float size = 1.9*open_*(1.0 + 0.9*smoothstep(900.0, 4000.0, dist));
        const float turn_ = a + float(i)*(Pi2/5.0);
        if(j<15u) {
          const vec2 d = turn(turn_);
          const vec2 p = vec2(-d.y, d.x);
          const vec2 e = q==0u ? d*size : d*(size*0.32) + p*(q==1u ? -0.34 : 0.34)*size;
          world  = mid + vec3(e.x, q==0u ? 0.35*size : 0.0, e.y);
          color  = vec3(0.97, 0.83, 0.08)*(q==0u ? 1.0 : 0.82);
          normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
          } else {
          const vec2 d = turn(turn_ + 0.63);
          const vec2 p = vec2(-d.y, d.x);
          const float r = q==2u ? size*1.25 : 0.0;
          const vec2 e = d*r + p*(q==1u ? 0.16*size : 0.0);
          world  = mid + vec3(e.x, q==2u ? size*0.95 : 0.0, e.y);
          color  = q==2u ? vec3(0.99, 0.62, 0.05) : vec3(0.98, 0.86, 0.30);
          normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
          }
        color *= night;
        }
      }
    color *= nettle ? 0.9 + 0.2*own : 1.0;
    // the wind takes a point by its height above the root; the rosette lies still
    if(!(dandy && k>=6u && k<114u))
      t = clamp((world.y - root.y)/max(height, 1.0), 0.0, 1.0);
    else
      height = max(height, 1.0);
    }

  if(push.kind==2u && blooms && far_>=0.999)
    height = 0.0;

  outColor  = clamp(color, 0.0, 1.0);
  outNormal = normal;
  if(height<=0.5) {
    gl_Position = vec4(0.0, 0.0, -1.0, 1.0);
#if defined(MOTION_VECTORS)
    outPrevClip = gl_Position;
#endif
    return;
    }
  const vec3 still = world;
  // nettles and St John's wort are stiffer than grass
  const float give = (push.kind==2u || push.kind==4u) ? 0.6 : 1.0;
  world += give*moved(root, still, height, t, own, false);
  gl_Position = scene.viewProject*vec4(world, 1.0);
#if defined(MOTION_VECTORS)
  outPrevClip = scene.viewProjectPrev*vec4(still + give*moved(root, still, height, t, own, true), 1.0);
#endif
  }
