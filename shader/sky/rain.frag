#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "common.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D depth;

layout(location = 0) out vec4 outColor;

// Rain as streaks on cylinders around the camera, near ones wide and few, far ones thin and many. The idea of drawing
// rain on a shape that travels with the camera is from Wang & Wade, "Rendering Falling Rain and Snow", SIGGRAPH 2004
// Sketches, doi:10.1145/1186223.1186241; the streaks here are procedural instead of textures.
const int   Layers     = 6;
const float DropSpeed  = 900.0; // cm per second, about what a raindrop reaches
const float Column     = 14.0;  // cm between two possible streaks on a cylinder
const float CellHeight = 260.0;

float hash(vec2 p) {
  uvec2 q = uvec2(ivec2(p));
  uint  h = q.x*73856093u ^ q.y*19349663u;
  h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
  return float(h & 0xFFFFu)/65535.0;
  }

void main() {
  const float rain = scene.weather.x;
  if(rain<=0.001)
    discard;

  const vec2  ndc   = (gl_FragCoord.xy*scene.screenResInv)*2.0-vec2(1.0);
  const float z     = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).r;
  // from the camera: differences of places in the world jump by a pixel
  const vec4  near4 = scene.viewProjectLwcInv*vec4(ndc, 0.0, 1.0);
  const vec4  pos4  = scene.viewProjectLwcInv*vec4(ndc, z,   1.0);
  const vec3  near  = near4.xyz/near4.w;
  const vec3  pos   = pos4.xyz/pos4.w;
  // The wind drives the rain along z (scene.wind): in a space sheared by the slant it falls straight down again
  const float slant = 0.9*min(scene.windStorm, 1.5);
  vec3        ray   = pos-near;
  ray.z += slant*ray.y;
  const float dist  = length(ray);
  const vec3  dir   = ray/max(dist, 0.001);

  const float time  = float(scene.tickCount32 % 1000000u)*0.001;
  const float flat_ = length(dir.xz);
  const float angle = atan(dir.z, dir.x);

  float streaks = 0.0;
  for(int i=0; i<Layers; ++i) {
    const float radius = 140.0*pow(1.75, float(i));
    // Looking up or down the cylinders run away to infinity
    if(flat_*dist<radius || flat_<0.08)
      continue;
    const float t      = radius/flat_;
    const float height = scene.camPos.y + near.y + dir.y*t;

    const float count  = floor(2.0*M_PI*radius/Column);
    // The wind slants the rain
    const float u      = fract(angle/(2.0*M_PI) + 0.5 + height*0.12/(2.0*M_PI*radius))*count;
    const float column = floor(u);
    const float speed  = DropSpeed*(0.8 + 0.4*hash(vec2(column, float(i)*7.0)));
    const float v      = (height + time*speed)/CellHeight + hash(vec2(column, float(i)*7.0 + 3.0))*17.0;
    const float row    = floor(v);
    if(hash(vec2(column + float(i)*131.0, row))>rain*0.7)
      continue;

    // A streak is as long as the drop falls while the eye holds one picture
    const float len    = 0.1 + 0.08*hash(vec2(row, column));
    const float along  = fract(v)/len;
    const float across = abs(fract(u)-0.5)*2.0;
    const float line   = (1.0 - smoothstep(0.05, 0.16, across)) * (along<1.0 ? sin(along*M_PI) : 0.0);
    streaks += line * mix(0.30, 0.14, float(i)/float(Layers-1));
    }

  // Rain in the distance is a grey veil
  const float veil  = rain*0.35*(1.0 - exp(-dist/12000.0));
  const float alpha = clamp(streaks + veil, 0.0, 0.9);
  // Drops are lit by the whole sky
  const vec3  light = (scene.ambient*3.0 + scene.sunColor*0.01)*scene.exposure;
  outColor = vec4(light*alpha, alpha);
  }
