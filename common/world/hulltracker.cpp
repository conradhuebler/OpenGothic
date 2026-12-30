#include "hulltracker.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <chrono>
#include <cmath>

#include "graphics/mesh/protomesh.h"
#include "graphics/worldview.h"
#include "resources.h"
#include "world/objects/vob.h"
#include "world/world.h"

using namespace Tempest;

// ms between two looks
static constexpr uint64_t Period = 200;
// a body has moved: farther than this, cm, or turned by more than this (length of the change of an axis)
static constexpr float    Shift  = 25.f;
static constexpr float    Turn   = 0.05f;
// the band of the sea the cross sections lie in, cm (hullmap.cpp)
static constexpr float    SeaLow = -30.f, SeaHigh = 90.f;

// largest change of the place, cm, and of an axis
static std::pair<float,float> difference(const Matrix4x4& a, const Matrix4x4& b) {
  float at = 0, axis = 0;
  for(int r=0; r<3; ++r) {
    at = std::max(at, std::abs(a.at(3,r)-b.at(3,r)));
    for(int c=0; c<3; ++c)
      axis = std::max(axis, std::abs(a.at(c,r)-b.at(c,r)));
    }
  return {at,axis};
  }

static std::string upperName(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

static uint64_t placeKey(float x, float y, float z) {
  return (uint64_t(uint32_t(int(std::lround(x/10.f)))&0x1FFFFF)<<42) |
         (uint64_t(uint32_t(int(std::lround(y/10.f)))&0x1FFFFF)<<21) |
          uint64_t(uint32_t(int(std::lround(z/10.f)))&0x1FFFFF);
  }

HullTracker::HullTracker(World& world) : world(world) {
  }

HullTracker::~HullTracker() = default;

// the vobs of the bodies of the level: a script may hide them or push them over
void HullTracker::findObjects() {
  fixed.assign(level->bodies.size(), Fixed());
  std::unordered_multimap<uint64_t,size_t> at;
  for(size_t i=0; i<level->bodies.size(); ++i) {
    const auto& b = level->bodies[i];
    at.emplace(placeKey(b.pos.x,b.pos.y,b.pos.z), i);
    fixed[i].state.slot->cells = b.cells;
    fixed[i].state.sea         = true;
    }
  world.forEachVob([this,&at](Vob& v) {
    const auto name = v.visualName();
    if(name.empty())
      return;
    const Vec3 p = v.position();
    const auto r = at.equal_range(placeKey(p.x,p.y,p.z));
    for(auto i=r.first; i!=r.second; ++i) {
      auto& f = fixed[i->second];
      if(f.vob!=nullptr || upperName(name)!=level->bodies[i->second].visual)
        continue;
      f.vob         = &v;
      f.state.used  = v.transform();
      f.state.seen  = v.transform();
      f.state.shown = true; // hidden ones are noticed at the first look
      f.state.known = true;
      break;
      }
    });
  }

// whether the outline of a body has to be taken anew
bool HullTracker::moved(State& s, const Matrix4x4& at, bool shown, uint32_t parts) {
  bool ret = !s.known || s.shown!=shown || s.parts!=parts;
  if(!ret && shown) {
    const auto used  = difference(s.used, at);
    const auto seen  = difference(s.seen, at);
    const bool still = seen.first<0.5f && seen.second<0.001f;
    // on the way it may lag a little behind; at rest it is exact
    ret = used.first>Shift || used.second>Turn || (still && (used.first>0.5f || used.second>0.001f));
    }
  s.seen = at;
  if(ret) {
    s.used  = at;
    s.shown = shown;
    s.parts = parts;
    s.known = true;
    }
  return ret;
  }

void HullTracker::update(State& s, Shape shape, const Matrix4x4& at) {
  // neither was nor is at the sea: nothing to do
  if(shape==nullptr && !s.sea)
    return;
  s.sea = shape!=nullptr;
  changes.push_back(Change{s.slot, std::move(shape), at});
  }

// by the box of the mesh as drawn, without reading the mesh: most movers are doors and lifts far from any sea
bool HullTracker::nearSea(std::string_view visual, const Matrix4x4& at) const {
  // effects, decals and animated meshes are no hulls
  const auto name = upperName(visual);
  if(!name.ends_with(".3DS") && !name.ends_with(".MRM"))
    return false;
  const auto* mesh = Resources::loadMesh(visual);
  if(mesh==nullptr)
    return false;
  const auto box = mesh->bbox();
  float lo = 1e9f, hi = -1e9f;
  for(int i=0; i<8; ++i) {
    Vec3 p(box[(i&1)!=0].x, box[(i&2)!=0].y, box[(i&4)!=0].z);
    at.project(p);
    lo = std::min(lo,p.y);
    hi = std::max(hi,p.y);
    }
  return hi>=level->seaLevel()+SeaLow && lo<=level->seaLevel()+SeaHigh;
  }

auto HullTracker::shapeOf(std::string_view visual) -> Shape {
  auto name = upperName(visual);
  auto it   = shapes.find(name);
  if(it==shapes.end()) {
    auto open = [](std::string_view file) -> std::unique_ptr<zenkit::Read> {
      const auto* node = Resources::vdfsIndex().find(file);
      return node!=nullptr ? node->open_read() : nullptr;
      };
    it = shapes.emplace(name, std::make_shared<const HullMap::Shape>(HullMap::loadShape(name,open))).first;
    }
  return it->second;
  }

void HullTracker::tick(const std::function<void(std::vector<Vob*>&)>& findMovers) {
  auto view = world.view();
  if(view==nullptr || !view->hasSea() || view->hulls()==nullptr)
    return;
  if(job.valid()) {
    if(job.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
      return;
    finish();
    }
  const uint64_t now = world.tickCount();
  if(now<next)
    return;
  next = now+Period;

  if(first) {
    level   = view->sharedHulls();
    applied = level;
    findObjects();
    }
  // a view made anew has the map of the level again
  const bool lost = view->sharedHulls()!=applied;
  ++pass;

  for(auto& f:fixed) {
    if(f.vob==nullptr)
      continue;
    const bool shown = f.vob->isShown();
    if(moved(f.state, f.vob->transform(), shown, 0))
      update(f.state, shown ? shapeOf(f.vob->visualName()) : nullptr, f.vob->transform());
    }

  std::vector<Vob*> movers;
  findMovers(movers);
  for(auto* v:movers) {
    auto&      s     = vobs[v];
    const bool shown = v->isShown() && !v->visualName().empty();
    if(!moved(s, v->transform(), shown, 0))
      continue;
    const bool sea = shown && nearSea(v->visualName(), v->transform());
    update(s, sea ? shapeOf(v->visualName()) : nullptr, v->transform());
    }

  // ships of a mod, their parts as one body; objects a script has placed
  world.modApi().forEachBody([&](const std::string& key, const Matrix4x4& at, const std::vector<ModWorld::BodyPart>& parts) {
    auto& s = scripted[key];
    s.pass = pass;
    uint32_t id = uint32_t(parts.size());
    for(auto& p:parts)
      id = id*31u + uint32_t(std::hash<std::string_view>()(p.visual));
    if(!moved(s, at, true, id))
      return;
    bool sea = false;
    for(auto& p:parts) {
      Matrix4x4 m = at;
      m.mul(p.local);
      sea = sea || nearSea(p.visual, m);
      }
    std::shared_ptr<HullMap::Shape> all;
    if(sea) {
      all = std::make_shared<HullMap::Shape>();
      for(auto& p:parts)
        all->add(*shapeOf(p.visual), p.local);
      }
    update(s, std::move(all), at);
    });
  // gone
  bool gone = false;
  for(auto i=scripted.begin(); i!=scripted.end();) {
    if(i->second.pass==pass) {
      ++i;
      continue;
      }
    gone |= i->second.sea;
    i = scripted.erase(i);
    }

  // the first map came without the movers
  if(!changes.empty() || gone || first || lost)
    start(gone || first || lost);
  first = false;
  }

// outlines and the map are made beside the game: a large ship takes tens of milliseconds
void HullTracker::start(bool always) {
  std::vector<std::shared_ptr<Slot>> bodies;
  for(auto& f:fixed)
    bodies.push_back(f.state.slot);
  for(auto& [v,s]:vobs)
    bodies.push_back(s.slot);
  for(auto& [k,s]:scripted)
    bodies.push_back(s.slot);
  job = std::async(std::launch::async, [base = level, bodies = std::move(bodies), todo = std::move(changes), always]
                   () -> std::shared_ptr<const HullMap> {
    const uint64_t t = Application::tickCount();
    bool changed = always;
    for(auto& c:todo) {
      auto cells = c.shape!=nullptr ? HullMap::cellsOf(*c.shape, c.at, base->seaLevel()) : HullMap::Cells();
      if(cells==c.slot->cells)
        continue;
      c.slot->cells = std::move(cells);
      changed       = true;
      }
    if(!changed)
      return nullptr;
    std::vector<const HullMap::Cells*> all;
    size_t                             n = 0;
    for(auto& b:bodies)
      if(!b->cells.empty()) {
        all.push_back(&b->cells);
        ++n;
        }
    auto ret = std::make_shared<const HullMap>(*base, all);
    if(always)
      Log::i("hull mask: ",n," bodies at the sea, ",Application::tickCount()-t," ms");
    else
      Log::d("hull mask anew: ",n," bodies at the sea, ",Application::tickCount()-t," ms");
    return ret;
    });
  changes.clear();
  }

void HullTracker::finish() {
  auto map = job.get();
  if(map==nullptr)
    return;
  applied = map;
  world.view()->setHulls(std::move(map));
  }
