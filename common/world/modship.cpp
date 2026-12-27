// Ships of the OG_Ship functions of mods (docs/mod-api.md): meshes that move together. Their parts collide as doors
// and lifts do; who stands on the deck is moved with it before the characters take their own step.
#include "modworld.h"

#include <Tempest/Log>

#include <algorithm>
#include <cctype>
#include <cmath>

#include "game/serialize.h"
#include "graphics/effect.h"
#include "physics/dynamicworld.h"
#include "utils/fileext.h"
#include "world/objects/npc.h"
#include "world/objects/vob.h"
#include "world/world.h"
#include "resources.h"

using namespace Tempest;

static const float deckAhead  = 620;  // cm from the middle: where somebody counts as being on board
static const float deckAside  = 200;
static const float deckBelow  = -60;
static const float deckAbove  = 320;
static const float speedUp    = 40;   // cm/s^2
static const float turnRate   = 0.10f;// radians/s, faster close to a mark
static const float arrived    = 300;  // cm
static const float maxTilt    = 0.21f;// radians, over a slope
static const float afloatBand = 200;  // cm: the middle of a ship that floats lies this close to the water
static const float toppleTime = 1.1f; // s

static std::string upperName(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

static Vec3 column(const Matrix4x4& m, int c) {
  return Vec3(m.at(c,0),m.at(c,1),m.at(c,2));
  }

// columns: along the ship, up, to the left
static Matrix4x4 frame(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& at) {
  return Matrix4x4(x.x, y.x, z.x, at.x,
                   x.y, y.y, z.y, at.y,
                   x.z, y.z, z.z, at.z,
                   0,   0,   0,   1);
  }

static Vec3 toWorld(const Matrix4x4& m, const Vec3& p) {
  return column(m,0)*p.x + column(m,1)*p.y + column(m,2)*p.z + column(m,3);
  }

// the columns are an orthonormal frame
static Vec3 toShip(const Matrix4x4& m, const Vec3& p) {
  const Vec3 d = p-column(m,3);
  return Vec3(Vec3::dotProduct(d,column(m,0)), Vec3::dotProduct(d,column(m,1)), Vec3::dotProduct(d,column(m,2)));
  }

static Vec3 level(Vec3 d) {
  d.y = 0;
  if(d.quadLength()<0.0001f)
    return Vec3(1,0,0);
  return Vec3::normalize(d);
  }

// The long waves of the open sea as shader/water/coast.glsl draws them (windSwell), without what the coast and the
// noise of the far sea do to them: near enough for the ship to rock with the picture, not to the centimeter
static float swell(float x, float z, double sec, float strength) {
  static const float len[3]    = {3900,2600,1700};
  static const float height[3] = {22,12,8};
  static const float turn[3]   = {-0.12f,0.28f,-0.42f};
  float ret = 0;
  for(int i=0; i<3; ++i) {
    const float k = 2.f*float(M_PI)/len[i];
    const float w = std::sqrt(981.f*k);
    ret += height[i]*strength*std::cos((std::cos(turn[i])*x + std::sin(turn[i])*z)*k - float(sec)*w);
    }
  return ret;
  }

ModWorld::Ship* ModWorld::findShip(std::string_view id) {
  const auto n = upperName(id);
  for(auto& s:ships)
    if(s.id==n)
      return &s;
  return nullptr;
  }

const ModWorld::Ship* ModWorld::findShip(std::string_view id) const {
  return const_cast<ModWorld*>(this)->findShip(id);
  }

bool ModWorld::waterAt(const Vec3& at, float& y) const {
  // the ray goes up from below the surface, and must not start below the ground of the sea: deeper step by step
  for(float below:{-100.f,80.f,150.f,400.f,800.f,1600.f,3000.f}) {
    const auto hit = world.physic()->waterRay(Vec3(at.x,at.y-below,at.z),0);
    if(hit.hasCol) {
      y = hit.wdepth;
      return true;
      }
    }
  return false;
  }

bool ModWorld::buildPart(const Ship& s, Part& p) {
  auto* mesh = Resources::loadMesh(p.visual);
  if(mesh==nullptr) {
    Log::e("OG_ShipPart: no mesh ",p.visual);
    return false;
    }
  Matrix4x4 m = s.transform;
  m.mul(p.local);
  p.view = world.addStaticView(mesh,false);
  p.view.setObjMatrix(m);
  p.physic = PhysicMesh(*mesh,*world.physic(),true);
  p.physic.setObjMatrix(m);
  return true;
  }

void ModWorld::placeShip(Ship& s) {
  const Vec3 fwd = level(s.heading);
  Vec3       x   = Vec3(fwd.x*std::cos(s.tilt), std::sin(s.tilt), fwd.z*std::cos(s.tilt));
  Vec3       z   = Vec3(-fwd.z,0,fwd.x);
  Vec3       at  = s.pos;

  float water = 0;
  s.afloat = !s.launching && waterAt(s.pos,water) && std::abs(s.pos.y-water)<afloatBand;
  if(s.afloat) {
    const double sec = double(world.tickCount())/1000.0;
    const float  str = world.seaState()*0.5f;
    auto h = [&](float ahead, float aside) {
      const Vec3 p = s.pos + x*ahead + z*aside;
      return swell(p.x,p.z,sec,str);
      };
    const float bow = h(500,0), stern = h(-500,0), left = h(0,170), right = h(0,-170);
    at.y += (bow+stern+left+right)*0.25f;
    // the plunge of a launch dies away
    const float wet = float(world.tickCount()-s.wetAt)/1000.f;
    if(s.wetAt!=0 && wet<8.f)
      at.y += 30.f*std::exp(-wet/1.8f)*std::sin(wet*3.5f);
    x = Vec3::normalize(x + Vec3(0,(bow-stern)/1000.f,0));
    // a hull rolls more than the slope of so long a wave
    z = z + Vec3(0,(left-right)/340.f + 0.012f*str*float(std::sin(sec*1.7)),0);
    }
  const Vec3 y = Vec3::normalize(Vec3::crossProduct(z,x));
  z = Vec3::crossProduct(x,y);
  s.transform = frame(x,y,z,at);
  for(auto& p:s.parts) {
    Matrix4x4 m = s.transform;
    m.mul(p.local);
    p.view.setObjMatrix(m);
    p.physic.setObjMatrix(m);
    }
  }

bool ModWorld::onDeck(const Ship& s, const Vec3& at) const {
  const Vec3 p = toShip(s.transform,at);
  return std::abs(p.x)<deckAhead && std::abs(p.z)<deckAside && p.y>deckBelow && p.y<deckAbove;
  }

// whoever stood on the deck of `from` stands on the same planks of the ship as it is now
void ModWorld::moveShip(Ship& s, const Matrix4x4& from) {
  const Vec3  a    = column(from,0), b = column(s.transform,0);
  const float turn = (std::atan2(b.z,b.x)-std::atan2(a.z,a.x))*180.f/float(M_PI);
  world.detectNpc(column(from,3), 2000.f, [&](Npc& npc) {
    const Vec3 local = toShip(from,npc.position());
    if(std::abs(local.x)>=deckAhead || std::abs(local.z)>=deckAside || local.y<=deckBelow || local.y>=deckAbove)
      return;
    const Vec3 to = toWorld(s.transform,local);
    npc.setPosition(to);
    if(std::abs(turn)>0.0001f)
      npc.setDirection(npc.rotation()+turn);
    });
  }

void ModWorld::burst(const char* pfx, const Vec3& at) {
  Matrix4x4 m;
  m.identity();
  m.translate(at);
  Effect e(world.addPfxView(pfx),"");
  e.setObjMatrix(m);
  e.setActive(true);
  world.runEffect(std::move(e));
  }

void ModWorld::launch(Ship& s, float sec) {
  const Vec3  dir  = level(s.foot-s.lip);
  const Vec3  side = Vec3(-dir.z,0,dir.x);
  const auto& sl   = s.slip;
  s.speed = std::min(s.maxSpeed, s.speed+ShipLaunch::pull(sl,s.at)*sec);
  s.at   += s.speed*sec;
  s.ran  += s.speed*sec;
  s.traveled += s.speed*sec;
  const auto  p    = ShipLaunch::pose(sl,s.at);
  const float off  = s.aside*std::max(0.f, 1.f-s.ran/ShipLaunch::SwerveWay);
  s.pos     = s.lip + dir*s.at + side*off;
  s.pos.y   = p.keel+ShipLaunch::KeelDepth;
  s.tilt    = p.tilt;
  s.heading = dir;

  // timber over rollers
  if(world.tickCount()>=s.noiseAt) {
    s.noiseAt = world.tickCount()+1400;
    world.addSound(WorldSound::T_3D,"RUMBLE_01",s.pos,0,true);
    }
  if(!s.splashed && p.bow<=sl.water) {
    s.splashed = true;
    for(float ahead:{350.f,550.f,700.f})
      for(float aside:{-220.f,0.f,220.f}) {
        Vec3 at = s.pos+dir*ahead+side*aside;
        at.y = sl.water;
        burst("PFX_WATERSPLASH",at);
        }
    world.addSound(WorldSound::T_3D,"CS_INTRO_WATERSPLASH.WAV",s.pos,0,false);
    }
  if(p.afloat) {
    s.launching = false;
    s.wetAt     = world.tickCount();
    for(float ahead:{-550.f,0.f,550.f})
      for(float aside:{-230.f,230.f}) {
        Vec3 at = s.pos+dir*ahead+side*aside;
        at.y = sl.water;
        burst("PFX_WATERSPLASH",at);
        }
    }
  }

void ModWorld::tickShips(uint64_t dt) {
  const float sec = float(std::min<uint64_t>(dt,100))/1000.f;
  tickTopple(sec);
  for(auto& s:ships) {
    const Matrix4x4 before = s.transform;
    float           tilt   = 0;
    if(s.launching) {
      launch(s,sec);
      tilt = s.tilt;
      }
    else if(!s.route.empty()) {
      const Leg  leg  = s.route.front();
      const Vec3 d    = leg.to-s.pos;
      const Vec3 flat = Vec3(d.x,0,d.z);
      const float dist = flat.length();
      // it goes the way it points until it has turned to the mark
      s.speed = s.speed<leg.speed ? std::min(leg.speed, s.speed+speedUp*sec) : std::max(leg.speed, s.speed-speedUp*sec);
      if(dist>1.f) {
        const Vec3  to    = level(d);
        const float have  = std::atan2(s.heading.z,s.heading.x);
        float       angle = std::atan2(to.z,to.x)-have;
        angle = std::remainder(angle,2.f*float(M_PI));
        // a ship may go out stern first: the slip of a yard faces either way
        const float rate = std::max(turnRate, 2.f*s.speed/std::max(dist,200.f))*sec;
        const float next = have + std::clamp(angle,-rate,rate);
        s.heading = Vec3(std::cos(next),0,std::sin(next));
        }
      const float step = std::min(s.speed*sec,dist);
      const Vec3  go   = level(s.heading);
      const float rise = dist>1.f ? d.y*std::min(step/dist,1.f) : d.y;
      s.pos      += Vec3(go.x*step, rise, go.z*step);
      s.traveled += step;
      if(dist>1.f)
        tilt = std::clamp(std::atan2(d.y,dist),-maxTilt,maxTilt)*(Vec3::dotProduct(go,level(d))>0 ? 1.f : -1.f);
      if(dist<=arrived) {
        s.pos.y = leg.to.y;
        s.route.erase(s.route.begin());
        }
      }
    else if(s.speed>0) {
      // no way left: it runs out, unless it lies on land
      s.speed = s.afloat ? std::max(0.f, s.speed-60.f*sec) : 0.f;
      const Vec3 go = level(s.heading);
      s.pos      += go*(s.speed*sec);
      s.traveled += s.speed*sec;
      }
    if(!s.launching)
      s.tilt += std::clamp(tilt-s.tilt, -0.1f*sec, 0.1f*sec);
    const bool wasAfloat = s.afloat;
    if(!s.launching && s.route.empty() && !wasAfloat && s.tilt==0 && s.pos==column(before,3))
      continue; // on land and still
    placeShip(s);
    moveShip(s,before);
    }
  }

bool ModWorld::shipNew(std::string_view id, const Place& at) {
  const auto* point = world.findPoint(at.point,false);
  Matrix4x4   m;
  if(!transformAt(at,false,m))
    return false;
  if(findShip(id)!=nullptr)
    return shipMove(id,at);
  Ship s;
  s.id  = upperName(id);
  s.pos = column(m,3);
  float water = 0;
  if(waterAt(s.pos,water))
    s.pos.y = water+float(at.up);
  const float a = std::atan2(point->direction().x,point->direction().z) + float(at.yaw)*float(M_PI)/180.f;
  s.heading = Vec3(std::sin(a),0,std::cos(a));
  ships.push_back(std::move(s));
  placeShip(ships.back());
  return true;
  }

bool ModWorld::shipFromVob(std::string_view id, std::string_view visual, std::string_view point, int radius) {
  if(findShip(id)!=nullptr)
    return true;
  const auto* wp = world.findPoint(point,false);
  if(wp==nullptr) {
    Log::e("OG_ShipFromVob: way point not found: ",point);
    return false;
    }
  Matrix4x4 m;
  if(!world.setVobsAt(visual,wp->position(),float(radius),false,&m)) {
    Log::e("OG_ShipFromVob: no ",visual," within ",radius," of ",point);
    return false;
    }
  Ship s;
  s.id          = upperName(id);
  s.pos         = column(m,3);
  s.heading     = level(column(m,0));
  s.takenVisual = visual;
  s.takenAt     = s.pos;
  placeShip(s);
  Part p;
  p.name   = "FRAME";
  p.visual = visual;
  p.local.identity();
  if(buildPart(s,p))
    s.parts.push_back(std::move(p));
  ships.push_back(std::move(s));
  return true;
  }

bool ModWorld::shipMove(std::string_view id, const Place& at) {
  auto*       s     = findShip(id);
  const auto* point = world.findPoint(at.point,false);
  Matrix4x4   m;
  if(s==nullptr || !transformAt(at,false,m))
    return false;
  const Matrix4x4 before = s->transform;
  s->pos = column(m,3);
  float water = 0;
  if(waterAt(s->pos,water))
    s->pos.y = water+float(at.up);
  const float a = std::atan2(point->direction().x,point->direction().z) + float(at.yaw)*float(M_PI)/180.f;
  s->heading = Vec3(std::sin(a),0,std::cos(a));
  s->tilt      = 0;
  s->speed     = 0;
  s->launching = false;
  s->route.clear();
  placeShip(*s);
  moveShip(*s,before);
  return true;
  }

void ModWorld::shipRemove(std::string_view id) {
  auto* s = findShip(id);
  if(s==nullptr)
    return;
  if(!s->takenVisual.empty())
    world.setVobsAt(s->takenVisual,s->takenAt,100.f,true);
  if(s->hasSlip)
    removeObject(s->id+"_SLIP");
  std::erase_if(ships, [s](const Ship& i) { return &i==s; });
  }

bool ModWorld::shipPart(std::string_view id, std::string_view part, std::string_view visual, int forward, int up,
                        int right, int yaw) {
  auto* s = findShip(id);
  if(s==nullptr)
    return false;
  Part p;
  p.name   = upperName(part);
  p.visual = visual;
  p.local.identity();
  p.local.translate(Vec3(float(forward),float(up),float(-right)));
  p.local.rotateOY(float(yaw));
  if(!buildPart(*s,p))
    return false;
  std::erase_if(s->parts, [&p](const Part& i) { return i.name==p.name; });
  s->parts.push_back(std::move(p));
  return true;
  }

void ModWorld::shipPartRemove(std::string_view id, std::string_view part) {
  const auto n = upperName(part);
  if(auto* s = findShip(id))
    std::erase_if(s->parts, [&n](const Part& i) { return i.name==n; });
  }

bool ModWorld::shipPut(std::string_view id, Npc& npc, int forward, int up, int right, int yaw) {
  auto* s = findShip(id);
  if(s==nullptr)
    return false;
  const Vec3 h = level(column(s->transform,0));
  npc.clearAiQueue();
  npc.setPosition(toWorld(s->transform,Vec3(float(forward),float(up),float(-right))));
  npc.setDirection(std::atan2(h.z,h.x)*180.f/float(M_PI) + float(yaw));
  if(!npc.isPlayer() && !holdsOnBoard(npc)) {
    npc.setHeld(true);
    held.push_back(&npc);
    }
  return true;
  }

bool ModWorld::holdsOnBoard(const Npc& npc) const {
  return std::find(held.begin(), held.end(), &npc)!=held.end();
  }

void ModWorld::shipRelease(Npc& npc) {
  npc.setHeld(false);
  std::erase(held,&npc);
  }

bool ModWorld::shipAboard(std::string_view id, const Npc& npc) const {
  auto* s = findShip(id);
  return s!=nullptr && onDeck(*s,npc.position());
  }

void ModWorld::shipSail(std::string_view id, const Vec3& to, int speed) {
  if(auto* s = findShip(id))
    s->route.push_back({to, float(std::clamp(speed,20,2000))});
  }

void ModWorld::shipStop(std::string_view id) {
  if(auto* s = findShip(id))
    s->route.clear();
  }

bool ModWorld::shipSlip(std::string_view id, const Vec3& lip, const Vec3& foot) {
  auto* s = findShip(id);
  if(s==nullptr)
    return false;
  const Vec3  dir  = level(foot-lip);
  const float run  = std::sqrt((foot.x-lip.x)*(foot.x-lip.x)+(foot.z-lip.z)*(foot.z-lip.z));
  const float at   = Vec3::dotProduct(s->pos-lip,dir);
  if(at>=0 || run<100 || foot.y>=lip.y) {
    Log::e("OG_ShipSlip: the ship has to lie before the lip, and the foot below it");
    return false;
    }
  // the rails begin under the stern of the ship where it lies
  const int back = int(-at)+700, rise = int(lip.y-(s->pos.y-ShipLaunch::KeelDepth));
  Object o;
  o.id     = s->id+"_SLIP";
  o.visual = "OG_SHIP_SLIP_"+std::to_string(back)+"_"+std::to_string(rise)+"_"+std::to_string(int(run))+"_"+
             std::to_string(int(lip.y-foot.y))+".3DS";
  o.flags  = Solid;
  o.transform = frame(dir,Vec3(0,1,0),Vec3(-dir.z,0,dir.x),lip);
  removeObject(o.id);
  if(!build(o))
    return false;
  objects.push_back(std::move(o));
  s->lip     = lip;
  s->foot    = foot;
  s->hasSlip = true;
  return true;
  }

bool ModWorld::shipLaunch(std::string_view id, int speed) {
  auto* s = findShip(id);
  if(s==nullptr || !s->hasSlip || s->launching)
    return false;
  const Vec3 dir  = level(s->foot-s->lip);
  const Vec3 side = Vec3(-dir.z,0,dir.x);
  auto&      sl   = s->slip;
  sl.from   = std::min(-1.f, Vec3::dotProduct(s->pos-s->lip,dir));
  sl.keel   = s->pos.y-ShipLaunch::KeelDepth;
  sl.lip    = s->lip.y;
  sl.foot   = s->foot.y;
  sl.length = std::sqrt((s->foot.x-s->lip.x)*(s->foot.x-s->lip.x)+(s->foot.z-s->lip.z)*(s->foot.z-s->lip.z));
  if(!waterAt(s->foot,sl.water)) {
    Log::e("OG_ShipLaunch: no water at the foot of the slip");
    return false;
    }
  s->at        = sl.from;
  s->aside     = Vec3::dotProduct(s->pos-s->lip,side);
  s->ran       = 0;
  s->speed     = 0;
  s->maxSpeed  = float(std::clamp(speed,50,1000));
  s->splashed  = false;
  s->launching = true;
  return true;
  }

void ModWorld::breakBox(const Box& b, bool animate, int* count) {
  std::vector<Vob*> found;
  world.adoptVobs(b.lo,b.hi);
  world.forEachVob([&](Vob& v) {
    const auto name = v.visualName();
    if(!(FileExt::hasExt(name,"3DS") || FileExt::hasExt(name,"ASC") || FileExt::hasExt(name,"MDS") || FileExt::hasExt(name,"MRM")))
      return;
    const Vec3 p = v.position();
    if(p.x<b.lo.x || p.y<b.lo.y || p.z<b.lo.z || p.x>b.hi.x || p.y>b.hi.y || p.z>b.hi.z)
      return;
    // what a ship has taken over is hidden already, and comes back with it
    for(auto& s:ships)
      if(!s.takenVisual.empty() && (s.takenAt-p).quadLength()<100.f*100.f)
        return;
    found.push_back(&v);
    });
  if(count!=nullptr)
    *count = int(found.size());
  const float middle = (b.lo.z+b.hi.z)*0.5f, middleX = (b.lo.x+b.hi.x)*0.5f;
  const bool  alongX = (b.hi.x-b.lo.x)>=(b.hi.z-b.lo.z);
  for(auto* v:found) {
    if(!animate) {
      v->setVobVisual(false,false);
      continue;
      }
    const Vec3 p = v->position();
    burst("PFX_DUST",p+Vec3(0,40,0));
    world.addSound(WorldSound::T_3D,"PILLAR_CRASH",p,0,false);
    if(!v->canTopple()) {
      // a moored boat: it goes down where it lies
      burst("PFX_WATERSPLASH",p+Vec3(0,40,0));
      v->setVobVisual(false,false);
      continue;
      }
    v->setVobVisual(true,false); // nothing stands in the way while it falls
    Topple t;
    t.vob  = v;
    t.from = v->transform();
    // away from the middle of the way that is cleared
    const float out = alongX ? p.z-middle : p.x-middleX;
    t.axis = alongX ? Vec3(out<0 ? -1.f : 1.f,0,0) : Vec3(0,0,out<0 ? 1.f : -1.f);
    toppling.push_back(t);
    }
  }

void ModWorld::tickTopple(float sec) {
  for(auto& t:toppling) {
    t.t += sec;
    const float k    = std::min(t.t/toppleTime, 1.f);
    const Vec3  base = column(t.from,3);
    Matrix4x4   m;
    m.identity();
    m.translate(base-Vec3(0,60.f*k*k,0));
    m.rotate(80.f*k*k, t.axis.x, t.axis.y, t.axis.z);
    m.translate(Vec3(-base.x,-base.y,-base.z));
    m.mul(t.from);
    t.vob->moveTo(m);
    if(k>=1.f) {
      burst("PFX_DUST",base);
      t.vob->setVobVisual(false,false);
      }
    }
  std::erase_if(toppling, [](const Topple& t) { return t.t>=toppleTime; });
  }

int ModWorld::vobsBreak(const Vec3& a, const Vec3& b) {
  Box box = {Vec3(std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)),
             Vec3(std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z))};
  int ret = 0;
  breakBox(box,true,&ret);
  broken.push_back(box);
  return ret;
  }

