// [PATCHES] skipUnseenWalk: a character on a long way of its routine or of a script, which the player cannot see, is
// moved ahead along that way, as far as it stays unseen; it then comes into view walking.
#include "npc.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

#include <Tempest/Log>

#include "camera.h"
#include "gothic.h"
#include "graphics/dynamic/frustrum.h"
#include "world/objects/interactive.h"
#include "world/waypoint.h"
#include "world/world.h"

using namespace Tempest;

namespace {
constexpr float    nearBy     = 1500;  // cm from the hero or the camera that always count as seen
constexpr uint64_t unseenFor  = 3000;  // ms the character must have been out of sight before
constexpr float    sampleStep = 200;
constexpr float    minHop     = 1000;  // shorter moves are not worth it
constexpr float    arrive     = 300;   // the last part is always walked, scripts that wait see an arrival
constexpr float    maxHop     = 8000;  // at once; the rest follows with the next test, so a long way costs no more
constexpr auto     budget     = std::chrono::milliseconds(3); // of one test, for the same reason
}

/// Could the player see a character standing at `feet`: near, or in the picture and not behind the land. Only the mesh of
/// the world hides; objects (fences, trees, houses built of vobs) do not, so the answer errs towards "seen"
bool Npc::isSeenByPlayer(const Vec3& feet) const {
  const auto camera = Gothic::inst().camera();
  const auto hero   = owner.player();
  if(camera==nullptr || hero==nullptr)
    return true;
  const Vec3 eye = camera->originLwc();
  if((feet-eye).length()<nearBy || (feet-hero->position()).length()<nearBy)
    return true;

  Frustrum view;
  view.make(camera->viewProj(),1,1);
  if(!view.testPoint(feet+Vec3(0,100,0),250.f))
    return false;

  Vec3 side = Vec3(eye.z-feet.z, 0, feet.x-eye.x);
  if(side.length()>1.f)
    side = side/side.length()*80.f;
  for(float h:{10.f,100.f,220.f})
    for(float s:{-1.f,0.f,1.f})
      if(!owner.physic()->rayLand(eye,feet+side*s+Vec3(0,h,0)).hasCol)
        return true;
  return false;
  }

// Gothic takes the people far from the hero out of the world and inserts them again at the point of their routine; the
// scripts and worlds count on it (Velaya's Brahim has no walkable way down from his mountain). Here they stay and walk,
// so whoever is that far away is moved to the end of the walk
bool Npc::implFarRoutine() {
  constexpr uint64_t wait    = 3000;  // ms, then as soon as nobody looks
  constexpr uint64_t waitMax = 20000; // ms, then in any case
  // 50 m: where Gothic takes a person out of the world (SPAWN_REMOVERANGE of its SystemPack.ini)
  const Npc* hero = owner.player();
  if(isPlayer() || hero==nullptr || qDistTo(*hero)<=5000.f*5000.f || go2.flag!=GT_Way || go2.wp==nullptr ||
     currentTarget!=nullptr || routines.empty())
    return false;
  const WayPoint* to = wayPath.size()>0 ? wayPath.last() : go2.wp;
  if(to!=currentTaPoint() || !isInDailyRoutine())
    return false;
  if(isDown() || isTalk() || interactive()!=nullptr)
    return false;
  const size_t AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  if(hnpc->aivar[AIV_PARTYMEMBER]!=0)
    return false;
  const std::string_view state = aiState.hint;
  for(auto i:{"FOLLOW","GUIDE","ESCORT","FLEE","ATTACK"})
    if(state.find(i)!=std::string_view::npos)
      return false;

  const uint64_t now = owner.tickCount();
  if(farRtnSince==0 || now-farRtnLast>1000)
    farRtnSince = now;
  farRtnLast = now;
  if(now-farRtnSince<wait)
    return false;
  if(now-farRtnSince<waitMax && (isSeenByPlayer(position()) || isSeenByPlayer(to->position())))
    return false;

  Log::i("[",displayName().data(),"] is far from the hero, placed at ",to->name);
  farRtnSince = 0;
  attachToPoint(to);
  clearGoTo();
  wayPath.clear();
  placeAt(to->position());
  setDirection(to->direction());
  mvAlgo.clearSpeed();
  return true;
  }

