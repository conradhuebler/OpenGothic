#include "heathaze.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <tuple>

#include "game/gamesession.h"
#include "gothic.h"
#include "graphics/lightgroup.h"
#include "graphics/pfx/pfxobjects.h"
#include "graphics/roofmap.h"
#include "graphics/worldview.h"
#include "world/world.h"

using namespace Tempest;

static const float MaxDist  = 4500; // cm, for a camp fire; smaller flames are seen from less far
static const float LavaDist = 6000;

static float smooth(float a, float b, float x) {
  const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

// Share of the shimmer of the ground that a world has, 0..1
static float heatOfWorld(std::string_view name) {
  if(auto at = name.find_last_of("/\\"); at!=std::string_view::npos)
    name.remove_prefix(at+1);
  if(auto at = name.find('.'); at!=std::string_view::npos)
    name = name.substr(0,at);
  std::string stem(name);
  for(auto& c:stem)
    c = char(std::toupper(static_cast<unsigned char>(c)));

  // Gothic.ini, else the ini of the mod, else by the name
  std::string text(Gothic::settingsGetS("HEAT",stem));
  if(text.empty())
    text = std::string(Gothic::modSettingsGetS("OPENGOTHIC_HEAT",stem));
  if(!text.empty())
    return float(std::clamp(std::atoi(text.c_str()),0,200))*0.01f;
  return (stem.find("DESERT")!=std::string::npos || stem.find("VARANT")!=std::string::npos) ? 1.f : 0.f;
  }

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

// Heat of the ground at this hour under this sky, 0..1
float HeatHaze::groundHeat(World& world, const WorldView& view, const Vec3& camera) {
  if(hotWorld!=world.name()) {
    hotWorld = std::string(world.name());
    hot      = heatOfWorld(hotWorld);
    }
  auto* game = Gothic::inst().gameSession();
  if(hot<=0 || game==nullptr)
    return 0;

  // rooms of the level, and under a roof of rock or wood
  bool indoor = !world.roomAt(camera).empty();
  if(auto* roof = world.roofMap(); !indoor && roof!=nullptr && !roof->isEmpty())
    indoor = roof->heightAt(camera.x,camera.z) > camera.y+250.f;
  const uint64_t tick = world.tickCount();
  const float    step = float(tick>=outdoorAt ? tick-outdoorAt : 0)/1000.f;
  if(outdoorAt==0 || step>1.f)
    outdoor = indoor ? 0.f : 1.f; else
    outdoor = std::clamp(outdoor + (indoor ? -step : step), 0.f, 1.f);
  outdoorAt = tick;

  // the ground takes its time to heat up, and keeps the heat into the afternoon
  const float hour = float(world.time().timeInDay().toInt())/float(gtime(1,0).toInt());
  const float day  = smooth(8.f,12.f,hour)*(1.f-smooth(15.f,18.5f,hour));
  const float sun  = smooth(0.1f,0.45f,view.sky().sunLight().dir().y);

  const auto& w   = game->weather();
  const float sky = (1.f-smooth(0.3f,0.75f,w.clouds()))*(1.f-smooth(0.02f,0.2f,w.rain()))*
                    (1.f-smooth(0.05f,0.4f,w.fog()))*(1.f-smooth(0.05f,0.5f,w.wetness()));
  return hot*day*sun*sky*outdoor;
  }

void HeatHaze::update(World& world, const WorldView& view, const Vec3& camera, float strength) {
  sources.clear();
  ground = 0;
  if(strength<=0)
    return;
  ground = strength*groundHeat(world,view,camera);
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
