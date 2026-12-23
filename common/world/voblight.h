#pragma once

#include "world/objects/pfxemitter.h"
#include "world/objects/vob.h"
#include "graphics/lightgroup.h"

class VobLight : public Vob {
  public:
    VobLight(Vob* parent, World& world, const zenkit::VLight& vob, Flags flags);

    // the object the light is attached to in the world; says what kind of flame the light belongs to
    void  setHost(const zenkit::VirtualObject& host, bool dynamicSibling);

  private:
    void  moveEvent() override;

    LightGroup::Light light;
    std::string       preset, flare;
    bool              warmFlicker = false;
    float             range    = 0;
    bool              isStatic = false;
    PfxEmitter        glow;
  };

