// Corner cutting on the way net ([PATCHES] pathShortcuts): before a character turns to a way point, the walk straight to the
// one after it is played through step by step against the collision world. It is only left out if every step passes.
#include "movealgo.h"

#include <algorithm>
#include <cmath>

#include "world/objects/interactive.h"
#include "world/objects/npc.h"
#include "world/waypoint.h"
#include "world/world.h"
#include "game/gamescript.h"

using namespace Tempest;

namespace {

constexpr float stepLen   = 30;   // cm between two samples of the walk
constexpr float maxLen    = 2000; // no longer shortcuts than this
constexpr float minGain   = 30;   // and none that saves less
constexpr float sideDrop  = 60;   // the ground left and right of the walker may differ this much

/// Does the segment a-b pass the box, seen from above, with this margin
bool passesBox(const Vec3& a, const Vec3& b, const Vec3* box, float margin) {
  float t0 = 0, t1 = 1;
  const float from[2] = {a.x, a.z};
  const float dir [2] = {b.x-a.x, b.z-a.z};
  const float lo  [2] = {std::min(box[0].x,box[1].x)-margin, std::min(box[0].z,box[1].z)-margin};
  const float hi  [2] = {std::max(box[0].x,box[1].x)+margin, std::max(box[0].z,box[1].z)+margin};
  for(int i=0; i<2; ++i) {
    if(std::abs(dir[i])<0.001f) {
      if(from[i]<lo[i] || from[i]>hi[i])
        return false;
      continue;
      }
    float ta = (lo[i]-from[i])/dir[i];
    float tb = (hi[i]-from[i])/dir[i];
    if(ta>tb)
      std::swap(ta,tb);
    t0 = std::max(t0,ta);
    t1 = std::min(t1,tb);
    if(t0>t1)
      return false;
    }
  return true;
  }

}

/// Walks from `from` to the x/z of `to`. Without `body` only the ground is followed (the edges of the way net as they are:
/// a gap or a step in them means a jump or a climb). `water` gets the deepest water on the way, `end` the last ground.
bool MoveAlgo::testWalk(const Vec3& from, const Vec3& to, bool body, float& water, Vec3& end) const {
  auto&       physic = *npc.world().physic();
  const float stepUp = std::min(stepHeight(),40.f);

  Vec3 dir = Vec3(to.x-from.x, 0, to.z-from.z);
  const float len = dir.length();
  end = from;
  if(len<1.f)
    return true;
  dir /= len;
  const Vec3 side  = Vec3(-dir.z,0,dir.x)*(npc.bodyRadius()+10.f);
  const int  count = int(std::ceil(len/stepLen));

  Vec3 at = from;
  for(int i=1; i<=count; ++i) {
    const float k    = float(i)/float(count);
    Vec3        next = {from.x+(to.x-from.x)*k, at.y, from.z+(to.z-from.z)*k};

    // ground under the step, seen from just above what can be stepped on
    const auto ground = physic.ray(Vec3(next.x,at.y+stepUp+20,next.z), Vec3(next.x,at.y-stepUp-20,next.z));
    if(!ground.hasCol || std::abs(ground.v.y-at.y)>stepUp)
      return false;
    next.y = ground.v.y;

    const auto w = physic.waterRay(next,stepHeight());
    if(w.hasCol)
      water = std::max(water, w.wdepth-next.y);

    if(body) {
      if(ground.surfaceNormal.y<0.75f) // steep enough to slide, or the edge of something
        return false;
      if(npc.world().isHazard(next))
        return false;
      for(float s:{-1.f,1.f}) {
        const Vec3 p    = next+side*s;
        const auto edge = physic.ray(Vec3(p.x,next.y+sideDrop+20,p.z), Vec3(p.x,next.y-sideDrop-20,p.z));
        if(!edge.hasCol || std::abs(edge.v.y-next.y)>sideDrop)
          return false;
        }
      // the collision body covers only the upper half: rails, fences and furniture below it are found by rays
      for(float s:{-1.f,0.f,1.f}) {
        for(float h:{55.f,95.f}) {
          const Vec3 o = side*s + Vec3(0,h,0);
          if(physic.ray(at+o,next+o).hasCol)
            return false;
          }
        }
      if(!npc.testMove(next,at))
        return false;
      }
    at = next;
    }
  end = at;
  return true;
  }

bool MoveAlgo::canCutCorner(const WayPoint& via, const WayPoint& to) const {
  const Vec3 a = npc.position();
  const Vec3 w = via.groundPos;
  const Vec3 c = to.groundPos;

  // ladders are never left out, nor what is next to them
  if(via.ladder!=nullptr || to.ladder!=nullptr)
    return false;

  const float len = Vec2(c.x-a.x,c.z-a.z).length();
  if(len>maxLen)
    return false;
  if(Vec2(w.x-a.x,w.z-a.z).length()+Vec2(c.x-w.x,c.z-w.z).length()-len < minGain)
    return false;

  // doors are never passed by; nothing that can be used (hearth, bed, bench, ladder) lies on the new way
  const float minY  = std::min({a.y,w.y,c.y})-50.f;
  const float maxY  = std::max({a.y,w.y,c.y})+200.f;
  const float reach = std::max((w-a).length(), (c-a).length())+600.f;
  bool        block = false;
  npc.world().detectMob(a,reach,[&](Interactive& mob) {
    auto box = mob.bBox();
    if(block || std::max(box[0].y,box[1].y)<minY || std::min(box[0].y,box[1].y)>maxY)
      return;
    if(mob.isDoor() || mob.isLadder())
      block = passesBox(a,w,box,100) || passesBox(w,c,box,100) || passesBox(a,c,box,100);
    else
      block = passesBox(a,c,box,50);
    });
  if(block)
    return false;

  // the new way, walked with the body
  float water = 0;
  Vec3  end;
  if(!testWalk(a,c,true,water,end) || std::abs(end.y-c.y)>60.f)
    return false;

  // and the two edges it replaces: if their ground cannot simply be walked, they are a jump or a climb
  float before = 0;
  Vec3  mid;
  if(!testWalk(a,w,false,before,mid) || std::abs(mid.y-w.y)>60.f)
    return false;
  if(!testWalk(mid,c,false,before,end) || std::abs(end.y-c.y)>60.f)
    return false;

  // no deeper into water than the way net goes
  return water<=before+10.f;
  }
