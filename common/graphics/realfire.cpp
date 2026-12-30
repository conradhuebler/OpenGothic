#include "realfire.h"

#include <algorithm>
#include <cmath>

#include "game/gamesession.h"
#include "graphics/visualobjects.h"
#include "graphics/worldview.h"
#include "physics/dynamicworld.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

using Kind = PfxObjects::FlameKind;

namespace {
// the flame of an open lantern, against the half extent of its fret work: where its foot stands below the middle,
// how high and how wide it is
const float LampFoot   = 0.80f;
const float LampHeight = 0.95f;
const float LampRadius = 0.20f;

// farther flames keep their sprites; the last quarter of the way fades from one to the other
float maxDistOf(Kind k) {
  switch(k) {
    case Kind::Candle: return 800.f;
    case Kind::Torch:  return 3000.f;
    case Kind::Fire:   return 4500.f;
    case Kind::Large:  return 3000.f;
    case Kind::Smoke:  break;
    case Kind::None:   break;
    }
  return 0;
  }

struct Candidate {
  PfxObjects::Flame src;
  float             dist   = 0;
  float             weight = 0;   // 0: sprites, 1: volume
  float             radius = 0;
  float             smoke  = 0;   // how much smoke of the game rises over it
  int               head   = -1;  // the flame this one is a part of
  int               sim    = -1;
  int               lamp   = -1;  // the open lantern it burns in
  };
}

