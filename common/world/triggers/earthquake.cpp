#include "earthquake.h"

#include "world/objects/npc.h"
#include "world/world.h"

using namespace Tempest;

Earthquake::Earthquake(Vob* parent, World& world, const zenkit::VEarthquake& data, Flags flags)
  : AbstractTrigger(parent,world,data,flags), radius(data.radius), duration(data.duration),
    amplitude(data.amplitude.x,data.amplitude.y,data.amplitude.z) {
  }

void Earthquake::onTrigger(const TriggerEvent& evt) {
  auto pl = world.player();
  if(pl==nullptr || duration<=0 || (pl->position()-position()).quadLength()>radius*radius)
    return;
  // the arguments of the effect earthquake.eqk: radius, seconds, amplitude
  const std::string argv[] = {
    std::to_string(radius),
    std::to_string(duration),
    std::to_string(amplitude.x)+" "+std::to_string(amplitude.y)+" "+std::to_string(amplitude.z)
    };
  quake = world.addGlobalEffect("earthquake.eqk",uint64_t(duration*1000.f),argv,3);
  }
