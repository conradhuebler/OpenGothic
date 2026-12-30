#include "backdrop.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <zenkit/Stream.hh>
#include <zenkit/Texture.hh>
#include <zenkit/Vfs.hh>

#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "gothic.h"
#include "resources.h"
#include "utils/workers.h"

using namespace Tempest;

static std::string stemOf(std::string_view name) {
  if(auto at = name.find_last_of("/\\"); at!=std::string_view::npos)
    name.remove_prefix(at+1);
  if(auto at = name.find('.'); at!=std::string_view::npos)
    name = name.substr(0,at);
  std::string ret(name);
  for(auto& c:ret)
    c = char(std::toupper(uint8_t(c)));
  return ret;
  }

std::unique_ptr<Backdrop> Backdrop::make(std::string_view world, std::shared_ptr<const zenkit::Mesh> level, bool openSea,
                                         std::vector<float> walked, std::shared_ptr<const LandEdit> edit, bool editable,
                                         const FarLands::Match* found) {
  const std::string stem = stemOf(world);

  // Gothic.ini, else the ini of the mod, else what is built in
  std::string text(Gothic::settingsGetS("BACKDROP",stem));
  if(text.empty())
    text = std::string(Gothic::modSettingsGetS("OPENGOTHIC_BACKDROP",stem));

  std::vector<Neighbour> list;
  const float          (*island)[2] = nullptr;
  const float          (*spots)[2]  = nullptr;
  BackdropMesh::Bay     bay;
  const char* edition = nullptr;
  std::vector<Neighbour> builtIn;
  if(found!=nullptr && found->place!=nullptr) {
    builtIn = found->neighbours();
    spots   = found->place->lands>0 ? found->place->island : nullptr;
    bay     = found->place->bay;
    edition = found->place->ground.empty() ? nullptr : found->family->name.c_str();
    } else {
    builtIn = BackdropMesh::ofGame(stem,spots,bay,level.get(),&edition);
    }
  if(edition!=nullptr)
    Log::i("distant lands: ", stem, " is the one of ", edition);
  if(text.empty() && builtIn.empty() && level!=nullptr) {
    // a level of a mod on the land of a world of the game sees what that sees
    const std::string base = BackdropMesh::builtOn(*level);
    if(!base.empty()) {
      builtIn = BackdropMesh::ofGame(base,spots,bay,level.get(),&edition);
      Log::i("distant lands: ", stem, " is built on ", base);
      }
    }
  if(text.empty()) {
    list   = std::move(builtIn);
    island = spots;
    }
  // entries: file name, x, y, z and, if the world is turned, the angle
  for(size_t at=0; at<text.size(); ) {
    char      name[128] = {};
    Neighbour n;
    auto&     off  = n.place.offset;
    int       used = 0;
    if(std::sscanf(text.c_str()+at, "%127s %f %f %f%n", name, &off[0], &off[1], &off[2], &used)!=4)
      break;
    at += size_t(used);
    // the next word is an angle if it starts like a number, else the next file
    const size_t next = text.find_first_not_of(" \t",at);
    if(next!=std::string::npos && (std::isdigit(uint8_t(text[next])) || text[next]=='-' || text[next]=='+'))
      if(std::sscanf(text.c_str()+next, "%f%n", &n.place.yaw, &used)==1)
        at = next+size_t(used);
    n.zen = name;
    list.push_back(std::move(n));
    }
  std::erase_if(list, [](const Neighbour& n) { return Resources::vdfsIndex().find(n.zen)==nullptr; });
  if(level==nullptr)
    return nullptr;

  auto ret = std::unique_ptr<Backdrop>(new Backdrop());
  ret->world  = stem;
  ret->list   = std::move(list);
  ret->island = island;
  ret->bay    = bay;
  ret->walked = std::move(walked);
  ret->level   = std::move(level);
  ret->openSea = openSea;
  ret->edit     = std::move(edit);
  ret->editable = editable;
  // the colour of the haze: Gothic.ini [HAZE] or the mod's [OPENGOTHIC_HAZE] name the dust of a level in percent
  std::string dust(Gothic::settingsGetS("HAZE",stem));
  if(dust.empty())
    dust = std::string(Gothic::modSettingsGetS("OPENGOTHIC_HAZE",stem));
  if(!dust.empty())
    ret->fixedDust = float(std::clamp(std::atoi(dust.c_str()),0,100))*0.01f;
  else if(stem.find("DESERT")!=std::string::npos)
    ret->fixedDust = 1.f;
  return ret;
  }

Backdrop::~Backdrop() {
  }

