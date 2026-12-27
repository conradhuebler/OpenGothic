#include "photoshoot.h"

#include <Tempest/Log>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "camera.h"
#include "game/gamescript.h"
#include "gothic.h"
#include "world/objects/npc.h"
#include "world/waypoint.h"
#include "world/world.h"

using Tempest::Log;
using Tempest::Vec3;

static const uint64_t warmUp   = 6000; // ms until the world around the hero has settled
static const uint64_t cameraMs = 1500; // ms a camera has to stand before its picture

std::unique_ptr<Photoshoot> Photoshoot::fromEnvironment() {
  const char* file = std::getenv("OG_PHOTO");
  if(file==nullptr)
    return nullptr;
  std::ifstream in(file);
  if(!in) {
    Log::e("OG_PHOTO: can't read ",file);
    return nullptr;
    }
  std::unique_ptr<Photoshoot> ret{new Photoshoot()};
  const char* out = std::getenv("OG_PHOTO_OUT");
  ret->folder = out!=nullptr ? out : ".";
  ret->scene  = std::filesystem::path(file).stem().string();
  for(std::string line; std::getline(in,line); )
    ret->lines.push_back(line);
  return ret;
  }

static bool readSpot(std::istream& s, std::string& point, int& right, int& up, int& forward) {
  return bool(s >> point >> right >> up >> forward);
  }

static bool place(World& world, const std::string& point, int right, int up, int forward, Vec3& out) {
  const auto* wp = world.findPoint(point,false);
  if(wp==nullptr) {
    Log::e("OG_PHOTO: way point not found: ",point);
    return false;
    }
  Vec3 dir = wp->direction();
  dir.y = 0;
  dir = dir.quadLength()<0.001f ? Vec3(0,0,1) : Vec3::normalize(dir);
  out = wp->position() + Vec3(dir.z,0,-dir.x)*float(right) + dir*float(forward) + Vec3(0,float(up),0);
  return true;
  }

void Photoshoot::setup() {
  auto& world = *Gothic::inst().world();
  auto& mod   = world.modApi();
  for(auto& line:lines) {
    std::istringstream s(line);
    std::string cmd;
    if(!(s >> cmd) || cmd[0]=='#')
      continue;
    if(cmd=="time") {
      int h = 12, m = 0;
      s >> h >> m;
      world.setDayTime(h,m);
      }
    else if(cmd=="weather") {
      int kind = -1;
      s >> kind;
      mod.setWeather(kind);
      }
    else if(cmd=="hero") {
      readSpot(s,hero.point,hero.right,hero.up,hero.forward);
      }
    else if(cmd=="view") {
      View v;
      s >> v.name;
      if(readSpot(s,v.camera.point,v.camera.right,v.camera.up,v.camera.forward) &&
         readSpot(s,v.target.point,v.target.right,v.target.up,v.target.forward))
        views.push_back(v);
      }
    else if(cmd=="fire" || cmd=="object") {
      std::string id, visual, point;
      int r = 0, u = 0, f = 0, size = 1, yaw = 0, flags = 0;
      s >> id;
      if(cmd=="object")
        s >> visual;
      if(!readSpot(s,point,r,u,f))
        continue;
      ModWorld::Place at;
      at.point = point; at.right = r; at.up = u; at.forward = f;
      if(cmd=="fire") {
        s >> size;
        mod.startFire(id,at,size);
        } else {
        s >> yaw >> flags;
        at.yaw = yaw;
        mod.addObject(id,visual,at,uint8_t(flags));
        }
      }
    else if(cmd=="npc") {
      std::string instance, at, goal;
      int torch = 0;
      s >> instance >> at >> goal >> torch;
      const size_t id = world.script().findSymbolIndex(instance);
      auto* npc = (id!=size_t(-1) && world.findPoint(at,false)!=nullptr) ? world.script().insertNpc(id,at) : nullptr;
      if(npc==nullptr) {
        Log::e("OG_PHOTO: can't insert ",instance," at ",at);
        continue;
        }
      mod.addMember("photo_"+at+instance,*npc);
      if(torch!=0)
        mod.setTorch(*npc,true);
      if(goal!="-")
        mod.march("photo_"+at+instance,goal);
      }
    else if(cmd=="at") {
      for(float t=0; s >> t; )
        times.push_back(t);
      }
    }
  std::sort(times.begin(),times.end());
  if(times.empty())
    times.push_back(2.f);
  if(auto* pl = Gothic::inst().player()) {
    Vec3 pos;
    if(!hero.point.empty() && place(world,hero.point,hero.right,hero.up,hero.forward,pos))
      pl->setPosition(pos);
    pl->handle().flags = static_cast<zenkit::NpcFlag>(uint32_t(pl->handle().flags) | uint32_t(zenkit::NpcFlag::IMMORTAL));
    }
  }

std::string Photoshoot::tick(uint64_t dt) {
  auto* world  = Gothic::inst().world();
  auto* camera = Gothic::inst().camera();
  if(done || world==nullptr || camera==nullptr || Gothic::inst().player()==nullptr)
    return "";
  elapsed += dt;
  if(!ready) {
    if(elapsed<warmUp)
      return "";
    setup();
    ready   = true;
    elapsed = 0;
    if(views.empty()) {
      Log::e("OG_PHOTO: no view in the scene");
      done = true;
      }
    return "";
    }

  auto& v = views[nextView];
  Vec3  from, to;
  if(!place(*world,v.camera.point,v.camera.right,v.camera.up,v.camera.forward,from) ||
     !place(*world,v.target.point,v.target.right,v.target.up,v.target.forward,to)) {
    done = true;
    return "";
    }
  camera->setPhoto(from,to);

  // every view is taken at each of the times: all views first, then wait for the next moment
  if(float(elapsed)<times[nextTime]*1000.f) {
    settle = 0;
    return "";
    }
  settle += dt;
  if(settle<cameraMs)
    return "";
  settle = 0;
  const std::string name = scene+"_"+v.name+"_"+std::to_string(nextTime+1)+".png";
  if(++nextView==views.size()) {
    nextView = 0;
    if(++nextTime==times.size())
      done = true;
    }
  return (std::filesystem::path(folder)/name).string();
  }
