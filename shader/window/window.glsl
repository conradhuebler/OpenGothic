// Panes of windows, see common/graphics/windowglass.h

const int WinBacklit = 0; // real glass with nothing behind it
const int WinReal    = 1; // real glass with a room behind
const int WinStreet  = 2; // painted window seen from outside
const int WinRoom    = 3; // painted window seen from a room

const int WinStained = 0;
const int WinLeaded  = 1;
const int WinOpening = 2;
const int WinLattice = 3;
const int WinInner   = 4; // a window added on the inner face of a wall, frame and lead drawn here

struct WindowPane {
  vec4 center; // w: kind
  vec4 u;      // w: style
  vec4 v;      // w: part of the sun or moon that reaches the pane
  vec4 normal; // w: lamp of the people behind it, 0..1
  vec4 uv;     // uv, uvU
  vec4 uvV;    // uvV, seed, strength
  vec4 light;  // xyz: direction of the light that falls out of the pane, w: its mode
  vec4 more;   // x: how far the light goes
  vec4 boxLo;  // the room behind: x along the wall, y up, z into it; w: cm to the far face of the wall
  vec4 boxHi;  // w: 1 if the level has something real behind the wall
  vec4 lamps;  // ids of the lamps behind the wall, -1 for none; +0.5 where a flame burns
  };

vec3 winLinear(vec3 c) {
  return pow(c, vec3(2.2));
  }

// Coordinates of a point on the plane of the pane, -1..1 across it
vec2 winPlane(const WindowPane p, vec3 rel) {
  return vec2(dot(rel,p.u.xyz)/dot(p.u.xyz,p.u.xyz), dot(rel,p.v.xyz)/dot(p.v.xyz,p.v.xyz));
  }

vec2 winUv(const WindowPane p, vec2 at) {
  return p.uv.xy + at.x*p.uv.zw + at.y*p.uvV.xy;
  }
