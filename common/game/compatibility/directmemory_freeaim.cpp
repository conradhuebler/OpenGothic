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
