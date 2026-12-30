#include "vob.h"

#include <Tempest/Log>
#include <Tempest/Vec>

#include "world/objects/fireplace.h"
#include "world/objects/interactive.h"
#include "world/objects/lensflare.h"
#include "world/objects/staticobj.h"
#include "world/triggers/earthquake.h"
#include "world/triggers/movetrigger.h"
#include "world/triggers/movercontroler.h"
#include "world/triggers/codemaster.h"
#include "world/triggers/triggerlist.h"
#include "world/triggers/triggerscript.h"
#include "world/triggers/triggeruntouch.h"
#include "world/triggers/triggerworldstart.h"
#include "world/triggers/zonetrigger.h"
#include "world/triggers/messagefilter.h"
#include "world/triggers/pfxcontroller.h"
#include "world/triggers/trigger.h"
#include "world/triggers/touchdamage.h"
#include "world/triggers/cscamera.h"
#include "world/voblight.h"
#include "world/world.h"
#include "graphics/worldview.h"
#include "game/serialize.h"

using namespace Tempest;

namespace {
// A sound follows the vob it hangs on: Velaya gets rid of the flies of a corpse by sinking
// a mover with the sound under the floor, out of earshot
class SoundVob final : public Vob {
  public:
    SoundVob(Vob* parent, World& world, const zenkit::VirtualObject& vob, Flags flags)
      : Vob(parent,world,vob,flags), id(world.addSound(vob)) {
      }

    // an entry of its own, which older savegames just do not have
    void save(Serialize& fout) const override {
      Vob::save(fout);
      const int on = world.soundSwitch(id);
      if(on<0)
        return;
      fout.setEntry("worlds/",fout.worldName(),"/mobsi/",vobObjectID,"/sound");
      fout.write(uint8_t(on));
      }

    void load(Serialize& fin) override {
      Vob::load(fin);
      if(!fin.setEntry("worlds/",fin.worldName(),"/mobsi/",vobObjectID,"/sound"))
        return;
      uint8_t on = 0;
      fin.read(on);
      world.setSoundSwitch(id,on!=0);
      }

  private:
    void moveEvent() override {
      world.moveSound(id,position());
      }

    size_t id;
  };
}

Vob::Vob(World& owner)
  : world(owner) {
  }

Vob::Vob(Vob* parent, World& owner, const zenkit::VirtualObject& vob, Flags flags)
  : world(owner), vobType(vob.type), vobObjectID(vob.id), parent(parent) {
  pos   = Tempest::Matrix4x4(vob.rotation.columns[0].x, vob.rotation.columns[1].x, vob.rotation.columns[2].x, vob.position.x,
                             vob.rotation.columns[0].y, vob.rotation.columns[1].y, vob.rotation.columns[2].y, vob.position.y,
                             vob.rotation.columns[0].z, vob.rotation.columns[1].z, vob.rotation.columns[2].z, vob.position.z,
                             0, 0, 0, 1);
  local = pos;

  if(parent!=nullptr) {
    auto m = parent->transform();
    m.inverse();
    m.mul(local);
    local = m;
    }

  if(!vob.vob_name.empty()) {
    registeredName = vob.vob_name;
    owner.registerVob(registeredName,this);
    }

  bool dynamicLight = false;
  for(auto& i:vob.children)
    if(i->type==zenkit::VirtualObjectType::zCVobLight && !reinterpret_cast<const zenkit::VLight&>(*i).is_static)
      dynamicLight = true;

  // world streaming: the level's own container gives its plants and decoration away (docs/seamless-world.md)
  const bool container = parent==nullptr && vob.type==zenkit::VirtualObjectType::zCVobLevelCompo;
  for(auto& i:vob.children) {
    if(container && owner.takeForStream(i))
      continue;
    auto p = Vob::load(this,owner,*i,flags);
    if(p==nullptr)
      continue;
    if(i->type==zenkit::VirtualObjectType::zCVobLight)
      static_cast<VobLight&>(*p).setHost(vob, dynamicLight);
    child.emplace_back(std::move(p));
    }
  }

Vob::~Vob() {
  if(!registeredName.empty())
    world.unregisterVob(registeredName,this);
  }

void Vob::setVobVisual(bool, bool) {
  }

void Vob::setTreeVisual(bool show, bool collideDynamic) {
  setVobVisual(show,collideDynamic);
  for(auto& i:child)
    i->setTreeVisual(show,collideDynamic);
  }

