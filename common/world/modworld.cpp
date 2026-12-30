#include "modworld.h"

#include "game/weather.h"

#include <Tempest/Log>

#include <algorithm>
#include <cctype>
#include <cmath>

#include <zenkit/vobs/Light.hh>

#include "game/serialize.h"
#include "physics/dynamicworld.h"
#include "utils/fileext.h"
#include "world/objects/npc.h"
#include "world/objects/vob.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static const uint64_t lookEvery = 500;  // ms
static const float    arriveAt  = 150;  // cm, over ground
static const float    strayed   = 800;  // cm: a member that had arrived and is this far off walks back

static std::string upperCase(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

static zenkit::VisualType visualType(std::string_view visual) {
  if(FileExt::hasExt(visual,"3DS") || FileExt::hasExt(visual,"MRM"))
    return zenkit::VisualType::MULTI_RESOLUTION_MESH;
  if(FileExt::hasExt(visual,"MDS") || FileExt::hasExt(visual,"MDL") || FileExt::hasExt(visual,"ASC"))
    return zenkit::VisualType::MODEL;
  if(FileExt::hasExt(visual,"MMS"))
    return zenkit::VisualType::MORPH_MESH;
  if(FileExt::hasExt(visual,"PFX"))
    return zenkit::VisualType::PARTICLE_EFFECT;
  return zenkit::VisualType::UNKNOWN;
  }

static void place(zenkit::VirtualObject& data, const Matrix4x4& transform) {
  data.position = {transform.at(3,0),transform.at(3,1),transform.at(3,2)};
  for(size_t c=0; c<3; ++c)
    data.rotation.columns[c] = {transform.at(int(c),0),transform.at(int(c),1),transform.at(int(c),2)};
  }

static std::shared_ptr<zenkit::VLight> lightData(const Matrix4x4& transform, float range, uint32_t rgb, bool flicker) {
  auto l = std::make_shared<zenkit::VLight>();
  l->type       = zenkit::VirtualObjectType::zCVobLight;
  l->light_type = zenkit::LightType::POINT;
  l->range      = range;
  l->color      = {uint8_t(rgb>>16), uint8_t(rgb>>8), uint8_t(rgb), 255};
  l->on         = true;
  l->is_static  = false;
  if(flicker) {
    // a light that changes its color and is more red than blue is a flame to the renderer
    for(float k:{1.f, 0.82f, 0.94f, 0.75f, 0.9f})
      l->color_animation_list.push_back({uint8_t(float(l->color.r)*k), uint8_t(float(l->color.g)*k),
                                         uint8_t(float(l->color.b)*k), 255});
    l->color_animation_fps    = 8;
    l->color_animation_smooth = true;
    }
  else {
    l->color_animation_list.push_back(l->color);
    }
  place(*l,transform);
  return l;
  }

ModWorld::ModWorld(World& world) : world(world) {
  }

ModWorld::~ModWorld() {
  }

bool ModWorld::empty() const {
  return objects.empty() && groups.empty() && hidden.empty() && torches.empty() && timers.list.empty() && weather<0 &&
         ships.empty() && held.empty() && broken.empty();
  }

bool ModWorld::transformAt(const Place& at, bool onGround, Matrix4x4& out) const {
  const auto* point = world.findPoint(at.point,false);
  if(point==nullptr) {
    Log::e("OG: way point not found: ",at.point);
    return false;
    }
  Vec3 dir = point->direction();
  dir.y = 0;
  if(dir.quadLength()<0.001f)
    dir = Vec3(0,0,1);
  dir = Vec3::normalize(dir);
  const Vec3 right(dir.z,0,-dir.x);
  Vec3 pos = point->position() + right*float(at.right) + dir*float(at.forward) + Vec3(0,float(at.up),0);
  if(onGround) {
    const auto hit = world.physic()->landRay(pos+Vec3(0,200,0));
    if(hit.hasCol)
      pos.y = hit.v.y + float(at.up);
    }
  out.identity();
  out.translate(pos);
  out.rotateOY(float(std::atan2(dir.x,dir.z)*180.0/M_PI) + float(at.yaw));
  return true;
  }

bool ModWorld::build(Object& o) {
  if(o.visual.empty()) {
    o.vob = Vob::load(nullptr,world,*lightData(o.transform,o.range,o.color,o.flicker),Vob::Scripted);
    return o.vob!=nullptr;
    }
  zenkit::VirtualObject data;
  data.type        = zenkit::VirtualObjectType::zCVob;
  data.show_visual = true;
  data.cd_dynamic  = (o.flags&Solid)!=0;
  data.visual      = std::make_shared<zenkit::VisualMesh>();
  data.visual->name = o.visual;
  data.visual->type = visualType(o.visual);
  if(data.visual->type==zenkit::VisualType::UNKNOWN) {
    Log::e("OG: unsupported visual: ",o.visual);
    return false;
    }
  if(o.range>0) {
    Matrix4x4 up = o.transform;
    up.set(3,1,up.at(3,1)+60.f); // the light above the logs, not between them
    data.children.push_back(lightData(up,o.range,o.color,o.flicker));
    }
  place(data,o.transform);
  o.vob = Vob::load(nullptr,world,data,Vob::Scripted);
  return o.vob!=nullptr;
  }

bool ModWorld::addObject(std::string_view id, std::string_view visual, const Place& at, uint8_t flags) {
  Object o;
  o.id     = upperCase(id);
  o.visual = visual;
  o.flags  = flags;
  if(visual.empty() || !transformAt(at,(flags&OnGround)!=0,o.transform) || !build(o))
    return false;
  objects.push_back(std::move(o));
  if(flags&BlockWay)
    updateWayBlocks();
  return true;
  }

bool ModWorld::addObjectAt(std::string_view id, std::string_view visual, const Vec3& at, int yaw, uint8_t flags) {
  Object o;
  o.id     = upperCase(id);
  o.visual = visual;
  o.flags  = flags;
  Vec3 pos = at;
  if(flags&OnGround) {
    const auto hit = world.physic()->landRay(pos+Vec3(0,200,0));
    if(hit.hasCol)
      pos.y = hit.v.y;
    }
  o.transform.identity();
  o.transform.translate(pos);
  o.transform.rotateOY(float(yaw));
  if(visual.empty() || !build(o))
    return false;
  objects.push_back(std::move(o));
  if(flags&BlockWay)
    updateWayBlocks();
  return true;
  }

static Vec3 facing(int yaw) {
  const double a = double(yaw)*M_PI/180.0;
  return Vec3(float(std::sin(a)),0,float(std::cos(a)));
  }

bool ModWorld::wayAdd(std::string_view name, const Vec3& at, int yaw, bool spot) {
  auto* net = world.wayNet();
  if(net==nullptr)
    return false;
  const auto* p = spot ? net->addSpot(at,facing(yaw),name) : net->addWayPoint(at,facing(yaw),name);
  if(p==nullptr)
    Log::e("OG: the name of a point is empty or taken: ",name);
  return p!=nullptr;
  }

bool ModWorld::wayRemove(std::string_view name) {
  auto* net = world.wayNet();
  return net!=nullptr && net->removePoint(name);
  }

bool ModWorld::wayLink(std::string_view a, std::string_view b, bool on) {
  auto* net = world.wayNet();
  if(net==nullptr)
    return false;
  return on ? net->connect(a,b) : net->disconnect(a,b);
  }

bool ModWorld::addLight(std::string_view id, const Place& at, int range, uint32_t rgb) {
  Object o;
  o.id    = upperCase(id);
  o.range = float(std::clamp(range,50,5000));
  o.color = rgb;
  if(!transformAt(at,false,o.transform) || !build(o))
    return false;
  objects.push_back(std::move(o));
  return true;
  }

bool ModWorld::startFire(std::string_view id, const Place& at, int size) {
  if(size<=0)
    return false;
  // offsets (right, up, forward) of the flames of a fire of this size, cm
  struct Part { const char* visual; int right, up, forward; float range; };
  static const Part small [] = {{"FIRE.PFX",0,0,0,450}, {"FIRE_SMOKE.PFX",0,40,0,0}};
  static const Part medium[] = {{"FIRE_HOT.PFX",0,0,0,800}, {"FIRE.PFX",70,0,40,0}, {"FIRE.PFX",-60,0,-30,0},
                                {"FIRE_SMOKE.PFX",0,80,0,0}, {"FIRE_SPARKS.PFX",0,40,0,0}};
  static const Part large [] = {{"FIRE_HOT.PFX",0,0,0,1400}, {"FIRE_HOT.PFX",160,0,60,0}, {"FIRE_HOT.PFX",-150,0,-50,0},
                                {"FIRE.PFX",60,0,-140,0}, {"FIRE.PFX",-70,0,150,0}, {"FIRE_SMOKE.PFX",0,120,0,0},
                                {"FIRE_SMOKE.PFX",100,220,0,0}, {"LIGHTSMOKE.PFX",0,300,0,0}, {"FIRE_SPARKS.PFX",0,80,0,0}};
  const Part* begin = size==1 ? small : (size==2 ? medium : large);
  const Part* end   = size==1 ? std::end(small) : (size==2 ? std::end(medium) : std::end(large));
  bool ret = false;
  for(auto* p=begin; p!=end; ++p) {
    Object o;
    o.id      = upperCase(id);
    o.visual  = p->visual;
    o.range   = p->range;
    o.color   = 0xFF9632;
    o.flicker = true;
    Place to = at;
    to.right   += p->right;
    to.up      += p->up;
    to.forward += p->forward;
    if(!transformAt(to,false,o.transform) || !build(o))
      continue;
    objects.push_back(std::move(o));
    ret = true;
    }
  return ret;
  }

void ModWorld::removeObject(std::string_view id) {
  const auto name = upperCase(id);
  if(std::erase_if(objects, [&name](const Object& o) { return o.id==name; })>0)
    updateWayBlocks();
  }

bool ModWorld::hasObject(std::string_view id) const {
  const auto name = upperCase(id);
  return std::any_of(objects.begin(), objects.end(), [&name](const Object& o) { return o.id==name; });
  }

void ModWorld::forEachBody(const std::function<void(const std::string&, const Matrix4x4&, const std::vector<BodyPart>&)>& f) const {
  std::vector<BodyPart> parts;
  for(auto& s:ships) {
    parts.clear();
    for(auto& p:s.parts)
      parts.push_back(BodyPart{p.visual,p.local});
    f("S "+s.id, s.transform, parts);
    }
  Matrix4x4 id;
  id.identity();
  for(auto& o:objects) {
    if(o.visual.empty() || (o.flags&Solid)==0)
      continue;
    parts.assign(1, BodyPart{o.visual,id});
    f("O "+o.id, o.transform, parts);
    }
  }

void ModWorld::updateWayBlocks() {
  std::vector<std::pair<Vec3,float>> blocks;
  for(auto& o:objects) {
    if((o.flags&BlockWay)==0)
      continue;
    float r = 100;
    if(auto* mesh = Resources::loadMesh(o.visual)) {
      const auto s = mesh->bbox()[1]-mesh->bbox()[0];
      r = std::clamp(std::max(s.x,s.z)*0.5f, 50.f, 600.f);
      }
    blocks.emplace_back(Vec3(o.transform.at(3,0),o.transform.at(3,1),o.transform.at(3,2)), r);
    }
  world.setWayBlocks(std::move(blocks));
  }

bool ModWorld::showVob(std::string_view name, bool show, bool solid) {
  const auto n = upperCase(name);
  // the parts the level editor put together share this name; their walls are in the mesh of the level anyway
  if(n=="LEVEL-VOB" || world.setVobTreeVisual(n,show,solid)==0) {
    Log::e("OG_VobShow: no vob of the level is named ",n);
    return false;
    }
  std::erase_if(hidden, [&n](const Hidden& h) { return h.name==n; });
  hidden.push_back({n,show,solid});
  return true;
  }

void ModWorld::setWeather(int kind) {
  weather      = std::clamp(kind,-1,5);
  weatherUntil = 0;
  applyWeather();
  }

void ModWorld::setRain(bool rain, int hours) {
  // no duration is given by scenes that stop the rain at once
  setWeather(rain ? Weather::Rain : Weather::Clear);
  weatherUntil = uint64_t(world.time().toInt()) + uint64_t(std::max(1,hours))*60u*60u*1000u;
  }

void ModWorld::applyWeather() {
  world.setScriptedWeather(weather);
  }

void ModWorld::setTorch(Npc& npc, bool use) {
  std::erase(torches,&npc);
  if(use)
    torches.push_back(&npc);
  npc.setTorch(use);
  }

bool ModWorld::holdsTorch(const Npc& npc) const {
  return std::find(torches.begin(), torches.end(), &npc)!=torches.end();
  }

ModWorld::Group* ModWorld::findGroup(std::string_view name) {
  const auto n = upperCase(name);
  for(auto& g:groups)
    if(g.name==n)
      return &g;
  return nullptr;
  }

const ModWorld::Group* ModWorld::findGroup(std::string_view name) const {
  return const_cast<ModWorld*>(this)->findGroup(name);
  }

bool ModWorld::isAlive(const Npc* npc) const {
  // a removed character is no longer known to the world
  return npc!=nullptr && world.npcId(npc)!=uint32_t(-1) && !npc->isDead();
  }

bool ModWorld::addMember(std::string_view group, Npc& npc) {
  auto* g = findGroup(group);
  if(g==nullptr) {
    groups.push_back({upperCase(group),0,{}});
    g = &groups.back();
    }
  for(auto& m:g->members)
    if(m.npc==&npc)
      return true;
  g->members.push_back({&npc,nullptr,false});
  ++g->total;
  return true;
  }

bool ModWorld::spawn(std::string_view group, size_t instance, std::string_view at, std::string_view goal) {
  if(world.findPoint(at,false)==nullptr) {
    Log::e("OG_GroupSpawn: way point not found: ",at);
    return false;
    }
  auto* npc = world.script().insertNpc(instance,at);
  if(npc==nullptr || world.npcId(npc)==uint32_t(-1))
    return false;
  addMember(group,*npc);
  if(!goal.empty()) {
    const auto* wp = world.findPoint(goal,false);
    if(wp==nullptr)
      Log::e("OG_GroupSpawn: way point not found: ",goal);
    for(auto& m:findGroup(group)->members)
      if(m.npc==npc)
        m.goal = wp;
    }
  return true;
  }

void ModWorld::march(std::string_view group, std::string_view goal) {
  auto* g = findGroup(group);
  if(g==nullptr)
    return;
  const WayPoint* wp = nullptr;
  if(!goal.empty()) {
    wp = world.findPoint(goal,false);
    if(wp==nullptr) {
      Log::e("OG_GroupMarch: way point not found: ",goal);
      return;
      }
    }
  for(auto& m:g->members) {
    m.goal    = wp;
    m.arrived = false;
    }
  }

int ModWorld::alive(std::string_view group) const {
  int ret = 0;
  if(auto* g = findGroup(group))
    for(auto& m:g->members)
      ret += isAlive(m.npc) ? 1 : 0;
  return ret;
  }

int ModWorld::size(std::string_view group) const {
  auto* g = findGroup(group);
  return g==nullptr ? 0 : int(g->total);
  }

int ModWorld::near(std::string_view group, std::string_view point, int radius) const {
  const auto* wp = world.findPoint(point,false);
  auto*       g  = findGroup(group);
  if(wp==nullptr || g==nullptr)
    return 0;
  int ret = 0;
  for(auto& m:g->members)
    if(isAlive(m.npc) && (m.npc->position()-wp->position()).quadLength()<=float(radius)*float(radius))
      ++ret;
  return ret;
  }

void ModWorld::removeGroup(std::string_view group, bool removeNpc) {
  auto* g = findGroup(group);
  if(g==nullptr)
    return;
  if(removeNpc)
    for(auto& m:g->members)
      if(isAlive(m.npc) && !m.npc->isPlayer()) {
        std::erase(torches,m.npc);
        world.removeNpc(*m.npc);
        }
  std::erase_if(groups, [g](const Group& i) { return &i==g; });
  }

void ModWorld::walk(Member& m) {
  if(m.goal==nullptr || !isAlive(m.npc))
    return;
  auto& npc = *m.npc;
  // fighting and talking come first; the order stands and is taken up again
  if(npc.isPlayer() || npc.isDown() || npc.isTalk() || world.script().isAttackOrQueued(npc))
    return;
  const Vec3  d    = m.goal->position()-npc.position();
  const float dist = std::sqrt(d.x*d.x+d.z*d.z);
  if(dist<arriveAt && std::abs(d.y)<300.f)
    m.arrived = true;
  if(m.arrived && dist<strayed)
    return;
  m.arrived = false;
  if(npc.isWalkingTo(*m.goal))
    return;
  npc.clearAiQueue();
  npc.aiPush(AiQueue::aiSetWalkMode(WalkBit::WM_Run));
  npc.aiPush(AiQueue::aiGoToPoint(*m.goal));
  }

void ModWorld::tick(uint64_t dt) {
  if(weatherUntil!=0 && uint64_t(world.time().toInt())>=weatherUntil) {
    weather      = -1;
    weatherUntil = 0;
    }
  // the sky is the one of the session: a world without a wish of its own takes back that of another
  applyWeather();
  if(empty())
    return;
  look += dt;
  if(look>=lookEvery) {
    look = 0;
    for(auto& g:groups)
      for(auto& m:g.members)
        walk(m);
    for(auto* n:torches)
      if(isAlive(n) && !n->isDown() && !n->isUsingTorch())
        n->setTorch(true);
    }
  // last: a script may change everything above
  for(auto& name:timers.advance(dt))
    world.script().callTimer(name);
  }

void ModWorld::save(Serialize& fout) const {
  if(empty())
    return;
  fout.setEntry("worlds/",world.name(),"/modApi");
  // version 4 adds the end of the weather, only written when there is one
  fout.write(uint32_t(weatherUntil!=0 ? 4 : 3), int32_t(weather));
  if(weatherUntil!=0)
    fout.write(weatherUntil);

  fout.write(uint32_t(objects.size()));
  for(auto& o:objects)
    fout.write(o.id, o.visual, o.transform, o.flags, o.range, o.color, uint8_t(o.flicker));

  fout.write(uint32_t(groups.size()));
  for(auto& g:groups) {
    fout.write(g.name, g.total, uint32_t(g.members.size()));
    for(auto& m:g.members)
      fout.write(m.npc, std::string(m.goal==nullptr ? "" : m.goal->name), uint8_t(m.arrived));
    }

  fout.write(uint32_t(hidden.size()));
  for(auto& h:hidden)
    fout.write(h.name, uint8_t(h.show), uint8_t(h.solid));

  fout.write(uint32_t(torches.size()));
  for(auto* n:torches)
    fout.write(static_cast<const Npc*>(n));

  fout.write(uint32_t(timers.list.size()));
  for(auto& t:timers.list)
    fout.write(t.name, t.left, t.period);
  saveShips(fout);
  }

void ModWorld::load(Serialize& fin) {
  objects.clear();
  groups.clear();
  hidden.clear();
  torches.clear();
  timers.list.clear();
  ships.clear();
  broken.clear();
  toppling.clear();
  for(auto* n:held)
    n->setHeld(false);
  held.clear();
  weather      = -1;
  weatherUntil = 0;
  if(!fin.setEntry("worlds/",world.name(),"/modApi")) {
    applyWeather();
    return;
    }
  uint32_t version = 0;
  int32_t  kind    = -1;
  fin.read(version, kind);
  if(version!=1 && version!=3 && version!=4)
    return;
  weather = kind;
  if(version==4)
    fin.read(weatherUntil);

  uint32_t sz = 0;
  fin.read(sz);
  for(uint32_t i=0; i<sz; ++i) {
    Object  o;
    uint8_t flicker = 0;
    fin.read(o.id, o.visual, o.transform, o.flags, o.range, o.color, flicker);
    o.flicker = flicker!=0;
    if(build(o))
      objects.push_back(std::move(o));
    }

  fin.read(sz);
  groups.resize(sz);
  for(auto& g:groups) {
    uint32_t count = 0;
    fin.read(g.name, g.total, count);
    g.members.resize(count);
    for(auto& m:g.members) {
      const Npc*  npc = nullptr;
      std::string goal;
      uint8_t     arrived = 0;
      fin.read(npc, goal, arrived);
      m.npc     = const_cast<Npc*>(npc);
      m.goal    = goal.empty() ? nullptr : world.findPoint(goal,false);
      m.arrived = arrived!=0;
      }
    }

  fin.read(sz);
  hidden.resize(sz);
  for(auto& h:hidden) {
    uint8_t show = 0, solid = 0;
    fin.read(h.name, show, solid);
    h.show  = show!=0;
    h.solid = solid!=0;
    world.setVobTreeVisual(h.name,h.show,h.solid);
    }

  fin.read(sz);
  for(uint32_t i=0; i<sz; ++i) {
    const Npc* npc = nullptr;
    fin.read(npc);
    if(npc!=nullptr)
      torches.push_back(const_cast<Npc*>(npc));
    }

  fin.read(sz);
  timers.list.resize(sz);
  for(auto& t:timers.list)
    fin.read(t.name, t.left, t.period);

  if(version>=3)
    loadShips(fin);
  updateWayBlocks();
  applyWeather();
  }