void RealFire::clear(WorldView* view) {
  instances.clear();
  seen.clear();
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
  seen.clear();
  if(level<=0 && active)
    view.particles().resetFlameShares();
  active = level>0;
  ++frame;
  for(auto& s:sim)
    s.due = false;

  const uint64_t tick = world.tickCount();
  dt       = lastTick!=0 && tick>lastTick ? std::min(float(tick-lastTick)*0.001f, 1.f/30.f) : 0.f;
  lastTick = tick;
  time     = float(tick%1000000u)*0.001f;

  std::vector<PfxObjects::Flame> flames;
  view.particles().flames(camera, maxDistOf(Kind::Fire), flames);

  // smoke of the game over a flame: not a flame, it goes with the one below it
  std::vector<PfxObjects::Flame> smokes;
  for(auto& f:flames)
    if(f.kind==Kind::Smoke)
      smokes.push_back(f);
  std::erase_if(flames, [](const PfxObjects::Flame& f) { return f.kind==Kind::Smoke; });

  static std::vector<VisualObjects::Lantern> lamps;
  lamps.clear();
  if(Gothic::settingsGetI("PATCHES","lanternGlow")!=0) {
    view.findLanterns(lamps);
    std::erase_if(lamps, [](const VisualObjects::Lantern& l) { return !l.open; });
    }

  std::vector<Candidate> items;
  items.reserve(flames.size());
  for(auto& f:flames) {
    Candidate c;
    c.src    = f;
    c.dist   = (f.pos-camera).length();
    c.radius = f.radius;
    for(size_t l=0; l<lamps.size(); ++l) {
      const auto& g = lamps[l];
      const Vec3  d = f.pos-g.pos;
      if(d.x*d.x+d.z*d.z<g.radius*g.radius && std::abs(d.y)<g.half.y+30.f) {
        c.lamp = int(l);
        break;
        }
      }
    if(f.kind==Kind::Large && c.lamp<0)
      continue;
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
      // one flame in one lantern
      if(c.lamp>=0 || k.lamp>=0) {
        if(c.lamp!=k.lamp)
          continue;
        c.head = h;
        break;
        }
      if(d.x*d.x+d.z*d.z<r*r && std::abs(d.y)<0.5f*k.src.height) {
        c.head   = h;
        k.radius = std::max(k.radius, std::min(1.4f*k.src.radius, std::sqrt(d.x*d.x+d.z*d.z)+0.7f*c.src.radius));
        break;
        }
      }
    if(c.head<0)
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
        if(items[size_t(h)].src.kind==Kind::Torch && items[size_t(h)].lamp<0 && d<best) {
          best      = d;
          wanted[0] = h;
          }
        }
      }
    std::vector<std::pair<float,int>> fires;
    for(int h:heads) {
      const auto& c = items[size_t(h)];
      float       d = (c.src.pos-hero).length();
      if(c.src.kind!=Kind::Fire || c.lamp>=0 || d>1500.f)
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

  // which smoke rises over which flame
  std::vector<int> smokeHead(smokes.size(), -1);
  for(size_t i=0; i<smokes.size(); ++i) {
    float best = -1;
    for(int h:heads) {
      const auto& k = items[size_t(h)];
      if(k.src.kind==Kind::Candle || k.lamp>=0)
        continue;
      const Vec3  d  = smokes[i].pos-k.src.pos;
      const float r  = 1.5f*k.radius+25.f;
      const float d2 = d.x*d.x+d.z*d.z;
      if(d2<r*r && d.y>-0.3f*k.src.height && d.y<2.f*k.src.height && (best<0 || d2<best)) {
        best         = d2;
        smokeHead[i] = h;
        }
      }
    if(smokeHead[i]>=0)
      items[size_t(smokeHead[i])].smoke = std::max(items[size_t(smokeHead[i])].smoke, smokes[i].full);
    }

  std::vector<LightGroup::Near> near;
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
      // The sprites of a fire reach well below their emitter, the volume has a flat foot: over a fire basin, where
      // the level sets the emitter a good way above the plate, it would stand in the air. Let it down onto what is there.
      // Many such basins have no collision (cd_dynamic off): with nothing to be found it goes where the sprites end
      st.drop      = 0;
      if(src.kind==Kind::Fire) {
        const float foot = 0.3f*c.radius;
        const auto  hit  = world.physic()->ray(src.pos, src.pos-Vec3(0,foot+60.f,0));
        // FIRE.pfx: particles start 10 cm around the emitter and are 40 cm wide, so they end 30 cm below it
        st.drop = hit.hasCol ? std::max(0.f, src.pos.y-foot-hit.v.y) : std::max(0.f, 30.f-foot);
        }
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
    i.pos       = src.pos - Vec3(0, src.kind==Kind::Candle ? 1.21f*src.height : 0.3f*c.radius+st.drop, 0);
    i.radius    = c.radius*(0.5f+0.5f*grow);
    i.height    = src.height*grow;
    i.intensity = c.weight*std::min(1.f, src.full*1.5f);
    i.seed      = float((src.id*2654435761u)%997u)/997.f;
    i.kind      = src.kind==Kind::Candle ? 0.f : (src.kind==Kind::Torch ? 1.f : 2.f);
    i.smoke     = std::min(1.f, c.smoke*1.5f);
    if(c.lamp>=0) {
      // In a lantern a small ragged flame stands on the floor of the cage, whatever effect the game has there
      const auto& g = lamps[size_t(c.lamp)];
      const float w = std::min(g.half.x, g.half.z);
      i.pos    = Vec3(g.pos.x, g.pos.y - LampFoot*g.half.y, g.pos.z);
      i.radius = LampRadius*w*(0.6f+0.4f*grow);
      i.height = LampHeight*g.half.y*grow;
      i.kind   = 1.f;
      i.smoke  = 0;
      }

    // the flame rises and sinks with the light that it throws
    if(st.light<0 || frame-st.lightAt>120u) {
      near.clear();
      view.lights().lightsNear(src.pos, 1.5f*c.radius+90.f, near);
      float best = -1;
      st.light   = -1;
      for(auto& l:near) {
        const float d = (l.pos-src.pos).quadLength();
        if(l.flame && l.lit && (best<0 || d<best)) {
          best     = d;
          st.light = int64_t(l.id);
          }
        }
      // not every frame, and not all flames in the same one
      st.lightAt = st.light>=0 ? frame : frame-90u-uint32_t(src.id%30u);
      }
    i.flicker = st.light>=0 ? view.lights().flameFlicker(uint32_t(st.light)) : 1.f;

    // the air as the flame feels it; the flame rises with about that speed
    Vec3        air  = wind - st.velocity*(src.kind==Kind::Candle ? 0.f : 0.8f);
    // the lantern keeps the wind off its flame
    if(c.lamp>=0)
      air = Vec3();
    const float rise = src.kind==Kind::Fire ? 190.f : (src.kind==Kind::Torch ? 140.f : 60.f);
    Vec3        lean = air*(i.height/rise);
    const float len  = std::sqrt(lean.x*lean.x+lean.z*lean.z);
    const float most = 1.4f*i.height;
    if(len>most)
      lean *= most/len;
    lean.y = std::clamp(lean.y, -0.4f*i.height, 0.4f*i.height);
    i.lean = lean;

    // nothing that is not a number goes to the shaders
    if(!std::isfinite(i.pos.x+i.pos.y+i.pos.z+i.lean.x+i.lean.y+i.lean.z+i.radius+i.height+i.flicker) || i.height<=0 || i.radius<=0)
      continue;
    {
      Instance w = i;
      w.intensity = std::min(1.f, src.full*1.5f);
      seen.push_back(w);
    }
    if(level<=0 || c.weight<=0)
      continue;

    if(c.sim>=0) {
      auto&       s    = sim[size_t(c.sim)];
      const bool  fire = src.kind==Kind::Fire;
      s.cell     = fire ? 4.5f : 2.4f;
      // the foot stands a fifth above the floor of the box
      const Vec3 boxNow = i.pos - Vec3(float(GridX)*0.5f, float(GridY)*0.18f, float(GridZ)*0.5f)*s.cell;
      Vec3       shift  = s.reset ? Vec3() : boxNow-s.boxMin;
      if(shift.quadLength()>100.f*100.f) {
        s.reset = true;
        shift   = Vec3();
        }
      // The flow is stepped 60 times a second at most. Every step blurs the gas a little, and with more steps a
      // second the heat would not get as far up as the flame is high. Between steps the box stays where it is
      s.pending  = s.reset ? 0.f : s.pending+dt;
      s.step     = 0;
      if(s.reset || s.pending>=1.f/60.f-0.0005f) {
        s.step = s.reset ? 0.f : std::min(s.pending, 1.f/30.f);
        // a running hero would blow the flame thin and out of its box: faster moves count for less
        const float fastest = 120.f*std::max(s.step, 1.f/240.f);
        if(shift.length()>fastest)
          shift *= fastest/shift.length();
        s.shift   = shift;
        s.boxMin  = boxNow;
        s.pending = 0;
        s.due     = true;
        } else {
        s.due     = false;
        }
      const Vec3 boxMin = s.boxMin;
      // The grid of a fire of logs knows no wind: a flame that is blown over leaves so small a box. Its flow only
      // stirs the flame, the wind bends it by the rule of level 1 (flameMarch in shader/fire/flame.glsl)
      s.wind     = fire ? Vec3() : wind;
      s.source   = (i.pos-boxMin)*(1.f/s.cell) + Vec3(0, fire ? 0.5f : 1.f, 0);
      s.radius   = std::max(3.5f, 1.1f*i.radius/s.cell);
      s.buoyancy = fire ? 700.f : 1600.f;
      // the gas stays warm far above the flame: fire.frag asks the grid where the flame has gone, up to its tips
      s.cooling  = (fire ? 0.22f : 0.3f)/std::max(0.5f, grow);
      s.speed    = fire ? 140.f : 130.f;
      s.confinement = fire ? 12.f : 8.f;
      s.patchy   = fire ? 3.f : 4.f;
      s.spots    = fire ? 0.36f : 0.f;
      s.stir     = 0.6f;
      s.maxDrift = 1.5f*i.height;
      s.age      = s.reset ? 0.f : s.age+s.step;
      i.sim      = c.sim;
      i.boxMin   = boxMin;
      i.cell     = s.cell;
      i.simMix   = std::clamp((s.age-0.4f)/0.8f, 0.f, 1.f);
      // a gale blows the gas of a torch out of its box: then the rule bends the flame. The motion of the hand is
      // no reason, the grid takes only 1.2 m/s of it
      if(!fire)
        i.simMix *= 1.f - std::clamp((wind.length()/rise-0.6f)/0.4f, 0.f, 1.f);
      // a flame that dies is fed less
      s.radius  *= grow;
      }
    instances.push_back(i);
    }
  std::erase_if(state, [this](const auto& s) { return s.second.seen!=frame; });

  // the smoke of the game gives way with the sprites of its flame: the volume has its own (shader/fire/flame.glsl)
  if(level>0) for(size_t i=0; i<smokes.size(); ++i)
    view.particles().setFlameShare(smokes[i], smokeHead[i]>=0 ? 1.f-items[size_t(smokeHead[i])].weight : 1.f);
  // sprites give way as far as the volume takes over, also those of the parts of a fire
  if(level>0) for(auto& c:items) {
    const auto& head  = c.head<0 ? c : items[size_t(c.head)];
    const bool  drawn = std::find(heads.begin(), heads.end(), c.head<0 ? int(&c-items.data()) : c.head)!=heads.end();
    view.particles().setFlameShare(c.src, drawn ? 1.f-head.weight : 1.f);
    }
  }
