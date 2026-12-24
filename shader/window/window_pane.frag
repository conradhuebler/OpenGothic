#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"
#include "window/window.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1, std430) readonly buffer Panes {
  WindowPane pane[];
  };
layout(binding = 2) uniform sampler2D paneTex;
layout(binding = 4) uniform sampler2D skyLUT;

layout(location = 0) in vec3     inPos;
layout(location = 1) in flat int inPane;

layout(location = 0) out vec4 outColor; // premultiplied: what is added, and how much of the wall it takes away

vec3 skyColor(vec3 dir) {
  dir.y = max(dir.y, 0.03);
  return textureSkyLUT(skyLUT, vec3(0,RPlanet,0), normalize(dir), scene.sunDir) * scene.GSunIntensity * scene.exposure;
  }

float hash(float s, float n) {
  return fract(sin(s*91.3 + n*17.7)*4375.85);
  }

// entry of a ray into a box, -1 if it misses
float boxHit(vec3 o, vec3 d, vec3 lo, vec3 hi, out vec3 normal) {
  const vec3  inv = 1.0/d;
  const vec3  t0  = (lo-o)*inv, t1 = (hi-o)*inv;
  const vec3  tn  = min(t0,t1), tf = max(t0,t1);
  const float n   = max(max(tn.x,tn.y),tn.z);
  const float f   = min(min(tf.x,tf.y),tf.z);
  if(n>f || n<0)
    return -1;
  normal = -sign(d)*vec3(equal(tn,vec3(n)));
  return n;
  }

// A made up room behind the pane: x along the wall, y up, z into the house, from the middle of the pane
vec3 interior(const WindowPane p, vec3 pos, vec3 view, float lamp, vec3 day) {
  const vec3  n    = p.normal.xyz;
  const vec3  side = normalize(cross(vec3(0,1,0), n));
  const float seed = p.uvV.z;
  const vec3  rel  = pos - p.center.xyz;
  const vec3  o    = vec3(dot(rel,side), rel.y, 0);
  vec3        d    = vec3(dot(view,side), view.y, -dot(view,n));
  d.z = max(d.z, 0.05);
  d  += vec3(equal(d, vec3(0)))*1e-4;

  const float hw    = length(p.u.xyz), hh = length(p.v.xyz);
  const float left  = -hw - mix(60.0, 220.0, hash(seed,1.0));
  const float right =  hw + mix(60.0, 220.0, hash(seed,2.0));
  const float floorY = -hh - 100.0;
  const float ceilY  =  hh + mix(50.0, 100.0, hash(seed,3.0));
  const float depth  = mix(260.0, 420.0, hash(seed,4.0));

  const float tx = ((d.x>0 ? right : left)  - o.x)/d.x;
  const float ty = ((d.y>0 ? ceilY : floorY) - o.y)/d.y;
  const float tz = (depth - o.z)/d.z;
  float t    = min(min(tx,ty),tz);
  vec3  norm = t==tx ? vec3(-sign(d.x),0,0) : (t==ty ? vec3(0,-sign(d.y),0) : vec3(0,0,-1));
  const vec3 h = o + d*t;

  const vec3 plaster = mix(vec3(0.34,0.27,0.18), vec3(0.22,0.20,0.16), hash(seed,5.0));
  const vec3 wood    = vec3(0.13,0.07,0.035);
  vec3 albedo = plaster;
  if(t==ty && d.y<0)
    albedo = wood*(0.8 + 0.4*hash(seed, floor(h.x/22.0)));
  else if(t==ty)
    albedo = fract(h.x/90.0)<0.22 ? wood*0.6 : plaster*0.5;
  else if(abs(h.x-left)<9.0 || abs(h.x-right)<9.0 || abs(h.y-floorY-95.0)<6.0)
    albedo = wood;
  else if(t==tz) {
    // a shelf with things on it
    const float x = h.x - mix(left, right, 0.25+0.5*hash(seed,6.0));
    if(abs(x)<60.0 && h.y<floorY+180.0)
      albedo = fract((h.y-floorY)/45.0)<0.12 ? wood : mix(wood*0.35, vec3(0.25,0.14,0.08), step(0.55, hash(seed, floor(x/14.0)+floor((h.y-floorY)/45.0)*7.0)));
    }

  // a table
  vec3        bn;
  const float cx = mix(left+80.0, right-80.0, hash(seed,7.0));
  const float cz = depth*mix(0.45, 0.7, hash(seed,8.0));
  const float tb = boxHit(o, d, vec3(cx-60.0, floorY+68.0, cz-35.0), vec3(cx+60.0, floorY+78.0, cz+35.0), bn);
  if(tb>0 && tb<t) {
    t      = tb;
    norm   = bn;
    albedo = wood*1.3;
    }
  const float tl = boxHit(o, d, vec3(cx-8.0, floorY, cz-8.0), vec3(cx+8.0, floorY+68.0, cz+8.0), bn);
  if(tl>0 && tl<t) {
    t      = tl;
    norm   = bn;
    albedo = wood;
    }

  const vec3  at      = o + d*t;
  const vec3  lampPos = vec3(cx, floorY+115.0, cz);
  const vec3  toLamp  = lampPos - at;
  const float near    = 1.0/(1.0 + dot(toLamp,toLamp)/(150.0*150.0));
  const float facing  = 0.35 + 0.65*max(dot(norm, normalize(toLamp)), 0.0);
  const float time    = float(scene.tickCount32)*0.001;
  const float flicker = 0.92 + 0.08*sin(time*11.0 + seed*40.0)*sin(time*7.3 + seed*13.0);
  vec3 ret = albedo*(vec3(1.0,0.56,0.22)*(lamp*flicker*(0.2+2.6*near*facing)) + day*(0.5*(1.0-0.7*at.z/depth)));
  // the flame on the table
  const vec3  toFlame = lampPos - o;
  const float tf      = dot(toFlame,d)/dot(d,d);
  if(tf>0 && tf<t+10.0)
    ret += vec3(1.0,0.6,0.2)*(2.2*lamp*flicker*smoothstep(7.0, 2.0, length(toFlame-d*tf)));
  return ret;
  }

