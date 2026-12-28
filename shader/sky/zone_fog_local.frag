#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

// [PATCHES] localFog: the fog of the zCZoneZFog zones lies in their boxes. Each pixel counts only what its ray runs
// through, so a swamp is seen as fog from outside and the world past it is dimmed by no more than the fog in between.

const int MaxZones = 16; // Renderer::ZoneFogMax
// The most a fog takes of what is behind it, seen from outside: the boxes of the levels are hundreds of meters long, and
// with all of their fog a bank would be a wall of one color rather than something one sees poorly into
const float OutsideMost = 0.75;
// The fog is laid over a picture that already has the haze of the air. A bank far off has that air in front of it: it is
// fainter for it, half as much at this distance in cm, and lit from all sides it is not as dark as from within
const float OutsideHalf  = 15000.0;
const float OutsideLight = 1.8;

struct Zone {
  vec4 centerInner; // center from the camera, share of the box with all of the fog
  vec4 halfWeight;  // half size, weight
  vec4 color;       // color, density2: transmittance of a way d in it is exp(-density2*d*d)
  vec4 sky;         // share of the sky that goes away, density2 of the way that takes it
  };

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;
layout(binding = 2) uniform sampler2D seaFlags; // colours of the g-buffer
layout(binding = 3, std140) uniform UboZones {
  vec4 base;   // the colored default zone, everywhere: color, density2
  vec4 params; // its sky, range of the colors, number of zones
  Zone zone[MaxZones];
  } fog;

#define SEA_HAZE
#define seaDepth depth
#include "water/open_sea.glsl"

layout(location = 0) out vec4 outColor;

float enter[MaxZones], leave[MaxZones];

// The part of the ray inside a box, from and to in cm along the ray
vec2 boxSpan(vec3 center, vec3 half_, vec3 invDir) {
  const vec3 a    = (center - half_)*invDir;
  const vec3 b    = (center + half_)*invDir;
  const vec3 near = min(a,b);
  const vec3 far  = max(a,b);
  return vec2(max(near.x, max(near.y, near.z)), min(far.x, min(far.y, far.z)));
  }

// As ZoneFog::weight: all of it in the inner box, none at the outer one
float weightAt(int i, vec3 p) {
  const Zone  z = fog.zone[i];
  const vec3  d = abs(p - z.centerInner.xyz)/z.halfWeight.xyz;
  const float r = max(d.x, max(d.y, d.z));
  if(r>=1.0)
    return 0.0;
  const float a = min((1.0-r)/(1.0-z.centerInner.w), 1.0);
  return a*a*(3.0-2.0*a)*z.halfWeight.w;
  }

