#version 450

layout(std140, push_constant) uniform Push {
  mat4 mvp;
  vec4 param;
  };

layout(location = 0) in vec4 inColor;
layout(location = 0) out vec4 outColor;

void main() {
  vec3 c = inColor.rgb;
  // striped where two lands lie on the same ground: red with the level, magenta among neighbours
  if(param.w>0.5 && inColor.a>0.25 && mod(gl_FragCoord.x+gl_FragCoord.y, 10.0)>=5.0)
    c = mix(c, inColor.a>0.75 ? vec3(0.92, 0.16, 0.16) : vec3(0.88, 0.2, 0.78), 0.75);
  outColor = vec4(c, 1.0);
  }
