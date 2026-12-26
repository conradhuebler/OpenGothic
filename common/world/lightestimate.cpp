#include "world.h"

#include <algorithm>
#include <vector>

#include "game/gamesession.h"
#include "game/visibility.h"
#include "graphics/roofmap.h"
#include "graphics/sky/sky.h"
#include "graphics/worldview.h"
#include "physics/dynamicworld.h"

using namespace Tempest;

// How much light falls on a place, 0..1 as by day. The one estimate of the game (NPC sight in the dark): a better sky
// light of the place (branch skyvis) takes the place of skyPart, the rest stays
static float skyPart(World& world, const Vec3& at) {
  auto view = world.view();
  if(view==nullptr)
    return 1.f;
  const auto& sky = view->sky();
  const float all = Visibility::skyLight(sky.sunLight().dir().y, sky.moonDirection().y, sky.moonPhase(),
                                         std::clamp(world.gameSession().weather().clouds(), 0.f, 1.f));
  const bool  room = !world.roomAt(at).empty();
  const float open = room ? 0.f : world.windExposure(at);
  float near = open;
  if(!room && open<1.f) {
    // under an arch or at the mouth of a cave some of the sky is a few steps away
    if(auto roof = world.roofMap(); roof!=nullptr && !roof->isEmpty()) {
      static const float d = 600;
      float part = 0;
      for(auto& i:{Vec3(d,0,0), Vec3(-d,0,0), Vec3(0,0,d), Vec3(0,0,-d)})
        if(roof->heightAt(at.x+i.x, at.z+i.z) < at.y+150.f)
          part += 0.25f;
      near = std::max(open, part);
      }
    }
  return Visibility::shelteredSky(all, open, near, room);
  }

float World::lightAt(const Vec3& at) {
  float ret  = skyPart(*this, at);
  auto  view = this->view();
  if(view==nullptr || ret>=Visibility::FullLight)
    return ret;

  static const float reach = 2500;
  std::vector<LightGroup::Near> lamps;
  view->lights().lightsNear(at, reach, lamps);
  struct Lamp {
    float light;
    Vec3  pos;
    };
  std::vector<Lamp> strong;
  for(auto& l:lamps) {
    const float v = l.lit ? Visibility::lampLight((l.pos-at).length(), l.range, l.flame) : 0.f;
    if(v>0.02f)
      strong.push_back({v,l.pos});
    }
  std::sort(strong.begin(), strong.end(), [](const Lamp& a, const Lamp& b) { return a.light>b.light; });

  // a lamp behind a wall does not light the place; only the strongest are asked
  int rays = 0;
  for(auto& l:strong) {
    if(ret>=Visibility::FullLight || rays>=4)
      break;
    const Vec3  d    = at - l.pos;
    const float len  = d.length();
    // the lamp itself hangs in its lantern or fire place
    if(len>60.f) {
      ++rays;
      if(physic()->ray(l.pos + d*(50.f/len), at).hasCol)
        continue;
      }
    ret = Visibility::addLight(ret, l.light);
    }
  return ret;
  }