void Npc::implSkipUnseenWalk() {
  if(go2.flag!=GT_Way || go2.wp==nullptr || isPlayer() || currentTarget!=nullptr)
    return;
  const uint64_t now = owner.tickCount();
  if(now<skipWalkTime)
    return;
  skipWalkTime = now+500;
  if(Gothic::settingsGetI("PATCHES","skipUnseenWalk")==0)
    return;
  if(isInAir() || isSlide() || isSwim() || isDive() || isDown() || isTalk() || interactive()!=nullptr)
    return;
  const size_t AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  if(hnpc->aivar[AIV_PARTYMEMBER]!=0)
    return;
  // a guide, an escort or somebody who runs away has to be where the hero left him
  const std::string_view state = aiState.hint;
  for(auto i:{"FOLLOW","GUIDE","ESCORT","FLEE","ATTACK"})
    if(state.find(i)!=std::string_view::npos)
      return;

  const Vec3 from = position();
  if(isSeenByPlayer(from)) {
    unseenSince = 0;
    return;
    }
  if(unseenSince==0)
    unseenSince = now;
  if(now-unseenSince<unseenFor)
    return;

  const auto t0 = std::chrono::steady_clock::now();
  struct Place { Vec3 pos; size_t passed; float way; };
  std::vector<Place> places;
  bool   stopSeen = false;
  float  way      = 0;
  Vec3   at       = from;
  const WayPoint* prev = currentFp;
  for(size_t n=0; n<=wayPath.size(); ++n) {
    const WayPoint* wp = n==0 ? go2.wp : wayPath.peek(n-1);
    if(wp==nullptr || wp->ladder!=nullptr || (prev!=nullptr && prev->ladder!=nullptr))
      break;
    const bool last = n==wayPath.size();
    const Vec3 to   = wp->groundPos;
    const Vec3 a    = at;
    const float len = (to-a).length();
    if(owner.isDoorNear(a,to))
      break;
    const int count = std::max(1,int(std::ceil(len/sampleStep)));
    bool stop = false;
    for(int i=1; i<=count; ++i) {
      if(std::chrono::steady_clock::now()-t0>budget) {
        stop = true;
        break;
        }
      const Vec3 target = a+(to-a)*(float(i)/float(count));
      float water = 0;
      Vec3  ground;
      // the ground between must be plain walking: a gap, a jump or deep water is left to the walk itself
      if(!mvAlgo.testWalk(at,target,false,water,ground) || std::abs(ground.y-target.y)>100.f ||
         water>mvAlgo.waterDepthKnee() || owner.physic()->ray(at+Vec3(0,100,0),ground+Vec3(0,100,0)).hasCol) {
        stop = true;
        break;
        }
      way += (ground-at).length();
      at   = ground;
      if(last && (to-at).length()<arrive) {
        stop = true;
        break;
        }
      if(isSeenByPlayer(at)) {
        stop = stopSeen = true;
        break;
        }
      if(physic.isFree(at))
        places.push_back({at,n,way});
      if(way>=maxHop) {
        stop = true;
        break;
        }
      }
    if(stop)
      break;
    prev = wp;
    }

  // where the way comes into view: stay one step behind
  if(stopSeen && !places.empty())
    places.pop_back();
  if(places.empty() || places.back().way<minHop) {
    skipWalkTime = now+2000; // nothing to gain here, ask again later
    return;
    }
  const auto to = places.back();
  for(size_t i=0; i<to.passed; ++i)
    go2.wp = wayPath.pop();
  attachToPoint(go2.wp);
  setPosition(to.pos);
  const Vec3 dir = go2.wp->position()-to.pos;
  setDirection(Vec3(dir.x,0,dir.z));
  mvAlgo.clearSpeed();
  goBestWp    = nullptr;
  goStuckPos  = to.pos;
  goStuckTime = 0;
  }
