#version 460

#extension GL_GOOGLE_include_directive : enable

#define LWC 1

#include "lighting/rt/rt_common.glsl"
#if defined(RAY_QUERY)
#define CAPSULE_BINDING 12
#include "lighting/character_capsules.glsl"
#endif

#include "lighting/tonemapping.glsl"
#include "scene.glsl"
#include "common.glsl"
#include "window/window.glsl"

layout(push_constant, std430) uniform UboPush {
  vec3 originLwc;
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1, std430) readonly buffer Panes {
  WindowPane pane[];
  };
layout(binding = 2) uniform sampler2D  paneTex;
layout(binding = 3) uniform sampler2D  gbufDiffuse;
layout(binding = 4) uniform usampler2D gbufNormal;
layout(binding = 5) uniform sampler2D  depth;

layout(location = 0) in flat int inPane;
layout(location = 0) out vec4 outColor;

#if defined(RAY_QUERY)
// Whether something stands between a lit surface and the place on the window the light comes from: walls, what is placed
// in the level, and characters as the capsules the lamps use. What is within 50 cm of the plane of the pane is left
// out: its own frame, sill and curtains, and old walls that lean. Measured off the plane, not along the ray, which may
// run flat beside the wall
bool isShaded(vec3 pos, vec3 from, vec3 n) {
  const vec3  to    = from - pos;
  const float len   = length(to);
  const float front = dot(-to, n); // of the lit place, off the plane
  if(front<=50.0)
    return false;
  const float far   = len*(1.0 - 50.0/front);
  const vec3  dir  = to/len;
  if(characterOccludes(pos, pos + dir*far))
    return true;
  rayQueryEXT rayQuery;
  // opaque things only: a tuft of grass tested as a solid card put out the light of a whole window
  rayQueryInitializeEXT(rayQuery, topLevelAS, RayFlagsShadow | gl_RayFlagsOpaqueEXT, CM_Opaque,
                        pos, 0.0, dir, far);
  rayQueryProceedEXT(rayQuery);
  return rayQueryGetIntersectionTypeEXT(rayQuery, true)!=gl_RayQueryCommittedIntersectionNoneEXT;
  }
#endif

void main() {
  const ivec2 fc = ivec2(gl_FragCoord.xy);
  const float z  = texelFetch(depth, fc, 0).x;
  if(z==1.0)
    discard;
  const vec2 scr = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  vec4 pos = scene.viewProjectLwcInv*vec4(scr,z,1.0);
  const vec3 wpos = pos.xyz/pos.w + push.originLwc;

  const WindowPane p    = pane[inPane];
  const vec3       n    = p.normal.xyz;
  const vec3       dir  = p.light.xyz;
  const int        mode = int(p.light.w);
  const vec3       rel  = wpos - p.center.xyz;
  const float      out_ = dot(rel,n);
  if(out_<3.0)
    discard;

  const vec3 normal = normalFetch(gbufNormal, fc);

  // the patch: along the light back to the plane of the pane
  float patch_ = 0;
  vec3  colour = vec3(0);
  const float dn = dot(dir,n);
  if(dn>0.05) {
    const float t = out_/dn;
    const float reach = p.more.x;
    if(t>12.0 && t<reach) {
      const vec2  at   = winPlane(p, rel - dir*t);
      const vec2  soft = 0.05 + t*(mode==2 ? 0.008 : 0.03)/vec2(length(p.u.xyz), length(p.v.xyz));
      const vec2  edge = smoothstep(vec2(1.0)+soft, vec2(1.0)-soft, abs(at));
      const float lod  = log2(1.0 + t/(mode==2 ? 120.0 : 80.0)) + 1.0;
      patch_ = edge.x*edge.y*max(-dot(normal,dir), 0.0)*(1.0 - smoothstep(0.75*reach, reach, t));
      colour = winLinear(textureLod(paneTex, winUv(p, clamp(at,-0.98,0.98)), lod).rgb);
      }
    }
  // and a soft light of the colour of the whole window around it
  const float dist  = length(rel);
  const float spill = max(dot(normal, -rel/max(dist,1.0)), 0.0) / (1.0 + dist*dist/(200.0*200.0)) *
                      smoothstep(3.0, 60.0, out_) * (1.0 - smoothstep(350.0, 600.0, dist));
  const vec3  avg   = winLinear(textureLod(paneTex, winUv(p, vec2(0)), 6.0).rgb);

  const vec3 albedo = textureAlbedo(texelFetch(gbufDiffuse, fc, 0).rgb);
  const bool stained = int(p.u.w)==WinStained;
  vec3 light = vec3(0);
  if(mode==1) {
    light = (colour*(patch_*3.2) + avg*(spill*1.3))*p.uvV.w;
    }
  else if(mode==2) {
    // coloured glass dyes the light, other glass lets it pass nearly as it is
    const vec3 dye = stained ? colour*3.0 : vec3(patch_>0 ? 0.55 : 0.0);
    light = dye*scene.lightColor*(patch_*p.v.w*Fd_Lambert*scene.exposure*min(p.uvV.w,2.0));
    }
  else {
    const float night = 1.0 - smoothstep(-0.04, 0.16, scene.sunDir.y);
    // little of it reaches far, or above the window
    const float near = (1.0 - smoothstep(150.0, 320.0, dist))*(1.0 - smoothstep(length(p.v.xyz), length(p.v.xyz)+90.0, rel.y));
    light = vec3(1.0,0.55,0.2)*((patch_*0.3 + spill*near*0.25)*p.normal.w*night*min(p.uvV.w,1.0));
    }
#if defined(RAY_QUERY)
  // no ray where no light falls
  if(max(light.r, max(light.g, light.b))<=0.0001)
    discard;
  {
    // the place on the pane: where the patch comes from, else the middle of the window
    vec3 from = p.center.xyz;
    if(patch_>0.0) {
      const float t = out_/dn;
      from = wpos - dir*t;
      }
    if(isShaded(wpos + normal*2.0, from, n))
      discard;
    }
#endif
  outColor = vec4(albedo*light, 0.0);
  }
