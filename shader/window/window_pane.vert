#version 450

#extension GL_GOOGLE_include_directive : enable

#include "scene.glsl"
#include "window/window.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };

layout(binding = 1, std430) readonly buffer Panes {
  WindowPane pane[];
  };
layout(binding = 3, std430) readonly buffer Vertices {
  vec4 vert[];
  };

out gl_PerVertex {
  vec4 gl_Position;
  };
layout(location = 0) out vec3     outPos;
layout(location = 1) out flat int outPane;

void main() {
  const vec4 v = vert[gl_VertexIndex];
  outPos  = v.xyz;
  outPane = int(v.w);
  // Towards the eye, so that the pane wins against the wall it lies on and takes the place of the glass of the level.
  // Real glass with a room behind stays behind that glass: its mirror image is dyed by it and the room is not hidden
  const float shift = int(pane[outPane].center.w)==WinReal ? 1.001 : 0.999;
  gl_Position = scene.viewProject*vec4(mix(scene.camPos, v.xyz, shift), 1.0);
  }
