#include "gamescript.h"

#include <Tempest/Log>

#include <algorithm>
#include <cctype>

#include "game/gamesession.h"

#include "game/modapi.h"
#include "world/modworld.h"
#include "world/objects/npc.h"
#include "world/world.h"

using namespace Tempest;

// The OG_ functions for mods (docs/mod-api.md). A mod declares them in its own scripts with empty bodies, the engine
// puts its own in their place by name. So a mod compiles with any Daedalus compiler, and on an engine without them
// nothing happens: OG_Version() stays 0 there.

template<class F>
void GameScript::bindModFunction(std::string_view name, F function) {
  auto* sym = vm.find_symbol_by_name(name);
  if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::FUNCTION || sym->is_external())
    return;
  try {
    vm.override_function(name, function);
    }
  catch(const std::exception& e) {
    Log::e("mod function ",name," is declared differently than docs/mod-api.md says: ",e.what());
    }
  }

void GameScript::callTimer(std::string_view name) {
  auto* sym = vm.find_symbol_by_name(name);
  if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::FUNCTION || sym->is_external() ||
     !vm.find_parameters_for_function(sym).empty()) {
    Log::e("OG_TimerStart: no function without parameters is named ",name);
    owner.world()->modApi().timers.stop(std::string(name));
    return;
    }
  auto* pl = owner.world()->player();
  if(pl==nullptr)
    return;
  const auto self  = vm.global_self()->get_instance();
  const auto other = vm.global_other()->get_instance();
  vm.global_self() ->set_instance(pl->handlePtr());
  vm.global_other()->set_instance(pl->handlePtr());
  try {
    vm.call_function(sym);
    }
  catch(const std::exception& e) {
    Log::e("exception in timer \"",name,"\": ",e.what());
    }
  vm.global_self() ->set_instance(self);
  vm.global_other()->set_instance(other);
  }

void GameScript::initModApi() {
  struct Host {
    GameScript& script;
    ModWorld&   mod() { return script.world().modApi(); }
    Npc*        npc(const std::shared_ptr<zenkit::INpc>& n) { return script.findNpc(n); }
    };
  bindModApi<ModWorld>([this](std::string_view name, auto function) { bindModFunction(name,function); }, Host{*this});
  }