void Vob::forTree(const std::function<void(Vob&)>& f) {
  f(*this);
  for(auto& i:child)
    i->forTree(f);
  }

void Vob::moveTo(const Tempest::Matrix4x4& global) {
  setGlobalTransform(global);
  moveEvent();
  }

void Vob::setShadowless(bool s) {
  for(auto& i:child)
    i->setShadowless(s);
  }

void Vob::setFire(bool, float) {
  }

Vec3 Vob::position() const {
  return Vec3(pos.at(3,0),pos.at(3,1),pos.at(3,2));
  }

void Vob::setGlobalTransform(const Matrix4x4& p) {
  pos   = p;
  local = pos;

  if(parent!=nullptr) {
    auto m = parent->transform();
    m.inverse();
    m.mul(local);
    local = m;
    }
  }

// 10 m of slack for what stands on the highest peak; only Velaya and a few palms of Odyssee are higher than that
bool Vob::isAboveLand(const WorldView& view, float y) {
  return y>view.bbox().second.y+1000.f;
  }

Matrix4x4 Vob::viewTransform() const {
  auto view = world.view();
  if(view==nullptr || !isAboveLand(*view,pos.at(3,1)))
    return pos;
  Matrix4x4 sunk;
  sunk.identity();
  sunk.translate(0,-1000000,0);
  sunk.mul(pos);
  return sunk;
  }

void Vob::setLocalTransform(const Matrix4x4& p) {
  local = p;
  recalculateTransform();
  }

bool Vob::setMobState(std::string_view scheme, int32_t st) {
  bool ret = true;
  for(auto& i:child)
    ret &= i->setMobState(scheme,st);
  return ret;
  }

void Vob::moveEvent() {
  }

bool Vob::isDynamic() const {
  return false;
  }

float Vob::extendedSearchRadius() const {
  return 0;
  }

void Vob::recalculateTransform() {
  auto old = position();
  if(parent!=nullptr) {
    pos = parent->transform();
    pos.mul(local);
    } else {
    pos = local;
    }
  if(old!=position() && !isDynamic()) {
    switch(vobType) {
      case zenkit::VirtualObjectType::oCMOB:
      case zenkit::VirtualObjectType::oCMobBed:
      case zenkit::VirtualObjectType::oCMobDoor:
      case zenkit::VirtualObjectType::oCMobInter:
      case zenkit::VirtualObjectType::oCMobContainer:
      case zenkit::VirtualObjectType::oCMobSwitch:
      case zenkit::VirtualObjectType::oCMobLadder:
      case zenkit::VirtualObjectType::oCMobWheel:
        world.invalidateVobIndex();
        break;
      default:
        break;
      }
    }
  moveEvent();
  for(auto& i:child) {
    i->recalculateTransform();
    }
  }


