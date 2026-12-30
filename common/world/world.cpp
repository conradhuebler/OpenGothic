#include "game/aimscatter.h"
#include "world.h"

#include "world/objects/sound.h"
#include "graphics/skyvisjob.h"

#include "world/segment.h"
#include "world/worldstream.h"
#include "world/objects/interactive.h"
#include "worlddata.h"
#include "utils/saveloadprofile.h"
#include "world/objects/vob.h"

#include <functional>
#include <future>
#include <cctype>
#include <stdexcept>
#include <cmath>
#include <cassert>

#include <Tempest/Log>
#include <Tempest/Painter>

#include "graphics/mesh/submesh/packedmesh.h"
#include "physics/physicmeshshape.h"
#include "graphics/mesh/protomesh.h"
#include "graphics/visualfx.h"
#include "graphics/windowglass.h"
#include "world/objects/globalfx.h"
#include "world/objects/npc.h"
#include "world/objects/item.h"
#include "world/objects/interactive.h"
#include "world/triggers/abstracttrigger.h"
#include "world/triggers/cscamera.h"
#include "game/globaleffects.h"
#include "game/serialize.h"
#include "utils/string_frm.h"
#include "gothic.h"
#include "camera.h"
#include <random>
#include "focus.h"
#include "resources.h"

const char* materialTag(ItemMaterial src) {
  switch(src) {
    case ItemMaterial::MAT_WOOD:
      return "WO";
    case ItemMaterial::MAT_STONE:
      return "ST";
    case ItemMaterial::MAT_METAL:
      return "ME";
    case ItemMaterial::MAT_LEATHER:
      return "LE";
    case ItemMaterial::MAT_CLAY:
      return "CL";
    case ItemMaterial::MAT_GLAS:
      return "GL";
    case ItemMaterial::MAT_COUNT:
      return "UD";
    }
  return "UD";
  }

const char* materialTag(zenkit::MaterialGroup src) {
  switch(src) {
    case zenkit::MaterialGroup::UNDEFINED:
    case zenkit::MaterialGroup::NONE:
      return "UD";
    case zenkit::MaterialGroup::METAL:
      return "ME";
    case zenkit::MaterialGroup::STONE:
      return "ST";
    case zenkit::MaterialGroup::WOOD:
      return "WO";
    case zenkit::MaterialGroup::EARTH:
      return "EA";
    case zenkit::MaterialGroup::WATER:
      return "WA";
    case zenkit::MaterialGroup::SNOW:
      return "SA"; // sand?
    }
  return "UD";
  }

// Static meshes of the level's vobs, so their CPU work can run in parallel before the vobs are created
static std::vector<std::string> vobMeshes(const zenkit::World& world) {
  std::vector<std::string> ret;
  std::vector<const zenkit::VirtualObject*> stack;
  for(auto& vob:world.world_vobs)
    stack.push_back(vob.get());
  while(!stack.empty()) {
    auto* vob = stack.back();
    stack.pop_back();
    for(auto& child:vob->children)
      stack.push_back(child.get());
    // Items come from the save or the scripts, not from the level
    if(vob->visual==nullptr || vob->type==zenkit::VirtualObjectType::oCItem)
      continue;
    if(vob->visual->type==zenkit::VisualType::MESH || vob->visual->type==zenkit::VisualType::MULTI_RESOLUTION_MESH)
      ret.emplace_back(vob->visual->name);
    }
  return ret;
  }

std::shared_ptr<const SkyVis> World::skyVis() const {
  return skyLight!=nullptr ? skyLight->result() : nullptr;
  }

