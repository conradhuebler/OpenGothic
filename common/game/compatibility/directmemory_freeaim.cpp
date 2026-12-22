// Free aiming for mods that embed Gothic Free Aim (GFA).
//
// GFA patches the code of the original engine. Those patches are not emulated: the engine does the aiming itself and asks
// the configuration functions of the mod how it should behave.
//
// Behaviour and configuration interface follow GFA 1.4.0, https://github.com/szapp/GothicFreeAim,
// Copyright (c) 2016-2024 Sören Zapp, MIT license.
#include "directmemory.h"

#include <Tempest/Log>

#include "world/objects/item.h"
#include "world/objects/npc.h"

using namespace Tempest;

void DirectMemory::setupFreeAim() {
  auto* init    = vm.find_symbol_by_name("GFA_INIT");
  auto* version = vm.find_symbol_by_name("GFA_VERSION");
  if(init==nullptr || version==nullptr || version->type()!=zenkit::DaedalusDataType::STRING ||
     version->get_string().find("Gothic Free Aim v1.4")!=0)
    return;

  overrideFunction("GFA_INIT", [this](int flags) {
    auto set = [this](std::string_view name, int value) {
      if(auto* s = vm.find_symbol_by_name(name); s!=nullptr && s->type()==zenkit::DaedalusDataType::INT)
        s->set_int(value);
      };
    set("GFA_FLAGS",       flags);
    set("GFA_INITIALIZED", 1);
    set("GFA_ACTIVE",      1);
    if(vm.find_symbol_by_name("GFA_FILLCONSTANTS")!=nullptr)
      vm.call_function("GFA_FILLCONSTANTS");
    freeAimActive = true;
    Log::i("free aim: GFA ", vm.find_symbol_by_name("GFA_VERSION")->get_string());
    });
  }

void DirectMemory::freeAimSet(std::string_view name, int value) {
  if(auto* s = vm.find_symbol_by_name(name); s!=nullptr && s->type()==zenkit::DaedalusDataType::INT)
    s->set_int(value);
  }

float DirectMemory::freeAimConstant(std::string_view name, float fallback) const {
  auto* s = vm.find_symbol_by_name(name);
  if(s!=nullptr && s->type()==zenkit::DaedalusDataType::FLOAT)
    return s->get_float();
  if(s!=nullptr && s->type()==zenkit::DaedalusDataType::INT)
    return float(s->get_int());
  return fallback;
  }

float DirectMemory::freeAimMinDistance() const {
  return freeAimConstant("RANGED_CHANCE_MINDIST", 1500.f);
  }

// The draw force of the configuration counts from the moment the player starts to aim
void DirectMemory::freeAimAiming(bool aiming) {
  if(aiming && !freeAimWasAiming)
    freeAimSet("GFA_BOWDRAWONSET", zTimer.TOTALTIME);
  freeAimWasAiming = aiming;
  freeAimSet("GFA_ACTIVE", aiming ? 5 : 1);
  }

void DirectMemory::freeAimReload() {
  // GFA_DRAWTIME_RELOAD
  freeAimSet("GFA_BOWDRAWONSET", zTimer.TOTALTIME+1250);
  }

auto DirectMemory::freeAimShot(Npc& shooter) -> FreeAimShot {
  FreeAimShot ret;
  auto* weapon = shooter.activeWeapon();
  if(!freeAimActive || weapon==nullptr)
    return ret;
  const int talent = shooter.handle().hitchance[weapon->isCrossbow() ? TALENT_CROSSBOW : TALENT_BOW];

  auto config = [&](std::string_view name, int fallback, int min, int max) {
    if(vm.find_symbol_by_name(name)==nullptr)
      return fallback;
    return std::clamp(vm.call_function<int>(name, weapon->handlePtr(), talent), min, max);
    };
  // order of GFA_SetupProjectile
  ret.accuracy  = config("GFA_GETACCURACY",  50,  1, 100);
  ret.recoil    = config("GFA_GETRECOIL",    0,   0, 100);
  ret.drawForce = config("GFA_GETDRAWFORCE", 100, 0, 100);
  return ret;
  }

int DirectMemory::freeAimBaseDamage(Npc& shooter, int damage, int damageType, float distance) {
  auto* weapon = shooter.activeWeapon();
  if(!freeAimActive || weapon==nullptr || vm.find_symbol_by_name("GFA_GETINITIALBASEDAMAGE")==nullptr)
    return damage;
  const int   talent = shooter.handle().hitchance[weapon->isCrossbow() ? TALENT_CROSSBOW : TALENT_BOW];
  const float dMin   = freeAimMinDistance();
  const float dMax   = freeAimConstant("RANGED_CHANCE_MAXDIST", 4500.f);
  const int   dist   = std::clamp(int(100.f*(distance-dMin)/std::max(1.f,dMax-dMin)), 0, 100);
  return std::max(0, vm.call_function<int>("GFA_GETINITIALBASEDAMAGE", damage, damageType, weapon->handlePtr(), talent, dist));
  }

bool DirectMemory::freeAimReticle(Npc& shooter, Npc* target, int distance, FreeAimReticle& out) {
  // GFA_Reticle: {zString texture; int size; int color}
  static const uint32_t stringSize = sizeof(Compatibility::zString), structSize = stringSize + 8;

  auto* weapon = shooter.activeWeapon();
  if(!freeAimActive || weapon==nullptr || vm.find_symbol_by_name("GFA_GETRANGEDRETICLE")==nullptr)
    return false;
  if(freeAimReticlePtr==0) {
    freeAimReticlePtr = mem32.alloc(structSize, "GFA_Reticle");
    if(auto* str = mem32.deref<zString>(freeAimReticlePtr))
      *str = {};
    }

  auto* texture = mem32.deref<zString>(freeAimReticlePtr);
  if(texture==nullptr)
    return false;
  // what GFA presets before it calls the configuration
  memAssignString(*texture, "");
  mem32.writeInt(freeAimReticlePtr+stringSize,   75);
  mem32.writeInt(freeAimReticlePtr+stringSize+4, -1);

  const int  talent = shooter.handle().hitchance[weapon->isCrossbow() ? TALENT_CROSSBOW : TALENT_BOW];
  const auto other  = target!=nullptr ? target->handlePtr() : std::shared_ptr<zenkit::INpc>();
  vm.call_function("GFA_GETRANGEDRETICLE", other, weapon->handlePtr(), talent, distance, int(freeAimReticlePtr));

  memFromString(out.texture, *mem32.deref<zString>(freeAimReticlePtr));
  out.size  = mem32.readInt(freeAimReticlePtr+stringSize);
  out.color = uint32_t(mem32.readInt(freeAimReticlePtr+stringSize+4));
  return true;
  }
