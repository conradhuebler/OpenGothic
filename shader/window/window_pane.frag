#version 460

#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_samplerless_texture_functions : enable

#include "lighting/rt/rt_common.glsl"
#include "lighting/tonemapping.glsl"
#include "scene.glsl"
#include "common.glsl"
#include "window/window.glsl"
#include "fire/fire.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
#include "lighting/ambient.glsl"
layout(binding = 1, std430) readonly buffer Panes {
  WindowPane pane[];
  };
layout(binding = 2) uniform sampler2D paneTex;
layout(binding = 4) uniform sampler2D skyLUT;
#if defined(RAY_QUERY)
layout(binding = 5, std430) readonly buffer SsboLighting {
  LightSource lights[];
  };
layout(binding = 12) uniform texture2D irradiance;
// characters and other moving things, see window_figure.frag; bound and read only if more.y of the pane is set
layout(binding = 13) uniform texture2D  figureAlbedo;
layout(binding = 14) uniform utexture2D figureNormal;
layout(binding = 15) uniform texture2D  figureDistance;
// the flames of the world, see common/graphics/realfire.h; the list ends with one that has no height
layout(binding = 16, std430) readonly buffer Flames {
  FireInstance flame[];
  };
layout(binding = 17) uniform sampler3D fireNoise;
#endif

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

#if defined(RAY_QUERY)
vec3 skyIrradiance(vec3 n) {
  const ivec3 d = ivec3(n.x>=0 ? 1 : 0, n.y>=0 ? 1 : 0, n.z>=0 ? 1 : 0);
  n = n*n;
  return texelFetch(irradiance, ivec2(0,d.x), 0).rgb * n.x +
         texelFetch(irradiance, ivec2(1,d.y), 0).rgb * n.y +
         texelFetch(irradiance, ivec2(2,d.z), 0).rgb * n.z;
  }

bool isBlocked(vec3 pos, vec3 dir, float len) {
  rayQueryEXT rayQuery;
  rayQueryInitializeEXT(rayQuery, topLevelAS, RayFlagsShadow, CM_ShadowCaster, pos, 1.0, dir, len);
  rayQueryProceedShadow(rayQuery);
  return rayQueryGetIntersectionTypeEXT(rayQuery, true)!=gl_RayQueryCommittedIntersectionNoneEXT;
  }

// A surface behind a window, lit as the ambient and lamp passes light what is seen directly
vec3 litSurface(const WindowPane p, vec3 pos, vec3 nr, vec3 albedo) {
  vec3 ambient = ambientLight(nr, skyIrradiance(nr));
  vec3 ret     = ambient*scene.exposure*scene.ambientScale + ambientLeast(vec3(1), nr, 1.0);
  // there is no light bounced off walls in this engine; a room somebody has lit is warm at night, as the made up one is
  if(int(p.center.w)==WinStreet) {
    const float night = 1.0 - smoothstep(-0.04, 0.16, scene.sunDir.y);
    ret += vec3(1.0,0.56,0.22)*(0.35*night*p.normal.w);
    }
  for(int i=0; i<4; ++i) {
    const int id = int(floor(p.lamps[i]));
    if(id<0)
      break;
    const LightSource l    = lights[id];
    const vec3        to   = l.pos - pos;
    const float       dist = length(to);
    if(dist>=l.range)
      continue;
    const float light = max(0.0, dot(to/dist, nr)) * lightFalloff(dist*dist/(l.range*l.range), l.nearCap);
    // the light usually sits inside a lamp housing: its own geometry must not shadow it
    const float len   = dist - max(l.range*0.0375, 40.0);
    if(light<=0.0 || (len>1.0 && isBlocked(pos + nr*2.0, to/dist, len)))
      continue;
    ret += l.color * (light * max(1.0, scene.exposure) * Fd_Lambert * 0.25);
    }
  return albedo*ret;
  }