std::unique_ptr<Vob> Vob::load(Vob* parent, World& world, const zenkit::VirtualObject& vob, Flags flags) {
  switch(vob.type) {
    case zenkit::VirtualObjectType::UNKNOWN:
      return nullptr;
    case zenkit::VirtualObjectType::zCVob:
    case zenkit::VirtualObjectType::zCVobStair:
      return std::unique_ptr<Vob>(new StaticObj(parent,world,vob,flags));
    case zenkit::VirtualObjectType::zCVobAnimate:
      // NOTE: engine animates all objects anyway
      return std::unique_ptr<Vob>(new StaticObj(parent,world,vob,flags));
    case zenkit::VirtualObjectType::zCVobLevelCompo:
      return std::unique_ptr<Vob>(new Vob(parent,world,vob,flags));
    case zenkit::VirtualObjectType::oCMobFire:
      return std::unique_ptr<Vob>(new FirePlace(parent,world,reinterpret_cast<const zenkit::VFire&>(vob),flags));
    case zenkit::VirtualObjectType::oCMOB:
      // Irdotar bow-triggers
      // focusOverride=true
      return std::unique_ptr<Vob>(new Interactive(parent,world,reinterpret_cast<const zenkit::VMovableObject&>(vob),flags));
    case zenkit::VirtualObjectType::oCMobInter:
    case zenkit::VirtualObjectType::oCMobBed:
    case zenkit::VirtualObjectType::oCMobDoor:
    case zenkit::VirtualObjectType::oCMobContainer:
    case zenkit::VirtualObjectType::oCMobSwitch:
    case zenkit::VirtualObjectType::oCMobLadder:
    case zenkit::VirtualObjectType::oCMobWheel:
      return std::unique_ptr<Vob>(new Interactive(parent,world,reinterpret_cast<const zenkit::VMovableObject&>(vob),flags));

    case zenkit::VirtualObjectType::zCMover:
      return std::unique_ptr<Vob>(new MoveTrigger(parent,world,reinterpret_cast<const zenkit::VMover&>(vob),flags));
    case zenkit::VirtualObjectType::zCCodeMaster:
      return std::unique_ptr<Vob>(new CodeMaster(parent,world,reinterpret_cast<const zenkit::VCodeMaster&>(vob),flags));
    case zenkit::VirtualObjectType::zCTriggerList:
      return std::unique_ptr<Vob>(new TriggerList(parent,world,reinterpret_cast<const zenkit::VTriggerList&>(vob),flags));
    case zenkit::VirtualObjectType::oCTriggerScript:
      return std::unique_ptr<Vob>(new TriggerScript(parent,world,reinterpret_cast<const zenkit::VTriggerScript&>(vob),flags));
    case zenkit::VirtualObjectType::zCTriggerWorldStart:
      return std::unique_ptr<Vob>(new TriggerWorldStart(parent,world,reinterpret_cast<const zenkit::VTriggerWorldStart&>(vob),flags));
    case zenkit::VirtualObjectType::oCTriggerChangeLevel:
      return std::unique_ptr<Vob>(new ZoneTrigger(parent,world,reinterpret_cast<const zenkit::VTriggerChangeLevel&>(vob),flags));
    case zenkit::VirtualObjectType::zCTrigger:
      return std::unique_ptr<Vob>(new Trigger(parent,world,vob,flags));
    case zenkit::VirtualObjectType::zCMessageFilter:
      return std::unique_ptr<Vob>(new MessageFilter(parent,world,reinterpret_cast<const zenkit::VMessageFilter&>(vob),flags));
    case zenkit::VirtualObjectType::zCPFXController:
      return std::unique_ptr<Vob>(new PfxController(parent,world,reinterpret_cast<const zenkit::VParticleEffectController&>(vob),flags));
    case zenkit::VirtualObjectType::oCTouchDamage:
      return std::unique_ptr<Vob>(new TouchDamage(parent,world,reinterpret_cast<const zenkit::VTouchDamage&>(vob),flags));
    case zenkit::VirtualObjectType::zCTriggerUntouch:
      return std::unique_ptr<Vob>(new TriggerUntouch(parent,world,reinterpret_cast<const zenkit::VTriggerUntouch&>(vob),flags));
    case zenkit::VirtualObjectType::zCMoverController:
      return std::unique_ptr<Vob>(new MoverControler(parent,world,reinterpret_cast<const zenkit::VMoverController&>(vob),flags));
    case zenkit::VirtualObjectType::zCEarthquake:
      return std::unique_ptr<Vob>(new Earthquake(parent,world,reinterpret_cast<const zenkit::VEarthquake&>(vob),flags));
    case zenkit::VirtualObjectType::zCVobStartpoint: {
      float dx = vob.rotation[2].x;
      float dy = vob.rotation[2].y;
      float dz = vob.rotation[2].z;
      world.addStartPoint(Vec3(vob.position.x,vob.position.y,vob.position.z),Vec3(dx,dy,dz),vob.vob_name);
      // FIXME
      return std::unique_ptr<Vob>(new Vob(parent,world,vob,flags));
      }
    case zenkit::VirtualObjectType::zCVobSpot: {
      float dx = vob.rotation[2].x;
      float dy = vob.rotation[2].y;
      float dz = vob.rotation[2].z;
      world.addFreePoint(Vec3(vob.position.x,vob.position.y,vob.position.z),Vec3(dx,dy,dz),vob.vob_name);
      // FIXME
      return std::unique_ptr<Vob>(new Vob(parent,world,vob,flags));
      }
    case zenkit::VirtualObjectType::oCItem: {
      if(flags)
        world.addItem(reinterpret_cast<const zenkit::VItem&>(vob));
      // FIXME
      return std::unique_ptr<Vob>(new Vob(parent,world,vob,flags));
      }

    case zenkit::VirtualObjectType::zCVobSound:
    case zenkit::VirtualObjectType::zCVobSoundDaytime:
      return std::unique_ptr<Vob>(new SoundVob(parent,world,vob,flags));
    case zenkit::VirtualObjectType::oCZoneMusic:
    case zenkit::VirtualObjectType::oCZoneMusicDefault: {
      world.addSound(vob);
      // FIXME
      return std::unique_ptr<Vob>(new Vob(parent,world,vob,flags));
      }
    case zenkit::VirtualObjectType::zCVobLight: {
      return std::unique_ptr<Vob>(new VobLight(parent,world,reinterpret_cast<const zenkit::VLight&>(vob),flags));
      }
    case zenkit::VirtualObjectType::zCCSCamera:
      return std::unique_ptr<Vob>(new CsCamera(parent,world,reinterpret_cast<const zenkit::VCutsceneCamera&>(vob),flags));
    case zenkit::VirtualObjectType::zCCamTrj_KeyFrame:
      break;
    case zenkit::VirtualObjectType::zCZoneZFog:
    case zenkit::VirtualObjectType::zCZoneZFogDefault:
      world.addFogZone(reinterpret_cast<const zenkit::VZoneFog&>(vob));
      break;
    case zenkit::VirtualObjectType::zCZoneVobFarPlane:
    case zenkit::VirtualObjectType::zCZoneVobFarPlaneDefault:
      // Per-zone far-plane blending is not implemented yet.
      break;
    case zenkit::VirtualObjectType::zCVobLensFlare:
      return std::unique_ptr<Vob>(new LensFlare(parent,world,reinterpret_cast<const zenkit::VLensFlare&>(vob),flags));
    case zenkit::VirtualObjectType::zCVobScreenFX:
      break;
    case zenkit::VirtualObjectType::oCNpc:
    case zenkit::VirtualObjectType::oCCSTrigger:
      break;
    }

  return std::unique_ptr<Vob>(new Vob(parent,world,vob,flags));
  }

