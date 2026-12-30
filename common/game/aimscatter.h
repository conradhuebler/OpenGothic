#pragma once

#include <algorithm>
#include <cmath>
#include <random>

// Scatter of the free aiming of this port (not of Gothic Free Aim): the error of the arrow is normally distributed,
// independently to the side and in height, and narrows with the talent. Angles in radians.
namespace AimScatter {

// The circle drawn around the crosshair has a radius of 2 sigma, 86.5 % of the arrows lie inside it
constexpr float CircleSigmas = 2.f;
// Nothing is further out than this
constexpr float MaxSigmas    = 3.5f;

struct Offset final { float x = 0, y = 0; };

// Half the angle of that circle in degrees by talent (skill 0..1), after the user's own practice with a bow and his
// play: 15 degrees at 10 %, 10 at 30 %, 5 at 60 %, 1.5 for a master (26 cm on 10 m). Straight between these
inline float circleDegrees(float skill) {
  static const float at[][2] = {{0.f,18.f},{0.10f,15.f},{0.30f,10.f},{0.60f,5.f},{1.f,1.5f}};
  skill = std::clamp(skill,0.f,1.f);
  for(size_t i=1; i<std::size(at); ++i)
    if(skill<=at[i][0])
      return at[i-1][1] + (at[i][1]-at[i-1][1])*(skill-at[i-1][0])/(at[i][0]-at[i-1][0]);
  return at[std::size(at)-1][1];
  }

// Both axes from N(0,sigma); what would land beyond MaxSigmas of the center is drawn again
template<class Rnd>
Offset sample(float sigma, Rnd& rnd) {
  if(!(sigma>0.f))
    return Offset();
  std::normal_distribution<float> normal(0.f,1.f);
  for(;;) {
    const float x = normal(rnd), y = normal(rnd);
    if(x*x+y*y<=MaxSigmas*MaxSigmas)
      return Offset{x*sigma, y*sigma};
    }
  }
}