// What was built last, for the next game in the same level: loading a save of the level one is in waited for these
// lands longer than for all the rest. Only while the prepared level itself is kept ([ENGINE] worldCacheMiB): setKeepBuilt
struct Backdrop::Cache final {
  std::weak_ptr<const zenkit::Mesh> level;
  std::string                       key;
  std::shared_ptr<const Result>     result;
  };

static std::mutex cacheSync;

Backdrop::Cache& Backdrop::cache() {
  static Cache c;
  return c;
  }

void Backdrop::forgetBuilt() {
  std::lock_guard<std::mutex> guard(cacheSync);
  cache() = Cache();
  }

std::string Backdrop::cacheKey() const {
  std::string key = world;
  auto add = [&key](const void* data, size_t size) {
    key.append(reinterpret_cast<const char*>(data),size);
    };
  auto num = [&add](float v) { add(&v,sizeof(v)); };
  key.push_back(char(detail+2));
  key.push_back(char(barrier));
  key.push_back(char(openSea));
  key.push_back(char(island!=nullptr));
  if(island!=nullptr)
    add(island,sizeof(float)*4);
  for(auto& c:bay.at) {
    num(c.x);
    num(c.z);
    num(c.radius);
    }
  num(bay.keepOff);
  num(float(bay.open));
  for(auto& n:list) {
    key += n.zen;
    key.push_back(char(n.keeps));
    add(n.place.offset,sizeof(n.place.offset));
    num(n.place.yaw);
    }
  key.push_back('|');
  add(walked.data(),walked.size()*sizeof(float));
  return key;
  }

void Backdrop::start(int wanted, bool wantedBarrier) {
  if((wanted!=detail || wantedBarrier!=barrier || dirty) && !work.valid()) {
    detail  = wanted;
    barrier = wantedBarrier;
    dirty   = false;
    auto source = level!=nullptr ? level : levelLater.lock();
    if(source==nullptr) {
      Log::i("distant lands: the level is no longer in memory, the new detail applies after loading");
      return;
      }
    if(!ibo.isEmpty()) {
      Resources::device().waitIdle();
      vbo      = VertexBuffer<Vertex>();
      ibo      = IndexBuffer<uint32_t>();
      texArray = DescriptorArray();
      }
    pending.reset();
    loaded.clear();
    if(!editable && keepBuilt) {
      std::lock_guard<std::mutex> guard(cacheSync);
      auto& c    = cache();
      auto  kept = c.level.lock();
      if(kept==nullptr)
        c = Cache(); // its level is gone
      else if(kept.get()==source.get() && c.key==cacheKey()) {
        Log::i("distant lands of ", world, ": as built before");
        pending = std::make_unique<Result>(*c.result);
        if(level!=nullptr) {
          levelLater = level;
          level.reset();
          }
        return;
        }
      }
    work = std::async(std::launch::async, &Backdrop::build, world, list, island, source, detail, barrier, openSea, bay, walked);
    }
  }

void Backdrop::load() {
  const auto start = Application::tickCount();
  if(work.valid())
    work.wait();
  // upload() takes the textures a few at a time
  while(work.valid() || pending!=nullptr)
    ready(detail,barrier);
  Log::i("distant lands: loading waited ", Application::tickCount()-start, " ms");
  }

bool Backdrop::ready(int wanted, bool wantedBarrier) {
  start(wanted,wantedBarrier);
  if(work.valid() && work.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
    if(level!=nullptr && !editable) {
      levelLater = level;
      level.reset();
      }
    try {
      pending = std::make_unique<Result>(work.get());
      if(auto source = levelLater.lock(); source!=nullptr && !editable && keepBuilt) {
        std::lock_guard<std::mutex> guard(cacheSync);
        auto& c  = cache();
        c.level  = source;
        c.key    = cacheKey();
        c.result = std::make_shared<const Result>(*pending);
        }
      }
    catch(const std::exception& e) {
      Log::e("distant lands: ", e.what());
      }
    }
  if(pending!=nullptr)
    upload();
  return !ibo.isEmpty();
  }

void Backdrop::setEdit(std::shared_ptr<const LandEdit> e) {
  edit = std::move(e);
  if(kept==nullptr || isBuilding())
    return; // being built: upload() takes the new one
  std::vector<uint32_t> left;
  if(edit!=nullptr)
    edit->applyFar(*kept,left); else
    left = kept->indices;
  Resources::device().waitIdle();
  ibo = left.empty() ? IndexBuffer<uint32_t>() : Resources::ibo(left.data(), left.size());
  if(keptNear!=nullptr) {
    nearLand = std::make_unique<BarrierMesh::Result>(*keptNear);
    if(edit!=nullptr)
      edit->applyNear(*nearLand);
    }
  }

void Backdrop::setLevel(std::shared_ptr<const zenkit::Mesh> l) {
  level = std::move(l);
  dirty = true;
  }

