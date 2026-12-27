#pragma once

#include "interactive.h"
#include "vobbundle.h"

class FirePlace : public Interactive {
  public:
    FirePlace(Vob* parent, World& world, const zenkit::VFire& vob, Flags flags);

    // For a world whose scripts set no routine for its fire places: lanterns and torch holders are lit at night,
    // and by day where no sun comes in. Other fire places stay as they are
    void  keepLamp(bool enabled, bool night);

  protected:
    void  load(Serialize& fin) override;
    void  moveEvent() override;
    void  onStateChanged() override;

  private:
    VobBundle   fireVobtree;
    std::string fireVobtreeName;
    std::string fireSlot;
    bool        isLamp  = false;
    int8_t      lampLit = -1; // what keepLamp() has set; -1 nothing yet
    int8_t      covered = -1; // in a room or under rock; -1 not looked up yet
  };

