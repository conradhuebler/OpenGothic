#pragma once

#include "abstracttrigger.h"
#include "world/objects/globalfx.h"

class World;

class Earthquake : public AbstractTrigger {
  public:
    Earthquake(Vob* parent, World& world, const zenkit::VEarthquake& data, Flags flags);

    void onTrigger(const TriggerEvent& evt) override;

    GlobalFx      quake;
    float         radius   = 0;
    float         duration = 0;
    Tempest::Vec3 amplitude;

  private:

  };
