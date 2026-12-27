#include "worldstream.h"

#include <Tempest/Log>
#include <zenkit/World.hh>

#include <algorithm>
#include <chrono>
#include <string>
#include <unordered_set>

#include "camera.h"
#include "gothic.h"
#include "graphics/worldview.h"
#include "resources.h"
#include "utils/fileext.h"
#include "world/objects/npc.h"
#include "world/objects/vob.h"
#include "world/world.h"

using namespace Tempest;

// cm, the side of a tile: a few hundred objects in a dense forest
static constexpr float TileSize = 12800.f;
// cm around the camera and the player, where every object exists before the next frame is drawn
static constexpr float NearRadius = 15000.f;
// ms of game time between two portions, so that the caches of the far shadows and of ray tracing hold in between
static constexpr uint64_t StepPeriod = 250;
// us of one portion, and of one while much is missing (after a jump to another place)
static constexpr int64_t StepBudget    = 1500;
static constexpr int64_t CatchUpBudget = 3000;
static constexpr size_t  CatchUp       = 1500; // objects

static std::string upperName(std::string_view name) {
  std::string ret(name);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

// By the name of the mesh. Narrow on purpose: a plant with collision leaves the level while nobody is near, and
// whatever a far character may stand on has to stay
bool WorldStream::isPlant(std::string_view visual) {
  const std::string name = upperName(visual);
  auto has = [&](const char* part) { return name.find(part)!=std::string::npos; };
  for(const char* k:{"STONE","ROCK","STEIN","FELS","HANG","HOUSE","HAUS","BRIDGE","BRUECKE","PLANK","STAIR","TREPPE",
                     "LADDER","LEITER","STAMM","STUMP","ROOT","WURZEL","WALL","MAUER","FENCE","ZAUN"})
    if(has(k))
      return false;
  for(const char* k:{"TREE","BAUM","TANNE","FICHTE","KIEFER","PINE","FIR_","PALM","EICHE","OAK","BIRKE","BIRCH",
                     "BUCHE","BEECH","LINDE","WEIDE","WILLOW","BUSH","BUSCH","FARN","FERN","GRASS","GRAS_","PLANT",
                     "PFLANZE","FLOWER","BLUME","WEED","SCHILF","REED","SHRUB","KRAUT","HECKE","HEDGE"})
    if(has(k))
      return true;
  return false;
  }

// What nothing else of the engine refers to: a plain object without name and children, which no savegame holds
bool WorldStream::isStreamable(const zenkit::VirtualObject& vob) {
  if(vob.type!=zenkit::VirtualObjectType::zCVob || !vob.children.empty() || !vob.vob_name.empty())
    return false;
  if(vob.visual==nullptr || !FileExt::hasExt(vob.visual->name,"3DS"))
    return false;
  if(vob.visual->type!=zenkit::VisualType::MESH && vob.visual->type!=zenkit::VisualType::MULTI_RESOLUTION_MESH)
    return false;
  return !vob.cd_dynamic || isPlant(vob.visual->name);
  }

size_t WorldStream::countStreamable(const zenkit::World& world) {
  size_t ret = 0;
  for(auto& v:world.world_vobs) {
    if(isStreamable(*v))
      ++ret;
    // the objects of a level of the games hang below one container
    if(v->type!=zenkit::VirtualObjectType::zCVobLevelCompo)
      continue;
    for(auto& c:v->children)
      if(isStreamable(*c))
        ++ret;
    }
  return ret;
  }

static std::string stemOf(std::string_view world) {
  if(auto at = world.find('.'); at!=std::string_view::npos)
    world = world.substr(0,at);
  return upperName(world);
  }

bool WorldStream::isWanted(std::string_view worldName, const zenkit::World& world, float extent) {
  const int mode = Gothic::settingsGetI("ENGINE","worldStreaming");
  if(mode<=Off)
    return false;
  if(mode>=Always)
    return true;
  // the mod says it: [OPENGOTHIC_STREAM] <level>=1, or 0 to keep a large level whole
  if(const auto told = Gothic::modSettingsGetS("OPENGOTHIC_STREAM",stemOf(worldName)); !told.empty())
    return told[0]!='0';
  return extent>=AutoExtent || countStreamable(world)>=AutoObjects;
  }

float WorldStream::slowNpcDistance() {
  return float(std::clamp(Gothic::settingsGetI("ENGINE","streamNpcDistance"),0,100000))*100.f;
  }

WorldStream::WorldStream(World& owner)
  : owner(owner) {
  }

WorldStream::~WorldStream() {
  Log::i("world streaming: ",made," objects made and ",removed," removed in all, longest portion ",
         longest," us, ",jumps," fills at once (longest ",longestFill," us)");
  }

void WorldStream::add(const std::shared_ptr<zenkit::VirtualObject>& vob) {
  grid.add(Vec3(vob->position.x,vob->position.y,vob->position.z),uint32_t(source.size()));
  source.push_back(vob);
  }

void WorldStream::build() {
  vobs.resize(source.size());
  grid.build(TileSize);
  // One object of every kind now, while the level loads, and away with it: its mesh, textures and ray tracing
  // structure are loaded and its place in the buffers of the scene is taken, and they stay. So while the game runs
  // nothing of that is created, whatever comes into view
  std::unordered_set<std::string_view> names;
  for(size_t i=0; i<source.size(); ++i) {
    if(!names.insert(source[i]->visual->name).second)
      continue;
    make(uint32_t(i));
    vobs[i].reset();
    }
  Log::i("world streaming: ",grid.size()," objects in ",grid.tiles()," tiles of ",int(TileSize/100.f)," m, ",
         names.size()," meshes");
  }

void WorldStream::readSettings() {
  radius  = float(std::clamp(Gothic::settingsGetI("ENGINE","streamRadius"),0,100000))*100.f;
  maxLive = size_t(std::clamp(Gothic::settingsGetI("ENGINE","streamMaxObjects"),0,10000000));
  }

StreamGrid::View WorldStream::view() const {
  StreamGrid::View v;
  auto             camera = Gothic::inst().camera();
  auto*            pl     = owner.player();
  v.eye  = camera!=nullptr ? camera->originLwc() : (pl!=nullptr ? pl->position() : Vec3());
  v.hero = pl!=nullptr ? pl->position() : v.eye;
  // nothing is drawn beyond the far plane: one tile more, so what comes into view is there already
  v.radius     = radius>0 ? radius : Gothic::settingsLandscapeDistance()+TileSize;
  v.hysteresis = std::max(v.radius*0.1f, TileSize*1.5f);
  v.nearRadius = std::min(NearRadius,v.radius);
  v.maxLive    = maxLive;
  return v;
  }

void WorldStream::make(uint32_t id) {
  vobs[id] = Vob::load(nullptr,owner,*source[id],Vob::Static);
  ++made;
  }

void WorldStream::tick() {
  if(Gothic::inst().camera()==nullptr && owner.player()==nullptr)
    return;
  const uint64_t now = owner.tickCount();
  if(!filled || now>=settingsAt) {
    readSettings();
    settingsAt = now+1000;
    }
  const auto v = view();
  // a jump to another place is a moment of loading as well: better one long frame than a forest growing in
  if(filled && (v.eye-lastEye).length()>2.f*TileSize)
    filled = false;
  lastEye = v.eye;
  grid.plan(v);

  using clock = std::chrono::steady_clock;
  const auto t0 = clock::now();
  auto       us = [&]() { return std::chrono::duration_cast<std::chrono::microseconds>(clock::now()-t0).count(); };

  uint32_t id   = 0;
  size_t   done = 0;
  // The first frame of a level belongs to its loading; and around the viewer nothing may be missing, ever
  while(grid.nextMake(id,filled)) {
    make(id);
    ++done;
    }
  if(!filled) {
    filled = true;
    ++jumps;
    if(auto* view = owner.view())
      view->rtSceneNow();
    longestFill = std::max<uint64_t>(longestFill,uint64_t(us()));
    Log::i("world streaming: ",done," objects at once, ",grid.live()," of ",grid.size()," live, ",int(us()/1000),
           " ms, radius ",int(grid.radius()/100.f)," m");
    return;
    }

  const bool catchUp = grid.backlog()>CatchUp;
  if(grid.backlog()>0 && (catchUp || now>=nextStep)) {
    nextStep = now+StepPeriod;
    const int64_t budget = catchUp ? CatchUpBudget : StepBudget;
    for(bool more=true; more && us()<budget; ) {
      more = false;
      for(int i=0; i<4 && grid.nextRemove(id); ++i) {
        vobs[id].reset();
        more = true;
        ++done;
        ++removed;
        }
      for(int i=0; i<4 && grid.nextMake(id,false); ++i) {
        make(id);
        more = true;
        ++done;
        }
      }
    }

  longest = std::max<uint64_t>(longest,uint64_t(us()));
  // what a test in the game looks for: a portion that took longer than a frame can spare
  if(const auto spent = us(); spent>4000 && now>=reportAt) {
    reportAt = now+2000;
    Log::i("world streaming: ",done," objects took ",int(spent)," us, ",grid.backlog()," to go, ",grid.live()," live");
    }
  }

void WorldStream::adopt(const Vec3& lo, const Vec3& hi, std::vector<std::unique_ptr<Vob>>& out) {
  std::vector<StreamGrid::Taken> taken;
  grid.take(lo,hi,taken);
  for(auto& t:taken) {
    if(!t.live)
      make(t.id);
    if(vobs[t.id]!=nullptr)
      out.emplace_back(std::move(vobs[t.id]));
    }
  }
