#include "numberslots.h"

#include "game/gamescript.h"
#include "utils/string_frm.h"
#include "utils/uitext.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "gothic.h"

bool NumberSlots::enabled() {
  return Gothic::settingsGetI("PATCHES","numberSlots")!=0;
  }

int NumberSlots::slotOf(Tempest::Event::KeyType key) {
  if(Tempest::Event::K_1<=key && key<=Tempest::Event::K_9)
    return int(key-Tempest::Event::K_1);
  if(key==Tempest::Event::K_0)
    return 9;
  return -1;
  }

char NumberSlots::digit(int slot) {
  return slot==9 ? '0' : char('1'+slot);
  }

Item* NumberSlots::resolve(Npc& pl, int slot) {
  if(slot<0 || slot>=count)
    return nullptr;
  auto&       script = pl.world().script();
  const auto& name   = script.numberSlot(slot);
  if(name.empty())
    return nullptr;
  const size_t id = script.findSymbolIndex(name);
  auto*        it = pl.getItem(id);
  return (it!=nullptr && it->count()>0) ? it : nullptr;
  }

void NumberSlots::toggle(Npc& pl, int slot, const Item& item) {
  if(slot<0 || slot>=count)
    return;
  auto& script = pl.world().script();
  auto* symbol = script.findSymbol(item.clsId());
  if(symbol==nullptr)
    return;
  if(script.numberSlot(slot)==symbol->name()) {
    script.setNumberSlot(slot,"");
    return;
    }
  // one item, one key
  for(int i=0; i<count; ++i)
    if(script.numberSlot(i)==symbol->name())
      script.setNumberSlot(i,"");
  script.setNumberSlot(slot,symbol->name());
  }

std::string NumberSlots::replaced(Npc& pl, int slot) {
  if(slot==0)
    return std::string(UiText::tr("draw melee weapon"));
  if(slot==1)
    return std::string(UiText::tr("draw ranged weapon"));
  std::string ret(string_frm(UiText::tr("spell slot "),int(digit(slot)-'0')));
  const auto  spellSlot = uint8_t(slot==9 ? 10 : slot+1);
  if(auto* spell = pl.inventory().currentSpell(uint8_t(spellSlot-3)))
    ret += " ("+std::string(spell->description())+")";
  return ret;
  }
