#pragma once

#include "graphics/lightgroup.h"
#include "graphics/objvisual.h"
#include "vob.h"

class StaticObj : public Vob {
  public:
    StaticObj(Vob* parent, World& world, const zenkit::VirtualObject& vob, Flags flags);

    ~StaticObj() override;

    void  setVobVisual(bool show, bool collideDynamic) override;
    bool  isShown() const override { return shown; }
    void  drawAt(const Tempest::Matrix4x4& view) override { visual.setObjMatrix(view); }
    std::string_view visualName() const override { return scheme; }
    void  holdMorph(std::string_view anim) override { visual.holdMorph(anim); }
    bool  canTopple() const override { return true; }
    void  setFire(bool burns, float level) override;
    void  lightBareFlame() override;

  private:
    void  moveEvent() override;
    bool  setMobState(std::string_view scheme,int32_t st) override;

    ObjVisual   visual;
    std::string scheme;
    bool        isFire = false;
    bool        isBlaze = false;
    LightGroup::Light torchLight; // of lightBareFlame()
    bool        hasTorchLight = false;
    float       fireLevel = 1;
    bool             shown = true;
  };