// The first face of the level, seen from its front; w: distance, -1 if there is none
vec4 traceLevel(const WindowPane p, vec3 start, vec3 dir, float maxDist, bool outdoor) {
  rayQueryEXT rayQuery;
  rayQueryInitializeEXT(rayQuery, topLevelAS, gl_RayFlagsCullBackFacingTrianglesEXT | gl_RayFlagsSkipAABBEXT, CM_ShadowCaster,
                        start, 0.5, dir, maxDist);
  rayQueryProceedAlphaTest(rayQuery);
  if(rayQueryGetIntersectionTypeEXT(rayQuery, true)==gl_RayQueryCommittedIntersectionNoneEXT)
    return vec4(0,0,0,-1);

  const float   rayT  = rayQueryGetIntersectionTEXT(rayQuery, true);
  const HitDesc hit   = pullCommitedHitDesc(rayQuery);
  const uint    id    = hit.instanceId;
  const uvec3   index = pullTrinagleIds(id, hit.primitiveId);
  const vec3    b     = hit.baryCoord;

  const vec2 uv = b.x*pullTexcoord(id,index.x) + b.y*pullTexcoord(id,index.y) + b.z*pullTexcoord(id,index.z);
  vec3       nr = b.x*pullNormal  (id,index.x) + b.y*pullNormal  (id,index.y) + b.z*pullNormal  (id,index.z);
  nr = normalize(mat3x3(rayQueryGetIntersectionObjectToWorldEXT(rayQuery, true))*nr);

  const float lod    = clamp(log2(rayT/500.0), 0.0, 6.0);
  const vec3  albedo = textureAlbedo(textureLod(sampler2D(textures[nonuniformEXT(id)], smp), uv, lod).rgb);
  const vec3  pos    = start + dir*rayT;

  vec3 ret = litSurface(p, pos, nr, albedo);
  if(outdoor) {
    const float sun = max(dot(nr, scene.lightDir), 0.0);
    if(sun>0.0 && !isBlocked(pos + nr*2.0, scene.lightDir, 500000.0))
      ret += albedo*scene.lightColor*(sun*Fd_Lambert*scene.exposure);
    }
  return vec4(ret, rayT);
  }

#define fireNoiseTex fireNoise
vec4 fireGridAt(int id, vec3 uvw) {
  return vec4(0.0); // the flow of level 2 is not looked at through a window
  }
#include "fire/flame.glsl"

// Flames are particles and not part of the traced scene. The flames of candles, torches and fires between `start`
// and what the ray hits after maxDist are walked through as fire.frag does it, with fewer steps.
// rgb: their light, a: what they hide of what is behind
vec4 flamesBehind(vec3 start, vec3 dir, float maxDist) {
  vec4        ret    = vec4(0.0);
  const float time   = float(scene.tickCount32 % 1048576u)*0.001;
  const float jitter = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))) +
                             0.61803399*float(scene.tickCount32 % 16u));
  const float toPane = length(start - scene.camPos);
  const vec3  inv    = 1.0/(dir + vec3(equal(dir, vec3(0.0)))*1e-5);
  for(int i=0; i<FireMaxFlames; ++i) {
    const FireInstance f = flame[i];
    if(!(f.height>0.0))
      break;
    vec3 lo, hi;
    fireBox(f, lo, hi);
    const vec3  a  = (lo - start)*inv;
    const vec3  b  = (hi - start)*inv;
    const vec3  mn = min(a, b);
    const vec3  mx = max(a, b);
    const float t0 = max(max(mn.x, mn.y), max(mn.z, 0.0));
    const float t1 = min(min(min(mx.x, mx.y), mx.z), maxDist);
    if(!(t1>t0))
      continue;
    const float pixels = abs(scene.project[1][1])*0.5*float(scene.screenRes.y)*f.height/max(toPane + t0, 50.0);
    const float finest = f.kind<0.5 ? 0.25*f.radius : 0.16*f.radius;
    const float wanted = min(pixels*0.3, (t1 - t0)/finest);
    const int   steps  = wanted>8.0 ? int(min(wanted, 32.0)) : 8;
    const vec4  c      = flameMarch(f, start, dir, t0, t1, steps, jitter, time);
    ret = vec4(ret.rgb*(1.0 - c.a) + c.rgb, ret.a + (1.0 - ret.a)*c.a);
    }
  return ret;
  }

// A lamp too far from the camera to have its flame worked out: a small glow where the light is
vec3 lampFlames(const WindowPane p, vec3 start, vec3 dir, float maxDist) {
  vec3 ret = vec3(0);
  for(int i=0; i<4; ++i) {
    if(p.lamps[i]<0.0 || fract(p.lamps[i])<0.25)
      continue;
    const LightSource l   = lights[int(p.lamps[i])];
    const float       at  = dot(l.pos-start, dir);
    const float       far = smoothstep(0.85, 1.0, length(l.pos - scene.camPos)/FireFarthest);
    if(l.range<=0.0 || at<=0.0 || at>maxDist+10.0 || far<=0.0)
      continue;
    const vec3 hue = l.color/max(max(l.color.r, max(l.color.g, l.color.b)), 1e-4);
    ret += hue*(2.0*far*smoothstep(6.0, 1.5, length(l.pos-start-dir*at)));
    }
  return ret;
  }

