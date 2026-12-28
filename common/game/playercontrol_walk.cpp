// [PATCHES] walkToUse: what the hero is too far from (a chest, a bed, a lever; a body or chest for quick loot) he walks
// to and then does what was asked, once. The way is only walked where the straight walk passes the test of
// pathshortcut.cpp: no gap or drop, no deep water, no fire, no wall. Doors are not opened on the way.
#include "playercontrol.h"

#include <algorithm>
#include <cmath>

#include "game/gamescript.h"
#include "game/inventory.h"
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
constexpr uint64_t giveUpAfter = 15000; // ms
constexpr uint64_t stuckAfter  = 1500;

float flatDist(const Vec3& a, const Vec3& b) {
  return Vec2(a.x-b.x,a.z-b.z).length();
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

  Vec3 target;
  if(kind==WalkTo::Use) {
    // in use or out of order: the game says so
    if(!mob->isAvailable())
      return false;
    target = mob->nearestPoint(*pl);
    // the same test as Interactive::attach
    if((pl->centerPosition()-target).quadLength()<=float(MAX_AI_USE_DISTANCE)*float(MAX_AI_USE_DISTANCE))
      return false;
    } else {
    target = body!=nullptr ? body->position() : mob->position();
    }
  if(isAttacked(*pl))
    return false;

  std::vector<Vec3> route;
  const bool found = kind==WalkTo::Use ? findRoute(*w,*pl,target,{60.f,110.f},route)
                                       : findRoute(*w,*pl,target,{150.f,250.f},route);
  if(!found)
    return false;

  const bool held = ctrl[KeyCodec::ActionGeneric];
  clearInput();
  walk.kind        = kind;
  walk.world       = w;
  walk.hero        = pl;
  walk.mob         = mob;
  walk.body        = body;
  walk.route       = std::move(route);
  walk.start       = w->tickCount();
  walk.look        = walk.start;
  walk.progressAt  = walk.start;
  walk.progressPos = pl->position();
  walk.hp          = pl->attribute(ATR_HITPOINTS);
  walk.actionHeld  = held;
  return true;
  }

/// true while the walk moves the hero; false once it is over, then the input moves him as ever
bool PlayerControl::tickWalkTo(Npc& pl, uint64_t dt) {
  if(walk.kind==WalkTo::None)
    return false;
  auto w = Gothic::inst().world();
  // another world or hero: the pointers are of no use any more
  if(w!=walk.world || &pl!=walk.hero) {
    cancelWalkTo();
    return false;
    }

  const bool stick  = std::abs(gamepadLX)>0.25f || std::abs(gamepadLY)>0.25f || touchTurn!=0.f;
  const bool weapon = pl.weaponState()!=WeaponState::NoWeapon || pendingEquipment!=size_t(-1) ||
                      std::any_of(std::begin(wctrl),std::end(wctrl),[](bool pending){ return pending; });
  Focus target;
  if(walk.body!=nullptr)
    target = Focus(*walk.body); else
    target = Focus(*walk.mob);
  const auto valid = w->validateFocus(target);
  if(stick || weapon || dlg.isActive() || valid.npc!=target.npc || valid.interactive!=target.interactive ||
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
  pl.setAnimRotate(0);

  const uint64_t now  = w->tickCount();
  const Vec3     at   = pl.position();
  const bool     use  = walk.kind==WalkTo::Use;
  bool           there = false;
  if(use)
    there = (pl.centerPosition()-walk.mob->nearestPoint(pl)).length()<useReach; else
    there = ((walk.body!=nullptr ? walk.body->position() : walk.mob->position())-at).length()<lootReach;

  if(there) {
    pl.setAnim(Npc::Anim::Idle);
    if(walk.arrivedAt==0)
      walk.arrivedAt = now;
    if((!pl.isStanding() || !canInteract()) && now<walk.arrivedAt+1000)
      return true;

    const auto done = walk;
    cancelWalkTo();
    if(use) {
      interact(*done.mob);
      }
    else if(done.body!=nullptr ? done.body->isDead() :
            (!done.mob->isLocked() && !done.mob->needToLockpick(pl))) {
      auto& from = done.body!=nullptr ? const_cast<Inventory&>(done.body->inventory()) : done.mob->inventory();
      quickLoot(pl,from,target);
      if(Gothic::settingsGetI("PATCHES","quickLootItems")!=0)
        quickLootGround(*w,pl);
      }
    return true;
    }

  while(walk.next+1<walk.route.size() && flatDist(at,walk.route[walk.next])<50.f) {
    ++walk.next;
    walk.look = now;
    }
  const Vec3 aim = walk.route[walk.next];

  if(flatDist(at,walk.progressPos)>40.f) {
    walk.progressPos = at;
    walk.progressAt  = now;
    }
  bool giveUp = now>walk.start+giveUpAfter || now>walk.progressAt+stuckAfter ||
                (walk.next+1==walk.route.size() && flatDist(at,aim)<20.f);
  if(!giveUp && now>=walk.look) {
    walk.look = now+250;
    giveUp    = !pl.canWalkToUse(at,aim);
    }
  if(giveUp) {
    cancelWalkTo();
    pl.setAnim(Npc::Anim::Idle);
    w->script().printMobTooFar(pl);
    return true;
    }

  const float yaw   = std::atan2(aim.z-at.z,aim.x-at.x)*180.f/float(M_PI);
  const float delta = std::remainder(yaw-pl.rotation(),360.f);
  const float step  = 360.f*float(dt)/1000.f;
  pl.setDirection(pl.rotation()+std::clamp(delta,-step,step));
  // turns on the spot first, so that he does not swing out beside the way
  pl.setAnim(std::abs(delta)<45.f ? Npc::Anim::Move : Npc::Anim::Idle);
  return true;
  }
