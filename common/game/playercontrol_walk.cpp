// [PATCHES] walkToUse: what the hero is too far from (a chest, a bed, a lever; a body or chest for quick loot) he walks
// to and then does what was asked, once. The way is only walked where the straight walk passes the test of
// pathshortcut.cpp: no gap or drop, no deep water, no fire, no wall. Doors are not opened on the way.
// Within reach the game puts the hero onto the place of use at once. With the switch he takes the last steps there and
// turns into place first; where that does not work, the game puts him there as before.
// He moves as he did: sneaking he sneaks all the way and never gets up for it, walking he does not run.
#include "playercontrol.h"

#include <algorithm>
#include <cmath>

#include "game/gamescript.h"
#include "game/inventory.h"
#include "game/property.h"
#include "utils/uitext.h"
#include "world/objects/npc.h"
#include "world/objects/interactive.h"
#include "world/world.h"
#include "world/waypoint.h"
#include "world/waypath.h"
#include "ui/dialogmenu.h"
#include "gothic.h"

using namespace Tempest;

namespace {

constexpr float    useReach    = 140;   // cm from the middle of the hero to the place of use; the engine takes 165
constexpr float    lootReach   = 280;   // cm; quick loot takes 300
constexpr float    snapSeen    = 40;    // cm; a jump onto the place of use that is longer than this is walked
constexpr float    onSpot      = 20;    // cm
constexpr float    turnSeen    = 45;    // degrees
constexpr uint64_t giveUpAfter = 15000; // ms
constexpr uint64_t stuckAfter  = 1500;

float flatDist(const Vec3& a, const Vec3& b) {
  return Vec2(a.x-b.x,a.z-b.z).length();
  }

// degrees, as Npc::rotation
float heading(const Vec3& from, const Vec3& to) {
  return std::atan2(to.z-from.z,to.x-from.x)*180.f/float(M_PI);
  }

// straight if that is free, else over the way net, cut short wherever the straight walk is free
bool findRoute(World& w, const Npc& pl, const Vec3& target, std::initializer_list<float> pulls, std::vector<Vec3>& route) {
  const Vec3 from = pl.position();
  Vec3       dir  = Vec3(from.x-target.x,0,from.z-target.z);
  const float len = dir.length();
  if(len>1.f)
    dir /= len;

  // next to the target, on the side the hero comes from
  auto goal = [&](float pull) { return target+dir*std::min(pull,len); };
  for(float pull:pulls)
    if(pl.canWalkToUse(from,goal(pull))) {
      route = {goal(pull)};
      return true;
      }

  auto end = w.findWayPoint(target, [&](const WayPoint& wp) {
    if(!wp.isConnected() || std::abs(wp.groundPos.y-target.y)>150.f || flatDist(wp.groundPos,target)>800.f)
      return false;
    for(float pull:pulls)
      if(pl.canWalkToUse(wp.groundPos,goal(pull)))
        return true;
    return false;
    });
  if(end==nullptr)
    return false;

  std::vector<Vec3> points;
  WayPath path = w.wayTo(pl,*end);
  while(auto next = path.pop())
    points.push_back(next->groundPos);
  if(points.empty() || points.size()>30)
    return false;

  route.clear();
  Vec3 at = from;
  for(size_t i=0; i<points.size();) {
    size_t far = points.size();
    while(far>i && !pl.canWalkToUse(at,points[far-1]))
      --far;
    if(far==i)
      return false;
    at = points[far-1];
    route.push_back(at);
    i = far;
    }
  for(float pull:pulls)
    if(pl.canWalkToUse(at,goal(pull))) {
      route.push_back(goal(pull));
      return true;
      }
  return false;
  }

}

bool PlayerControl::isAttacked(Npc& pl) const {
  bool ret = false;
  pl.world().detectNpc(pl.position(),2000.f,[&](Npc& npc) {
    if(&npc!=&pl && !npc.isDown() && npc.target()==&pl && npc.isAttack())
      ret = true;
    });
  return ret;
  }

