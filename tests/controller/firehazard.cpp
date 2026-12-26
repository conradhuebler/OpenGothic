#include "../../common/game/firehazard.h"

#include <iostream>
#include <stdexcept>

int main() {
  using namespace FireHazard;
  try {
    auto check=[](bool ok,const char* text) { if(!ok) throw std::runtime_error(text); };
    for(auto name:{"FIRE.PFX","fire_hot.pfx","FIRE_SWAMP.PFX","FIREFLOOR.PFX","CAMPFIRE_1.PFX","HOUSE_BURNING.PFX"})
      check(radius(name,20)>0,"Flames hurt");
    for(auto name:{"FIRE_SMOKE.PFX","FIRE_SPARKS.PFX","FIRE_MEDIUM.PFX","FIREGOLEM_DEADSMOKE.PFX","FIRE_MODEL.PFX",
                   "FIRE_SWORD.PFX","MFX_FIRESPELL_HUMANBURN.PFX","TORCH.PFX","COALGLOW.PFX","WATERFALL.PFX",
                   "FIREFLY.PFX","FIRE_COMPLETE_A0.TGA"})
      check(radius(name,20)==0,"Smoke, candles, weapons and spells do not");
    check(radius("FIRE_BIG.PFX",400)>radius("FIRE.PFX",20),"A large blaze reaches farther");

    const float r = radius("FIRE_HOT.PFX",40);
    check(inFlame(0,0,0,r) && inFlame(r,20,0,r),"In the flames and at their edge");
    check(!inFlame(r+Body+1,0,0,r),"Beside it");
    check(!inFlame(0,200,0,r) && !inFlame(0,-100,0,r),"Over the head or far below");
    check(!inFlame(0,0,0,0),"No flame, no burn");

    check(damage(0)==Damage && damage(4)==Damage-4,"Armor takes its share");
    check(damage(50)==0 && damage(-1)==0,"Protected or immune");
    std::cout<<"fire hazard: ok\n";
    }
  catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
    }
  }
