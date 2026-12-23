#include "triggeruntouch.h"

#include "world/objects/item.h"
#include "world/triggers/abstracttrigger.h"
#include "world/world.h"

TriggerUntouch::TriggerUntouch(Vob* parent, World& world, const zenkit::VTriggerUntouch& data, Flags flags)
  :Vob(parent,world,data,flags), vobName(data.vob_name), target(data.target) {
  bbox[0] = {data.bbox.min.x,data.bbox.min.y,data.bbox.min.z};
  bbox[1] = {data.bbox.max.x,data.bbox.max.y,data.bbox.max.z};
  world.addUntouch(this);
  }

void TriggerUntouch::onItemRemoved(const Item& itm) {
  const auto p = itm.position();
  if(p.x<bbox[0].x || p.y<bbox[0].y || p.z<bbox[0].z ||
     p.x>bbox[1].x || p.y>bbox[1].y || p.z>bbox[1].z)
    return;
  world.triggerEvent(TriggerEvent(target,vobName,TriggerEvent::T_Trigger));
  }
