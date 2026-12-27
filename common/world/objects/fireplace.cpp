#include "fireplace.h"

#include <zenkit/vobs/MovableObject.hh>

#include <cctype>

#include "physics/dynamicworld.h"
#include "world/world.h"
#include "gothic.h"

FirePlace::FirePlace(Vob* parent, World& world, const zenkit::VFire& vob, Flags flags)
  : Interactive(parent,world,vob,flags){
  fireVobtreeName = vob.vob_tree;
  fireSlot        = vob.slot;

  std::string name = vob.visual!=nullptr ? vob.visual->name : std::string();
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  for(auto i:{"LAMP","LATERN","LANTERN","TORCHHOLDER"})
    isLamp |= name.find(i)!=std::string::npos;
  }

void FirePlace::keepLamp(bool enabled, bool night, int32_t script) {
  if(!isLamp)
    return;
  if(!enabled) {
    // switched off in the menu: back to what the scripts say
    const int32_t st = script>0 ? script : 0;
    if((ownLamp || script<0) && stateId()!=st)
      setState(st);
    ownLamp = false;
    return;
    }
  if(script<0 && covered<0) {
    const auto at = position();
    covered = (!world.roomAt(at).empty() ||
               world.physic()->ray(at+Tempest::Vec3(0,250,0), at+Tempest::Vec3(0,4000,0)).hasCol) ? 1 : 0;
    }
  const int32_t lit = (night || (script<0 && covered>0)) ? 1 : 0;
  if(stateId()!=lit)
    setState(lit);
  ownLamp = true;
  }

bool FirePlace::setMobState(std::string_view scheme, int32_t st) {
  // the routine of the scripts does not switch a lamp that keepLamp() looks after
  if(isLamp && schemeName()==scheme && Gothic::settingsGetI("PATCHES","lampsAtNight")!=0)
    return Vob::setMobState(scheme,st);
  return Interactive::setMobState(scheme,st);
  }

void FirePlace::load(Serialize& fin) {
  Interactive::load(fin);
  onStateChanged();
  }

void FirePlace::moveEvent() {
  Interactive::moveEvent();

  auto at = this->mapBone(fireSlot);
  fireVobtree.setObjMatrix(at);
  }

void FirePlace::onStateChanged() {
  if(stateId()>0) {
    auto at = this->mapBone(fireSlot);
    fireVobtree = VobBundle(world,fireVobtreeName,Vob::Startup);
    fireVobtree.setObjMatrix(at);
    } else {
    fireVobtree = VobBundle();
    }
  }
