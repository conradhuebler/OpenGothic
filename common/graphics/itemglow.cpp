#include "itemglow.h"

#include <cctype>
#include <string>

#include "graphics/effect.h"
#include "graphics/mesh/protomesh.h"
#include "graphics/pfx/particlefx.h"
#include "graphics/visualfx.h"
#include "graphics/worldview.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

// Mods give their fire arrows the effect SPELLFX_FIREARROW (C_ITEM.effect), magic ones SPELLFX_ARROW or SPELLFX_BOLT.
// The engine plays no effect of items. Some mods name none: then the damage type tells, last of all the mesh's name
static const VisualFx* glowEffect(const zenkit::IItem& item) {
  if(!item.effect.empty())
    return Gothic::inst().loadVisualFx(item.effect);

  bool fire = (item.damage_type & (1<<int(zenkit::DamageType::FIRE)))!=0;
  if(!fire) {
    std::string name = item.visual;
    for(auto& c:name)
      c = char(std::toupper(static_cast<unsigned char>(c)));
    for(auto key:{"FIREARROW","FIRE_ARROW","FIREBOLT","FIRE_BOLT"})
      fire |= name.find(key)!=std::string::npos;
    }
  return fire ? Gothic::inst().loadVisualFx("SPELLFX_FIREARROW") : nullptr;
  }

void ItemGlow::setup(World& world, const zenkit::IItem& item, const MeshObjects::Mesh& mesh) {
  *this = ItemGlow();
  if(Gothic::settingsGetI("PATCHES","spellGlow")==0)
    return;
  auto view = world.view();
  auto vfx  = glowEffect(item);
  Vec3 color;
  if(view==nullptr || vfx==nullptr || !Effect::glowColor(*vfx,*view,color))
    return;

  // the arrow flies with its local -X ahead
  if(auto proto = mesh.protoMesh())
    tip = proto->bbox()[0].x;

  if(auto decl = Gothic::inst().loadParticleFx(vfx->visName_S)) {
    pfx = world.addPfxView(decl);
    pfx.setLooped(true);
    pfx.setActive(false);
    }

  // weaker than the light of a spell in the hand (250, 500)
  static const float strength = 200, reach = 400;
  color *= (strength*strength)/(reach*reach);

  zenkit::VLight vob;
  vob.is_static = true;
  vob.range     = reach;
  vob.color     = zenkit::Color(uint8_t(color.x*255.f), uint8_t(color.y*255.f), uint8_t(color.z*255.f), 255);
  light = world.addLight(vob);
  light.setCarried();
  light.setEnabled(false);
  }

void ItemGlow::setObjMatrix(const Matrix4x4& mt) {
  auto m = mt;
  m.translate(tip,0,0);
  if(!pfx.isEmpty())
    pfx.setObjMatrix(m);
  light.setPosition(Vec3(m.at(3,0),m.at(3,1)+10.f,m.at(3,2)));
  }

void ItemGlow::setActive(bool a) {
  if(active==a)
    return;
  active = a;
  if(!pfx.isEmpty())
    pfx.setActive(a);
  light.setEnabled(a);
  }