bool PlayerControl::startWalkTo(WalkTo::Kind kind, Interactive* mob, Npc* body) {
  auto w  = Gothic::inst().world();
  auto pl = Gothic::inst().player();
  if(w==nullptr || pl==nullptr || (mob==nullptr && body==nullptr) || Gothic::settingsGetI("PATCHES","walkToUse")==0)
    return false;
  if(w->isControlled(*pl) || pl->isDown() || pl->interactive()!=nullptr || pl->weaponState()!=WeaponState::NoWeapon ||
     pl->isInAir() || pl->isFalling() || pl->isSlide() || pl->isSwim() || pl->isDive() || !pl->isAiQueueEmpty())
    return false;

  // what would cancel the walk at once must not start one: the use would be lost
  if(dlg.isActive() || !pl->isInState(ScriptFn()) || pendingEquipment!=size_t(-1) || isAttacked(*pl))
    return false;

  Vec3          target;
  WalkTo::Phase phase = WalkTo::Far;
  std::vector<Vec3> route;
  if(kind==WalkTo::Use) {
    // in use or out of order: the game says so
    float yaw = 0;
    if(!mob->isAvailable() || !mob->useSpot(*pl,target,yaw))
      return false;
    // the same test as Interactive::attach
    if((pl->centerPosition()-target).quadLength()<=float(MAX_AI_USE_DISTANCE)*float(MAX_AI_USE_DISTANCE)) {
      const float off  = flatDist(pl->position(),target);
      const float turn = std::abs(std::remainder(yaw-pl->rotation(),360.f));
      // near enough that nothing is seen to jump, or no way to step there: used as ever
      if(off<=snapSeen && turn<=turnSeen)
        return false;
      if(off>snapSeen && !pl->canStepToUse(target))
        return false;
      phase = off>snapSeen ? WalkTo::Step : WalkTo::Turn;
      }
    else if(!findRoute(*w,*pl,target,{60.f,110.f},route)) {
      return false;
      }
    } else {
    target = body!=nullptr ? body->position() : mob->position();
    if(!findRoute(*w,*pl,target,{150.f,250.f},route))
      return false;
    }

  const bool held  = ctrl[KeyCodec::ActionGeneric];
  const bool stick = std::abs(gamepadLX)>0.25f || std::abs(gamepadLY)>0.25f || touchTurn!=0.f;
  // the slow gait of a stick pushed only a little is gone with the input
  const bool slow  = bool(pl->walkMode() & WalkBit::WM_Walk) && !bool(pl->baseWalkMode() & WalkBit::WM_Walk);
  clearInput();
  walk.kind        = kind;
  walk.slow        = slow;
  walk.phase       = phase;
  walk.stickHeld   = stick;
  walk.world       = w;
  walk.hero        = pl;
  walk.mob         = mob;
  walk.body        = body;
  walk.route       = std::move(route);
  walk.start       = w->tickCount();
  walk.look        = walk.start;
  walk.progressAt  = walk.start;
  walk.stepAt      = walk.start;
  walk.arrivedAt   = walk.start; // of use for a walk that only has to turn
  walk.progressPos = pl->position();
  walk.hp          = pl->attribute(ATR_HITPOINTS);
  walk.actionHeld  = held;
  return true;
  }

void PlayerControl::stopWalkGait() {
  // the gait was slowed for the walk; give it back
  if(walk.kind!=WalkTo::None && (walk.slow || walk.phase!=WalkTo::Far) && Gothic::inst().world()==walk.world &&
     Gothic::inst().player()==walk.hero)
    walk.hero->setWalkOverride(std::nullopt);
  }

void PlayerControl::turnWalk(Npc& pl, float yaw, uint64_t dt) {
  const float delta = std::remainder(yaw-pl.rotation(),360.f);
  const float step  = 360.f*float(dt)/1000.f;
  pl.setDirection(pl.rotation()+std::clamp(delta,-step,step));
  }

