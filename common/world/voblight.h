#pragma once

#include "world/objects/pfxemitter.h"
#include "world/objects/vob.h"
#include "graphics/lightgroup.h"

class VobLight : public Vob {
  public:
    VobLight(Vob* parent, World& world, const zenkit::VLight& vob, Flags flags);
    ~VobLight() override;

    void  setFire(bool burns, float level) override;
    void  setShadowless(bool s) override { light.setShadowless(s); Vob::setShadowless(s); }

    // the object the light is attached to in the world; says what kind of flame the light belongs to
    void  setHost(const zenkit::VirtualObject& host, bool dynamicSibling);

  private:
    void  moveEvent() override;

    LightGroup::Light light;
    std::string       preset, flare;
    bool                      warm = false;
    bool              warmFlicker = false;
    float             range    = 0;
    bool              isStatic = false;
    bool              isFire   = false;
    bool                      carried = false; // part of an item, such as a torch
    bool                      seenFlame = false; // a flame one sees burns there: no lens flare on top of it
    bool              hasGlow  = false;
    Tempest::Vec3     toFlame;          // from the vob to where its light is drawn, see setHost
    bool              gameVob  = false; // of the level, not inserted by a script
    PfxEmitter        glow;
  };

