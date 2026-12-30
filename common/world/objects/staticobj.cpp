#include "staticobj.h"

#include "resources.h"
#include "game/firehazard.h"
#include "graphics/pfx/particlefx.h"
#include "gothic.h"
#include "graphics/windowholes.h"
#include "graphics/worldview.h"
#include <zenkit/vobs/Light.hh>
#include <Tempest/Log>

#include "world/fires.h"
#include "world/world.h"
#include "utils/string_frm.h"

using namespace Tempest;

StaticObj::StaticObj(Vob* parent, World& world, const zenkit::VirtualObject& vob, Flags flags)
  : Vob(parent, world, vob, flags) {
  visual.setVisual(vob,world,(flags & Flags::Static));
  // a window frame before an opening loses its glass (realWindowsMode)
  if(auto holes = world.windowHoles(); holes!=nullptr && vob.visual->name.starts_with("NW_CITY_WINDOW_") &&
     holes->isHoledFrame(Tempest::Vec3(vob.position.x,vob.position.y,vob.position.z)))
    visual.dropTexture(Resources::loadTexture("OBJ_CITY_WINDOWSTONE_01.TGA"));
  visual.setObjMatrix(viewTransform());

  scheme = vob.visual->name;

  if((flags & Flags::Carried)==Flags::None && visual.isParticles()) {
    const auto* pfx  = Gothic::inst().loadParticleFx(scheme,true);
    const float size = pfx!=nullptr ? std::max(pfx->shpDim.x, pfx->shpDim.z) : 0.f;
    if(const float r = FireHazard::radius(scheme,size); r>0) {
      world.fires().addBlaze(*this,r);
      isBlaze = true;
      }
    }

  const auto role = (flags & (Flags::Carried|Flags::Scripted))==Flags::None ? Fires::visualRole(scheme) : Fires::NoFire;
  if(role!=Fires::NoFire && visual.isParticles()) {
    std::string name(scheme);
    for(auto& c:name)
      c = char(std::toupper(static_cast<unsigned char>(c)));
    const bool blaze = name.find("SMOKE")==std::string::npos && name.find("COALGLOW")==std::string::npos;
    const bool camp  = blaze && (name.starts_with("FIRE.") || name.starts_with("FIRE_HOT") || name.starts_with("CAMPFIRE"));
    // what a script has inserted stays as it is, but for the fire places of houses: mods furnish houses that way
    const bool placed = (flags & (Flags::Static|Flags::Startup))!=Flags::None ||
                        (camp && !world.roomAt(position()).empty());
    if(!placed)
      return;
    world.fires().add(*this, role, false, camp, blaze && name.ends_with(".PFX"));
    isFire = true;
    }
  }

StaticObj::~StaticObj() {
  if(isBlaze)
    world.fires().delBlaze(*this);
  if(isFire)
    world.fires().del(*this);
  }

void StaticObj::setFire(bool burns, float level) {
  // particles die out by themselves, a decal has no fade
  const bool decal = visual.isDecalParticles();
  if(isBlaze)
    world.fires().setBlazing(*this,burns);
  visual.setDoused(decal ? level<0.5f : !burns, world, viewTransform());
  fireLevel = level;
  if(hasTorchLight)
    torchLight.setDim(level);
  }

void StaticObj::lightBareFlame() {
  if(!isFire || hasTorchLight)
    return;
  std::string name(scheme);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  auto view = world.view();
  if(name!="TORCH.PFX" || view==nullptr)
    return;
  const Vec3 at = position();
  std::vector<LightGroup::Near> near;
  view->lights().lightsNear(at,200.f,near);
  for(auto& i:near)
    if(i.lit && i.range>=250.f)
      return;

  // Legend of Ahssûn has torches with a flame and no light vob, at the tavern of the town for one
  zenkit::VLight l;
  l.position  = {at.x,at.y,at.z};
  l.range     = 550.f;
  l.color     = {255,119,66,255}; // as FIRETREE_LARGE.ZEN
  l.is_static = false;
  l.on        = true;
  torchLight    = world.addLight(l);
  hasTorchLight = true;
  torchLight.setFlame(LightSource::Flame::Torch,l.range);
  torchLight.setDim(fireLevel);
  }

void StaticObj::setVobVisual(bool show, bool collideDynamic) {
  shown = show;
  visual.setShown(show,collideDynamic ? 1 : 0,world,viewTransform());
  }

void StaticObj::moveEvent() {
  Vob::moveEvent();
  visual.setObjMatrix(viewTransform());
  if(hasTorchLight)
    torchLight.setPosition(position());
  }

bool StaticObj::setMobState(std::string_view sc, int32_t st) {
  const bool ret = Vob::setMobState(sc,st);

  if(scheme.find(sc)!=0)
    return ret;
  string_frm name("S_S",st);
  if(visual.startAnimAndGet(name,world.tickCount())!=nullptr) {
    // state = st;
    return ret;
    }
  return false;
  }
