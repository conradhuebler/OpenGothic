#include "grassbend.h"

#include <algorithm>
#include <cmath>

#include "world/objects/npc.h"
#include "world/world.h"

using namespace Tempest;

static constexpr float    Reach     = 2500; // cm from the camera
static constexpr size_t   MaxLive   = 12;
static constexpr float    Step      = 30;   // cm walked between two points of a trail
static constexpr uint64_t TrailTime = 1600; // ms
static constexpr float    Body      = 55;   // cm, the reach of a push, as in shader/wind.glsl

void GrassBend::clear() {
  trail.clear();
  walkers.clear();
  count = 0;
  }

void GrassBend::update(const World& world, const Vec3& camera, uint64_t time) {
  if(time<lastTime)
    clear(); // another world or a loaded game
  lastTime = time;

  std::vector<std::pair<float,const Npc*>> near;
  for(uint32_t i=0; i<world.npcCount(); ++i) {
    const Npc* npc = const_cast<World&>(world).npcById(i);
    if(npc==nullptr || npc->isDead())
      continue;
    const float dist = (npc->position()-camera).length();
    if(dist<Reach)
      near.emplace_back(npc==world.player() ? 0.f : dist, npc);
    }
  std::sort(near.begin(), near.end(), [](auto& l, auto& r) { return l.first<r.first; });
  if(near.size()>MaxLive)
    near.resize(MaxLive);

  count = 0;
  for(auto& [dist,npc]:near) {
    const Vec3 pos = npc->position();
    auto [it,fresh] = walkers.try_emplace(npc, Walker{pos, time, pos, 0.f});
    auto& w = it->second;
    if(!fresh && time>w.seen) {
      const float v = (pos-w.before).length()*1000.f/float(time-w.seen);
      w.speed  = w.speed*0.8f + std::min(v,1000.f)*0.2f;
      w.before = pos;
      }
    const float step = (pos-w.last).length();
    // a jump is a teleport, nobody walked there
    if(fresh || step>300.f)
      w.last = pos;
    else if(step>=Step) {
      trail.push_back(Trail{w.last, time});
      w.last = pos;
      }
    w.seen = time;
    // up to a quarter more from a run
    const float run = std::clamp((w.speed-200.f)/300.f, 0.f, 1.f);
    point[count++] = Vec4(pos.x, pos.y, pos.z, 1.f+0.25f*run);
    }
  std::erase_if(walkers, [&](auto& w) { return w.second.seen!=time; });
  std::erase_if(trail,   [&](auto& t) { return time-t.time>TrailTime; });
  if(trail.size()>MaxPoints)
    trail.erase(trail.begin(), trail.end()-std::ptrdiff_t(MaxPoints));

  const size_t live = count;
  for(size_t i=trail.size(); i>0 && count<MaxPoints; --i) {
    const auto& t   = trail[i-1];
    const float age = float(time-t.time)*0.001f;
    // a damped swing around the rest position, fading out before the point is dropped
    float k = std::exp(-age/0.5f)*std::cos(age*8.f)*std::min(1.f, (float(TrailTime)*0.001f-age)/0.4f);
    // no second push right where the character still stands
    for(size_t r=0; r<live; ++r) {
      const Vec3 d = Vec3(point[r].x, point[r].y, point[r].z) - t.pos;
      if(d.length()<Body)
        k *= d.length()/Body;
      }
    point[count++] = Vec4(t.pos.x, t.pos.y, t.pos.z, k);
    }
  }
