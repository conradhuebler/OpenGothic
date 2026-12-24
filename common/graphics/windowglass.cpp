#include "windowglass.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <algorithm>
#include <cmath>

#include "graphics/shaders.h"
#include "graphics/worldview.h"
#include "physics/dynamicworld.h"
#include "world/world.h"

using namespace Tempest;

static const float  PaintedDist = 7000;  // cm
static const float  GlassDist   = 14000;
static const float  PeopleDist  = 800;   // behind a window
static const size_t MaxVertices = 16384;
static const int    Looks       = 8;     // panes looked at anew per frame

static bool blocked(World& world, const Vec3& from, const Vec3& to) {
  return world.physic()->ray(from,to).hasCol;
  }

WindowGlass::Kind WindowGlass::classify(World& world, const WindowData::Pane& p) const {
  const Vec3 front = p.center + p.normal*60.f;
  if(p.glass) {
    // rays see one face of a wall only, hence both ways
    const Vec3 a = p.center - p.normal*3.f;
    const Vec3 b = p.center - p.normal*2000.f;
    if(blocked(world,a,b) || blocked(world,b,a))
      return Real;
    // any roof will do, the halls with church windows are high
    return !world.roomAt(front).empty() || blocked(world, front, front+Vec3(0,8000,0)) ? Backlit : Ignore;
    }
  if(p.side!=WindowData::Unknown)
    return p.side==WindowData::Inside ? Room : Street;
  if(!world.roomAt(front).empty())
    return Room;
  // a hall without a sector. An eave over a facade is not a room: a roof and walls on most sides
  if(!blocked(world, front, front+Vec3(0,1500,0)))
    return Street;
  int walls = 0;
  for(auto& d:{Vec3(1,0,0), Vec3(-1,0,0), Vec3(0,0,1), Vec3(0,0,-1)})
    walls += blocked(world, front, front+d*1500.f) ? 1 : 0;
  return walls>=3 ? Room : Street;
  }

void WindowGlass::update(World& world, const WorldView& view, const Vec3& camera, float strength, bool painted) {
  paneGpu.clear();
  vert.clear();
  draws.clear();
  uploaded = false;

  const WindowData* d = world.windowData();
  if(d==nullptr || d->serial!=serial) {
    data   = d;
    serial = d!=nullptr ? d->serial : 0;
    state.assign(d!=nullptr ? d->panes.size() : 0, State());
    textures.clear();
    if(d!=nullptr)
      for(auto& i:d->textures)
        textures.push_back(Resources::loadTexture(i));
    }
  if(data==nullptr || (strength<=0 && !painted))
    return;

  const uint64_t now = Application::tickCount();
  const float    dt  = lastTick==0 ? 0.f : std::min(float(now-lastTick)*0.001f, 0.1f);
  lastTick = now;
  ++frame;

  struct Item {
    uint32_t id;
    float    dist;
    float    fade;
    };
  std::vector<Item> items;
  for(size_t i=0; i<data->panes.size(); ++i) {
    auto& p = data->panes[i];
    if(p.glass ? strength<=0 : !painted)
      continue;
    const float max  = p.glass ? GlassDist : PaintedDist;
    const float dist = (p.center-camera).length();
    if(dist<max)
      items.push_back({uint32_t(i), dist, std::clamp((max-dist)/(0.25f*max), 0.f, 1.f)});
    }
  std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.dist<b.dist; });
  if(items.size()>MaxPanes)
    items.resize(MaxPanes);

  int looks = Looks;
  for(auto& i:items) {
    auto& s = state[i.id];
    if(s.kind<0 && looks>0) {
      auto& p = data->panes[i.id];
      s.kind = int8_t(classify(world, p));
      // how far below the pane the floor is, on the side one looks at
      const Vec3 from = p.center + p.normal*150.f;
      const auto down = world.physic()->ray(from, from-Vec3(0,3000,0));
      s.height = down.hasCol ? std::max(from.y-down.v.y, 0.f) : 400.f;
      --looks;
      }
    }
  std::erase_if(items, [this](const Item& i) { return state[i.id].kind<0 || state[i.id].kind==Ignore; });
  std::sort(items.begin(), items.end(), [this](const Item& a, const Item& b) {
    return data->panes[a.id].texture < data->panes[b.id].texture;
    });

  const Vec3 toSun = view.mainLight().dir();
  int rays = Looks;
  for(auto& it:items) {
    auto& p    = data->panes[it.id];
    auto& s    = state[it.id];
    auto  kind = Kind(s.kind);
    if(vert.size()+p.vertexCount>MaxVertices)
      break;

    // the sun on the pane: through it into the room one looks at, or mirrored in it
    const bool  through = (kind==Real || kind==Room);
    const float facing  = Vec3::dotProduct(toSun, p.normal)*(through ? -1.f : 1.f);
    if(kind!=Backlit && ((s.sun<0 && rays>0) || (frame+it.id)%64==0)) {
      // the wall of a house is about that thick
      const Vec3 from = p.center + p.normal*(through ? -100.f : 8.f);
      const bool lit  = facing>0.05f && toSun.y>0 && !blocked(world, from, from+toSun*20000.f);
      if(s.sun<0)
        --rays;
      s.sun = lit ? 1.f : 0.f;
      }
    if(kind!=Backlit && kind!=Real && ((frame+it.id)%32==0 || s.seen+1!=frame))
      s.inhabited = world.fires().isInhabited(p.center, p.normal, PeopleDist);
    const float to = s.inhabited ? 1.f : 0.f;
    if(s.seen+1!=frame)
      s.lamp = to; // nobody has seen it go on
    else
      s.lamp += std::clamp(to-s.lamp, -dt*0.7f, dt*0.7f);
    s.seen = frame;

    // light that falls out of the pane towards the side one looks at
    Vec3  dir;
    float mode = 0;
    if(kind==Backlit) {
      dir  = p.normal - Vec3(0,0.9f,0);
      mode = 1;
      }
    else if(through && s.sun>0 && facing>0.1f) {
      dir  = toSun*(-1.f);
      mode = 2;
      }
    else if(kind==Street && s.lamp>0) {
      dir  = p.normal - Vec3(0,1.f,0);
      mode = 3;
      }
    dir = dir.length()>0 ? Vec3::normalize(dir) : Vec3(0,-1,0);
    // the light is followed down to the floor
    const float reach = std::clamp(s.height/std::max(-dir.y, 0.2f) + 300.f, 500.f, 3000.f);

    const float seed = std::fmod(std::abs(p.center.x*0.0137f + p.center.y*0.0291f + p.center.z*0.0173f), 1.f);
    const float amp  = it.fade*(p.glass ? strength : 1.f);

    Gpu g;
    g.center = Vec4(p.center.x, p.center.y, p.center.z, float(kind));
    g.u      = Vec4(p.u.x, p.u.y, p.u.z, float(p.style));
    g.v      = Vec4(p.v.x, p.v.y, p.v.z, std::max(s.sun,0.f));
    g.normal = Vec4(p.normal.x, p.normal.y, p.normal.z, s.lamp);
    g.uv     = Vec4(p.uv.x, p.uv.y, p.uvU.x, p.uvU.y);
    g.uvV    = Vec4(p.uvV.x, p.uvV.y, seed, amp);
    g.light  = Vec4(dir.x, dir.y, dir.z, mode);
    g.more   = Vec4(reach, 0, 0, 0);

    if(draws.empty() || draws.back().texture!=p.texture)
      draws.push_back({p.texture, uint32_t(paneGpu.size()), 0, uint32_t(vert.size()), 0});
    const float id = float(paneGpu.size());
    for(uint32_t i=0; i<p.vertexCount; ++i) {
      const Vec3& v = data->vertices[p.firstVertex+i];
      vert.emplace_back(v.x, v.y, v.z, id);
      }
    paneGpu.push_back(g);
    draws.back().paneCount++;
    draws.back().vertexCount += p.vertexCount;
    }
  }