void main() {
  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const float z     = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  // from the camera: differences of places in the world jump by a pixel
  const vec4  near4 = scene.viewProjectLwcInv*vec4(ndc, 0.0, 1.0);
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, min(z, 0.9999998), 1.0);
  const vec3  ray   = pos4.xyz/pos4.w - near4.xyz/near4.w;
  const vec3  pos   = pos4.xyz/pos4.w;
  const float dist  = z==1.0 ? 1e8 : length(ray);
  const vec3  dir   = normalize(z==1.0 ? pos : ray);
  const vec3  invDir = 1.0/mix(dir, vec3(1e-6), lessThan(abs(dir), vec3(1e-6)));

  const int   count = int(fog.params.z);
  const float range = fog.params.y;
  uint        hits  = 0u;
  float       front = dist; // where the first fog begins on this ray
  for(int i=0; i<count; ++i) {
    const vec2 s = boxSpan(fog.zone[i].centerInner.xyz, fog.zone[i].halfWeight.xyz, invDir);
    enter[i] = max(s.x, 0.0);
    leave[i] = min(s.y, dist);
    if(leave[i]>enter[i]) {
      hits |= (1u << i);
      if(fog.zone[i].color.w>0.0 || fog.zone[i].sky.x>0.0)
        front = min(front, enter[i]);
      }
    }

  // The densities are of the squared distance: the roots of them are what adds up along a way
  const float baseSigma = sqrt(fog.base.w);
  const float baseSky   = fog.params.x;
  const float baseColorW = fog.base.w*range*range + baseSky;

  float depthSum  = baseSigma*(z==1.0 ? 0.0 : dist); // of the fog
  vec3  colorSum  = fog.base.rgb*depthSum;
  float skyDepth  = 0.0;                             // of the way that hides the sky
  float skySum    = 0.0;
  vec3  skyColSum = vec3(0.0);

  for(int i=0; i<count; ++i) {
    if((hits & (1u << i))==0u)
      continue;
    // the others on this stretch of the ray
    uint others = 0u;
    for(int j=0; j<count; ++j)
      if((hits & (1u << j))!=0u && enter[j]<leave[i] && leave[j]>enter[i])
        others |= (1u << j);

    // ends of the stretch and of the part within the inner box, where nothing changes
    const float inner = fog.zone[i].centerInner.w;
    const vec2  core  = boxSpan(fog.zone[i].centerInner.xyz, fog.zone[i].halfWeight.xyz*inner, invDir);
    vec4        cut   = vec4(enter[i], clamp(core.x, enter[i], leave[i]), clamp(core.y, enter[i], leave[i]), leave[i]);
    if(core.y<=core.x || cut.z<=cut.y)
      cut.yz = vec2(0.5*(enter[i]+leave[i]));

    for(int part=0; part<3; ++part) {
      const float ds = (cut[part+1]-cut[part])*0.25;
      if(ds<=0.0)
        continue;
      for(int k=0; k<4; ++k) {
        const vec3 p = dir*(cut[part] + (float(k)+0.5)*ds);

        float sum = 0.0, density2 = 0.0, sky = 0.0, way2 = 0.0, own = 0.0, colorW = 0.0;
        vec3  color = vec3(0.0);
        for(int j=0; j<count; ++j) {
          if((others & (1u << j))==0u)
            continue;
          const float w = weightAt(j, p);
          if(w<=0.0)
            continue;
          const Zone  o = fog.zone[j];
          const float c = w*(o.color.w*range*range + o.sky.x);
          sum      += w;
          density2 += w*o.color.w;
          sky      += w*o.sky.x;
          way2     += w*o.sky.y;
          color    += o.color.rgb*c;
          colorW   += c;
          if(j==i)
            own = w;
          }
        if(own<=0.0)
          continue;
        // where zones overlap each of them walks the ray, and they share every place
        const float share = own/sum;
        // as ZoneFog::at: overlapping zones do not add up, and the colored default zone gives way
        const float norm = max(sum, 1.0);
        const float rest = max(1.0 - sum, 0.0);
        density2 = density2/norm + fog.base.w*rest;
        sky      = sky/norm + baseSky*rest;
        way2     = way2/norm;
        color   += fog.base.rgb*baseColorW*rest;
        colorW  += baseColorW*rest;
        color    = colorW>0.0 ? color/colorW : vec3(0.0);

        const float sigma = sqrt(density2);
        depthSum += (sigma - baseSigma)*share*ds;
        colorSum += (color*sigma - fog.base.rgb*baseSigma)*share*ds;

        const float way = sqrt(way2)*share*ds;
        skyDepth  += way;
        skySum    += way*sky;
        skyColSum += way*sky*color;
        }
      }
    }

  // how far the camera is in a fog; the colored default zone is one everywhere
  float within = fog.base.w>0.0 ? 1.0 : 0.0;
  for(int i=0; i<count; ++i)
    within += weightAt(i, vec3(0.0));
  // thin fog is as it is, only the thick one runs out below `most`
  within = min(within, 1.0);
  const float most  = mix(OutsideMost, 1.0, within);
  const float air   = mix(1.0/(1.0 + front/OutsideHalf), 1.0, within);
  const float light_ = mix(OutsideLight, 1.0, within);

  depthSum = max(depthSum, 0.0);
  float alpha = air*most*(1.0 - exp(-depthSum*depthSum/most));
  vec3  color = depthSum>0.0 ? max(colorSum/depthSum, vec3(0.0)) : vec3(0.0);

  // as much of the sky goes as the way through the zones justifies: little of it up out of a shallow layer
  const float cover    = air*most*(1.0 - exp(-skyDepth*skyDepth/most));
  const float zoneSky  = skyDepth>0.0 ? skySum/skyDepth : 0.0;
  const float skyAlpha = mix(baseSky, zoneSky, cover);
  const vec3  skyColor = skySum>0.0 ? mix(fog.base.rgb, skyColSum/skySum, cover) : fog.base.rgb;

  vec3 premul = color*alpha;
  if(z==1.0) {
    premul = skyColor*skyAlpha;
    alpha  = skyAlpha;
    } else {
    // far out the sea goes over into the sky, with its fog, or a hard line would stand between the two
    const float haze = openSeaHaze();
    premul = mix(premul, skyColor*skyAlpha, haze);
    alpha  = mix(alpha, skyAlpha, haze);
    }

  // Lit by the whole sky, like the rain
  const vec3 light = (scene.ambient*3.0 + scene.sunColor*0.01)*scene.exposure;
  outColor = vec4(premul*light*light_, alpha);
  }
