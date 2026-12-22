#version 450
#extension GL_GOOGLE_include_directive : enable

#include "antialiasing/cas.glsl"

// Sharpening of the final image, for SMAA and no anti-aliasing; the temporal methods sharpen on their own
layout(binding = 0) uniform sampler2D src;
layout(push_constant, std430) uniform Push {
  float sharpness; // 0..1
  } push;
layout(location = 0) out vec4 outColor;

void main() {
  outColor = vec4(casSharpen(src, ivec2(gl_FragCoord.xy), push.sharpness), 1);
  }
