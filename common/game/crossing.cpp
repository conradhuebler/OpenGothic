#include "crossing.h"

#include <Tempest/Log>

#include <zenkit/Vfs.hh>

#include <cmath>
#include <cstdlib>

#include "game/gamescript.h"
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
static constexpr float    SwimBack  = 600;  // of a swimmer, whom the waves carry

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
    told    = false;
    landed  = false;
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
  // OG_CROSSING_LOG: what the hero is doing, at every look
  static const bool verbose = std::getenv("OG_CROSSING_LOG")!=nullptr;
  if(verbose && hero!=nullptr)
    Log::i("crossing: hero at ",int(hero->position().x)," ",int(hero->position().y)," ",int(hero->position().z),
           hero->isDead() ? " dead" : "", hero->isSwim() ? " swims" : "", hero->isDive() ? " dives" : "",
           hero->isInAir() ? " in the air" : "", hero->isFalling() ? " falls" : "", far==nullptr ? " no far lands" : "",
           armed ? " armed" : "", landed ? " landed" : "", " pending '",pending,"'");
  if(hero==nullptr || far==nullptr || hero->isDead() || hero->isUnconscious() || hero->isInAir() || hero->isFalling() ||
     hero->isDive() || Gothic::inst().isInDialog()) {
    if(verbose && Gothic::inst().isInDialog())
      Log::i("crossing: in a dialogue");
    pending.clear();
    return false;
    }
  // the placements are those of the worlds of the game, not of a world of a mod under the same name
  if(auto* island = far->islandSpots()) {
    for(int i=0; i<2; ++i)
      if(!world.physic()->landRay(Vec3(island[i][0],100000,island[i][1]),200000).hasCol) {
        if(verbose)
          Log::i("crossing: not the level of the game, no land at ",int(island[i][0])," ",int(island[i][1]));
        return false;
        }
    }

  // a swimmer is where the water is, not where his feet are
  const bool swims = hero->isSwim();
  // who came swimming, or is found in the water, has to go ashore before the end of the sea takes him over again
  landed = landed || !swims;
  auto       pos   = hero->position();
  if(swims) {
    const auto water = world.physic()->waterRay(pos,0);
    if(!water.hasCol)
      return false;
    pos.y = water.wdepth;
    }
  const auto* wp  = world.findWayPoint(pos);
  if(wp==nullptr)
    return false;
  const float own = std::hypot(wp->position().x-pos.x, wp->position().z-pos.z);
  if(own<=armAt) {
    armed = true;
    told  = false;
    armAt = CrossingMap::LeftWay;
    }

  Request     best;
  std::string closed;
  float   bestDist = 1e9f;
  // not from inside a house or a cave: the other side is under the open sky
  if(own>CrossingMap::LeftWay && !world.physic()->ray(pos+Vec3(0,200,0), pos+Vec3(0,100000,0)).hasCol) {
    for(auto& n:far->neighbours()) {
      auto* m = map(n.zen);
      if(m==nullptr || m->empty())
        continue;
      const float yaw = n.place.yaw*3.14159265f/180.f, c = std::cos(yaw), s = std::sin(yaw);
      const float dx  = pos.x-n.place.offset[0], dz = pos.z-n.place.offset[2];
      const Vec3  p(dx*c+dz*s, pos.y-n.place.offset[1], -dx*s+dz*c);
      const float d = m->wayDist(p.x,p.z);
      if(d>=bestDist)
        continue;
      CrossingMap::Spot spot;
      // a swimmer comes out in the sea of the other land, where that joins a shore with a way; or on its ground
      bool swim  = d<own && swims && m->swimSpot(p.x,p.y,p.z,spot);
      bool found = swim || (d<own && m->spot(p.x,p.y,p.z,spot));
      if(!found && swims && landed) {
        // His sea ends here. The sea of the other land takes him over: here, or across the water neither lets one
        // swim in, at the nearest place that is sea in both
        auto* mine = map(std::string(world.name()));
        if(mine!=nullptr && mine->atRim(pos.x,pos.y,pos.z)) {
          auto both = [&](const float q[3]) {
            float y = 0;
            return mine->sea(q[0]*c-q[2]*s+n.place.offset[0], q[0]*s+q[2]*c+n.place.offset[2], q[1]+n.place.offset[1], 50, y);
            };
          swim  = m->swimSpot(p.x,p.y,p.z,spot) || m->nearSwim(p.x,p.y,p.z,CrossingMap::Strait,both,spot);
          found = swim;
          }
        }
      if(!found)
        continue;
      // never open a world the scripts may keep closed: only one the hero has been to by a level change of the game
      if(!game.wasVisited(n.zen)) {
        closed = n.zen;
        continue;
        }
      best.swim     = swim;
      bestDist      = d;
      best.zen      = n.zen;
      best.way      = spot.way;
      best.pos      = Vec3(spot.pos[0],spot.pos[1],spot.pos[2]);
      best.rotation = hero->rotation()-n.place.yaw;
      }
    }

  const float back = swims ? SwimBack : StepBack;
  if(!pending.empty() && (best.zen!=pending || own<offered-back)) {
    pending.clear();
    armed = false;
    armAt = std::max(CrossingMap::LeftWay, own-back);
    Gothic::inst().onPrint("Umgekehrt.");
    return false;
    }
  if(best.zen.empty() && !closed.empty() && armed && !told) {
    told = true;
    Log::i("crossing: ",closed," is closed, the hero has not been there");
    string_frm text("Kein Übergang ",nameOf(closed),": Dort warst du noch nicht.");
    Gothic::inst().onPrintScreen(text,-1,-1,4,Resources::font("font_old_10_white.tga",Resources::FontType::Normal,1.0));
    }
  if(best.zen.empty() || !armed)
    return false;
  if(pending.empty()) {
    pending = best.zen;
    since   = 0;
    offered = own;
    Log::i("crossing: ",best.zen," offered at ",int(pos.x)," ",int(pos.y)," ",int(pos.z),best.swim ? " to a swimmer" : "");
    string_frm text("Weiter ",nameOf(best.zen),best.swim ? "? Bleiben oder weiterschwimmen. Umkehren bricht ab."
                                                         : "? Stehen bleiben oder weitergehen. Umkehren bricht ab.");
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

// the same look as CrossingMap::water, against what is really in the loaded level
bool Crossing::settleSwim(World& world, Vec3& pos) {
  auto* physic = world.physic();
  auto* hero   = world.player();
  if(hero==nullptr)
    return false;
  const float chest = float(world.script().guildVal().water_depth_chest[hero->guild()]);
  for(int ring=0; ring<=4; ++ring)
    for(int side=0; side<(ring==0 ? 1 : 8); ++side) {
      const float a = float(side)*3.14159265f/4.f, r = float(ring)*100.f;
      const Vec3  at(pos.x+std::cos(a)*r, pos.y-CrossingMap::Deep, pos.z+std::sin(a)*r);
      const auto  water = physic->waterRay(at,0);
      if(!water.hasCol || std::fabs(water.wdepth-pos.y)>CrossingMap::SeaLevel)
        continue;
      const Vec3 top(at.x,water.wdepth,at.z);
      // deep, and nothing over it: no rock, no hull, no pier
      if(physic->landRay(top,CrossingMap::Deep).hasCol || physic->ray(top-Vec3(0,CrossingMap::Deep,0), top+Vec3(0,100000,0)).hasCol)
        continue;
      pos = top-Vec3(0,chest+1,0);
      return true;
      }
  return false;
  }
