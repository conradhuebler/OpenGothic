#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "fire/fire.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1, std430) readonly buffer Flames {
  FireInstance flame[];
  };

out gl_PerVertex {
  vec4 gl_Position;
  };
layout(location = 0) out flat int fireId;
layout(location = 1) out vec3     toPoint;

// faces counter clockwise seen from outside
const int Corner[36] = {
  0,4,6, 0,6,2,  1,3,7, 1,7,5,
  0,1,5, 0,5,4,  2,6,7, 2,7,3,
  0,2,3, 0,3,1,  4,5,7, 4,7,6,
  };

void main() {
  vec3 lo, hi;
  fireBox(flame[gl_InstanceIndex], lo, hi);
  const int  c   = Corner[gl_VertexIndex];
  const vec3 k   = vec3(float(c & 1), float((c>>1) & 1), float((c>>2) & 1));
  const vec3 pos = mix(lo, hi, k);

  fireId      = gl_InstanceIndex;
  toPoint     = pos - scene.camPos;
  gl_Position = scene.viewProject*vec4(pos, 1.0);
  }
