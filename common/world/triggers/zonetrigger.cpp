#include "zonetrigger.h"

#include <zenkit/vobs/Trigger.hh>

#include "world/objects/npc.h"
#include "world/world.h"

ZoneTrigger::ZoneTrigger(Vob* parent, World &world, const zenkit::VTriggerChangeLevel& trig, Flags flags)
  :AbstractTrigger(parent,world,trig,flags){
  levelName = trig.level_name;
  startVobName = trig.start_vob;
  }

void ZoneTrigger::onIntersect(Npc &n) {
  // The ships of Odyssee leave after a few seconds (fire_delay)
  if(n.isPlayer())
    AbstractTrigger::onIntersect(n);
  }

void ZoneTrigger::onTrigger(const TriggerEvent& evt) {
  AbstractTrigger::onTrigger(evt);
  world.triggerChangeWorld(levelName, startVobName);
  }
