#pragma once

#include <zenkit/vobs/Misc.hh>

#include "world/objects/pfxemitter.h"
#include "world/objects/vob.h"

/// zCVobLensFlare: the glow around a flame, from the list in _work/Data/Presets/Lensflare.zen
class LensFlare : public Vob {
  public:
    LensFlare(Vob* parent, World& world, const zenkit::VLensFlare& vob, Flags flags);

    /// Glow of the effect, empty if there is none with this name
    static PfxEmitter mkGlow(World& world, std::string_view fx, const Tempest::Matrix4x4& at);

  private:
    void moveEvent() override;

    PfxEmitter glow;
  };