void WindowGlass::upload(uint8_t fId) {
  if(uploaded)
    return;
  uploaded = true;
  auto& device = Resources::device();
  if(paneSsbo[fId].isEmpty()) {
    paneSsbo[fId] = device.ssbo(BufferHeap::Upload, Tempest::Uninitialized, MaxPanes*sizeof(Gpu));
    vertSsbo[fId] = device.ssbo(BufferHeap::Upload, Tempest::Uninitialized, MaxVertices*sizeof(Vec4));
    }
  paneSsbo[fId].update(paneGpu.data(), 0, paneGpu.size()*sizeof(Gpu));
  vertSsbo[fId].update(vert.data(),    0, vert.size()*sizeof(Vec4));
  }

void WindowGlass::drawLight(Encoder<CommandBuffer>& cmd, uint8_t fId, const LightInput& in) {
  if(isEmpty())
    return;
  upload(fId);
  auto& shaders = Shaders::inst();

  cmd.setDebugMarker("Window light");
  cmd.setPushData(&in.originLwc, sizeof(in.originLwc));
  cmd.setBinding(0, in.scene);
  cmd.setBinding(1, paneSsbo[fId]);
  cmd.setBinding(3, in.diffuse, Sampler::nearest());
  cmd.setBinding(4, in.normal,  Sampler::nearest());
  cmd.setBinding(5, in.depth,   Sampler::nearest());
  for(auto& i:draws) {
    if(textures[i.texture]==nullptr)
      continue;
    cmd.setBinding(2, *textures[i.texture], Sampler::trillinear());
    cmd.setPipeline(shaders.windowLight);
    cmd.draw(nullptr, 0, 36, i.firstPane, i.paneCount);
    }
  }

void WindowGlass::drawPanes(Encoder<CommandBuffer>& cmd, uint8_t fId, const StorageBuffer& scene, const Attachment& skyLut,
                            Attachment& color, ZBuffer& depth) {
  if(isEmpty())
    return;
  upload(fId);
  auto& shaders = Shaders::inst();

  cmd.setDebugMarker("Window panes");
  cmd.setFramebuffer({{color, Tempest::Preserve, Tempest::Preserve}}, {depth, Tempest::Preserve, Tempest::Preserve});
  cmd.setBinding(0, scene);
  cmd.setBinding(1, paneSsbo[fId]);
  cmd.setBinding(3, vertSsbo[fId]);
  cmd.setBinding(4, skyLut, Sampler::bilinear(ClampMode::ClampToEdge));
  for(auto& i:draws) {
    if(textures[i.texture]==nullptr)
      continue;
    cmd.setBinding(2, *textures[i.texture], Sampler::trillinear());
    cmd.setPipeline(shaders.windowPane);
    cmd.draw(nullptr, i.firstVert, i.vertexCount);
    }
  }