void Backdrop::setNeighbours(std::vector<BackdropMesh::Neighbour> l, BackdropMesh::Bay b) {
  std::erase_if(l, [](const Neighbour& n) { return Resources::vdfsIndex().find(n.zen)==nullptr; });
  list   = std::move(l);
  bay    = b;
  island = nullptr;
  dirty  = true;
  }

static bool hitTriangle(const float s[3], const float d[3], const float a[3], const float b[3], const float c[3], float& t) {
  const float e1[3] = {b[0]-a[0], b[1]-a[1], b[2]-a[2]}, e2[3] = {c[0]-a[0], c[1]-a[1], c[2]-a[2]};
  const float p[3]  = {d[1]*e2[2]-d[2]*e2[1], d[2]*e2[0]-d[0]*e2[2], d[0]*e2[1]-d[1]*e2[0]};
  const float det   = e1[0]*p[0]+e1[1]*p[1]+e1[2]*p[2];
  if(std::fabs(det)<1e-9f)
    return false;
  const float inv  = 1.f/det;
  const float tv[3] = {s[0]-a[0], s[1]-a[1], s[2]-a[2]};
  const float u    = (tv[0]*p[0]+tv[1]*p[1]+tv[2]*p[2])*inv;
  if(u<0.f || u>1.f)
    return false;
  const float q[3] = {tv[1]*e1[2]-tv[2]*e1[1], tv[2]*e1[0]-tv[0]*e1[2], tv[0]*e1[1]-tv[1]*e1[0]};
  const float v    = (d[0]*q[0]+d[1]*q[1]+d[2]*q[2])*inv;
  if(v<0.f || u+v>1.f)
    return false;
  const float at = (e2[0]*q[0]+e2[1]*q[1]+e2[2]*q[2])*inv;
  if(at<=0.f || at>=t)
    return false;
  t = at;
  return true;
  }

void Backdrop::eachFar(const std::function<void(const FarTriangle&)>& fn) const {
  FarTriangle t;
  auto give = [&]() {
    t.cell = LandEdit::keyAt((t.pos[0][0]+t.pos[1][0]+t.pos[2][0])/3.f, (t.pos[0][2]+t.pos[1][2]+t.pos[2][2])/3.f);
    fn(t);
    };
  if(kept!=nullptr)
    for(size_t i=std::min(kept->ownIndices,kept->indices.size()); i+2<kept->indices.size(); i+=3) {
      for(size_t k=0; k<3; ++k)
        std::memcpy(t.pos[k], kept->vertices[kept->indices[i+k]].pos, sizeof(float)*3);
      give();
      }
  if(keptNear!=nullptr) {
    auto& m = keptNear->land;
    for(size_t i=0; i+2<m.polygons.vertex_indices.size(); i+=3) {
      for(size_t k=0; k<3; ++k) {
        const auto& v = m.vertices[m.polygons.vertex_indices[i+k]];
        t.pos[k][0] = v.x;
        t.pos[k][1] = v.y;
        t.pos[k][2] = v.z;
        }
      give();
      }
    }
  }

bool Backdrop::pick(const float src[3], const float dir[3], bool removedToo, float& maxT, FarTriangle& out) const {
  bool found = false;
  eachFar([&](const FarTriangle& t) {
    float at = maxT;
    if(!hitTriangle(src,dir,t.pos[0],t.pos[1],t.pos[2],at))
      return;
    if(!removedToo && edit!=nullptr && edit->isFarRemoved(t.cell))
      return;
    maxT  = at;
    out   = t;
    found = true;
    });
  return found;
  }

// The textures come a few per frame, then all goes to the graphics card at once
void Backdrop::upload() {
  auto& data = pending->data;
  textured = Resources::device().properties().descriptors.nonUniformIndexing;
  if(textured) {
    const auto start = Application::tickCount();
    while(loaded.size()<data.textures.size()) {
      loaded.push_back(Resources::loadTexture(data.textures[loaded.size()]));
      if(Application::tickCount()-start>=4)
        return;
      }
    }
  own      = std::move(pending->own);
  ownDust  = pending->dust;
  if(editable)
    keptNear = std::make_unique<BarrierMesh::Result>(pending->near);
  nearLand = std::make_unique<BarrierMesh::Result>(std::move(pending->near));
  if(edit!=nullptr)
    edit->applyNear(*nearLand);
  // pieces of the far lands removed by hand are left out of what is drawn
  std::vector<uint32_t> left;
  if(edit!=nullptr && !edit->far.empty() && !data.indices.empty()) {
    const auto removed = edit->applyFar(data,left);
    Log::i("distant lands of ", world, ": ", removed, " triangles removed by hand");
    }
  const auto& indices = (edit!=nullptr && !edit->far.empty()) ? left : data.indices;
  if(!indices.empty()) {
    if(textured) {
      // a texture that is nowhere to be found leaves the average colour of the material
      BackdropMesh::dropTextures(data, [this](uint32_t id) { return id<loaded.size() && loaded[id]!=nullptr; });
      for(auto& t:loaded)
        if(t==nullptr)
          t = &Resources::fallbackBlack();
      if(loaded.empty())
        loaded.push_back(&Resources::fallbackBlack());
      texArray = Resources::device().descriptors(loaded);
      }
    ownCount = data.ownIndices;
    vbo    = Resources::vbo(data.vertices.data(), data.vertices.size());
    ibo    = Resources::ibo(indices.data(), indices.size());
    }
  if(editable)
    kept = std::make_unique<BackdropMesh::Data>(std::move(data));
  ++buildCount;
  pending.reset();
  }