bool ModWorld::shipSailing(std::string_view id) const {
  auto* s = findShip(id);
  return s!=nullptr && (s->launching || !s->route.empty());
  }

int ModWorld::shipTraveled(std::string_view id) const {
  auto* s = findShip(id);
  return s==nullptr ? 0 : int(s->traveled);
  }

void ModWorld::saveShips(Serialize& fout) const {
  fout.write(uint32_t(ships.size()));
  for(auto& s:ships) {
    fout.write(s.id, s.pos, s.heading, s.speed, s.tilt, s.traveled, s.takenVisual, s.takenAt);
    fout.write(s.lip, s.foot, uint8_t(s.hasSlip), uint8_t(s.launching), uint8_t(s.splashed));
    fout.write(s.slip.from, s.slip.keel, s.slip.lip, s.slip.length, s.slip.foot, s.slip.water);
    fout.write(s.at, s.aside, s.ran, s.maxSpeed);
    fout.write(uint32_t(s.route.size()));
    for(auto& l:s.route)
      fout.write(l.to, l.speed);
    fout.write(uint32_t(s.parts.size()));
    for(auto& p:s.parts)
      fout.write(p.name, p.visual, p.local);
    }
  fout.write(uint32_t(held.size()));
  for(auto* n:held)
    fout.write(static_cast<const Npc*>(n));
  fout.write(uint32_t(broken.size()));
  for(auto& b:broken)
    fout.write(b.lo, b.hi);
  }

