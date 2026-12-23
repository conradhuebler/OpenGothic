#ifndef WIND_GLSL
#define WIND_GLSL

// Sway of trees, bushes and grass. Needs `scene` in scope.
// On a calm day a plant is sheared along the wind (scene.wind.xy) as a whole. In the wind of the weather
// (scene.windStorm, 1 in a gale) it bends from its foot instead: the crown moves most, each plant in its own rhythm,
// pushed by gusts that run over the land, and the leaves tremble. Only whole multiples of the phase, it wraps around.
// amplitude: of the object on a calm day, negative for one that the world keeps still; base: local height of its
// foot; local: the vertex in the mesh; world: the same in the world; at: place of the object (xz, cm)
vec3 windOffset(float amplitude, float base, vec3 local, vec3 world, vec2 at, float phase) {
  const float storm = scene.windStorm;
  float       still = 1.0;
  if(amplitude<0.0) {
    still     = scene.windAll*smoothstep(0.1, 0.6, storm);
    amplitude = -amplitude;
    }
  if(amplitude==0.0 || still<=0.0)
    return vec3(0);

  const float along = dot(at, scene.wind.xy);
  const float calm  = cos(phase + along*0.0001);
  const float k     = smoothstep(0.0, 0.3, storm);
  const vec2  dir   = scene.wind.xy;
  if(k<=0.0)
    return vec3(dir.x, 0, dir.y)*(amplitude*calm*local.y);

  // a number of its own for every plant
  const float own    = fract(sin(dot(floor(at*0.02), vec2(12.9898,78.233)))*43758.5453);
  const float across = at.x*scene.wind.y - at.y*scene.wind.x;
  const float gust   = clamp(0.5 + 0.3*sin(along*0.0004 - scene.windGust + 1.5*own) +
                             0.2*sin(along*0.0011 + across*0.0006 - 2.0*scene.windGust), 0.0, 1.0);
  const float swing  = 0.50*cos(    phase + 6.28*own) +
                       0.30*cos(2.0*phase + 17.0*own) +
                       0.20*cos(3.0*phase + 29.0*own);
  // mostly a lean with the gusts, the swinging around it grows with them
  const float lean   = storm*(0.7 + 2.3*gust);
  const float a      = amplitude*(lean + (0.5 + 0.9*storm*gust)*swing);

  const float height = max(local.y - base, 0.0);
  const float bent   = height*min(height/600.0, 1.3);
  const float shear  = amplitude*calm*local.y;
  vec3        ret    = vec3(dir.x, 0, dir.y)*mix(shear, clamp(a, -0.17, 0.17)*bent, k);
  // an arm that bends does not grow longer: the top comes down a little
  ret.y -= k*min(dot(ret.xz,ret.xz)/max(2.0*height, 1.0), 0.2*height);

  const float leaves = k*min(storm, 1.0)*(1.5 + 3.5*gust)*smoothstep(60.0, 300.0, height);
  ret += leaves*vec3(    sin( 7.0*phase + world.x*0.031 + world.y*0.047),
                     0.6*sin(11.0*phase + world.z*0.043 + world.x*0.019),
                         sin( 9.0*phase + world.y*0.029 + world.z*0.037));
  return still*ret;
  }

#endif
