#pragma once

#include <Tempest/Vec>

class RoofMap;

// What the weather has left on the ground at a place, for the sounds of steps. The same tests the shaders draw with,
// done on the CPU: shader/lighting/wetness.glsl for puddles and soaked earth, shader/lighting/hail.glsl for the
// graupel. Change one only together with the other.
namespace WeatherGround {
  enum Kind : uint8_t { Dry, Puddle, Graupel, Soaked };

  struct State {
    float wetness     = 0; // Weather::wetness
    float puddles     = 0; // Weather::puddles
    float wetStrength = 0; // Weather::wetnessStrength
    float hail        = 0; // Weather::hailCover
    };

  // pos: the foot on the ground, cm; normal: of that ground; camDist: from the camera, cm.
  // Under a roof or in a cave the answer is Dry
  Kind at(const RoofMap* roof, const Tempest::Vec3& pos, const Tempest::Vec3& normal, float camDist, const State& s);
  }
