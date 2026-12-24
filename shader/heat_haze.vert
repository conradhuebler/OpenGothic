#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

#include "heat_haze.glsl"

layout(binding = 1, std430) readonly buffer Sources {
  HeatSource src[];
  };

out gl_PerVertex {
  vec4 gl_Position;
  };
layout(location = 0) out flat int  srcId;
layout(location = 1) out flat vec2 lean;
layout(location = 2) out vec3      toPoint;

// a box around the column of air, faces counter clockwise seen from outside
const int Corner[36] = {
  0,4,6, 0,6,2,  1,3,7, 1,7,5,
  0,1,5, 0,5,4,  2,6,7, 2,7,3,
  0,2,3, 0,3,1,  4,5,7, 4,7,6,
  };

void main() {
  const HeatSource s = src[gl_InstanceIndex];
  const int        c = Corner[gl_VertexIndex];
  const vec3       k = vec3(float(c & 1), float((c>>1) & 1), float((c>>2) & 1));

  const vec2  slope = heatLean(s.pos, s.exposure, s.speed);
  const vec2  top   = slope*s.height;
  const float r     = s.radius*HeatWiden + 2.0;
  const vec2  lo    = s.pos.xz - vec2(r) + min(top, vec2(0));
  const vec2  hi    = s.pos.xz + vec2(r) + max(top, vec2(0));
  const vec3  pos   = vec3(mix(lo.x, hi.x, k.x), s.pos.y + k.y*s.height, mix(lo.y, hi.y, k.z));

  srcId       = gl_InstanceIndex;
  lean        = slope;
  toPoint     = pos - scene.camPos;
  gl_Position = scene.viewProject*vec4(pos, 1.0);
  }