// what is seen along the ray, with the flames in front of it
vec3 withFlames(const WindowPane p, vec3 seen, vec3 start, vec3 dir, float maxDist) {
  const vec4 f = flamesBehind(start, dir, maxDist);
  return seen*(1.0 - f.a) + f.rgb + lampFlames(p, start, dir, maxDist);
  }

// Something that moves between the pane and what the level has along the ray: furniture of the room hides it, the wall
// behind the pane does not. -1 in w if there is none
vec4 figureAt(const WindowPane p, vec3 pos, vec3 view, float farthest, bool outdoor) {
  if(p.more.y<=0.0)
    return vec4(0,0,0,-1);
  const ivec2 px = ivec2(gl_FragCoord.xy);
  const vec4  c  = texelFetch(figureAlbedo, px, 0);
  if(c.a<=0.0)
    return vec4(0,0,0,-1);
  const float dist = texelFetch(figureDistance, px, 0).r;
  const float wall = length(pos - scene.camPos);
  // nearer than the pane stands in front of it and is drawn there as everywhere else
  if(dist<wall+2.0 || dist>wall+farthest+1.0)
    return vec4(0,0,0,-1);
  const vec3 nr     = decodeNormal(texelFetch(figureNormal, px, 0).r);
  const vec3 at     = scene.camPos + view*dist;
  const vec3 albedo = textureAlbedo(c.rgb);
  vec3 ret = litSurface(p, at, nr, albedo);
  if(outdoor) {
    const float sun = max(dot(nr, scene.lightDir), 0.0);
    if(sun>0.0 && !isBlocked(at + nr*2.0, scene.lightDir, 500000.0))
      ret += albedo*scene.lightColor*(sun*Fd_Lambert*scene.exposure);
    }
  return vec4(ret, dist);
  }

// The room of the level behind the wall. Nothing beyond the room is shown: the ray ends where it leaves its box
vec3 realRoom(const WindowPane p, vec3 pos, vec3 view) {
  const vec3 n    = normalize(vec3(p.normal.x, 0, p.normal.z));
  const vec3 side = normalize(cross(vec3(0,1,0), n));
  const vec3 lo   = p.boxLo.xyz, hi = p.boxHi.xyz;

  vec3 d = vec3(dot(view,side), view.y, -dot(view,n));
  d  += vec3(equal(d, vec3(0)))*1e-4;
  // behind the wall
  const float skip = (p.boxLo.w+2.0)/max(d.z, 0.1);
  const vec3  rel  = pos + view*skip - p.center.xyz;
  const vec3  o    = vec3(dot(rel,side), rel.y, -dot(rel,n));

  const vec3 plaster = vec3(0.22,0.17,0.11);
  if(any(lessThan(o.xy, lo.xy)) || any(greaterThan(o.xy, hi.xy)))
    return litSurface(p, pos + view*skip, n, plaster*0.5); // seen into the side of the window hole

  const vec3  t3   = (mix(lo, hi, greaterThan(d, vec3(0))) - o)/d;
  const float tBox = max(min(min(t3.x,t3.y),t3.z), 1.0);

  const vec4 hit = traceLevel(p, pos + view*skip, view, tBox, false);
  const vec4 fig = figureAt(p, pos, view, skip + (hit.w>=0.0 ? hit.w : tBox), false);
  const vec3 start = pos + view*skip;
  if(fig.w>=0.0)
    return withFlames(p, fig.rgb, start, view, fig.w - length(start - scene.camPos));
  if(hit.w>=0.0)
    return withFlames(p, hit.rgb, start, view, hit.w);
  // a gap: a wall of the box stands for what is missing
  const vec3 nb = t3.x<=min(t3.y,t3.z) ? side*(-sign(d.x)) : (t3.y<=t3.z ? vec3(0,-sign(d.y),0) : n);
  return withFlames(p, litSurface(p, pos + view*(skip+tBox), nb, plaster), start, view, tBox);
  }

