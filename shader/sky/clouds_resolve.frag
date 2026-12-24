#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "common.glsl"
#include "scene.glsl"

// Gathers the volumetric clouds (clouds_march.frag) over the frames. The march starts every pixel at another depth
// and looks through another place of the pixel in every frame; one frame alone is grainy and coarse. Here the
// picture of the frames before is taken along to where its clouds are now and a part of the new frame is added:
// temporal upsampling as in Karis, "High Quality Temporal Supersampling", SIGGRAPH 2014, Advances in Real-Time
// Rendering in Games, with the picture before held inside what the new frame shows around the place, so that
// nothing trails behind a cloud that changes.

layout(std140, push_constant) uniform Push {
  vec2  jitter;    // where in its pixels the march looked in this frame, -0.5..0.5
  float windDelta; // m the clouds went along z since the frame before
  float reset;     // 1: there is no picture before
  };
layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D clouds;
layout(binding = 2) uniform sampler2D history;

#include "cloud_deck.glsl"

layout(location = 0) out vec4 outColor;

// The picture before is taken along by a fraction of a pixel in every frame. Read with the plain linear filter it
// would get softer each time; the Catmull-Rom filter keeps it sharp (nine linear reads, after Jimenez,
// "Filmic SMAA", SIGGRAPH 2016, Advances in Real-Time Rendering in Games)
vec4 historyAt(vec2 uv) {
  const vec2 size = vec2(textureSize(history, 0));
  const vec2 at   = uv*size;
  const vec2 mid  = floor(at - 0.5) + 0.5;
  const vec2 f    = at - mid;
  const vec2 w0   = f*(-0.5 + f*(1.0 - 0.5*f));
  const vec2 w1   = 1.0 + f*f*(-2.5 + 1.5*f);
  const vec2 w2   = f*(0.5 + f*(2.0 - 1.5*f));
  const vec2 w3   = f*f*(-0.5 + 0.5*f);
  const vec2 w12  = w1 + w2;
  const vec2 p0   = (mid - 1.0)/size;
  const vec2 p12  = (mid + w2/w12)/size;
  const vec2 p3   = (mid + 2.0)/size;
  vec4 ret = vec4(0);
  ret += textureLod(history, vec2(p0.x,  p0.y),  0)*(w0.x *w0.y);
  ret += textureLod(history, vec2(p12.x, p0.y),  0)*(w12.x*w0.y);
  ret += textureLod(history, vec2(p3.x,  p0.y),  0)*(w3.x *w0.y);
  ret += textureLod(history, vec2(p0.x,  p12.y), 0)*(w0.x *w12.y);
  ret += textureLod(history, vec2(p12.x, p12.y), 0)*(w12.x*w12.y);
  ret += textureLod(history, vec2(p3.x,  p12.y), 0)*(w3.x *w12.y);
  ret += textureLod(history, vec2(p0.x,  p3.y),  0)*(w0.x *w3.y);
  ret += textureLod(history, vec2(p12.x, p3.y),  0)*(w12.x*w3.y);
  ret += textureLod(history, vec2(p3.x,  p3.y),  0)*(w3.x *w3.y);
  return ret;
  }

void main() {
  const vec2 uv  = gl_FragCoord.xy/vec2(textureSize(history, 0));
  const vec2 low = vec2(textureSize(clouds, 0));
  const vec2 px  = 1.0/low;
  // the march has looked at the places (i + 0.5 + jitter)/low
  const vec2 at  = uv*low - jitter;
  const vec2 mid = floor(at) + 0.5;

  // what the new frame shows around this place: the box the picture before has to stay in, and a smooth
  // picture for where there is none before
  vec4  lo = vec4(1e9), hi = vec4(-1e9), soft = vec4(0);
  float softWeight = 0.0; // below 1 where the march has left pixels out (a<0)
  for(int y=-1; y<=1; ++y)
    for(int x=-1; x<=1; ++x) {
      const vec4 s = textureLod(clouds, (mid + vec2(x,y))*px, 0);
      if(s.a<0.0)
        continue;
      const float w = (x==0 ? 2.0 : 1.0)*(y==0 ? 2.0 : 1.0)*(1.0/16.0);
      lo          = min(lo, s);
      hi          = max(hi, s);
      soft       += s*w;
      softWeight += w;
      }
  const vec4 now = textureLod(clouds, at*px, 0);

  // where the clouds of this place were in the frame before: they are at the height of the deck or above
  vec4 far = scene.viewProjectLwcInv*vec4(uv*2.0-1.0, 1.0, 1.0);
  const vec3  view = normalize(far.xyz/far.w);
  const float r    = RPlanet + max(scene.camPos.y, 0.0)*0.01;
  const float b    = r*view.y;
  const float hgt  = RPlanet + CloudDeckHeight + 300.0;
  const float t    = -b + sqrt(max(b*b - r*r + hgt*hgt, 0.0));
  vec3 was = scene.camPos*0.01 + view*t;
  was.z -= windDelta;
  const vec4 prev = scene.viewProjectPrev*vec4(was*100.0, 1.0);
  const vec2 uvp  = prev.xy/prev.w*0.5 + 0.5;
  if(reset>0.0 || prev.w<=0.0 || any(lessThan(uvp, vec2(0))) || any(greaterThan(uvp, vec2(1)))) {
    outColor = softWeight>0.0 ? soft/softWeight : vec4(0,0,0,1);
    return;
    }
  // hidden behind the land and not marched in this frame: the picture before goes on
  if(softWeight<1.0) {
    outColor = max(historyAt(uvp), vec4(0));
    return;
    }

  // The picture before is not held inside what the new frame shows around the place, as it is done for a
  // picture of the land: one frame of the march is far too grainy for that, the rims of the clouds would boil.
  // It is not needed either. Clouds change slowly, and where they go is known; only lightning is fast, so the
  // new frame counts for more while it flashes. The filter can overshoot at a rim: no more or less light than
  // around the place in both pictures
  const vec4  held = textureLod(history, uvp, 0);
  const vec4  old  = clamp(historyAt(uvp), min(lo, held), max(hi, held));
  // more of the new frame where the march has looked right at this place
  const float near = 1.0 - clamp(length(at - mid)*1.6, 0.0, 1.0);
  const float take = max(mix(0.015, 0.05, near), min(scene.weather.w*0.5, 0.4));
  outColor = mix(old, now, take);
  }