/// true while the walk moves the hero; false once it is over, then the input moves him as ever
bool PlayerControl::tickWalkTo(Npc& pl, uint64_t dt) {
  if(walk.kind==WalkTo::None)
    return false;
  auto w = Gothic::inst().world();
  // another world or hero: the pointers are of no use any more
  if(w!=walk.world || &pl!=walk.hero) {
    walk = WalkTo();
    return false;
    }

  // a stick that was held when the walk started counts from the next push on
  const bool stick  = std::abs(gamepadLX)>0.25f || std::abs(gamepadLY)>0.25f || touchTurn!=0.f;
  walk.stickHeld    = walk.stickHeld && stick;
  const bool weapon = pl.weaponState()!=WeaponState::NoWeapon || pendingEquipment!=size_t(-1) ||
                      std::any_of(std::begin(wctrl),std::end(wctrl),[](bool pending){ return pending; });
  Focus target;
  if(walk.body!=nullptr)
    target = Focus(*walk.body); else
    target = Focus(*walk.mob);
  const auto valid = w->validateFocus(target);
  if((stick && !walk.stickHeld) || weapon || dlg.isActive() ||
     valid.npc!=target.npc || valid.interactive!=target.interactive ||
     pl.isDown() || pl.interactive()!=nullptr || !pl.isAiQueueEmpty() || !pl.isInState(ScriptFn()) ||
     pl.isFalling() || pl.isSlide() || pl.isInAir() || pl.isSwim() || pl.isDive() ||
     pl.attribute(ATR_HITPOINTS)<walk.hp || isAttacked(pl)) {
    cancelWalkTo();
    return false;
    }

  // the camera still looks around, but the walk steers
  rotMouse     = 0;
  runAngleDest = 0;
  pl.setRunAngle(0.f);
  if(walk.phase!=WalkTo::Turn)
    pl.setAnimRotate(0);

  const uint64_t now = w->tickCount();
  const Vec3     at  = pl.position();
  const bool     use = walk.kind==WalkTo::Use;

  Vec3  spot;
  float spotYaw = 0;
  if(use && !walk.mob->useSpot(pl,spot,spotYaw)) {
    cancelWalkTo();
    return false;
    }
  if(!use)
    spot = walk.body!=nullptr ? walk.body->position() : walk.mob->position();
  const bool inReach = use && (pl.centerPosition()-spot).length()<float(MAX_AI_USE_DISTANCE);

  auto progress = [&](float by) {
    if(flatDist(at,walk.progressPos)>by) {
      walk.progressPos = at;
      walk.progressAt  = now;
      }
    };
  auto turnIntoPlace = [&]() {
    walk.phase     = WalkTo::Turn;
    walk.arrivedAt = now;
    pl.setAnim(Npc::Anim::Idle);
    };

  if(walk.phase==WalkTo::Far) {
    const bool there = use ? (pl.centerPosition()-spot).length()<useReach : (spot-at).length()<lootReach;
    if(there) {
      if(use && flatDist(at,spot)>snapSeen && pl.canStepToUse(spot)) {
        walk.phase       = WalkTo::Step;
        walk.stepAt      = now;
        walk.progressAt  = now;
        walk.progressPos = at;
        } else {
        turnIntoPlace();
        }
      }
    }

  if(walk.phase==WalkTo::Step) {
    // no further: blocked, or it takes too long. The game puts him the rest of the way
    progress(8.f);
    if(flatDist(at,spot)<=onSpot || now>walk.progressAt+900 || now>walk.stepAt+3000) {
      turnIntoPlace();
      } else {
      const float yaw = heading(at,spot);
      turnWalk(pl,yaw,dt);
      pl.setWalkOverride(true);
      if(std::abs(std::remainder(yaw-pl.rotation(),360.f))<30.f) {
        pl.setAnim(Npc::Anim::Move);
        } else {
        pl.setAnim(Npc::Anim::Idle);
        walk.progressAt = now;
        }
      return true;
      }
    }

  if(walk.phase==WalkTo::Turn) {
    pl.setAnim(Npc::Anim::Idle);
    float delta = 0;
    if(use) {
      turnWalk(pl,spotYaw,dt);
      delta = std::remainder(spotYaw-pl.rotation(),360.f);
      pl.setAnimRotate(std::abs(delta)>20.f ? (delta>0 ? -1 : 1) : 0);
      }
    // sneaking is no idle pose to every animation set: a moment is enough there
    const bool settled = pl.isStanding() || (pl.bodyStateMasked()==BS_SNEAK && now>=walk.arrivedAt+300);
    if((std::abs(delta)>8.f || !settled || !canInteract()) && now<walk.arrivedAt+1000)
      return true;

    pl.setAnimRotate(0);
    const auto done = walk;
    cancelWalkTo();
    if(use) {
      walkArrived = true;
      interact(*done.mob);
      walkArrived = false;
      }
    else if(done.body!=nullptr ? done.body->isDead() :
            (!done.mob->isLocked() && !done.mob->needToLockpick(pl))) {
      auto& from = done.body!=nullptr ? const_cast<Inventory&>(done.body->inventory()) : done.mob->inventory();
      // asked again: from inside the room a chest may be somebody's that did not look so from outside
      bool left = done.body==nullptr && Gothic::settingsGetI("PATCHES","quickLootNoTheft")!=0 &&
                  Property::isOwned(pl,*done.mob);
      if(!left)
        quickLoot(pl,from,target);
      if(Gothic::settingsGetI("PATCHES","quickLootItems")!=0)
        left |= quickLootGround(*w,pl);
      if(left)
        Gothic::inst().onPrint(UiText::tr("Belongs to somebody: left alone"));
      }
    return true;
    }

  if(walk.slow)
    pl.setWalkOverride(true);
  while(walk.next+1<walk.route.size() && flatDist(at,walk.route[walk.next])<50.f) {
    ++walk.next;
    walk.look = now;
    }
  const Vec3 aim = walk.route[walk.next];

  progress(40.f);
  bool giveUp = now>walk.start+giveUpAfter || now>walk.progressAt+stuckAfter ||
                (walk.next+1==walk.route.size() && flatDist(at,aim)<20.f);
  if(!giveUp && now>=walk.look) {
    walk.look = now+250;
    giveUp    = !pl.canWalkToUse(at,aim);
    }
  if(giveUp) {
    // within reach of the game after all: used as without the switch
    if(inReach) {
      turnIntoPlace();
      return true;
      }
    cancelWalkTo();
    pl.setAnim(Npc::Anim::Idle);
    w->script().printMobTooFar(pl);
    return true;
    }

  const float yaw = heading(at,aim);
  turnWalk(pl,yaw,dt);
  // turns on the spot first, so that he does not swing out beside the way
  pl.setAnim(std::abs(std::remainder(yaw-pl.rotation(),360.f))<45.f ? Npc::Anim::Move : Npc::Anim::Idle);
  return true;
  }
