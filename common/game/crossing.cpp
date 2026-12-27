#include "crossing.h"

#include <Tempest/Log>

#include <zenkit/Vfs.hh>

#include <cmath>

#include "game/gamesession.h"
#include "graphics/worldview.h"
#include "physics/dynamicworld.h"
#include "world/objects/npc.h"
#include "world/waypoint.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"
#include "utils/string_frm.h"
#include "utils/workers.h"

using namespace Tempest;

static constexpr uint64_t Countdown = 5000; // ms
static constexpr uint64_t Look      = 250;
static constexpr float    StepBack  = 200;  // cm back toward the own land calls it off

static const char* nameOf(const std::string& zen) {
  if(zen.find("OLDWORLD")!=std::string::npos)
    return "ins Minental";
  if(zen.find("ADDONWORLD")!=std::string::npos)
    return "nach Jharkendar";
  if(zen.find("NEWWORLD")!=std::string::npos)
    return "nach Khorinis";
  return "ins Nachbarland";
  }

auto Crossing::map(const std::string& zen) -> const CrossingMap* {
  auto& e = maps[zen];
  if(e.map!=nullptr)
    return e.map.get();
  if(!e.work.valid()) {
    const auto version = Gothic::inst().version().game==1 ? zenkit::GameVersion::GOTHIC_1 : zenkit::GameVersion::GOTHIC_2;
    e.work = std::async(std::launch::async, [zen,version]() {
      Workers::setThreadName("Crossing thread");
      auto ret = std::make_unique<CrossingMap>();
      try {
        if(auto* node = Resources::vdfsIndex().find(zen)) {
          zenkit::World w;
          auto          rd = node->open_read();
          w.load(rd.get(),version);
          ret->build(w);
          }
        }
      catch(const std::exception& err) {
        Log::e("crossing: unable to read ",zen,": ",err.what());
        }
      return ret;
      });
    return nullptr;
    }
  if(e.work.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
    return nullptr;
  e.map = e.work.get();
  return e.map.get();
  }

bool Crossing::tick(GameSession& game, World& world, uint64_t dt, Request& out) {
  if(at!=&world) {
    at      = &world;
    armed   = false;
    armAt   = CrossingMap::LeftWay;
    since   = 0;
    wait    = 0;
    pending.clear();
    }
  since += dt;
  if(wait>dt) {
    wait -= dt;
    return false;
    }
  wait = Look;

  if(Gothic::settingsGetI("PATCHES","walkAcross")==0 || Gothic::settingsGetI("PATCHES","noLevelChange")!=0) {
    pending.clear();
    return false;
    }
  auto*     hero = world.player();
  auto*     view = world.view();
  Backdrop* far  = view!=nullptr ? view->backdrop() : nullptr;
  if(hero==nullptr || far==nullptr || hero->isDead() || hero->isUnconscious() || hero->isInAir() || hero->isFalling() ||
     hero->isSwim() || Gothic::inst().isInDialog()) {
    pending.clear();
    return false;
    }
  // the placements are those of the worlds of the game, not of a world of a mod under the same name
  if(auto* island = far->islandSpots()) {
    for(int i=0; i<2; ++i)
      if(!world.physic()->landRay(Vec3(island[i][0],100000,island[i][1])).hasCol)
        return false;
    }

  const auto  pos = hero->position();
  const auto* wp  = world.findWayPoint(pos);
  if(wp==nullptr)
    return false;
  const float own = std::hypot(wp->position().x-pos.x, wp->position().z-pos.z);
  if(own<=armAt) {
    armed = true;
    armAt = CrossingMap::LeftWay;
    }

  Request best;
  float   bestDist = 1e9f;
  // not from inside a house or a cave: the other side is under the open sky
  if(own>CrossingMap::LeftWay && !world.physic()->ray(pos+Vec3(0,200,0), pos+Vec3(0,100000,0)).hasCol) {
    for(auto& n:far->neighbours()) {
      // never open a world the scripts may keep closed: only one the hero has been to by a level change of the game
      if(!game.wasVisited(n.zen))
        continue;
      auto* m = map(n.zen);
      if(m==nullptr || m->empty())
        continue;
      const float yaw = n.place.yaw*3.14159265f/180.f, c = std::cos(yaw), s = std::sin(yaw);
      const float dx  = pos.x-n.place.offset[0], dz = pos.z-n.place.offset[2];
      const Vec3  p(dx*c+dz*s, pos.y-n.place.offset[1], -dx*s+dz*c);
      const float d = m->wayDist(p.x,p.z);
      if(d>=own || d>=bestDist)
        continue;
      CrossingMap::Spot spot;
      if(!m->spot(p.x,p.y,p.z,spot))
        continue;
      bestDist      = d;
      best.zen      = n.zen;
      best.way      = spot.way;
      best.pos      = Vec3(spot.pos[0],spot.pos[1],spot.pos[2]);
      best.rotation = hero->rotation()-n.place.yaw;
      }
    }

  if(!pending.empty() && (best.zen!=pending || own<offered-StepBack)) {
    pending.clear();
    armed = false;
    armAt = std::max(CrossingMap::LeftWay, own-StepBack);
    Gothic::inst().onPrint("Umgekehrt.");
    return false;
    }
  if(best.zen.empty() || !armed)
    return false;
  if(pending.empty()) {
    pending = best.zen;
    since   = 0;
    offered = own;
    Log::i("crossing: ",best.zen," offered at ",int(pos.x)," ",int(pos.y)," ",int(pos.z));
    string_frm text("Weiter ",nameOf(best.zen),"? Stehen bleiben oder weitergehen. Umkehren bricht ab.");
    Gothic::inst().onPrintScreen(text,-1,-1,int(Countdown/1000),Resources::font("font_old_10_white.tga",Resources::FontType::Normal,1.0));
    return false;
    }
  if(since<Countdown)
    return false;
  pending.clear();
  armed = false;
  out   = std::move(best);
  return true;
  }

// the same walk as CrossingMap::spot, against what is really in the loaded level
bool Crossing::settle(World& world, std::string_view way, Vec3& pos) {
  auto* physic = world.physic();
  auto* wp     = world.findWayPoint(way);
  if(wp==nullptr)
    return false;

  auto ground = [physic](float x, float z, float y, float tolerance, Vec3& out) {
    auto r = physic->landRay(Vec3(x,y+tolerance,z), 2*tolerance);
    if(!r.hasCol || std::fabs(r.n.y)<0.7f)
      return false;
    if(physic->ray(r.v+Vec3(0,20,0), r.v+Vec3(0,200,0)).hasCol)
      return false;
    auto water = physic->waterRay(r.v,0);
    if(water.hasCol && water.wdepth>r.v.y+80)
      return false;
    out = r.v;
    return true;
    };

  const Vec3 goal = wp->position();
  for(int ring=0; ring<=4; ++ring)
    for(int side=0; side<(ring==0 ? 1 : 8); ++side) {
      const float a = float(side)*3.14159265f/4.f, r = float(ring)*100.f;
      Vec3 from;
      if(!ground(pos.x+std::cos(a)*r, pos.z+std::sin(a)*r, pos.y, 100, from) ||
         physic->ray(from+Vec3(0,200,0), from+Vec3(0,100000,0)).hasCol)
        continue;
      const float dx = goal.x-from.x, dz = goal.z-from.z;
      const int   n  = std::max(1,int(std::ceil(std::hypot(dx,dz)/100.f)));
      Vec3 prev = from;
      bool ok   = true;
      for(int i=1; i<=n && ok; ++i) {
        Vec3 next;
        ok = ground(from.x+dx*float(i)/float(n), from.z+dz*float(i)/float(n), prev.y, 80, next) &&
             !physic->ray(prev+Vec3(0,100,0), next+Vec3(0,100,0)).hasCol;
        prev = next;
        }
      if(!ok || std::fabs(prev.y-goal.y)>=200)
        continue;
      pos = from;
      return true;
      }
  return false;
  }
