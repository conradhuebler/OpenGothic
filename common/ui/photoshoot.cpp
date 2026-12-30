#include "photoshoot.h"

#include <Tempest/Log>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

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
  // HERO: where the hero stands and looks, for a picture from the place of a save
  Vec3 from, dir;
  if(point=="@") {
    out = Vec3(float(right),float(up),float(forward));
    return true;
    }
  if(point=="HERO" && Gothic::inst().player()!=nullptr) {
    const auto* pl = Gothic::inst().player();
    const float a  = pl->rotationRad();
    from = pl->position();
    dir  = Vec3(-std::sin(a),0,std::cos(a));
    } else {
    const auto* wp = world.findPoint(point,false);
    if(wp==nullptr) {
      Log::e("OG_PHOTO: way point not found: ",point);
      return false;
      }
    from = wp->position();
    dir  = wp->direction();
    }
  dir.y = 0;
  dir = dir.quadLength()<0.001f ? Vec3(0,0,1) : Vec3::normalize(dir);
  out = from + Vec3(dir.z,0,-dir.x)*float(right) + dir*float(forward) + Vec3(0,float(up),0);
  return true;
  }

std::string Photoshoot::takeLoad() {
  return std::exchange(loadNow,std::string());
  }

void Photoshoot::setup() {
  auto& world = *Gothic::inst().world();
  auto& mod   = world.modApi();
  views.clear();
  times.clear();
  loads.clear();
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
    else if(cmd=="glide") {
      float sec = 0;
      s >> sec;
      glideMs = uint64_t(std::max(sec,0.f)*1000.f);
      }
    else if(cmd=="saveat") {
      s >> saveAt;
      }
    else if(cmd=="load") {
      std::string file;
      if(s >> file)
        loads.push_back(file);
      }
    else if(cmd=="setting") {
      std::string section, name;
      int value = 0;
      if(s >> section >> name >> value)
        Gothic::settingsSetI(section,name,value);
      }
    else if(cmd=="herofollows") {
      heroFollows = true;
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
  if(done || world==nullptr || camera==nullptr || Gothic::inst().player()==nullptr ||
     Gothic::inst().checkLoading()!=Gothic::LoadState::Idle)
    return "";
  elapsed += dt;
  if(!ready) {
    // he can not die while the world settles either: a save may stand among monsters
    auto* pl = Gothic::inst().player();
    pl->handle().flags = static_cast<zenkit::NpcFlag>(uint32_t(pl->handle().flags) | uint32_t(zenkit::NpcFlag::IMMORTAL));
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
  if(saveAt>=0 && float(elapsed)>=saveAt*1000.f) {
    saveAt = -1;
    auto& g = Gothic::inst();
    Log::i("OG_PHOTO: quick save (idle ",g.checkLoading()==Gothic::LoadState::Idle,", alive ",g.isInGameAndAlive(),
           ", pending ",g.isSavePending(),", scene ",world->currentCs()!=nullptr,", scripts forbid ",
           world->script().dmaSaveDisabled(),")");
    g.save("save_slot_9.sav","stream test");
    }

  // every view is taken at each of the times: all views first, then wait for the next moment
  if(float(elapsed)<times[nextTime]*1000.f) {
    settle = 0;
    return "";
    }
  if(glideMs>0 && hasLast && glideAt<glideMs) {
    if(glideAt==0 && heroFollows)
      Gothic::inst().player()->setPosition(to);
    // the first frame of the way holds the reading of the last picture
    worstFrame = glideAt==0 ? 0 : std::max(worstFrame,dt);
    glideAt   += dt;
    ++frames;
    const float k = std::min(float(glideAt)/float(glideMs),1.f);
    camera->setPhoto(lastFrom+(from-lastFrom)*k, lastTo+(to-lastTo)*k);
    if(glideAt>=glideMs)
      Log::i("OG_PHOTO: glide to ",v.name,": ",(from-lastFrom).length()/100.f," m in ",frames," frames, longest ",worstFrame," ms");
    return "";
    }
  if(settle==0 && heroFollows && glideMs==0)
    Gothic::inst().player()->setPosition(to);
  settle += dt;
  worstFrame = std::max(worstFrame,dt);
  if(settle<cameraMs)
    return "";
  Log::i("OG_PHOTO: at ",v.name,": longest frame ",worstFrame," ms");
  settle     = 0;
  glideAt    = 0;
  worstFrame = 0;
  frames     = 0;
  lastFrom   = from;
  lastTo     = to;
  hasLast    = true;
  const std::string name = scene+"_"+v.name+"_"+std::to_string(nextTime+1)+(round>0 ? "_r"+std::to_string(round+1) : "")+".png";
  if(++nextView==views.size()) {
    nextView = 0;
    if(++nextTime==times.size()) {
      if(round<loads.size()) {
        // the next save, and the scene anew in it
        loadNow  = loads[round++];
        nextTime = 0;
        elapsed  = 0;
        ready    = false;
        hasLast  = false;
        saveAt   = -1;
        } else {
        done = true;
        }
      }
    }
  return (std::filesystem::path(folder)/name).string();
  }