// colour of a material from the header of its texture
uint32_t Backdrop::colorOf(const zenkit::Material& m) {
  std::string name = m.texture;
  if(auto at = name.rfind('.'); at!=std::string::npos)
    name.resize(at);
  name += "-C.TEX";
  if(auto* node = Resources::vdfsIndex().find(name)) {
    try {
      zenkit::Texture tex;
      auto            read = node->open_read();
      tex.load(read.get());
      const uint32_t c = tex.average_color(); // ARGB
      if((c&0xFFFFFF)!=0)
        return 0xFF000000u | ((c>>16)&0xFF) | (c&0xFF00) | ((c&0xFF)<<16);
      }
    catch(const std::exception&) {
      }
    }
  return 0xFF000000u | m.color.r | (uint32_t(m.color.g)<<8) | (uint32_t(m.color.b)<<16);
  }

Backdrop::Result Backdrop::build(const std::string& world, const std::vector<Neighbour>& list, const float (*island)[2],
                                 std::shared_ptr<const zenkit::Mesh> level, int detail, bool barrier, bool openSea,
                                 BackdropMesh::Bay bay, std::vector<float> walked) {
  Workers::setThreadName("Distant lands thread");
  const auto start = Application::tickCount();

  Result ret;
  const float floor = openSea ? 0.f : BackdropMesh::floorOf(*level);
  ret.own = BackdropMesh::footprint(*level, BackdropMesh::Cell, openSea ? nullptr : &floor);
  ret.own.bay    = bay;
  ret.own.walked = std::move(walked);

  // A mod may use a name of the game for a world of its own: the built in places are only for the worlds of the game,
  // which have land at these spots
  std::vector<Neighbour> near = list;
  if(island!=nullptr && !(ret.own.covers(island[0][0],island[0][1]) && ret.own.covers(island[1][0],island[1][1]))) {
    Log::i("distant lands: ", world, " is not the world of the game, no neighbours drawn");
    near.clear();
    }

  std::unordered_map<std::string,uint32_t> colors;
  const BackdropMesh::ColorOf color = [&colors](const zenkit::Material& m) {
    auto [it,added] = colors.try_emplace(m.texture,0);
    if(added)
      it->second = colorOf(m);
    return it->second;
    };
  const BackdropMesh::OpenFile open = [](const std::string& name) -> std::unique_ptr<zenkit::Read> {
    auto* node = Resources::vdfsIndex().find(name);
    return node!=nullptr ? node->open_read() : nullptr;
    };
  ret.dust = BackdropMesh::dustOf(*level, color);
  // [PATCHES] distantLandsBarrier: only where the lands are laid into each other, so that neighbours are kept off the ways
  std::unique_ptr<BarrierMesh> wall;
  if(barrier && openSea && bay.keepOff>0.f && detail>=0 && !near.empty()) {
    for(int i=bay.open; i<3; ++i)
      ret.own.bay.at[i].radius = 0;
    auto fine = BackdropMesh::footprint(*level, BarrierMesh::Cell, &ret.own.seaLevel);
    fine.bay    = ret.own.bay;
    fine.walked = ret.own.walked;
    wall.reset(new BarrierMesh(fine,level.get()));
    }
  for(auto& error:BackdropMesh::compose(ret.data, *level, near, ret.own, detail, open, color, wall.get()))
    Log::e("distant lands: ", error);
  if(wall!=nullptr) {
    ret.near = wall->finish();
    Log::i("distant lands of ", world, ": near land as a barrier, ", int(ret.near.area*1e-4f), " ha, ", ret.near.real, " + ",
           ret.near.body, " triangles, wall of ", ret.near.line.size()/4, " pieces");
    }
  Log::i("distant lands of ", world, ", detail ", detail, ": ", ret.data.indices.size()/3, " triangles, ",
         ret.data.textures.size(), " textures, built in ", Application::tickCount()-start, " ms");
  return ret;
  }
