#include "heathaze.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "graphics/lightgroup.h"
#include "graphics/pfx/pfxobjects.h"
#include "graphics/worldview.h"
#include "world/world.h"

using namespace Tempest;

static const float MaxDist  = 4500; // cm, for a camp fire; smaller flames are seen from less far
static const float LavaDist = 6000;

static float fade(float dist, float maxDist) {
  return 1.f - std::clamp((dist-0.6f*maxDist)/(0.4f*maxDist), 0.f, 1.f);
  }

float HeatHaze::exposureOf(World& world, uint64_t id, const Vec3& at) {
  auto& s = shelter[id];
  if(s.seen==0 || (s.at-at).quadLength()>50.f*50.f) {
    s.at       = at;
    s.exposure = world.windExposure(at);
    }
  s.seen = frame;
  return s.exposure;
  }

void HeatHaze::update(World& world, const WorldView& view, const Vec3& camera, float strength) {
  sources.clear();
  if(strength<=0)
    return;
  ++frame;
  if(frame==0)
    frame = 1;

  struct Item {
    Source src;
    float  dist = 0;
    };
  std::vector<Item> items;
  auto add = [&](const Vec3& pos, float power, uint64_t id) {
    // from the thin thread of a candle (0.12) to the column of a camp fire (1) and the flames of a fire storm
    const float p    = std::min(power, 1.4f);
    const float dist = (pos-camera).length();
    Item it;
    it.dist          = dist;
    it.src.pos       = pos;
    it.src.radius    = 3.f + 40.f*p;
    it.src.height    = 30.f + 250.f*p;
    it.src.amplitude = (0.3f + 1.8f*p)*strength*fade(dist, MaxDist*std::min(p, 1.f));
    it.src.exposure  = exposureOf(world, id, pos);
    it.src.speed     = 30.f + 95.f*p;
    if(it.src.amplitude>0)
      items.push_back(it);
    };
  std::vector<PfxObjects::Hot> flames;
  view.particles().hotEmitters(camera, MaxDist, flames);
  for(auto& i:flames)
    add(i.pos, i.power, i.id);
  std::vector<LightGroup::Hot> hot;
  view.lights().hotLights(camera, MaxDist, hot);
  for(auto& i:hot)
    add(i.pos, i.power, uint64_t(i.id));
  for(auto& at:world.lavaPlaces()) {
    const float dist = (at-camera).length();
    if(dist>=LavaDist)
      continue;
    Item it;
    it.dist          = dist;
    it.src.pos       = at;
    it.src.radius    = 260.f;
    it.src.height    = 320.f;
    it.src.amplitude = 1.5f*strength*fade(dist, LavaDist);
    it.src.exposure  = 0.3f; // lava lies in caves and craters
    it.src.speed     = 70.f;
    items.push_back(it);
    }
  std::erase_if(shelter, [this](const auto& s) { return s.second.seen!=frame; });

  // the larger column first: several lights of one fire make one column
  std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
    return std::tie(b.src.radius, a.dist) < std::tie(a.src.radius, b.dist);
    });
  std::vector<Item> kept;
  for(auto& i:items) {
    bool doubled = false;
    for(auto& k:kept) {
      if(k.src.radius>=200.f && i.src.radius>=200.f)
        continue; // lava, already apart
      const Vec3  d = k.src.pos-i.src.pos;
      const float r = 1.5f*k.src.radius;
      if(d.x*d.x+d.z*d.z<r*r && std::abs(d.y)<0.6f*k.src.height) {
        doubled = true;
        break;
        }
      }
    if(!doubled)
      kept.push_back(i);
    }
  if(kept.size()>MaxSources) {
    std::partial_sort(kept.begin(), kept.begin()+MaxSources, kept.end(),
                      [](const Item& a, const Item& b) { return a.dist<b.dist; });
    kept.resize(MaxSources);
    }
  sources.reserve(kept.size());
  for(auto& i:kept)
    sources.push_back(i.src);
  }