void ModWorld::loadShips(Serialize& fin) {
  uint32_t sz = 0;
  fin.read(sz);
  ships.resize(sz);
  for(auto& s:ships) {
    fin.read(s.id, s.pos, s.heading, s.speed, s.tilt, s.traveled, s.takenVisual, s.takenAt);
    uint8_t hasSlip = 0, launching = 0, splashed = 0;
    fin.read(s.lip, s.foot, hasSlip, launching, splashed);
    fin.read(s.slip.from, s.slip.keel, s.slip.lip, s.slip.length, s.slip.foot, s.slip.water);
    fin.read(s.at, s.aside, s.ran, s.maxSpeed);
    s.hasSlip   = hasSlip!=0;
    s.launching = launching!=0;
    s.splashed  = splashed!=0;
    uint32_t count = 0;
    fin.read(count);
    s.route.resize(count);
    for(auto& l:s.route)
      fin.read(l.to, l.speed);
    if(!s.takenVisual.empty())
      world.setVobsAt(s.takenVisual,s.takenAt,100.f,false);
    placeShip(s);
    fin.read(count);
    for(uint32_t i=0; i<count; ++i) {
      Part p;
      fin.read(p.name, p.visual, p.local);
      if(buildPart(s,p))
        s.parts.push_back(std::move(p));
      }
    }
  fin.read(sz);
  for(uint32_t i=0; i<sz; ++i) {
    const Npc* npc = nullptr;
    fin.read(npc);
    if(npc==nullptr)
      continue;
    auto* n = const_cast<Npc*>(npc);
    n->setHeld(true);
    held.push_back(n);
    }
  fin.read(sz);
  broken.resize(sz);
  for(auto& b:broken) {
    fin.read(b.lo, b.hi);
    breakBox(b,false,nullptr);
    }
  }
