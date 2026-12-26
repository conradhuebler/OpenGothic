#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// [PATCHES] darkSight: how far a character sees somebody, by the light that falls on the one looked at. The numbers of
// docs/comfort.md; all light is 0 (none) to 1 (as by day). Nothing here knows the engine, see tests/controller
namespace Visibility {

  enum class Eyes : uint8_t {
    Human,
    Orc,
    Beast, // animals, monsters, the undead
    };

  inline constexpr float FullLight = 0.5f;  // from here on seen as by day
  inline constexpr float NearRange = 400.f; // cm: so close one is seen in any dark
  inline constexpr float SneakLoss = 0.35f; // of the range in full dark, for who sneaks

  inline float smooth(float from, float to, float v) {
    const float t = std::clamp((v-from)/(to-from), 0.f, 1.f);
    return t*t*(3.f-2.f*t);
    }

  // sunHeight, moonHeight: y of the direction to them; phase: 0 new, 0.5 full; clouds: 0..1
  inline float skyLight(float sunHeight, float moonHeight, float phase, float clouds) {
    const float day   = smooth(-0.1f, 0.2f, sunHeight)*(1.f - 0.2f*clouds);
    const float share = 0.5f - 0.5f*std::cos(6.2831853f*phase);
    const float moon  = share*share*smooth(0.02f, 0.2f, moonHeight)*(1.f - 0.9f*clouds);
    const float night = 0.08f - 0.04f*clouds + 0.26f*moon;
    return std::clamp(night + (1.f-night)*day, 0.f, 1.f);
    }

  // of the light of the sky: open is the share of open sky around the place (World::windExposure), near the share a few
  // steps farther, room whether it lies in a room of the level
  inline float shelteredSky(float sky, float open, float near, bool room) {
    if(room)
      return sky*0.55f; // windows and doors
    return sky*std::max(open, 0.05f + 0.6f*near);
    }

  // of a lamp or fire with that reach at that distance
  inline float lampLight(float dist, float range, bool flame) {
    if(range<=0)
      return 0;
    const float v = std::clamp((1.f - dist/range)*1.6f, 0.f, 1.f);
    return flame ? v : v*0.6f;
    }

  // two lights on the same place
  inline float addLight(float a, float b) {
    return 1.f - (1.f-a)*(1.f-b);
    }

  // share of the sight range that stays, strength 0..1 of the setting
  inline float sightFactor(float target, float observer, Eyes eyes, bool sneak, float strength) {
    const float floor  = eyes==Eyes::Human ? 0.2f : (eyes==Eyes::Orc ? 0.45f : 0.6f);
    const float dazzle = eyes==Eyes::Human ? 0.3f : (eyes==Eyes::Orc ? 0.2f  : 0.1f);
    const float dark   = std::clamp((FullLight-target)/FullLight, 0.f, 1.f);
    float f = 1.f - (1.f-floor)*dark;
    // from the light into the dark one sees worse
    if(dark>0)
      f *= 1.f - dazzle*smooth(0.2f, 0.6f, observer-target);
    if(sneak)
      f *= 1.f - SneakLoss*dark;
    return 1.f - std::clamp(strength, 0.f, 1.f)*(1.f-f);
    }

  inline float sightRange(float range, float factor) {
    return std::max(range*factor, std::min(range, NearRange));
    }
  }
