#include "realfire.h"

#include <algorithm>
#include <cmath>

#include "game/gamesession.h"
#include "graphics/worldview.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

using Kind = PfxObjects::FlameKind;

namespace {
// farther flames keep their sprites; the last quarter of the way fades from one to the other
float maxDistOf(Kind k) {
  switch(k) {
    case Kind::Candle: return 800.f;
    case Kind::Torch:  return 3000.f;
    case Kind::Fire:   return 4500.f;
    case Kind::None:   break;
    }
  return 0;
  }

struct Candidate {
  PfxObjects::Flame src;
  float             dist   = 0;
  float             weight = 0;   // 0: sprites, 1: volume
  float             radius = 0;
  int               head   = -1;  // the flame this one is a part of
  int               sim    = -1;
  };
}

void RealFire::clear(WorldView* view) {
  instances.clear();
  for(auto& i:sim)
    i = Sim();
  state.clear();
  if(active && view!=nullptr)
    view->particles().resetFlameShares();
  active = false;
  dt     = 0;
  }

void RealFire::update(World& world, WorldView& view, const Vec3& camera, int level) {
  instances.clear();
  active = true;
  ++frame;

  const uint64_t tick = world.tickCount();
  dt       = lastTick!=0 && tick>lastTick ? std::min(float(tick-lastTick)*0.001f, 1.f/30.f) : 0.f;
  lastTick = tick;
  time     = float(tick%1000000u)*0.001f;

  std::vector<PfxObjects::Flame> flames;
  view.particles().flames(camera, maxDistOf(Kind::Fire), flames);

  std::vector<Candidate> items;
  items.reserve(flames.size());
  for(auto& f:flames) {
    Candidate c;
    c.src    = f;
    c.dist   = (f.pos-camera).length();
    c.radius = f.radius;
    const float far = maxDistOf(f.kind);
    c.weight = std::clamp((far-c.dist)/(0.25f*far), 0.f, 1.f);
    items.push_back(c);
    }
  // the large flame first: several emitters of one fire make one volume
  std::sort(items.begin(), items.end(), [](const Candidate& a, const Candidate& b) {
    if(a.src.radius!=b.src.radius)
      return a.src.radius>b.src.radius;
    return a.dist<b.dist;
    });
  std::vector<int> heads;
  for(size_t i=0; i<items.size(); ++i) {
    auto& c = items[i];
    for(int h:heads) {
      auto&       k = items[size_t(h)];
      const Vec3  d = c.src.pos-k.src.pos;
      const float r = 0.8f*k.src.radius + 0.3f*c.src.radius;
      if(d.x*d.x+d.z*d.z<r*r && std::abs(d.y)<0.5f*k.src.height) {
        c.head   = h;
        k.radius = std::max(k.radius, std::min(1.4f*k.src.radius, std::sqrt(d.x*d.x+d.z*d.z)+0.7f*c.src.radius));
        break;
        }
      }
    if(c.head<0 && c.weight>0)
      heads.push_back(int(i));
    }
  std::sort(heads.begin(), heads.end(), [&](int a, int b) { return items[size_t(a)].dist<items[size_t(b)].dist; });
  if(heads.size()>MaxFlames)
    heads.resize(MaxFlames);

  // grids: the torch in the hero's hand first, then the camp fires closest to him
  std::array<int,MaxSims> wanted = {-1,-1,-1};
  if(level>=2) {
    const Npc* pl   = world.player();
    const Vec3 hero = pl!=nullptr ? pl->centerPosition() : camera;
    if(pl!=nullptr && pl->isUsingTorch()) {
      float best = 200.f*200.f;
      for(int h:heads) {
        const float d = (items[size_t(h)].src.pos-hero).quadLength();
        if(items[size_t(h)].src.kind==Kind::Torch && d<best) {
          best      = d;
          wanted[0] = h;
          }
        }
      }
    std::vector<std::pair<float,int>> fires;
    for(int h:heads) {
      const auto& c = items[size_t(h)];
      float       d = (c.src.pos-hero).length();
      if(c.src.kind!=Kind::Fire || d>1500.f)
        continue;
      for(auto& s:sim)
        if(s.active && s.id==c.src.id)
          d -= 150.f; // two fires equally far do not take turns
      fires.push_back({d,h});
      }
    std::sort(fires.begin(), fires.end());
    for(size_t i=0; i<fires.size() && i+1<MaxSims; ++i)
      wanted[i+1] = fires[i].second;
    }

  // a flame keeps its grid as long as it is wanted
  std::array<bool,MaxSims> keep = {};
  std::array<bool,MaxSims> done = {};
  for(size_t s=0; s<MaxSims; ++s)
    for(size_t w=0; w<MaxSims; ++w)
      if(sim[s].active && wanted[w]>=0 && !done[w] && items[size_t(wanted[w])].src.id==sim[s].id) {
        items[size_t(wanted[w])].sim = int(s);
        keep[s] = true;
        done[w] = true;
        break;
        }
  for(size_t s=0; s<MaxSims; ++s) {
    if(!keep[s])
      sim[s] = Sim(); else
      sim[s].reset = false;
    }
  for(size_t w=0; w<MaxSims; ++w) {
    if(wanted[w]<0 || done[w])
      continue;
    for(size_t s=0; s<MaxSims; ++s)
      if(!sim[s].active) {
        sim[s].active = true;
        sim[s].reset  = true;
        sim[s].id     = items[size_t(wanted[w])].src.id;
        items[size_t(wanted[w])].sim = int(s);
        break;
        }
    }

  float storm = 0, gustPhase = 0;
  if(auto game = Gothic::inst().gameSession()) {
    storm     = std::min(game->weather().wind(), 1.5f);
    gustPhase = game->weather().gustPhase();
    }

  for(auto it = heads.rbegin(); it!=heads.rend(); ++it) {
    auto&       c   = items[size_t(*it)];
    const auto& src = c.src;
    auto&       st  = state[src.id];
    if(st.seen==0 || st.seen+1!=frame || (src.pos-st.pos).quadLength()>200.f*200.f) {
      st.pos      = src.pos;
      st.velocity = Vec3();
      }
    if(st.exposure<0 || (st.shelterAt-src.pos).quadLength()>50.f*50.f) {
      st.shelterAt = src.pos;
      st.exposure  = world.windExposure(src.pos);
      }
    const Vec3 moved = src.pos-st.pos;
    if(dt>0) {
      const float k = 1.f-std::exp(-dt/0.12f);
      st.velocity += (moved*(1.f/dt) - st.velocity)*k;
      st.pos       = src.pos;
      }
    st.seen = frame;

    // as heatWind in shader/heat_haze.glsl, so that flames and hot air lean alike
    const float gust = std::clamp(0.5f + 0.3f*std::sin(src.pos.z*0.0004f - gustPhase) +
                                  0.2f*std::sin(src.pos.z*0.0011f + src.pos.x*0.0006f - 2.f*gustPhase), 0.f, 1.f);
    const Vec3  wind = Vec3(0, 0, st.exposure*(8.f + 110.f*storm*(0.4f + 1.2f*gust)));

    const float grow = std::sqrt(src.full);
    Instance i;
    i.pos       = src.pos - Vec3(0, src.kind==Kind::Candle ? 0.45f*src.height : 0.3f*c.radius, 0);
    i.radius    = c.radius*(0.5f+0.5f*grow);
    i.height    = src.height*grow;
    i.intensity = c.weight*std::min(1.f, src.full*1.5f);
    i.seed      = float((src.id*2654435761u)%997u)/997.f;

    // the air as the flame feels it; the flame rises with about that speed
    Vec3        air  = wind - st.velocity*(src.kind==Kind::Candle ? 0.f : 0.8f);
    const float rise = src.kind==Kind::Fire ? 190.f : (src.kind==Kind::Torch ? 140.f : 60.f);
    Vec3        lean = air*(i.height/rise);
    const float len  = std::sqrt(lean.x*lean.x+lean.z*lean.z);
    const float most = 1.4f*i.height;
    if(len>most)
      lean *= most/len;
    lean.y = std::clamp(lean.y, -0.4f*i.height, 0.4f*i.height);
    i.lean = lean;

    if(c.sim>=0) {
      auto&       s    = sim[size_t(c.sim)];
      const bool  fire = src.kind==Kind::Fire;
      s.cell     = fire ? 4.5f : 2.4f;
      // the foot stands a fifth above the floor of the box
      const Vec3 boxMin = i.pos - Vec3(float(GridX)*0.5f, float(GridY)*0.18f, float(GridZ)*0.5f)*s.cell;
      s.shift    = s.reset ? Vec3() : boxMin-s.boxMin;
      if(s.shift.quadLength()>100.f*100.f) {
        s.reset = true;
        s.shift = Vec3();
        }
      // a running hero would blow the flame thin and out of its box: faster moves count for less
      const float fastest = 120.f*std::max(dt, 1.f/240.f);
      if(s.shift.length()>fastest)
        s.shift *= fastest/s.shift.length();
      s.boxMin   = boxMin;
      s.wind     = wind;
      s.source   = (i.pos-boxMin)*(1.f/s.cell) + Vec3(0, fire ? 0.5f : 1.f, 0);
      s.radius   = std::max(3.5f, (fire ? 1.f : 0.8f)*i.radius/s.cell);
      s.buoyancy = fire ? 700.f : 1600.f;
      s.cooling  = (fire ? 0.22f : 0.85f)/std::max(0.5f, grow);
      s.speed    = fire ? 140.f : 130.f;
      s.confinement = fire ? 12.f : 14.f;
      s.patchy   = fire ? 3.f : 4.f;
      s.spots    = fire ? 0.36f : 0.f;
      s.age      = s.reset ? 0.f : s.age+dt;
      i.sim      = c.sim;
      i.boxMin   = boxMin;
      i.cell     = s.cell;
      i.simMix   = std::clamp((s.age-0.25f)/0.6f, 0.f, 1.f);
      // a flame that dies is fed less
      s.radius  *= grow;
      }
    instances.push_back(i);
    }
  std::erase_if(state, [this](const auto& s) { return s.second.seen!=frame; });

  // sprites give way as far as the volume takes over, also those of the parts of a fire
  for(auto& c:items) {
    const auto& head  = c.head<0 ? c : items[size_t(c.head)];
    const bool  drawn = std::find(heads.begin(), heads.end(), c.head<0 ? int(&c-items.data()) : c.head)!=heads.end();
    view.particles().setFlameShare(c.src, drawn ? 1.f-head.weight : 1.f);
    }
  }