// What stands before the outer side of the wall, seen from the room
vec3 realStreet(const WindowPane p, vec3 pos, vec3 view) {
  const vec3  n    = normalize(vec3(p.normal.x, 0, p.normal.z));
  const float skip = (p.boxLo.w+2.0)/max(-dot(view,n), 0.1);
  const vec4  hit  = traceLevel(p, pos + view*skip, view, 100000.0, true);
  const vec4  fig  = figureAt(p, pos, view, skip + (hit.w>=0.0 ? hit.w : 100000.0), true);
  // torches that lie or stand in the street, and the fires there
  const vec3  start = pos + view*skip;
  vec3 seen;
  if(fig.w>=0.0) {
    const vec4 f = flamesBehind(start, view, fig.w - length(start - scene.camPos));
    return fig.rgb*(1.0 - f.a) + f.rgb;
    }
  if(hit.w<0.0)
    seen = view.y>-0.02 ? skyColor(view) : skyColor(vec3(0,1,0))*0.15; else
    seen = mix(skyColor(vec3(view.x, 0, view.z)), hit.rgb, exp(-hit.w/30000.0));
  const vec4 f = flamesBehind(start, view, hit.w>=0.0 ? hit.w : 100000.0);
  return seen*(1.0 - f.a) + f.rgb;
  }
#endif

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

  // a lit window far off glows, as a torch far off does: no room, no street, no ray. It takes the place of the near
  // picture bit by bit, both are premultiplied
  vec4 glow = vec4(0);
  if(p.more.z>0.0 && (kind==WinStreet)) {
    float part = 0.6;
    if(style==WinOpening)
      part = 1.0 - smoothstep(0.03, 0.10, lum);
    else if(style==WinStained)
      part = smoothstep(0.02, 0.07, lum);
    else if(style!=WinInner)
      part = 0.9*smoothstep(0.05, 0.20, lum);
    const float a = part*p.normal.w*night*p.more.z;
    glow = vec4(vec3(0.13,0.065,0.02)*a, a);
    }
  if(amp<=0.0) {
    outColor = glow;
    return;
    }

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

  if(style==WinInner) {
    // nothing of it is painted on the wall: wood and lead darken what is there, which keeps its light and shadows
    const vec2 size = vec2(length(p.u.xyz), length(p.v.xyz));
    const vec2 cm   = at*size;
    const vec2 past = abs(cm) - size; // beyond the glass
    float wood = 0.0;
    if(max(past.x,past.y)>0.0) {
      const float grain = hash(floor((past.x>past.y ? cm.x : cm.y)*1.3), 3.0);
      wood = 0.82 + 0.08*grain;
      if(max(past.x,past.y)<2.0)
        wood = 0.95; // the shadow line at the glass
      else if(max(past.x,past.y)>7.5)
        wood = 0.55;
      }
    else if(size.x>28.0 && abs(cm.x)<3.5)
      wood = 0.9;  // the post between the wings
    if(wood>0.0) {
      outColor = vec4(0,0,0,wood)*clamp(amp,0.0,1.0) + glow*(1.0-wood);
      return;
      }
    const vec2  dia  = vec2(cm.x+cm.y, cm.x-cm.y)/13.0;
    const vec2  lead = (0.5-abs(fract(dia)-0.5))*13.0;
    const float g    = 0.93*smoothstep(0.4, 1.1, min(lead.x,lead.y));
    // old glass, as on the facades; no two panes lie quite flat
    const float tone = 0.8 + 0.2*hash(floor(dia.x)*7.0+floor(dia.y), 5.0);
    if(p.boxHi.w<=0.0) {
      // over an opening: what is behind is in the picture already, the glass only dims it and mirrors a little
      const float open = smoothstep(0.4, 1.1, min(lead.x,lead.y));
      outColor = vec4(mirror*(fresnel*tone*open), mix(0.9, 0.16 + 0.12*(1.0-tone), open))*clamp(amp,0.0,1.0);
      return;
      }
#if defined(RAY_QUERY)
    // on the inner face the street, over closed shutters the room
    const vec3  behind = (kind==WinStreet ? realRoom(p, inPos, view) : realStreet(p, inPos, view))*vec3(0.78,0.86,0.76)*tone;
    outColor = vec4((behind*(1.0-fresnel) + mirror*fresnel)*g, mix(0.88, 1.0, g))*clamp(amp,0.0,1.0) + glow;
    return;
#else
    discard;
#endif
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
    outColor = vec4((warm + mirror*fresnel)*(glass*min(amp,1.0)), 0) + glow;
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
#if defined(RAY_QUERY)
  if(p.boxHi.w>0.0) {
    behind = kind==WinStreet ? realRoom(p, inPos, view) : realStreet(p, inPos, view);
    }
  else
#endif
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
  outColor = vec4(col*glass, glass)*clamp(amp,0.0,1.0) + glow;
  }