void main() {
  const WindowPane p     = pane[inPane];
  const int        kind  = int(p.center.w);
  const int        style = int(p.u.w);
  const vec3       n     = p.normal.xyz;
  const vec3       view  = normalize(inPos - scene.camPos);
  const vec2       at    = winPlane(p, inPos - p.center.xyz);
  const vec4       tex   = texture(paneTex, winUv(p, at));
  const float      lum   = dot(tex.rgb, vec3(0.2126,0.7152,0.0722));
  const float      amp   = p.uvV.w;
  if(dot(view,n)>0.0)
    discard; // from behind

  const float night   = 1.0 - smoothstep(-0.04, 0.16, scene.sunDir.y);
  const float fresnel = 0.05 + 0.95*pow(1.0 - clamp(-dot(view,n), 0.0, 1.0), 5.0);

  if(kind==WinBacklit) {
    // light stands behind the glass: its own colours
    const vec3  c    = winLinear(tex.rgb)*(1.05*min(amp,2.0));
    outColor = vec4(c, clamp(amp,0.0,1.0));
    return;
    }

  // what the pane mirrors
  const vec3 refl   = reflect(view, n);
  const bool indoor = (kind==WinRoom || kind==WinReal);
  vec3 mirror = vec3(0);
  if(!indoor) {
    const vec3 sky    = skyColor(refl);
    const vec3 ground = skyColor(vec3(0,1,0))*0.12;
    mirror = mix(ground, sky, smoothstep(-0.15, 0.1, refl.y));
    // the glint of the sun on glass that is not quite flat
    const vec3 rn = normalize(refl + 0.015*vec3(sin(at.x*7.0), sin(at.y*9.0), sin((at.x+at.y)*5.0)));
    mirror += scene.lightColor*(pow(max(dot(rn, scene.lightDir),0.0), 1200.0)*6.0*p.v.w*scene.exposure);
    }

  if(kind==WinReal) {
    outColor = vec4(mirror*(fresnel*0.6*amp), 0);
    return;
    }

  if(style==WinStained) {
    const float glass = smoothstep(0.02, 0.07, lum);
    if(kind==WinRoom) {
      // daylight comes through, on top of how the glass is lit from the room; at night a faint shimmer is left
      const float glow = mix(0.02, 0.6, 1.0-night)*(1.0 - 0.6*scene.weather.y);
      outColor = vec4(winLinear(tex.rgb)*(glow*glass*min(amp,1.0)), 0);
      return;
      }
    const vec3 warm = winLinear(tex.rgb)*vec3(1.0,0.62,0.3)*(3.0*p.normal.w*night);
    outColor = vec4((warm + mirror*fresnel)*glass, 0);
    return;
    }

  // how much of this texel is glass, the lead and the frame stay as they are lit
  float glass = 1.0;
  // lead lines are darker than what is around them
  const float around = max(dot(textureLod(paneTex, winUv(p, at), 4.0).rgb, vec3(0.2126,0.7152,0.0722)), 0.02);
  const float facet  = lum/around;
  if(style==WinLeaded)
    glass = mix(0.08, 0.72, smoothstep(0.75, 1.05, facet));
  else if(style==WinOpening)
    glass = 1.0 - smoothstep(0.03, 0.10, lum);
  else
    glass = 0.9*smoothstep(0.10, 0.20, lum);

  vec3 behind;
  if(kind==WinStreet) {
    const vec3 day = skyColor(vec3(0,1,0))*0.45;
    behind = interior(p, inPos, view, p.normal.w*night, day);
    }
  else {
    // out of the window of a room: the sky, or the dim ground
    behind = view.y>-0.02 ? skyColor(view) : skyColor(vec3(0,1,0))*0.15;
    }
  if(style==WinLeaded || style==WinLattice) {
    // old glass is green and not quite clear
    const vec3 tint = clamp(winLinear(tex.rgb)*9.0, vec3(0.45), vec3(1.0));
    behind *= tint;
    mirror *= clamp(facet, 0.6, 1.5); // no two panes lie quite flat
    }
  const vec3 col = behind*(1.0-fresnel) + mirror*fresnel;
  outColor = vec4(col*glass, glass)*clamp(amp,0.0,1.0);
  }
