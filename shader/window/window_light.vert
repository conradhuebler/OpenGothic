#version 460

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "window/window.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1, std430) readonly buffer Panes {
  WindowPane pane[];
  };

out gl_PerVertex {
  vec4 gl_Position;
  };
layout(location = 0) out flat int outPane;

// a box around the lit part of the room, faces counter clockwise seen from outside
const int Corner[36] = {
  0,4,6, 0,6,2,  1,3,7, 1,7,5,
  0,1,5, 0,5,4,  2,6,7, 2,7,3,
  0,2,3, 0,3,1,  4,5,7, 4,7,6,
  };

void main() {
  const WindowPane p = pane[gl_InstanceIndex];
  outPane = gl_InstanceIndex;
  if(p.light.w<=0.0) {
    gl_Position = vec4(0);
    return;
    }
  const int  c   = Corner[gl_VertexIndex];
  const vec3 k   = vec3(float(c & 1), float((c>>1) & 1), float((c>>2) & 1));
  const vec3 end = p.center.xyz + p.light.xyz*p.more.x;
  const float r  = max(length(p.u.xyz), length(p.v.xyz)) + 260.0;
  const vec3 lo  = min(p.center.xyz, end) - vec3(r);
  const vec3 hi  = max(p.center.xyz, end) + vec3(r);
  gl_Position = scene.viewProject*vec4(mix(lo,hi,k), 1.0);
  }
