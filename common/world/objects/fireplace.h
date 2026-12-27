#pragma once

#include "interactive.h"
#include "vobbundle.h"

class FirePlace : public Interactive {
  public:
    FirePlace(Vob* parent, World& world, const zenkit::VFire& vob, Flags flags);

    // [PATCHES] lampsAtNight: lanterns and torch holders are lit for the night, by the sunset of the day length
    // (World::isLampNight), not at the hours of the scripts. script: the state the routine of the scripts asks for,
    // -1 if they set none; then they are lit by day too where no sun comes in. Other fire places stay as they are
    void  keepLamp(bool enabled, bool night, int32_t script);
    bool  setMobState(std::string_view scheme, int32_t st) override;

  protected:
    void  load(Serialize& fin) override;
    void  moveEvent() override;
    void  onStateChanged() override;

  private:
    VobBundle   fireVobtree;
    std::string fireVobtreeName;
    std::string fireSlot;
    bool        isLamp  = false;
    bool        ownLamp = false; // keepLamp() has switched it, not the scripts
    int8_t      covered = -1; // in a room or under rock; -1 not looked up yet
  };