static std::string upperName(std::string_view name) {
  std::string ret(name);
  for(char& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

World::World(GameSession& game, std::string_view file, bool startup, std::function<void(int)> loadProgress)
  :wname(std::move(file)), game(game), wsound(game,*this), wobj(*this) {
  if(Resources::vdfsIndex().find(wname)==nullptr) {
    Tempest::Log::e("unable to open Zen-file: \"",wname,"\"");
    return;
    }

  SaveLoadProfile::Timer time("load/world-build-total");
  try {
    const auto data = Resources::loadWorld(wname, version().game==1 ? zenkit::GameVersion::GOTHIC_1
                                                                  : zenkit::GameVersion::GOTHIC_2);
    const auto& world = data->world;
    roof    = data->roof;
    vobIdCached = data->vobIdCached;
    skyLight = data->skyVis;
    meadow  = data->meadow;
    topView = data->map;
    windows = data->windows;
    time.step("load/static-world-data");

    std::unique_ptr<Backdrop> distant;
    if(world.world_bsp_tree.mode!=zenkit::BspTreeType::INDOOR) {
      std::vector<float> walked;
      if(world.way_net!=nullptr)
        for(auto& p:world.way_net->points) {
          walked.push_back(p->position.x);
          walked.push_back(p->position.z);
          }
      // and every 5 m of the ways between them
      if(world.way_net!=nullptr)
        for(auto& e:world.way_net->edges) {
          const auto a = e.first->position, b = e.second->position;
          const int  n = int(std::hypot(b.x-a.x, b.z-a.z)/500.f);
          for(int i=1; i<=n; ++i) {
            walked.push_back(a.x + (b.x-a.x)*float(i)/float(n+1));
            walked.push_back(a.z + (b.z-a.z)*float(i)/float(n+1));
            }
          }
      distant = Backdrop::make(wname, std::shared_ptr<const zenkit::Mesh>(data,&world.world_mesh),
                               data->coast->reachesEdge(), std::move(walked), data->landEdit, false, &data->farLands);
      }
    // Built beside the rest of the loading, so it is there with the world; switched on later, it comes while playing.
    // Started before anything else of the world: it takes the longest
    const bool lands = Gothic::settingsGetI("PATCHES","distantLands")!=0 && Gothic::settingsGetI("PATCHES","farView")>0;
    if(distant!=nullptr)
      distant->setKeepBuilt(data->retained);
    if(auto* land = distant.get(); land!=nullptr && (Gothic::settingsGetI("PATCHES","farView")>0 || Gothic::settingsGetI("PATCHES","openSea")!=0))
      land->start(lands ? std::clamp(Gothic::settingsGetI("PATCHES","distantLandsDetail"),0,1) : -1,
                  Gothic::settingsGetI("PATCHES","distantLandsBarrier")!=0);
    time.step("load/backdrop-make-and-start");

    loadProgress(20);
    auto wdynamicFut = std::async(std::launch::async, [&]() {
      Workers::setThreadName("Loading: BVH thread");
      SaveLoadProfile::Timer time("load/collision-instance");
      return std::unique_ptr<DynamicWorld>(new DynamicWorld(this,data->landscape));
      });
    // [PATCHES] realWindowsMode 1: the drawn level gets openings, which takes the rays of the collision first
    const bool openings = windows!=nullptr && Gothic::settingsGetI("PATCHES","realWindows")!=0 &&
                          Gothic::settingsGetI("PATCHES","realWindowsMode")==1;
    auto wviewFut = std::async(openings ? std::launch::deferred : std::launch::async, [&]() {
      if(openings && holes!=nullptr && !holes->holes.empty()) {
        SaveLoadProfile::Timer time("load/visual-build-openings");
        PackedMesh cut(holes->cut(world.world_mesh),PackedMesh::PK_VisualLnd);
        Resources::appendRim(cut, world.world_mesh, world.way_net.get(), data->rim);
        return std::unique_ptr<WorldView>(new WorldView(cut, wname, data->coast, data->roof.get(), data->falls, data->hull));
        }
      Workers::setThreadName("Loading: PackedMesh thread");
      SaveLoadProfile::Timer time("load/visual-build-parallel");
      return std::unique_ptr<WorldView>(new WorldView(*data->visual, wname, data->coast, data->roof.get(), data->falls, data->hull));
      });
    auto meshesFut = std::async(std::launch::async, [&]() {
      Workers::setThreadName("Loading: mesh thread");
      SaveLoadProfile::Timer time("load/mesh-prepare-parallel");
      Resources::prepareMeshes(vobMeshes(world));
      });

    loadProgress(30);

    {
      bsp.nodes             = world.world_bsp_tree.nodes;
      bsp.sectors           = world.world_bsp_tree.sectors;
      bsp.leaf_node_indices = world.world_bsp_tree.leaf_node_indices;
      bsp.sectorsData.resize(bsp.sectors.size());
    }
    loadProgress(50);

    wdynamic = wdynamicFut.get();
    time.step("load/wait-collision");
    windows = WindowGlass::fixSides(*this, windows);
    if(openings && windows!=nullptr)
      holes = WindowGlass::findHoles(*this, *windows, world.world_mesh);

    time.step("load/windows-sides-and-holes");
    wview = wviewFut.get();
    time.step("load/wait-visual");
    wview->setBackdrop(std::move(distant));
    loadProgress(60);
    meshesFut.get();
    time.step("load/wait-meshes");
    loadProgress(70);

    globFx.reset(new GlobalEffects(*this));
    wmatrix.reset(new WayMatrix(this, *world.way_net));
    time.step("load/waypoints");
    // a large level: plants and decoration exist only around the viewer (docs/seamless-world.md)
    const auto box = wview->bbox();
    if(WorldStream::isWanted(wname,world,std::max(box.second.x-box.first.x, box.second.z-box.first.z)))
      wstream.reset(new WorldStream(*this));
    wstreamCollects = wstream!=nullptr;
    for(auto& vob:world.world_vobs) {
      if(!takeForStream(vob))
        wobj.addRoot(vob,startup);
      }
    wstreamCollects = false;
    if(wstream!=nullptr && wstream->isEmpty())
      wstream.reset(); // a large level without anything to stream stays as it was
    if(wstream!=nullptr) {
      wstream->build();
      wview->setStreamed(true);
      }
    Resources::dropPreparedMeshes();

    time.step("load/vobs");
    wmatrix->buildIndex();
    time.step("load/waypoint-index");
    if(Gothic::settingsGetI("ENGINE","waterCurrent")!=0) {
      wflow.reset(new WaterFlow(world.world_mesh));
      if(wflow->isEmpty())
        wflow.reset();
      }
    time.step("load/water-flow");
    if(auto* land = wview->backdrop()) {
      land->load();
      applyNearLand();
      time.step("load/distant-lands");
      }
    loadProgress(100);
    }
  catch(...) {
    Tempest::Log::e("unable to load landscape mesh");
    throw;
    }
  }

World::~World() {
  }

// [PATCHES] distantLandsBarrier: land of a neighbour near the ways is drawn like the level and has a wall before it.
// Nothing of it is saved. Main thread, or the loading one while nothing runs yet
void World::applyNearLand() {
  auto* land = wview!=nullptr ? wview->backdrop() : nullptr;
  if(land==nullptr)
    return;
  auto near = land->takeNearLand();
  if(near==nullptr)
    return;
  barrierWall = DynamicWorld::Item();
  barrierShape.reset();
  barrierTrees.clear();
  barrierLand = MeshObjects::Mesh();
  if(barrierProto!=nullptr) {
    Resources::device().waitIdle();
    barrierProto.reset();
    }
  // An object, not a second landscape: the renderer draws all landscape from the buffers of one mesh
  if(!near->land.polygons.material_indices.empty()) {
    barrierProto.reset(new ProtoMesh(PackedMesh(near->land,PackedMesh::PK_Visual), nullptr, "BARRIER"));
    barrierLand = wview->addStaticView(barrierProto.get(),true);
    Tempest::Matrix4x4 m;
    m.identity();
    barrierLand.setObjMatrix(m);
    }
  for(auto& o:near->objects) {
    // a tree stands with its foot on the ground it had; one that hangs on something not shown is left out
    const auto* proto = Resources::loadMesh(o.visual);
    if(proto==nullptr || std::fabs(o.pos[1]+proto->bbox()[0].y-o.ground)>400.f)
      continue;
    auto tree = wview->addStaticView(proto,true);
    tree.setObjMatrix(Tempest::Matrix4x4(o.rot[0], o.rot[3], o.rot[6], o.pos[0],
                                         o.rot[1], o.rot[4], o.rot[7], o.pos[1],
                                         o.rot[2], o.rot[5], o.rot[8], o.pos[2],
                                         0,        0,        0,        1));
    barrierTrees.push_back(std::move(tree));
    }
  if(!near->wall.polygons.material_indices.empty()) {
    barrierShape.reset(PhysicMeshShape::load(PackedMesh(near->wall,PackedMesh::PK_Physic)));
    if(barrierShape!=nullptr) {
      Tempest::Matrix4x4 m;
      m.identity();
      barrierWall = wdynamic->addStaticObj(barrierShape.get(),m);
      }
    }
  // OG_BARRIER_TEST: rays and spheres through every tenth piece of the wall, from both sides, as the game casts them
  if(std::getenv("OG_BARRIER_TEST")!=nullptr && !near->line.empty()) {
    size_t all = 0, rays = 0, sweeps = 0;
    for(size_t i=0; i+3<near->line.size(); i+=40) {
      const float* s  = &near->line[i];
      const float  dx = s[2]-s[0], dz = s[3]-s[1], l = std::hypot(dx,dz);
      if(l<10.f)
        continue;
      for(float side:{-1.f,1.f}) {
        const Tempest::Vec3 mid((s[0]+s[2])*0.5f, land->seaLevel()+100.f, (s[1]+s[3])*0.5f);
        const Tempest::Vec3 n(-dz/l*side, 0, dx/l*side);
        ++all;
        if(wdynamic->ray(mid+n*800.f, mid-n*800.f).hasCol)
          ++rays;
        if(wdynamic->sweep(mid+n*800.f, mid-n*800.f, 40.f).hasCol)
          ++sweeps;
        }
      }
    Tempest::Log::i("barrier test: of ", all, " tries across the wall ", rays, " rays and ", sweeps, " spheres were stopped; ",
                    barrierTrees.size(), " trees");
    }
  }

void World::createPlayer(std::string_view cls) {
  size_t id = script().findSymbolIndex(cls);
  if(id==size_t(-1))
    return;
  std::string_view waypoint = wmatrix->startPoint().name;
  if(auto at = Gothic::inst().defaultStartPoint(); !at.empty()) {
    if(findPoint(at,false)!=nullptr)
      waypoint = at; else
      Tempest::Log::e("STARTPOINT of the mod not found: ",at);
    }
  auto             npc      = std::make_unique<Npc>(*this, id, waypoint, NpcProcessPolicy::Player);
  npcPlayer = wobj.insertPlayer(std::move(npc), waypoint);
  game.script()->setInstanceNPC("HERO",*npcPlayer);
  }

void World::insertPlayer(std::unique_ptr<Npc> &&npc, std::string_view waypoint) {
  if(npc==nullptr)
    return;
  npcPlayer = wobj.insertPlayer(std::move(npc),waypoint);
  game.script()->setInstanceNPC("HERO",*npcPlayer);
  }

void World::setPlayer(Npc* npc) {
  endControl();
  if(npc==nullptr)
    return;
  npcPlayer->setProcessPolicy(NpcProcessPolicy::AiNormal);
  if(!npcPlayer->isDead()) {
    npcPlayer->resumeAiRoutine();
    }
  
  npc->setProcessPolicy(NpcProcessPolicy::Player);
  npc->clearState(true);
  npc->clearAiQueue();

  for(size_t i=0;i<PERC_Count;++i)
    npc->setPerceptionDisable(PercType(i));
  
  npcPlayer = npc;
  }

bool World::startControl(Npc& caster, Npc& target) {
  if(npcControlCaster!=nullptr || player()!=&caster || &caster==&target || caster.isDown() || target.isDown() ||
     !target.isHuman() || target.isImmortal() || caster.qDistTo(target)>4000.f*4000.f)
    return false;

  target.setInteraction(nullptr,true);
  target.clearState(true);
  target.clearAiQueue();
  target.clearSpeed();
  target.stopAnim("");
  target.setAnim(Npc::Anim::Idle);
  // ZS_Controlled_End owns the recovery animation, dropped equipment and retaliation.
  target.startState(script().findSymbolIndex("ZS_CONTROLLED"), "");
  caster.clearState(true);
  caster.clearAiQueue();
  caster.clearSpeed();
  caster.setProcessPolicy(NpcProcessPolicy::AiNormal);
  caster.startState(script().findSymbolIndex("ZS_PC_CONTROLLING"), "");

  npcControlCaster = &caster;
  controlCasterHp  = caster.attribute(ATR_HITPOINTS);
  target.setProcessPolicy(NpcProcessPolicy::Player);
  npcPlayer = &target;
  assert(isControlling(caster) && isControlled(target) && !caster.isPlayer() && target.isPlayer());
  return true;
  }

void World::endControl() {
  if(npcControlCaster==nullptr)
    return;
  Npc& caster = *npcControlCaster;
  Npc& target = *npcPlayer;
  if(controlRangeWarning)
    if(auto* fx = Gothic::inst().loadVisualFx("CONTROL_LEAVERANGEFX"))
      target.stopEffect(*fx);
  npcControlCaster = nullptr;
  controlRangeWarning = false;
  npcPlayer = &caster;
  caster.setProcessPolicy(NpcProcessPolicy::Player);
  target.setProcessPolicy(NpcProcessPolicy::AiNormal);
  target.clearSpeed();
  if(!caster.isDown()) {
    if(caster.isInState(script().findSymbolIndex("ZS_PC_CONTROLLING")))
      caster.clearState(false);
    caster.stopAnim("");
    caster.setAnim(Npc::Anim::Idle);
    }
  if(!target.isDown()) {
    target.clearAiQueue();
    target.setTarget(&caster);
    target.clearState(true);
    script().invokeState(&target,&caster,nullptr,script().findSymbolIndex("ZS_CONTROLLED_END"));
    }
  assert(caster.isPlayer() && !target.isPlayer());
  }

void World::postInit() {
  // NOTE: level inspector override player stats globaly
  // lvlInspector.reset(new Npc(*this,script().getSymbolIndex("PC_Levelinspektor"),""));

  // game.script()->inserNpc("Snapper",wmatrix->startPoint().name);
  }

void World::load(Serialize &fin) {
  npcControlCaster = nullptr;
  controlRangeWarning = false;
  fin.setContext(this);
  // before the characters: they name the points they stand at and walk to
  if(wmatrix!=nullptr)
    wmatrix->load(fin,wname);
  fin.setEntry("worlds/",wname,"/world");

  uint32_t sz=0;
  fin.read(sz);
  std::string tag;
  for(size_t i=0;i<sz;++i) {
    int32_t guild=GIL_NONE;
    fin.read(tag,guild);
    if(auto p = portalAt(tag))
      p->guild = guild;
    }

  SaveLoadProfile::Timer time("load/world-state-total");
  wobj.load(fin);
  time.step("load/state-objects");
  npcPlayer = wobj.findHero();
  modState.load(fin);
  globFx->load(fin);
  wsound.load(fin);
  fireVobs.load(fin);
  if(fin.setEntry("worlds/",wname,"/control")) {
    uint8_t version = 0;
    fin.read(version);
    if(version==1) {
      fin.read(npcControlCaster,controlCasterHp);
      if(npcPlayer==nullptr || npcControlCaster==npcPlayer)
        npcControlCaster = nullptr;
      }
    }
  }

void World::save(Serialize &fout) {
  fout.setContext(this);
  fout.setEntry("worlds/",wname,"/world");

  fout.write(uint32_t(bsp.sectorsData.size()));
  for(size_t i=0;i<bsp.sectorsData.size();++i) {
    fout.write(bsp.sectors[i].name,bsp.sectorsData[i].guild);
    }

  wobj.save(fout);
  modState.save(fout);
  if(wmatrix!=nullptr)
    wmatrix->save(fout,wname);
  globFx->save(fout);
  wsound.save(fout);
  fireVobs.save(fout);
  if(npcControlCaster!=nullptr) {
    fout.setEntry("worlds/",wname,"/control");
    fout.write(uint8_t(1),npcControlCaster,controlCasterHp);
    }
  }

uint32_t World::npcId(const Npc *ptr) const {
  return wobj.npcId(ptr);
  }

Npc *World::npcById(uint32_t id) {
  if(id<wobj.npcCount())
    return &wobj.npc(id);
  return nullptr;
  }

void World::forEachPoint(const std::function<void(const WayPoint&)>& f) const {
  if(wmatrix!=nullptr)
    wmatrix->forEachPoint(f);
  }

uint32_t World::npcCount() const {
  return uint32_t(wobj.npcCount());
  }

uint32_t World::mobsiId(const Interactive* ptr) const {
  return wobj.mobsiId(ptr);
  }

Interactive* World::mobsiById(uint32_t id) {
  if(id<wobj.mobsiCount())
    return &wobj.mobsi(id);
  return nullptr;
  }

uint32_t World::itmId(const void *ptr) const {
  return wobj.itmId(ptr);
  }

Item *World::itmById(uint32_t id) {
  if(id<wobj.itmCount())
    return &wobj.itm(id);
  return nullptr;
  }

void World::runEffect(Effect&& e) {
  wobj.runEffect(std::move(e));
  }

void World::stopEffect(const VisualFx& root) {
  auto* vfx = &root;
  while(vfx!=nullptr) {
    globFx->stopEffect(*vfx);
    vfx = vfx->emFXCreate;
    }
  wobj.stopEffect(root);
  }

GlobalFx World::addGlobalEffect(std::string_view what, uint64_t len, const std::string* argv, size_t argc) {
  return globFx->startEffect(what,len,argv,argc);
  }

MeshObjects::Mesh World::addView(std::string_view visual) const {
  return addView(visual,0,0,0);
  }

MeshObjects::Mesh World::addView(std::string_view visual, int32_t headTex, int32_t teetTex, int32_t bodyColor) const {
  return view()->addView(visual,headTex,teetTex,bodyColor);
  }

MeshObjects::Mesh World::addView(const zenkit::IItem& itm) {
  return view()->addView(itm.visual,itm.material,0,itm.material);
  }

MeshObjects::Mesh World::addView(const ProtoMesh* visual) {
  return view()->addView(visual);
  }

MeshObjects::Mesh World::addAtachView(const ProtoMesh::Attach& visual, const int32_t version) {
  return view()->addAtachView(visual,version);
  }

MeshObjects::Mesh World::addStaticView(const ProtoMesh* visual, bool staticDraw) {
  return view()->addStaticView(visual,staticDraw);
  }

MeshObjects::Mesh World::addStaticView(std::string_view visual) {
  return view()->addStaticView(visual);
  }

MeshObjects::Mesh World::addDecalView(const zenkit::VisualDecal& decal) {
  return view()->addDecalView(decal);
  }

LightGroup::Light World::addLight(const zenkit::VLight& vob) {
  return view()->addLight(vob, tickCount());
  }

LightGroup::Light World::addLight(std::string_view preset) {
  return view()->addLight(preset, tickCount());
  }

PfxEmitter World::addPfxView(std::string_view visual) {
  return wview->addPfxView(Gothic::inst().loadParticleFx(visual));
  }

PfxEmitter World::addPfxView(const ParticleFx* effect) {
  return wview->addPfxView(effect);
  }

PfxEmitter World::addPfxView(const zenkit::VirtualObject& vob) {
  return wview->addPfxView(vob);
  }

void World::updateAnimation(uint64_t dt) {
  wobj.updateAnimation(dt);
  }

void World::resetPositionToTA() {
  wobj.resetPositionToTA(false);
  }

std::unique_ptr<Npc> World::takeHero() {
  endControl();
  return wobj.takeNpc(npcPlayer);
  }

Item* World::findItemByInstance(size_t instance, size_t n) {
  return wobj.findItemByInstance(instance,n);
  }

Npc *World::findNpcByInstance(size_t instance, size_t n) {
  return wobj.findNpcByInstance(instance,n);
  }

std::string_view World::roomAt(const Tempest::Vec3& p) {
  if(bsp.nodes.empty())
    return "";

  const auto* node=&bsp.nodes[0];

  while(true) {
    const auto v    = node->plane;
    float        sgn  = v.x*p.x + v.y*p.y + v.z*p.z - v.w;
    uint32_t     next = (sgn>0) ? uint32_t(node->front_index) : uint32_t(node->back_index);
    if(next>=bsp.nodes.size())
      break;

    node = &bsp.nodes[next];
    }

  if(node->bbox.min.x <= p.x && p.x <node->bbox.max.x &&
     node->bbox.min.y <= p.y && p.y <node->bbox.max.y &&
     node->bbox.min.z <= p.z && p.z <node->bbox.max.z) {
    return roomAt(*node);
    }

  return "";
  }

float World::windExposure(const Tempest::Vec3& at) {
  if(!roomAt(at).empty())
    return 0;
  if(roof==nullptr || roof->isEmpty())
    return 1;
  // a place next to a wall or under an eave gets a part of the wind
  static const float d = 150;
  float open = 0;
  for(auto& i:{Tempest::Vec3(0,0,0), Tempest::Vec3(d,0,0), Tempest::Vec3(-d,0,0), Tempest::Vec3(0,0,d), Tempest::Vec3(0,0,-d)})
    if(roof->heightAt(at.x+i.x, at.z+i.z) < at.y+d)
      open += 0.2f;
  return open;
  }

bool World::snowNear(const Tempest::Vec3& at, float reach) const {
  return roof!=nullptr && roof->snowNear(at,reach);
  }

auto World::lavaPlaces() const -> const std::vector<Tempest::Vec3>& {
  static const std::vector<Tempest::Vec3> none;
  return roof!=nullptr ? roof->lava : none;
  }

std::string_view World::roomAt(const zenkit::BspNode& node) {
  const std::string* ret=nullptr;
  size_t       count=0;
  auto         id = &node-bsp.nodes.data();(void)id;

  for(auto& i:bsp.sectors) {
    for(auto r:i.node_indices)
      if(r<bsp.leaf_node_indices.size()){
        size_t idx = bsp.leaf_node_indices[r];
        if(idx>=bsp.nodes.size())
          continue;
        if(&bsp.nodes[idx]==&node) {
          ret = &i.name;
          count++;
          }
        }
    }
  if(count==1) {
    // TODO: portals
    return *ret;
    }
  static std::string empty;
  return empty;
  }

World::BspSector* World::portalAt(std::string_view tag) {
  if(tag.empty())
    return nullptr;

  for(size_t i=0;i<bsp.sectors.size();++i)
    if(bsp.sectors[i].name==tag)
      return &bsp.sectorsData[i];
  return nullptr;
  }

void World::scaleTime(uint64_t& dt) {
  globFx->scaleTime(dt);
  }

void World::tick(uint64_t dt) {
  static bool doTicks=true;
  if(!doTicks)
    return;
  modState.tickShips(dt);
  applyNearLand();
  if(wstream!=nullptr)
    wstream->tick();
  wobj.tick(dt,dt);
  modState.tick(dt);
  fireVobs.tick(dt);
  if(npcControlCaster!=nullptr) {
    const float distance = npcControlCaster->qDistTo(*npcPlayer);
    if(npcControlCaster->isDown() || npcPlayer->isDown() ||
       npcControlCaster->attribute(ATR_HITPOINTS)<controlCasterHp || distance>=4000.f*4000.f) {
      endControl();
      } else {
      const bool warning = distance>=3500.f*3500.f;
      if(warning!=controlRangeWarning) {
        if(auto* fx = Gothic::inst().loadVisualFx("CONTROL_LEAVERANGEFX")) {
          if(warning)
            npcPlayer->startEffect(*npcPlayer,*fx); else
            npcPlayer->stopEffect(*fx);
          }
        controlRangeWarning = warning;
        }
      controlCasterHp = npcControlCaster->attribute(ATR_HITPOINTS);
      }
    }
  wdynamic->tick(dt);
  if(auto pl = player())
    wsound.tick(*pl);
  globFx->tick(dt);
  }

uint64_t World::tickCount() const {
  return game.tickCount();
  }

void World::setDayTime(int32_t h, int32_t min) {
  gtime now     = game.time();
  auto  day     = now.day();
  gtime dayTime = now.timeInDay();
  gtime next    = gtime(h,min);

  if(dayTime<=next){
    game.setTime(gtime(day,h,min));
    } else {
    game.setTime(gtime(day+1,h,min));
    }
  wobj.resetPositionToTA(true);
  }

gtime World::time() const {
  return game.time();
  }

// The night of the lights people make: torches, lanterns and camp fires, and the silence of the birds. The sky is
// light before the sun is up and long after it is down, so it begins [PATCHES] npcTorchDusk minutes after sunset and
// ends npcTorchDawn minutes before sunrise; the sun as in sky.cpp
bool World::isLampNight() const {
  const int  hours = std::clamp(Gothic::settingsGetI("PATCHES","dayLength"),8,16);
  const auto clock = time().timeInDay().toInt();
  const auto noon  = gtime(13,0).toInt(), half = gtime(hours,0).toInt()/2;
  const auto dawn  = gtime(0,std::clamp(Gothic::settingsGetI("PATCHES","npcTorchDawn"),0,240)).toInt();
  const auto dusk  = gtime(0,std::clamp(Gothic::settingsGetI("PATCHES","npcTorchDusk"),0,240)).toInt();
  return clock<noon-half-dawn || clock>=noon+half+dusk;
  }

Focus World::validateFocus(const Focus &def) {
  Focus ret = def;
  ret.npc         = wobj.validateNpc(ret.npc);
  ret.interactive = wobj.validateInteractive(ret.interactive);
  ret.item        = wobj.validateItem(ret.item);

  return ret;
  }

Focus World::findFocus(const Npc &pl, const Focus& def, bool unarmed) {
  auto  opt      = WorldObjects::NoFlg;
  auto  collAlgo = TARGET_COLLECT_FOCUS;
  auto  collType = TARGET_TYPE_ALL;
  auto& policy   = searchPolicy(pl,collAlgo,collType,opt,unarmed);

  WorldObjects::SearchOpt optNpc {policy.npc_range1, npcFocusRange(pl,policy.npc_range2,unarmed), policy.npc_azi, collAlgo, collType, opt};
  WorldObjects::SearchOpt optMob {policy.mob_range1,  policy.mob_range2,  policy.mob_azi,  collAlgo};
  if(bool(collType&TARGET_TYPE_MOB))
    optMob.collectType = collType;
  WorldObjects::SearchOpt optItm {policy.item_range1, policy.item_range2, policy.item_azi, collAlgo, collType};

  if(pl.isPlayer() && Gothic::settingsGetI("GAME","skipEmptyLoot")!=0) {
    // Nothing is left to do with an emptied body, whatever the hero holds
    optNpc.flags = WorldObjects::SearchFlg(optNpc.flags | WorldObjects::NoEmptyCorpse);
    // Armed focus must still reach unconscious NPCs for finishing moves and spell targets.
    if(unarmed || pl.weaponState()==WeaponState::NoWeapon)
      optNpc.flags = WorldObjects::SearchFlg(optNpc.flags | WorldObjects::NoEmptyLoot);
    }

  if(unarmed || pl.weaponState()==WeaponState::NoWeapon) {
    // used only for dialogs it seems
    optNpc.rangeMax = std::max(optNpc.rangeMax, policy.npc_longrange);
    }

  auto n     = policy.npc_prio <0 ? nullptr : wobj.findNpcNear    (pl,def.npc,        optNpc);
  auto it    = policy.item_prio<0 ? nullptr : wobj.findItem       (pl,def.item,       optItm);
  auto inter = policy.mob_prio <0 ? nullptr : wobj.findInteractive(pl,def.interactive,optMob);
  auto ws = unarmed ? WeaponState::NoWeapon : pl.weaponState();
  if(ws==WeaponState::Bow || ws==WeaponState::CBow) {
    optMob.flags = WorldObjects::SearchFlg(optMob.flags | WorldObjects::FcOverride | WorldObjects::NoRay);
    inter = wobj.findInteractive(pl,def.interactive,optMob);
    }

  if(policy.npc_prio>=policy.item_prio &&
     policy.npc_prio>=policy.mob_prio) {
    if(n)
      return Focus(*n);
    if(policy.item_prio>=policy.mob_prio && it)
      return Focus(*it);
    return inter ? Focus(*inter) : Focus();
    }

  if(policy.mob_prio>=policy.item_prio &&
     policy.mob_prio>=policy.npc_prio) {
    if(inter)
      return Focus(*inter);
    if(policy.npc_prio>=policy.item_prio && n)
      return Focus(*n);
    return it ? Focus(*it) : Focus();
    }

  if(policy.item_prio>=policy.mob_prio &&
     policy.item_prio>=policy.npc_prio) {
    if(it)
      return Focus(*it);
    if(policy.npc_prio>=policy.mob_prio && n)
      return Focus(*n);
    return inter ? Focus(*inter) : Focus();
    }

  return Focus();
  }

Focus World::findFocus(const Focus &def) {
  if(npcPlayer==nullptr || npcPlayer->interactive()!=nullptr)
    return Focus();
  return findFocus(*npcPlayer,def);
  }

bool World::testFocusNpc(Npc* def) {
  auto  opt      = WorldObjects::NoFlg;
  auto  collAlgo = TARGET_COLLECT_FOCUS;
  auto  collType = TARGET_TYPE_ALL;
  auto& policy   = searchPolicy(*npcPlayer,collAlgo,collType,opt);

  WorldObjects::SearchOpt optNpc{policy.npc_range1, npcFocusRange(*npcPlayer,policy.npc_range2), policy.npc_azi, collAlgo, collType, opt};
  return wobj.testFocusNpc(*npcPlayer,def,optNpc);
  }

Interactive *World::availableMob(const Npc &pl, std::string_view name) {
  return wobj.availableMob(pl,name);
  }

Interactive* World::findInteractive(const Npc& pl) {
  WorldObjects::SearchOpt optMvMob;
  optMvMob.rangeMax = 100;
  optMvMob.flags    = WorldObjects::SearchFlg::NoAngle;

  return wobj.findInteractive(pl,nullptr,optMvMob);
  }

void World::triggerEvent(const TriggerEvent &e) {
  wobj.triggerEvent(e);
  }

void World::execTriggerEvent(const TriggerEvent& e) {
  if(e.timeBarrier > this->tickCount()) {
    triggerEvent(std::move(e));
    return;
    }

  // An empty target names nobody. Without this it reached every unnamed vob: an empty entry in a trigger list of Velaya
  // (THORBENS_HAUS_EINRICHTEN) sent the hero to the dragon island, as the level change there has no name either.
  // [PATCHES] emptyTriggerIgnored=0 restores the old behaviour
  if(e.target.empty() && Gothic::settingsGetI("PATCHES","emptyTriggerIgnored")!=0)
    return;

  // every vob of that name gets it: a sound may be named like the trigger next to it
  bool emitted = wobj.execTriggerEvent(e);
  emitted |= wsound.execTriggerEvent(e);

  if(!emitted) {
    if(e.target=="EVT_LEFT_ROOM_01_TRAP_MOVER_FOR_DMG_MASTER" ||
       e.target=="EVT_LEFT_UP_01_TOGGLE_TRIGGER_01" ||
       e.target=="EVT_RIGHT_ROOM_01_SPAWN_ROT_02_SOUND" ||
       e.target=="NULL")
      return; // known problem on dragonisland.zen, skip for now
    Tempest::Log::d("unable to process trigger: \"",e.target,"\"");
    }
  }

void World::enableDefTrigger(AbstractTrigger& t) {
  wobj.enableDefTrigger(t);
  }

void World::enableTicks(AbstractTrigger& t) {
  wobj.enableTicks(t);
  }

void World::disableTicks(AbstractTrigger& t) {
  wobj.disableTicks(t);
  }

void World::setCurrentCs(CsCamera* cs) {
  wobj.setCurrentCs(cs);
  }

CsCamera* World::currentCs() const {
  return wobj.currentCs();
  }

bool World::isCutsceneLock() const {
  // CoM replaces the check of the global cutscene in oCAIHuman::Moving with ISINCAMERA: the player does not move while a camera
  // of a cutscene runs, whatever the vob of the camera says
  if(script().dmaInCamera())
    return true;
  // CoM: while the commands of a scene hold the hero (he walks to a way point, plays an animation) the player does nothing
  if(npcPlayer!=nullptr && script().hasDma() && npcPlayer->isScriptDriven())
    return true;
  if(auto cs = wobj.currentCs())
    return !cs->isPlayerMovable();
  // CoM: the final boards of the end of the game
  return script().dmaInFinalBoards();
  }

void World::enableCollizionZone(CollisionZone& z) {
  wobj.enableCollizionZone(z);
  }

void World::disableCollizionZone(CollisionZone& z) {
  wobj.disableCollizionZone(z);
  }

void World::triggerChangeWorld(std::string_view world, std::string_view wayPoint) {
  if(Gothic::settingsGetI("PATCHES","noLevelChange")!=0) {
    // the trigger fires as long as somebody stands in it
    static uint64_t said = 0;
    const auto now = tickCount();
    if(said==0 || now<said || now-said>4000) {
      said = now;
      Tempest::Log::i("level change to ",world," refused: [PATCHES] noLevelChange");
      Gothic::inst().onPrint("Der Weg ist versperrt.");
      }
    return;
    }
  game.changeWorld(world,wayPoint);
  }

void World::setMobRoutine(gtime time, std::string_view scheme, int32_t state) {
  wobj.setMobRoutine(time,scheme,state);
  }

void World::marchInteractives(DbgPainter &p) const {
  wobj.marchInteractives(p);
  }

void World::marchPoints(DbgPainter& p) const {
  wmatrix->marchPoints(p);
  }

void World::marchCsCameras(DbgPainter& p) const {
  wobj.marchCsCameras(p);
  }

void World::drawVobBoxNpcNear(DbgPainter& p) const {
  wobj.drawVobBoxNpcNear(p);
  }

AiOuputPipe *World::openDlgOuput(Npc &player, Npc &npc) {
  return game.openDlgOuput(player,npc);
  }

void World::aiOutputSound(Npc &player, std::string_view msg) {
  wsound.aiOutput(player.position(),msg);
  }

bool World::isInDialog() const {
  return game.isInDialog();
  }

bool World::isTargeted(Npc& npc) {
  return wobj.isTargeted(npc);
  }

Npc *World::addNpc(std::string_view name, std::string_view at) {
  size_t id = script().findSymbolIndex(name);
  if(id==size_t(-1))
    return nullptr;
  return wobj.addNpc(id,at);
  }

Npc *World::addNpc(size_t npcInstance, std::string_view at) {
  return wobj.addNpc(npcInstance,at);
  }

Npc* World::addNpc(size_t npcInstance, const Tempest::Vec3& at) {
  return wobj.addNpc(npcInstance,at);
  }

void World::addRespawn(Npc& npc, size_t npcInstance, std::string_view at, int32_t delayHours) {
  wobj.addRespawn(npc,npcInstance,at,delayHours);
  }

void World::removeNpc(Npc& npc) {
  return wobj.removeNpc(npc);
  }

Item *World::addItem(size_t itemInstance, std::string_view at) {
  return wobj.addItem(itemInstance,at);
  }

Vob* World::addObject(std::string_view visual, std::string_view at) {
  const auto* point = findPoint(at,false);
  if(point==nullptr) {
    Tempest::Log::e("Wld_InsertObject: spawn point not found: ",at);
    return nullptr;
    }
  Tempest::Matrix4x4 transform;
  transform.identity();
  transform.translate(point->position());
  const auto dir = point->direction();
  transform.rotateOY(float(std::atan2(dir.x,dir.z)*180.0/M_PI));
  return wobj.addScriptObject(visual,transform);
  }

Item* World::addItem(const zenkit::VItem& vob) {
  return wobj.addItem(vob);
  }

Item* World::addItem(size_t itemInstance, const Tempest::Vec3& pos) {
  return wobj.addItem(itemInstance, pos);
  }

Item* World::addItemDyn(size_t itemInstance, const Tempest::Matrix4x4& pos, size_t owner) {
  return wobj.addItemDyn(itemInstance, pos, owner);
  }

std::unique_ptr<Item> World::takeItem(Item &it) {
  return wobj.takeItem(it);
  }

void World::removeItem(Item& it) {
  wobj.removeItem(it);
  }

size_t World::hasItems(std::string_view tag, size_t itemCls) {
  return wobj.hasItems(tag,itemCls);
  }

Bullet& World::shootSpell(const Item &itm, const Npc &npc, const Npc *target) {
  Tempest::Vec3   dir     = {1.f,0.f,0.f};
  auto            pos     = npc.collosionCenter();
  const VisualFx* vfx     = script().spellVfx(itm.spellId());
  float           tgRange = vfx==nullptr ? 0 : vfx->emTrjTargetRange;

  if(target!=nullptr) {
    auto tgPos = target->collosionCenter();
    if(vfx!=nullptr && !vfx->emTrjOriginNode.empty()) {
      pos = npc.mapBone(vfx->emTrjOriginNode);
      }
    if(vfx!=nullptr && !vfx->emTrjTargetNode.empty()) {
      tgPos = target->mapBone(vfx->emTrjTargetNode);
      }
    dir = tgPos-pos;
    } else {
    float a = npc.rotationRad();
    dir.x = std::cos(a);
    dir.z = std::sin(a);
    pos  = npc.mapWeaponBone();
    }

  auto& b = wobj.shootBullet(itm, pos, dir, tgRange, DynamicWorld::spellSpeed);
  b.setTarget(target);
  return b;
  }

auto World::freeAimPoint() const -> std::optional<FreeAim> {
  auto camera = Gothic::inst().camera();
  if(camera==nullptr || npcPlayer==nullptr)
    return std::nullopt;

  auto inv = camera->viewProj();
  inv.inverse();
  Tempest::Vec3 eye = {0,0,0}, fwd = {0,0,0.5f};
  inv.project(eye);
  inv.project(fwd);
  fwd -= eye;
  if(fwd.length()<=0.f)
    return std::nullopt;
  fwd /= fwd.length();

  // Start abreast of the hero, so that nothing behind him is hit. Measured along the ground: the distance to the hero
  // taken along a view that looks down would start well in front of him and leave out what is close.
  const auto  hero = npcPlayer->centerPosition()-eye;
  const float flat = fwd.x*fwd.x + fwd.z*fwd.z;
  const float t    = flat>0.01f ? (hero.x*fwd.x + hero.z*fwd.z)/flat : hero.length();
  const auto  from = eye + fwd*std::max(0.f,t);
  const auto to   = from + fwd*5000.f;
  const auto hit  = physic()->rayNpc(from,to,npcPlayer);
  FreeAim ret;
  ret.point = hit.hasCol ? hit.v : to;
  ret.npc   = hit.npcHit;
  if(hit.npcHit!=nullptr)
    ret.point = from + fwd*std::max(0.f, Tempest::Vec3::dotProduct(hit.npcHit->centerPosition()-from, fwd));
  ret.eye      = eye;
  ret.forward  = fwd;
  ret.right    = Tempest::Vec3::normalize(Tempest::Vec3::crossProduct(fwd, Tempest::Vec3(0,1,0)));
  ret.up       = Tempest::Vec3::crossProduct(ret.right, fwd);
  ret.distance = (ret.point-eye).length();
  return ret;
  }

float World::freeAimSpread() const {
  if(npcPlayer==nullptr || !game.script()->freeAim() || game.script()->dmaFreeAim())
    return 0;
  const auto* weapon = npcPlayer->inventory().activeWeapon();
  const auto  talent = weapon!=nullptr && weapon->isCrossbow() ? TALENT_CROSSBOW : TALENT_BOW;
  const float skill  = float(std::clamp<int>(npcPlayer->handle().hitchance[talent],0,100))/100.f;
  const float scale  = float(std::clamp(Gothic::settingsGetI("PATCHES","aimSpread"),0,300))/100.f;
  const float deg = AimScatter::circleDegrees(skill);
  return std::tan(std::min(deg*scale, 20.f)*float(M_PI)/180.f);
  }

Bullet& World::shootBullet(const Item &itm, const Npc &npc, const Npc *target, const Interactive* inter) {
  Tempest::Vec3 dir = {1.f,0.f,0.f};
  auto          pos = npc.mapWeaponBone();

  const bool freeAim = npc.isPlayer() && game.script()->freeAim();
  if(const auto aim = freeAim ? freeAimPoint() : std::nullopt) {
    // The steps of GFA_SetupProjectile: scatter, recoil, gravity
    // Without the configuration of a mod the talent is the accuracy, as in the defaults of Gothic Free Aim
    const auto* weapon = npcPlayer->inventory().activeWeapon();
    const auto  talent = weapon!=nullptr && weapon->isCrossbow() ? TALENT_CROSSBOW : TALENT_BOW;
    int drawForce = 100, accuracy = std::clamp<int>(npcPlayer->handle().hitchance[talent],1,100), recoil = 0;
    game.script()->dmaFreeAimShot(*npcPlayer, drawForce, accuracy, recoil);

    const float hitDistance = (aim->point-npc.centerPosition()).length();
    float       distance    = aim->distance;
    if(game.script()->dmaFreeAim()) {
      if(hitDistance<140.f) // GFA_MIN_AIM_DIST
        distance += 140.f;
      } else {
      // The arrow leaves from the bow, beside the view: a point further out would lead it past what is close. Only a
      // point the bow has already reached is moved ahead, so that the arrow does not fly backwards.
      const float ahead = Tempest::Vec3::dotProduct(aim->eye + aim->forward*distance - pos, aim->forward);
      if(ahead<30.f)
        distance += 30.f-ahead;
      }

    // Uniform over a disc whose radius grows as the accuracy sinks; 50 cm is what still hits
    const float a       = float(accuracy)/100.f;
    const float minDist = game.script()->dmaFreeAimMinDistance();
    const float scale   = hitDistance<minDist ? 1.f + (hitDistance/minDist)*(a-1.f) : a;
    const float radius  = 50.f/std::sqrt(std::max(0.01f,scale));
    static std::minstd_rand rnd{std::random_device{}()};
    std::uniform_real_distribution<float> uniform(0.f,1.f);
    float       dev     = std::sqrt(uniform(rnd))*radius;
    const float phi     = uniform(rnd)*2.f*float(M_PI);
    const float minDev  = 10.f + (1.f-a)*40.f;
    if(dev>75.f)
      dev = 75.f;
    else if(dev<50.f && dev>minDev)
      dev = minDev;
    float side = dev*std::cos(phi), height = dev*std::sin(phi);
    if(!game.script()->dmaFreeAim()) {
      // without a mod: normally distributed, the circle drawn around the crosshair is two sigma
      const float sigma = std::atan(freeAimSpread())/AimScatter::CircleSigmas;
      const auto  off   = AimScatter::sample(sigma,rnd);
      side   = std::tan(off.x)*distance;
      height = std::tan(off.y)*distance;
      }
    const auto target = aim->eye + aim->right*side + aim->up*height + aim->forward*distance;

    auto& b = wobj.shootBullet(itm, pos, target-pos, 0, DynamicWorld::bulletSpeed);
    // no gravity on the first part of the flight, little afterwards; more of it for a weak draw
    b.setBallistics(float(std::max(2,drawForce*2)), drawForce<25 ? 0.45f : 0.15f);
    b.setAimed();
    if(recoil>0) {
      if(auto camera = Gothic::inst().camera())
        camera->onRotateMouse(Tempest::PointF(-15.f*float(recoil)/100.f, 0.f)); // GFA_MAX_RECOIL
      }
    return b;
    }

  if(target!=nullptr) {
    dir = target->collosionCenter() - pos;

    float lxz   = std::sqrt(dir.x*dir.x+0*0+dir.z*dir.z);
    float speed = DynamicWorld::bulletSpeed;
    float t     = lxz/speed;

    dir/=t;
    dir.y += 0.5f*DynamicWorld::gravity*t;
    } else
  if(inter!=nullptr) {
    auto  tgPos = inter->position();
    dir = tgPos-pos;

    float lxz   = std::sqrt(dir.x*dir.x+0*0+dir.z*dir.z);
    float speed = DynamicWorld::bulletSpeed;
    float t     = lxz/speed;

    dir/=t;
    dir.y += 0.5f*DynamicWorld::gravity*t;
    } else {
    float a = npc.rotationRad();
    dir.x = std::cos(a);
    dir.z = std::sin(a);
    }

  auto& b = wobj.shootBullet(itm, pos, dir, 0, DynamicWorld::bulletSpeed);
  b.setTarget(target);
  return b;
  }

void World::sendPassivePerc(Npc &self, Npc &other, int32_t perc) {
  wobj.sendPassivePerc(self,other,nullptr,nullptr,perc);
  }

void World::sendPassivePerc(Npc& self, Npc& other, Npc& victim, int32_t perc) {
  wobj.sendPassivePerc(self,other,&victim,nullptr,perc);
  }

void World::sendPassivePerc(Npc& self, Npc& other, Npc& victim, Item& item, int32_t perc) {
  wobj.sendPassivePerc(self,other,&victim,&item,perc);
  }

void World::sendPassivePerc(Npc &self, Npc &other, Item& item, int32_t perc) {
  wobj.sendPassivePerc(self,other,nullptr,&item,perc);
  }

void World::sendImmediatePerc(Npc& self, Npc& other, Npc& victim, int32_t perc) {
  wobj.sendImmediatePerc(self,other,victim,nullptr,perc);
  }

void World::sendImmediatePerc(Npc& self, Npc& other, Npc& victim, Item& item, int32_t perc) {
  wobj.sendImmediatePerc(self,other,victim,&item,perc);
  }

void World::addWeaponHitEffect(Npc& src, const Bullet* srcArrow, Npc& reciver) {
  auto p0 = src.centerPosition();
  auto p1 = reciver.centerPosition();

  Tempest::Matrix4x4 pos;
  pos.identity();
  pos.translate((p0+p1)*0.5f);

  const char* armor = "FL";
  if(auto a = reciver.currentArmor()) {
    auto m = ItemMaterial(a->handle().material);
    // NOTE: in vanilla only those sfx are defined for armor
    if(m==ItemMaterial::MAT_METAL || m==ItemMaterial::MAT_WOOD)
      armor = materialTag(m);
    }

  if(srcArrow!=nullptr && !srcArrow->isSpell()) {
    auto m = ItemMaterial(srcArrow->itemMaterial());
    addHitEffect(materialTag(m),armor,"IAM",pos);
    return;
    }

  if(auto w = src.inventory().activeWeapon()) {
    auto m = ItemMaterial(w->handle().material);
    addHitEffect(materialTag(m),armor,"IAM",pos);
    return;
    }

  if(src.isMonster())
    addHitEffect("JA",armor,"MAM",pos); else
    addHitEffect("FI",armor,"MAM",pos);
  }

void World::addLandHitEffect(ItemMaterial src, zenkit::MaterialGroup reciver, const Tempest::Matrix4x4& pos, float volumeMul) {
  // IHI - item hits item
  // IHL - Item hits Level
  addHitEffect(materialTag(src),materialTag(reciver),"IHL",pos,volumeMul);
  }

void World::addWeaponBlkEffect(ItemMaterial src, ItemMaterial reciver, const Tempest::Matrix4x4& pos) {
  // IAI - item attacks item
  addHitEffect(materialTag(src),materialTag(reciver),"IAI",pos);
  }

void World::addHitEffect(std::string_view src, std::string_view dst, std::string_view scheme, const Tempest::Matrix4x4& pos, float volumeMul) {
  Tempest::Vec3 pos3;
  pos.project(pos3);

  string_frm sound("CS_",scheme,'_',src,'_',dst);
  addSound(WorldSound::T_Regular, sound, pos3, 2500.f, false, volumeMul);

  string_frm buf("CPFX_",scheme,'_',src,'_',dst);
  if(Gothic::inst().loadParticleFx(buf,true)==nullptr) {
    if(dst=="ME")
      buf = string_frm("CPFX_",scheme,"_METAL");
    else if(dst=="WO")
      buf = string_frm("CPFX_",scheme,"_WOOD");
    else if(dst=="ST")
      buf = string_frm("CPFX_",scheme,"_STONE");
    else
      return;
    }
  if(Gothic::inst().loadParticleFx(buf,true)==nullptr)
    return;

  Effect e(addPfxView(buf), "");
  e.setObjMatrix(pos);
  e.setActive(true);
  runEffect(std::move(e));
  }

bool World::isInSfxRange(const Tempest::Vec3& pos) const {
  return wsound.isInListenerRange(pos,WorldSound::talkRange);
  }

bool World::canSeeSoundSource(const Tempest::Vec3& pos) const {
  return wsound.canSeeSource(pos);
  }

bool World::isInPfxRange(const Tempest::Vec3& p) const {
  return wview->isInPfxRange(p);
  }

Sound World::addDlgSound(const Tempest::Sound& snd, const Tempest::Vec3& pos, float range) {
  auto sfx = wsound.addDlgSound(snd,pos,range);
  sfx.play();
  return sfx;
  }

void World::addUntouch(TriggerUntouch* trigger) {
  wobj.addUntouch(trigger);
  }

void World::addTrigger(AbstractTrigger* trigger) {
  wobj.addTrigger(trigger);
  }

void World::addInteractive(Interactive* inter) {
  wobj.addInteractive(inter);
  }

void World::addStartPoint(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name) {
  wmatrix->addStartPoint(pos,dir,name);
  }

void World::addFreePoint(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name) {
  wmatrix->addFreePoint(pos,dir,name);
  }

size_t World::addSound(const zenkit::VirtualObject& vob) {
  if(vob.type==zenkit::VirtualObjectType::zCVobSound || vob.type==zenkit::VirtualObjectType::zCVobSoundDaytime) {
    return wsound.addSound(reinterpret_cast<const zenkit::VSound&>(vob));
    }
  else if(vob.type==zenkit::VirtualObjectType::oCZoneMusic) {
    wsound.addZone(reinterpret_cast<const zenkit::VZoneMusic&>(vob));
    }
  else if(vob.type==zenkit::VirtualObjectType::oCZoneMusicDefault) {
    wsound.setDefaultZone(reinterpret_cast<const zenkit::VZoneMusicDefault&>(vob));
    }
  return size_t(-1);
  }

void World::moveSound(size_t id, const Tempest::Vec3& pos) {
  wsound.moveSound(id,pos);
  }

int World::soundSwitch(size_t id) {
  return wsound.soundSwitch(id);
  }

void World::setSoundSwitch(size_t id, bool on) {
  wsound.setSoundSwitch(id,on);
  }


void World::registerVob(std::string_view name, Vob* vob) {
  if(!name.empty() && vob!=nullptr)
    vobNames.emplace(upperName(name),vob);
  }

void World::unregisterVob(std::string_view name, Vob* vob) {
  if(name.empty())
    return;
  auto range = vobNames.equal_range(upperName(name));
  for(auto i=range.first; i!=range.second; ++i)
    if(i->second==vob) {
      vobNames.erase(i);
      return;
      }
  }

size_t World::setVobVisual(std::string_view name, bool show, bool collide) {
  size_t count = 0;
  auto   range = vobNames.equal_range(upperName(name));
  for(auto i=range.first; i!=range.second; ++i) {
    i->second->setVobVisual(show,collide);
    ++count;
    }
  return count;
  }

size_t World::holdVobMorph(std::string_view name, std::string_view anim) {
  const auto ani   = upperName(anim);
  size_t     count = 0;
  auto       range = vobNames.equal_range(upperName(name));
  for(auto i=range.first; i!=range.second; ++i) {
    i->second->holdMorph(ani);
    ++count;
    }
  return count;
  }

size_t World::setVobTreeVisual(std::string_view name, bool show, bool collide) {
  size_t count = 0;
  auto   range = vobNames.equal_range(upperName(name));
  for(auto i=range.first; i!=range.second; ++i) {
    i->second->setTreeVisual(show,collide);
    ++count;
    }
  return count;
  }

Tempest::Vec3 World::waterFlow(const Tempest::Vec3& pos) const {
  return wflow!=nullptr ? wflow->at(pos) : Tempest::Vec3();
  }

void World::setWayBlocks(std::vector<std::pair<Tempest::Vec3,float>>&& blocks) {
  if(wmatrix!=nullptr)
    wmatrix->setBlocks(std::move(blocks));
  }

bool World::setVobsAt(std::string_view visual, const Tempest::Vec3& at, float radius, bool show, Tempest::Matrix4x4* found) {
  const auto name = upperName(visual);
  bool       ret  = false;
  adoptVobs(at-Tempest::Vec3(radius,radius,radius), at+Tempest::Vec3(radius,radius,radius));
  wobj.forEachVob([&](Vob& v) {
    if((v.position()-at).quadLength()>radius*radius || upperName(v.visualName())!=name)
      return;
    if(found!=nullptr && !ret)
      *found = v.transform();
    v.setVobVisual(show,show);
    ret = true;
    });
  return ret;
  }

void World::forEachVob(const std::function<void(Vob&)>& f) {
  wobj.forEachVob(f);
  }

void World::adoptVobs(const Tempest::Vec3& lo, const Tempest::Vec3& hi) {
  if(wstream==nullptr)
    return;
  std::vector<std::unique_ptr<Vob>> taken;
  wstream->adopt(lo,hi,taken);
  wobj.adoptRoots(std::move(taken));
  }

bool World::isStreamed() const {
  return wstream!=nullptr;
  }

bool World::takeForStream(const std::shared_ptr<zenkit::VirtualObject>& vob) {
  if(!wstreamCollects || !WorldStream::isStreamable(*vob))
    return false;
  wstream->add(vob);
  return true;
  }

float World::seaState() const {
  return game.weather().seaState();
  }

void World::setScriptedWeather(int kind) {
  game.weather().setScripted(kind);
  }

bool World::vobPosition(std::string_view name, Tempest::Vec3& pos) const {
  auto range = vobNames.equal_range(upperName(name));
  if(range.first==range.second)
    return false;
  pos = range.first->second->position();
  return true;
  }

void World::addSound(WorldSound::SoundType type, std::string_view s, const Tempest::Vec3& pos, float range,
                     bool freeSlot, float volumeMul) {
  if(type == WorldSound::T_3D) {
    addSoundHandle(type, s, pos, range, freeSlot, volumeMul);
    return;
    }

  if(range <= 0.f)
    range = 3500.f;

  if(!wsound.isInListenerRange(pos, range))
    return;
  if(freeSlot && !wsound.hasFreeSoundSlot(std::string(s)))
    return;

  Gothic::inst().emitWorldSound(type, s, pos, range, freeSlot, volumeMul);
  }

Sound World::addSound(WorldSound::SoundType type, const Tempest::Sound& s, const Tempest::Vec3& pos, float range,
                     bool freeSlot, std::string_view slot, float volumeMul, bool loop) {
  return wsound.addSound(type, s, pos, range, freeSlot, slot, volumeMul, loop);
  }

Sound World::addSoundHandle(WorldSound::SoundType type, std::string_view s, const Tempest::Vec3& pos, float range,
                            bool freeSlot, float volumeMul) {
  if(range <= 0.f)
    range = 3500.f;

  if(!wsound.isInListenerRange(pos, range))
    return Sound();
  if(freeSlot && !wsound.hasFreeSoundSlot(std::string(s)))
    return Sound();

  return Gothic::inst().emitWorldSound(type, s, pos, range, freeSlot, volumeMul, this);
  }

void World::invalidateVobIndex() {
  wobj.invalidateVobIndex();
  }

float World::npcFocusRange(const Npc& pl,float range,bool unarmed) const {
  // Adjust only the player's melee NPC focus, consistently for acquisition and retention.
  if(&pl!=npcPlayer || unarmed) return range;
  const auto ws=pl.weaponState();
  if(ws==WeaponState::Fist || ws==WeaponState::W1H || ws==WeaponState::W2H) {
    if(meleeFocusRangeScale==0.f) {
      // Ordinary monsters begin warning at this scripted perception boundary, not their attack distance.
      // Read the installed scripts without invoking AI or changing enemy awareness.
      auto* warning=game.script()->findSymbol("PERC_DIST_MONSTER_ACTIVE_MAX");
      if(warning!=nullptr && warning->type()==zenkit::DaedalusDataType::INT && warning->count()>0) {
        const int distance=warning->get_int();
        if(distance>0) return float(distance);
        }
      return range*2.f;
      }
    return range*meleeFocusRangeScale;
    }
  return range;
  }

const zenkit::IFocus& World::searchPolicy(const Npc& pl, TargetCollect& collAlgo, TargetType& collType, WorldObjects::SearchFlg& opt, bool unarmed) const {
  opt      = WorldObjects::NoFlg;
  collAlgo = TARGET_COLLECT_FOCUS;
  collType = TARGET_TYPE_ALL;

  switch(unarmed ? WeaponState::NoWeapon : pl.weaponState()) {
    case WeaponState::Fist:
    case WeaponState::W1H:
    case WeaponState::W2H:
      opt = WorldObjects::NoDeath;
      return game.script()->focusMelee();
    case WeaponState::Bow:
    case WeaponState::CBow:
      opt = WorldObjects::SearchFlg(WorldObjects::NoDeath | WorldObjects::NoUnconscious);
      return game.script()->focusRange();
    case WeaponState::Mage:{
      if(auto weapon = pl.inventory().activeWeapon()) {
        int32_t id  = weapon->spellId();
        auto&   spl = script().spellDesc(id);
        // mods of Ikarus change the focus of the magic for some spells (CoM: the lock picking)
        script().dmaSpellFocus(const_cast<Npc&>(pl),id);
        collAlgo = TargetCollect(spl.target_collect_algo);
        collType = TargetType(spl.target_collect_type);
        // Telekinesis only moves items, so a person nearby must not take the focus from one
        if(script().isTelekinesisSpell(id))
          collType = TARGET_TYPE_ITEMS;
        }
      opt = WorldObjects::SearchFlg(WorldObjects::NoDeath | WorldObjects::NoUnconscious);
      return game.script()->focusMage();
      }
    case WeaponState::NoWeapon:
      return game.script()->focusNorm();
    }
  return game.script()->focusNorm();
  }

void World::triggerOnStart(bool firstTime) {
  wobj.triggerOnStart(firstTime);
  }

const WayPoint *World::findPoint(std::string_view name, bool inexact) const {
  return wmatrix->findPoint(name,inexact);
  }

const WayPoint* World::findWayPoint(std::string_view name) const {
  return wmatrix->findWayPoint(name);
  }

const WayPoint* World::findWayPoint(const Tempest::Vec3& pos) const {
  return wmatrix->findWayPoint(pos,[](const WayPoint&){ return true; });
  }

const WayPoint* World::findWayPoint(const Tempest::Vec3& pos, const std::function<bool(const WayPoint&)>& f) const {
  return wmatrix->findWayPoint(pos,f);
  }

const WayPoint* World::findWayPoint(const Tempest::Vec3& pos, std::string_view name) const {
  return wmatrix->findWayPoint(pos,[name](const WayPoint& wp) -> bool {
    if(wp.isLocked())
      return false;
    if(!wp.checkName(name,false))
      return false;
    return true;
    });
  }

const WayPoint* World::findFreePoint(const Npc &npc, std::string_view name) const {
  if(auto p = npc.currentWayPoint()){
    if(p->isFreePoint() && p->checkName(name)) {
      return p;
      }
    }

  const auto pos = npc.centerPosition();
  return wmatrix->findFreePoint(pos,name,[&npc](const WayPoint& wp) -> bool {
    if(wp.isLocked())
      return false;
    if(!npc.canRayHitPoint(Tempest::Vec3(wp.pos.x,wp.pos.y+10,wp.pos.z)))
      return false;
    return true;
    });
  }

const WayPoint* World::findFreePoint(const Tempest::Vec3& pos, std::string_view name) const {
  return wmatrix->findFreePoint(pos,name,[](const WayPoint& wp) -> bool {
    if(wp.isLocked())
      return false;
    return true;
    });
  }

const WayPoint* World::findNextFreePoint(const Npc &npc, std::string_view name) const {
  auto pos = npc.centerPosition();
  auto cur = npc.currentWayPoint();
  if(cur!=nullptr && !cur->checkName(name)) {
    cur = nullptr;
    }
  auto filter = [&](const WayPoint& wp) {
    if(wp.isLocked() || &wp==cur)
      return false;
    if(!npc.canRayHitPoint(Tempest::Vec3(wp.pos.x,wp.pos.y+10,wp.pos.z)))
      return false;
    return true;
    };
  auto wp  = wmatrix->findFreePoint(pos, name, filter);
  return wp;
  }

const WayPoint* World::findNextWayPoint(const Npc &npc) const {
  auto pos     = npc.centerPosition();
  auto nearest = npc.currentWayPoint();
  if(nearest==nullptr || nearest->isFreePoint()) {
    nearest = findWayPoint(pos);
    }
  auto filter  = [&](const WayPoint& wp) {
    if(!npc.canRayHitPoint(Tempest::Vec3(wp.pos.x,wp.pos.y+10,wp.pos.z)))
      return false;
    return nearest != &wp;
    };
  return nearest ? findWayPoint(pos, filter) : nullptr;
  }

const WayPoint *World::findNextPoint(const WayPoint &pos) const {
  return wmatrix->findNextPoint(pos.position());
  }

const WayPoint& World::startPoint() const {
  return wmatrix->startPoint();
  }

const WayPoint& World::deadPoint() const {
  return wmatrix->deadPoint();
  }

bool World::hasDeadPoint() const {
  return wmatrix->hasDeadPoint();
  }

void World::detectNpcNear(std::function<void (Npc &)> f) {
  wobj.detectNpcNear(f);
  }

void World::detectNpc(const Tempest::Vec3& p, const float r, const std::function<void(Npc&)>& f) {
  wobj.detectNpc(p.x,p.y,p.z,r,f);
  }

void World::detectItem(const Tempest::Vec3& p, const float r, const std::function<void(Item&)>& f) {
  wobj.detectItem(p.x,p.y,p.z,r,f);
  }

bool World::isDoorNear(const Tempest::Vec3& a, const Tempest::Vec3& b) {
  bool ret = false;
  detectMob(a,(b-a).length()+600.f,[&](Interactive& mob) {
    auto box = mob.bBox();
    if(mob.isDoor() && std::max(box[0].y,box[1].y)>std::min(a.y,b.y)-50.f && std::min(box[0].y,box[1].y)<std::max(a.y,b.y)+200.f)
      ret |= passesBox(a,b,box,100);
    });
  return ret;
  }

bool World::isHazard(const Tempest::Vec3& at) const {
  return wobj.isHazard(at);
  }

void World::detectMob(const Tempest::Vec3& p, const float r, const std::function<void(Interactive&)>& f) {
  wobj.detectMob(p,r,f);
  }

WayPath World::wayTo(const Npc &npc, const WayPoint &end) const {
  const auto npcPos = npc.centerPosition();

  auto begin = npc.currentWayPoint();
  if(begin==&end && MoveAlgo::isClose(npc,end)) {
    return WayPath();
    }
  if(begin==&end && !end.isConnected() && npc.canRayHitPoint(end.position()+Tempest::Vec3(0,10,0))) {
    WayPath ret;
    ret.add(end);
    return ret;
    }
  if(begin && begin->isConnected() && MoveAlgo::isClose(npc,*begin)) {
    return wmatrix->wayTo(&begin,1,npcPos,end);
    }
  auto near = wmatrix->findWayPoint(npcPos, [&npc](const WayPoint &wp) {
    if(!npc.canRayHitPoint(wp.pos))
      return false;
    return true;
    });

  if(near==nullptr) {
    // fallback to any closest point
    near = wmatrix->findWayPoint(npcPos, [](const WayPoint &wp) { return true; });
    }

  if(MoveAlgo::isClose(npc,*near) && near==&end)
    return WayPath();

  std::vector<const WayPoint*> wpoint;
  wpoint.push_back(near);
  for(auto& i:near->connections()) {
    auto p = i.point->position();
    if(npc.canRayHitPoint(Tempest::Vec3(p.x,p.y+10,p.z)))
      wpoint.push_back(i.point);
    }

  return wmatrix->wayTo(wpoint.data(),wpoint.size(),npcPos,end);
  }

GameScript& World::script() const {
  return *game.script();
  }

const VersionInfo& World::version() const {
  return game.version();
  }

void World::assignRoomToGuild(std::string_view r, int32_t guildId) {
  auto room = std::string(r);
  for(auto& i:room)
    i = char(std::toupper(i));

  if(auto rx=portalAt(room)){
    rx->guild=guildId;
    return;
    }

  Tempest::Log::d("room not found: ",room);
  }

int32_t World::guildOfRoom(const Tempest::Vec3& pos) {
  std::string_view tg = roomAt(pos);
  if(auto room=portalAt(tg)) {
    if(room->guild==GIL_PUBLIC) //FIXME: proper portal implementation
      return room->guild;
    }
  return GIL_NONE;
  }

int32_t World::assignedRoomGuild(const Tempest::Vec3& pos) {
  auto room = portalAt(roomAt(pos));
  return room!=nullptr ? room->guild : GIL_NONE;
  }

bool World::isPrivateRoom(const Tempest::Vec3& pos) {
  auto room = portalAt(roomAt(pos));
  return room!=nullptr && room->guild!=GIL_NONE && room->guild!=GIL_PUBLIC;
  }

int32_t World::guildOfRoom(std::string_view portalName) {
  size_t b = portalName.find(':');
  if(b==std::string::npos)
    return -1;
  b++;

  size_t e=portalName.find('_');
  if(e==std::string::npos || b>e)
    return -1;

  auto name = portalName.substr(b,e-b);

  for(size_t i=0;i<bsp.sectors.size();++i) {
    auto& s = bsp.sectors[i].name;
    if(s==name)
      return bsp.sectorsData[i].guild;
    }
  return GIL_NONE;
  }
