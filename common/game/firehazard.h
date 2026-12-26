#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

// [PATCHES] fireDamage: which flames hurt, how near one has to be and how much. Nothing here knows the engine, see
// tests/controller
namespace FireHazard {

  inline constexpr int   Damage      = 10;    // fire damage per hit, less the protection against fire
  inline constexpr int   HitEvery    = 500;   // ms
  inline constexpr float Body        = 25.f;  // cm: half the width of who walks by
  inline constexpr float Below       = 60.f;  // a flame this far under the feet still burns them
  inline constexpr float Above       = 110.f; // and this high over them: torches on walls stay out of reach

  // Horizontal reach of the flames of a particle effect, cm; 0 for what does not hurt. size: its spawn volume
  inline float radius(std::string_view visual, float size) {
    std::string name(visual);
    for(char& c:name)
      c = char(std::toupper(static_cast<unsigned char>(c)));
    if(!name.ends_with(".PFX"))
      return 0;
    const bool fire = name.starts_with("FIRE") || name.starts_with("CAMPFIRE") || name.find("BURN")!=std::string::npos;
    if(!fire)
      return 0;
    // smoke, glow, sparks, small flames, weapons and spells
    for(auto i:{"SMOKE","SPARK","GLOW","MEDIUM","COMPLETE","FLY","MODEL","SWORD","BOW","ARROW","MENU","MFX_","TORCH"})
      if(name.find(i)!=std::string::npos)
        return 0;
    if(name.starts_with("FIREFLOOR"))
      return 100.f;
    if(name.starts_with("FIRE_HOT") || name.starts_with("CAMPFIRE"))
      return 55.f;
    return std::clamp(size*0.5f+25.f, 35.f, 300.f);
    }

  // dx, dy, dz: the flame seen from the feet
  inline bool inFlame(float dx, float dy, float dz, float radius) {
    const float r = radius+Body;
    return radius>0 && dx*dx+dz*dz<r*r && dy>=-Below && dy<=Above;
    }

  // protection below 0 is immunity, as everywhere in the game
  inline int damage(int protection) {
    return protection<0 ? 0 : std::max(Damage-protection, 0);
    }
  }
