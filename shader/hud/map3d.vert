#version 450

// The 3D view of the map of the editor (spacer/ui/editors/map3d.cpp): the lands as plain coloured triangles and lines

layout(std140, push_constant) uniform Push {
  mat4 mvp;
  // x: height a land is pressed flat to (its shadow on the ground), y: 1 if it is, z: brightness, w: 1 with stripes
  vec4 param;
  };

layout(location = 0) in vec3 inPos;
layout(location = 1) in uint inColor;

layout(location = 0) out vec4 outColor;

void main() {
  vec3 pos = inPos;
  if(param.y>0.5)
    pos.y = param.x;
  const vec4 c = unpackUnorm4x8(inColor);
  outColor    = vec4(c.rgb*param.z, c.a);
  gl_Position = mvp*vec4(pos, 1.0);
  }
