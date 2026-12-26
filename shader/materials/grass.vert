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
  uint  kind;  // 0 grass, 1 flowers, 2 herbs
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
const float Pi2 = 6.2831853;

float rnd(inout uint s) {
  s = s*747796405u + 2891336453u;
  uint w = ((s >> ((s >> 28u) + 4u)) ^ s)*277803737u;
  return float((w >> 22u) ^ w)*(1.0/4294967296.0);
  }

vec2 turn(float a) {
  return vec2(cos(a), sin(a));
  }

// share of the plants still drawn at a horizontal distance, as keepAt of grass.cpp
float keepAt(float d) {
  float k = mix(1.0, 0.35, smoothstep(1200.0, 3000.0, d));
  k *= mix(1.0, 0.4, smoothstep(3000.0, 7000.0, d));
  return k*(1.0 - smoothstep(0.8*push.range, push.range, d));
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
  float       fade = clamp((keepAt(dist)*1.15 - rank)/0.15, 0.0, 1.0);

  const vec2  slope  = unpackSnorm2x16(c.slope);
  const float slopeY = sqrt(max(1.0 - dot(slope,slope), 0.25));
  const vec3  ground = vec3(uvec3(c.color, c.color >> 8u, c.color >> 16u) & 0xFFu)/255.0;
  const float tall   = float(c.color >> 24u);
  const uint  seed   = c.info & 0xFFFFu;
  const uint  vert   = uint(gl_VertexIndex);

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
      fade *= 1.0 - smoothstep(1800.0, 2200.0, dist);
    else if(blade>=3u)
      fade *= 1.0 - smoothstep(5000.0, 5500.0, dist);
    // graupel lies down the grass
    height = tall*(0.7 + 0.7*rnd(s))*fade*(1.0 - 0.35*scene.hail);

    const vec2 at = turn(Pi2*rnd(s))*(20.0*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - 1.5, at.y);

    const vec2  face  = turn(Pi2*rnd(s));
    const vec2  side  = vec2(-face.y, face.x);
    const float lean  = 0.15 + 0.55*rnd(s);
    const float width = (0.95 + 0.8*rnd(s))*(1.0 + 2.8*smoothstep(1000.0, 6000.0, dist))*min(fade*2.0, 1.0);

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
  else if(push.kind==1u) {
    const uint head = vert/HeadVertices;
    const uint k    = vert%HeadVertices;
    const uint kind = c.info >> 24u;
    uint  s  = seed*4u + head;
    own      = rnd(s);
    if(head>0u && (rnd(s) > (head==1u ? 0.7 : 0.4)))
      fade = 0.0;
    if(head>0u)
      fade *= 1.0 - smoothstep(2500.0, 3000.0, dist);
    height = tall*(0.8 + 0.35*rnd(s))*fade*(1.0 - 0.3*scene.hail);

    const vec2 at = turn(Pi2*rnd(s))*(13.0*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - 1.0, at.y);
    const vec2  nod  = turn(Pi2*rnd(s))*(0.3*rnd(s));
    const float spin = Pi2*rnd(s);
    const vec3  up   = normalize(vec3(nod.x, 1.0, nod.y));
    const vec3  ax   = normalize(cross(up, vec3(0,0,1)));
    const vec3  az   = cross(ax, up);
    const vec3  top  = root + vec3(nod.x*height*0.6, height, nod.y*height*0.6);

    if(k<6u) {
      // the stem
      const float along[6]  = float[6](0.0, 0.0, 1.0, 1.0, 0.0, 1.0);
      const float across[6] = float[6](-1.0, 1.0, -1.0, -1.0, 1.0, 1.0);
      t = along[k];
      const vec2 face = turn(spin);
      world  = mix(root, top, t) + vec3(face.x, 0, face.y)*(across[k]*0.35*min(fade*2.0, 1.0)*(1.0 + smoothstep(1000.0, 4000.0, dist)));
      normal = normalize(vec3(face.y*0.55, 1.0, -face.x*0.55));
      color  = mix(ground*0.9, mix(ground*1.4, vec3(0.30, 0.36, 0.13), 0.5), t);
      } else {
      t = 1.0;
      // shy of rain and night
      const float shut = clamp(max(scene.weather.x*1.5, scene.isNight*0.8), 0.0, 1.0);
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
      size *= (0.8 + 0.4*own)*min(fade*1.5, 1.0)*(1.0 + 1.4*smoothstep(900.0, 4000.0, dist));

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
          else {
            radius = even ? 0.95 : 0.7;
            lift   = even ? -1.5 : -1.2;
            }
          }
        color = petal*(corner==0u ? 0.72 : 1.0);
        } else {
        // the middle
        i      = (k-54u)/3u;
        corner = (k-54u)%3u;
        if(corner!=0u && kind!=4u) {
          angle  = spin + float((i + corner - 1u)%6u)*(Pi2/6.0);
          radius = 0.32;
          }
        lift  = kind==4u ? 0.0 : (corner==0u ? 0.3 : 0.16);
        color = heart;
        }
      // a bell hangs from the bent end of its stem
      if(kind!=4u) {
        radius *= 1.0 - 0.4*shut;
        lift   += 0.7*shut*radius;
        }
      const vec2 r = turn(angle);
      world  = top + (ax*r.x + az*r.y)*(radius*size) + up*(lift*size);
      if(kind==4u)
        world += vec3(nod.x, -0.2, nod.y)*(size*1.5);
      normal = normalize(vec3(r.x*0.55, 1.0, r.y*0.55));
      // white and yellow must not shine in the night brightness of the player
      color *= mix(0.6, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
      }
    }

  if(push.kind==2u) {
    // Stinging nettle (species 1): upright stems with pairs of pointed, toothed leaves, each pair crosswise to the
    // next. St John's wort (species 0): branched at the top, with clusters of yellow five petalled flowers and long
    // stamens over them
    const uint stem    = vert/StemVertices;
    const uint k       = vert%StemVertices;
    const bool nettle  = (c.info >> 24u)==1u;
    uint  s  = seed*4u + stem;
    own      = rnd(s);
    if(stem>0u)
      fade *= 1.0 - smoothstep(2000.0, 2500.0, dist);
    height = tall*(0.75 + 0.35*rnd(s))*fade*(1.0 - 0.25*scene.hail);

    const vec2 at = turn(Pi2*rnd(s))*((stem==0u ? 8.0 : 24.0)*sqrt(rnd(s)));
    root = pos + vec3(at.x, -dot(slope,at)/slopeY - 1.5, at.y);
    const vec2  nod   = turn(Pi2*rnd(s))*(0.12*rnd(s));
    const float spin  = Pi2*rnd(s);
    const vec3  top   = root + vec3(nod.x*height, height, nod.y*height);
    const float open_ = min(fade*2.0, 1.0);
    const float thick = 1.0 + smoothstep(1500.0, 5000.0, dist);

    world  = root;
    normal = vec3(0,1,0);
    if(k<6u) {
      const float along[6]  = float[6](0.0, 0.0, 1.0, 1.0, 0.0, 1.0);
      const float across[6] = float[6](-1.0, 1.0, -1.0, -1.0, 1.0, 1.0);
      const vec2  face = turn(spin);
      world  = mix(root, top, along[k]) + vec3(face.x, 0, face.y)*(across[k]*(nettle ? 0.7 : 0.45)*(1.0 - 0.5*along[k])*open_*thick);
      normal = normalize(vec3(face.y*0.55, 1.0, -face.x*0.55));
      color  = nettle ? vec3(0.24, 0.31, 0.13) : vec3(0.37, 0.31, 0.13);
      }
    else if(nettle) {
      const uint  id   = (k-6u)/54u;  // 8 leaves
      const uint  j    = (k-6u)%54u;
      const uint  pair = id/2u;
      const uint  seg  = j/9u;        // 3 pieces along each half
      const uint  half_ = seg/3u;
      const uint  part = seg%3u;
      const uint  q    = j%9u;
      const float a    = spin + float(pair)*(Pi2*0.25) + float(id%2u)*(Pi2*0.5);
      const vec2  dir  = turn(a);
      const float size = (pair==3u ? 0.6 : (pair==0u ? 0.85 : 1.0))*(0.85 + 0.3*own);
      const float len  = 12.0*size*open_;
      const float wide = 4.6*size*open_*(half_==0u ? -1.0 : 1.0);
      const vec3  from = mix(root, top, 0.28 + 0.23*float(pair));
      // midrib point m, edge point e of the smooth leaf, and a tooth that leans to the tip
      const float u0 = float(part)/3.0, u1 = float(part+1u)/3.0;
      const float edge[4] = float[4](0.50, 0.70, 0.44, 0.0);
      float u = 0.0, w = 0.0;
      if(q==0u)      { u = u0; }
      else if(q==1u) { u = u0; w = edge[part]; }
      else if(q==2u) { u = u1; }
      else if(q==3u) { u = u1; }
      else if(q==4u) { u = u0; w = edge[part]; }
      else if(q==5u) { u = u1; w = edge[part+1u]; }
      else if(q==6u) { u = u0; w = edge[part]; }
      else if(q==7u) { u = min(u1+0.04, 1.0); w = edge[part]*0.55 + edge[part+1u]*0.45 + 0.6*(1.0-u0*0.5); }
      else           { u = u1; w = edge[part+1u]; }
      // the tip droops
      const float out_ = 1.2 + u*len;
      const float lift = len*(0.34*u - 0.55*u*u) + abs(w)*wide*wide*0.01;
      world  = from + vec3(dir.x, 0, dir.y)*out_ + vec3(-dir.y, 0, dir.x)*(w*wide) + vec3(0, lift, 0);
      normal = normalize(vec3(dir.x*0.45 - dir.y*w*0.2, 1.0, dir.y*0.45 + dir.x*w*0.2));
      // the midrib lighter, older leaves below darker
      color  = vec3(0.19, 0.28, 0.11)*(w==0.0 ? 1.22 : 1.0)*(0.82 + 0.09*float(pair));
      }
    else {
      const vec3 ax = vec3(cos(spin), 0, sin(spin));
      const vec3 az = vec3(-ax.z, 0, ax.x);
      // the two side branches of the top end a little below the stem
      const vec3 tips[3] = vec3[3](top, top + ax*(5.0*open_) - vec3(0, height*0.07, 0),
                                   top - ax*(3.0*open_) + az*(4.5*open_) - vec3(0, height*0.11, 0));
      if(k<18u) {
        const uint  b = (k-6u)/6u + 1u;
        const uint  q = (k-6u)%6u;
        const float along[6]  = float[6](0.0, 0.0, 1.0, 1.0, 0.0, 1.0);
        const float across[6] = float[6](-1.0, 1.0, -1.0, -1.0, 1.0, 1.0);
        world  = mix(mix(root, top, 0.62), tips[b], along[q]) + az*(across[q]*0.3*open_*thick);
        color  = vec3(0.36, 0.33, 0.13);
        }
      else if(k<90u) {
        // 12 small oval leaves in pairs
        const uint  id = (k-18u)/6u;
        const uint  q  = (k-18u)%6u;
        const float a  = spin + float(id/2u)*(Pi2*0.25) + float(id%2u)*(Pi2*0.5);
        const vec2  d  = turn(a);
        const float u[6] = float[6](0.0, 0.5, 1.0, 0.0, 1.0, 0.5);
        const float w[6] = float[6](0.0, 1.0, 0.0, 0.0, 0.0, -1.0);
        const vec3  from = mix(root, top, 0.18 + 0.11*float(id/2u));
        world  = from + vec3(d.x, 0, d.y)*(u[q]*4.6*open_) + vec3(-d.y, 0, d.x)*(w[q]*1.4*open_) + vec3(0, u[q]*1.8, 0);
        normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
        color  = vec3(0.31, 0.40, 0.15);
        }
      else if(k<270u) {
        // 6 flowers, two at the end of each branch: 5 petals and 5 stamens
        const uint  id = (k-90u)/30u;
        const uint  j  = (k-90u)%30u;
        const uint  i  = (j%15u)/3u;
        const uint  q  = j%3u;
        const float a  = spin*3.0 + float(id)*2.1;
        const vec3  mid = tips[id%3u] + vec3(cos(a), 0, sin(a))*(2.4*open_) + vec3(0, float(id/3u)*1.6 - 0.4, 0);
        const float size = 2.7*open_*(1.0 + 0.9*smoothstep(900.0, 4000.0, dist));
        const float turn_ = a + float(i)*(Pi2/5.0);
        if(j<15u) {
          const vec2 d = turn(turn_ + (q==1u ? -0.55 : (q==2u ? 0.55 : 0.0)));
          const float r = q==0u ? 0.0 : size;
          world  = mid + vec3(d.x*r, q==0u ? 0.0 : 0.25*size, d.y*r);
          color  = vec3(0.90, 0.68, 0.05)*(q==0u ? 0.8 : 1.0);
          normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
          } else {
          const vec2 d = turn(turn_ + 0.63);
          const vec2 p = vec2(-d.y, d.x);
          const float r = q==2u ? size*0.8 : 0.0;
          world  = mid + vec3(d.x*r + p.x*(q==1u ? 0.22 : 0.0), 0.1 + (q==2u ? size*0.85 : 0.0), d.y*r + p.y*(q==1u ? 0.22 : 0.0));
          color  = vec3(0.98, 0.82, 0.22);
          normal = normalize(vec3(d.x*0.5, 1.0, d.y*0.5));
          }
        color *= mix(0.6, 1.0, clamp(scene.ambientScale, 0.0, 1.0));
        }
      }
    color *= nettle ? 0.9 + 0.2*own : 1.0;
    t = clamp((world.y - root.y)/max(height, 1.0), 0.0, 1.0);
    }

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
  const float give = push.kind==2u ? 0.6 : 1.0;
  world += give*moved(root, still, height, t, own, false);
  gl_Position = scene.viewProject*vec4(world, 1.0);
#if defined(MOTION_VECTORS)
  outPrevClip = scene.viewProjectPrev*vec4(still + give*moved(root, still, height, t, own, true), 1.0);
#endif
  }
