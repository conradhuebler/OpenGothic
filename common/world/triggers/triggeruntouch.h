#pragma once

#include "world/objects/vob.h"

#include <zenkit/vobs/Trigger.hh>

class Item;

/// zCTriggerUntouch: sets off its target once an item is taken out of its box
// Not an AbstractTrigger: savegames hold these vobs as plain ones
class TriggerUntouch : public Vob {
  public:
    TriggerUntouch(Vob* parent, World& world, const zenkit::VTriggerUntouch& data, Flags flags);

    void onItemRemoved(const Item& itm);

  private:
    std::string   vobName, target;
    Tempest::Vec3 bbox[2] = {};
  };
