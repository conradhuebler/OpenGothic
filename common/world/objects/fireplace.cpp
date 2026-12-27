#include "fireplace.h"

#include <zenkit/vobs/MovableObject.hh>

#include <cctype>

#include "physics/dynamicworld.h"
#include "world/world.h"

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

void FirePlace::keepLamp(bool enabled, bool night) {
  if(!isLamp)
    return;
  if(covered<0) {
    const auto at = position();
    covered = (!world.roomAt(at).empty() ||
               world.physic()->ray(at+Tempest::Vec3(0,250,0), at+Tempest::Vec3(0,4000,0)).hasCol) ? 1 : 0;
    }
  const bool lit = enabled && (night || covered!=0);
  if(lampLit==int8_t(lit))
    return;
  // switched off from the start: whatever has lit it stays
  if(lit || enabled || lampLit>0)
    setState(lit ? 1 : 0);
  lampLit = int8_t(lit);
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
