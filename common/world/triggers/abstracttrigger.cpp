#include "abstracttrigger.h"

#include <Tempest/Log>

#include <zenkit/vobs/Trigger.hh>

#include "world/objects/npc.h"
#include "world/world.h"
#include "game/serialize.h"

using namespace Tempest;

AbstractTrigger::AbstractTrigger(Vob* parent, World &world, const zenkit::VirtualObject& data, Flags flags)
  : Vob(parent,world,data,flags & (~Flags::Static)), callback(this), vobName(data.vob_name) {
  bboxSize   = Vec3(data.bbox.max.x-data.bbox.min.x,data.bbox.max.y-data.bbox.min.y,data.bbox.max.z-data.bbox.min.z)*0.5f;
  bboxOrigin = Vec3(data.bbox.max.x+data.bbox.min.x,data.bbox.max.y+data.bbox.min.y,data.bbox.max.z+data.bbox.min.z)*0.5f;
  bboxOrigin = bboxOrigin - position();

  box        = world.physic()->bboxObj(&callback,data.bbox);
  if(bboxSize!=Vec3()) {
    boxNpc = CollisionZone(world,bboxOrigin+position(),bboxSize);
    boxNpc.setCallback([this](Npc& npc){
      this->onIntersect(npc);
      });
    // Only these pass an untrigger on
    if(data.type==zenkit::VirtualObjectType::zCTrigger || data.type==zenkit::VirtualObjectType::oCTriggerScript)
      boxNpc.setLeaveCallback([this](Npc& npc){
        this->onLeave(npc);
        });
    }

  using zenkit::VirtualObjectType;

  if(data.type == VirtualObjectType::zCTrigger            || data.type == VirtualObjectType::zCTriggerList ||
     data.type == VirtualObjectType::oCTriggerScript      || data.type == VirtualObjectType::zCMover ||
     data.type == VirtualObjectType::oCTriggerChangeLevel || data.type == VirtualObjectType::oCCSTrigger) {
    auto& trigger = reinterpret_cast<const zenkit::VTrigger&>(data);
    if(data.type == VirtualObjectType::zCMover) {
      maxActivationCount = (trigger.max_activation_count==0) ? 0 : uint32_t(-1);
      } else {
      fireDelay          = uint64_t(trigger.fire_delay_sec*1000.f);
      retriggerDelay     = uint64_t(trigger.retrigger_delay_sec*1000.f);
      maxActivationCount = uint32_t(trigger.max_activation_count);
      sendUntrigger      = trigger.send_untrigger;
      }
    target             = trigger.target;
    disabled           = !trigger.start_enabled;
    reactToOnTrigger   = trigger.react_to_on_trigger;
    reactToOnTouch     = trigger.react_to_on_touch;
    reactToOnDamage    = trigger.react_to_on_damage;
    damageThreshold    = trigger.damage_threshold;
    respondToNpc       = trigger.respond_to_npc;
    respondToPlayer    = trigger.respond_to_pc;
    respondToObject    = trigger.respond_to_object;
    }

  // The others draw their visual themselves
  if(data.type!=VirtualObjectType::zCMover && data.type!=VirtualObjectType::zCPFXController &&
     data.type!=VirtualObjectType::zCCSCamera && data.visual!=nullptr && !data.visual->name.empty()) {
    // spikes and pits of Archolos are the damage they deal
    visual.setVisual(data,world,false);
    visual.setObjMatrix(transform());
    }

  world.addTrigger(this);
  }

AbstractTrigger::~AbstractTrigger() {}

std::string_view AbstractTrigger::name() const {
  return vobName;
  }

bool AbstractTrigger::isEnabled() const {
  return !disabled;
  }

void AbstractTrigger::processDelayedEvents() {
  if(!hasDelayedEvents())
    return;
  if(world.tickCount()<delayedEvent.timeBarrier)
    return;
  auto evt = std::move(delayedEvent);
  delayedEvent = TriggerEvent();
  implProcessEvent(evt);
  }

void AbstractTrigger::processEvent(const TriggerEvent& evt) {
  if(hasDelayedEvents()) {
    // discard, if already have pending
    return;
    }
  if(0!=emitTimeLast && world.tickCount()<emitTimeLast+retriggerDelay) {
    // need to discard event
    return;
    }
  if(fireDelay>0) {
    TriggerEvent ex(evt.target, evt.emitter, world.tickCount() + fireDelay, evt.type);
    delayedEvent = std::move(ex);
    world.enableDefTrigger(*this);
    return;
    }
  implProcessEvent(evt);
  }

void AbstractTrigger::implProcessEvent(const TriggerEvent& evt) {
  emitTimeLast = world.tickCount();
  switch(evt.type) {
    case TriggerEvent::T_Startup:
    case TriggerEvent::T_StartupFirstTime:
    case TriggerEvent::T_Trigger:
    case TriggerEvent::T_Touch:
    case TriggerEvent::T_Damage:
      if(!reactToOnTouch && evt.type==TriggerEvent::T_Touch)
        return;
      if(!reactToOnTrigger && evt.type==TriggerEvent::T_Trigger)
        return;
      if(disabled)
        return;
      if(emitCount>=maxActivationCount)
        return;
      ++emitCount;
      onTrigger(evt);
      break;
    case TriggerEvent::T_Untrigger:
      if(disabled || !sendUntrigger)
        return;
      onUntrigger(evt);
      if(reactToOnTrigger && (vobType==zenkit::VirtualObjectType::zCTrigger || vobType==zenkit::VirtualObjectType::oCTriggerScript))
        sendUntriggerEvent();
      break;
    case TriggerEvent::T_Enable:
      disabled = false;
      break;
    case TriggerEvent::T_Disable:
      disabled = true;
      break;
    case TriggerEvent::T_ToggleEnable:
      disabled = !disabled;
      break;
    case TriggerEvent::T_Move: {
      onGotoMsg(evt);
      };
    }
  }