void Vob::saveVobTree(Serialize& fin) const {
  for(auto& i:child)
    i->saveVobTree(fin);
  if(vobType==zenkit::VirtualObjectType::zCVob)
    return;
  if(vobObjectID!=uint32_t(-1))
    save(fin);
  }

void Vob::loadVobTree(Serialize& fin) {
  if(fin.version()<43) {
    if(vobType==zenkit::VirtualObjectType::zCEarthquake ||
       vobType==zenkit::VirtualObjectType::zCCSCamera)
      return;
    }

  for(auto& i:child)
    i->loadVobTree(fin);
  if(vobObjectID!=uint32_t(-1) && vobType!=zenkit::VirtualObjectType::zCVob) {
    load(fin);
    // Plain vobs are not in the savegame. Those attached to a mover have to follow to where it was saved:
    // the buildings of a camp in Battle of the Kings, its barriers.
    for(auto& i:child)
      i->recalculateTransform();
    }
  }

size_t Vob::saveMismatch(Serialize& fin, const std::unordered_map<uint32_t,uint32_t>* ids) const {
  size_t ret = 0;
  for(auto& i:child)
    ret += i->saveMismatch(fin,ids);
  if(vobObjectID==uint32_t(-1) || vobType==zenkit::VirtualObjectType::zCVob)
    return ret;
  uint32_t id = vobObjectID;
  if(ids!=nullptr) {
    if(auto it=ids->find(id); it!=ids->end())
      id = it->second;
    }
  if(!fin.setEntry("worlds/",fin.worldName(),"/mobsi/",id,"/data"))
    return ret+1;
  uint8_t type = 0;
  fin.read(type);
  return ret + (type!=uint8_t(vobType) ? 1 : 0);
  }

void Vob::renumber(const std::unordered_map<uint32_t,uint32_t>& ids) {
  for(auto& i:child)
    i->renumber(ids);
  if(auto it=ids.find(vobObjectID); it!=ids.end())
    vobObjectID = it->second;
  }

void Vob::save(Serialize& fout) const {
  fout.setEntry("worlds/",fout.worldName(),"/mobsi/",vobObjectID,"/data");
  fout.write(uint8_t(vobType),pos,local);
  }

void Vob::load(Serialize& fin) {
  if(!fin.setEntry("worlds/",fin.worldName(),"/mobsi/",vobObjectID,"/data"))
    return;
  auto type = uint8_t(vobType);
  uint8_t savValue;
  fin.read(savValue,pos,local);

  if(fin.version() > 41) {
    if(savValue!=type) {
      Log::e("savegame: object ",vobObjectID," is of type ",int(type)," in the world and of type ",int(savValue)," in the save");
      throw std::logic_error("inconsistent *.sav vs world");
      }
    }
  moveEvent();
  }
