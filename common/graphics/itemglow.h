#pragma once

#include <Tempest/Matrix4x4>
#include <zenkit/addon/daedalus.hh>

#include "graphics/lightgroup.h"
#include "graphics/meshobjects.h"
#include "world/objects/pfxemitter.h"

class World;

// [PATCHES] spellGlow: flame and light of ammunition that glows (fire and magic arrows), nocked or in flight
class ItemGlow final {
  public:
    ItemGlow() = default;

    // empty if the item does not glow
    void setup(World& world, const zenkit::IItem& item, const MeshObjects::Mesh& view);
    void setObjMatrix(const Tempest::Matrix4x4& mt); // the one of the item's mesh
    void setActive(bool a);

  private:
    PfxEmitter        pfx;
    LightGroup::Light light;
    float             tip    = 0;
    bool              active = false;
  };