void AbstractTrigger::onTrigger(const TriggerEvent&) {
  if(target.empty())
    return;
  TriggerEvent e(target,vobName,TriggerEvent::T_Trigger);
  world.triggerEvent(e);
  }

bool AbstractTrigger::covers(const Tempest::Vec3& at, float margin) const {
  if(bboxSize==Tempest::Vec3())
    return false;
  const auto d = at - (position()+bboxOrigin);
  return std::abs(d.x)<=bboxSize.x+margin && std::abs(d.y)<=bboxSize.y+margin && std::abs(d.z)<=bboxSize.z+margin;
  }

void AbstractTrigger::onUntrigger(const TriggerEvent&) {
  }

void AbstractTrigger::onGotoMsg(const TriggerEvent&) {
  }

void AbstractTrigger::moveEvent() {
  boxNpc.setPosition(position()+bboxOrigin);
  visual.setObjMatrix(transform());
  }

void AbstractTrigger::setVobVisual(bool show, bool collideDynamic) {
  visual.setShown(show,collideDynamic ? 1 : 0,world,transform());
  }

bool AbstractTrigger::hasTicksEnabled() const {
  return ticksEnabled;
  }

void AbstractTrigger::onIntersect(Npc& n) {
  if(vobType==zenkit::VirtualObjectType::zCMover || vobType==zenkit::VirtualObjectType::zCCSCamera)
    return;
  if((n.isPlayer() ? !respondToPlayer : !respondToNpc) || !reactToOnTouch)
    return;
  if(!isEnabled())
    return;
  if(boxNpc.intersections().size()>0) {
    // enableTicks();
    TriggerEvent e(target,vobName,TriggerEvent::T_Touch);
    processEvent(e);
    }
  }

void AbstractTrigger::onLeave(Npc& n) {
  if((n.isPlayer() ? !respondToPlayer : !respondToNpc) || !reactToOnTouch || !isEnabled())
    return;
  // Not through processEvent: it must not take the place of a delayed event
  sendUntriggerEvent();
  }

void AbstractTrigger::sendUntriggerEvent() {
  // Scripts that repeat themselves have their own name as the target
  if(!sendUntrigger || target.empty() || target==vobName)
    return;
  world.triggerEvent(TriggerEvent(target,vobName,TriggerEvent::T_Untrigger));
  }

void AbstractTrigger::tick(uint64_t) {
  }

void AbstractTrigger::save(Serialize& fout) const {
  Vob::save(fout);
  boxNpc.save(fout);
  fout.write(emitCount,disabled);
  fout.write(emitTimeLast);

  delayedEvent.save(fout);
  fout.write(ticksEnabled);
  }

void AbstractTrigger::load(Serialize& fin) {
  Vob::load(fin);
  boxNpc.load(fin);
  fin.read(emitCount,disabled);
  fin.read(emitTimeLast);

  if(fin.version()>=47) {
    delayedEvent.load(fin);
    if(hasDelayedEvents())
      world.enableDefTrigger(*this);
    }
  if(fin.version()>=48) {
    fin.read(ticksEnabled);
    if(ticksEnabled)
      world.enableTicks(*this);
    }
  }

bool AbstractTrigger::hasDelayedEvents() const {
  // Not the target: a script trigger touched by the player has none, and would never fire
  return delayedEvent.timeBarrier!=0;
  }

void AbstractTrigger::enableTicks() {
  if(ticksEnabled)
    return;
  ticksEnabled = true;
  world.enableTicks(*this);
  }

void AbstractTrigger::disableTicks() {
  if(!ticksEnabled)
    return;
  ticksEnabled = false;
  world.disableTicks(*this);
  }

const std::vector<Npc*>& AbstractTrigger::intersections() const {
  return boxNpc.intersections();
  }

void AbstractTrigger::Cb::onCollide(DynamicWorld::BulletBody& b) {
  if(!tg->respondToObject)
    return;
  // Most boxes react to damage only because the editor sets it, a threshold marks a target to shoot at. Magic does for those
  const bool damage = tg->reactToOnDamage && (tg->damageThreshold>0 || (!b.isSpell() && !tg->reactToOnTouch));
  if(!damage && (b.isSpell() || !tg->reactToOnTouch))
    return;
  TriggerEvent ex(tg->target,tg->vobName,tg->world.tickCount(),damage ? TriggerEvent::T_Damage : TriggerEvent::T_Touch);
  tg->processEvent(ex);
  }

void TriggerEvent::save(Serialize& fout) const {
  fout.write(target,emitter,uint8_t(type),timeBarrier);
  if(type==T_Move)
    fout.write(uint8_t(move.msg),move.key);
  }

void TriggerEvent::load(Serialize& fin) {
  fin.read(target,emitter,reinterpret_cast<uint8_t&>(type),timeBarrier);
  if(type==T_Move)
    fin.read(reinterpret_cast<uint8_t&>(move.msg),move.key);
  }
