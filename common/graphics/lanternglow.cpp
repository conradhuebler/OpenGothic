#include "lanternglow.h"

#include <algorithm>

#include "graphics/dynamic/frustrum.h"
#include "graphics/shaders.h"
#include "graphics/worldview.h"

using namespace Tempest;

static const float    flameReach = 150;   // cm from the middle of the glass to the light of its flame
// The light of a lit lantern of a fire place counts as carried, as a hand torch does: one of those has to sit in the
// glass, so that a torch carried past does not light a lantern that is out
static const float    ownReach   = 40;    // cm
static const uint64_t askAgain   = 500;   // ms
static const size_t   askPerCall = 32;    // lanterns asked in a frame: each looks through all lights
static const float    farFrom    = 3000;  // cm: from here on the far point fades in
static const float    farFull    = 7000;  // cm

void LanternGlow::match(const WorldView& view, State& s) {
  static std::vector<LightGroup::Near> near;
  near.clear();
  view.lights().lightsNear(s.pos, flameReach, near);
  s.light = -1;
  float best  = 0;
  bool  isLit = false;
  for(auto& i:near) {
    const float d = (i.pos-s.pos).quadLength();
    if(!i.flame || (i.carried && d>ownReach*ownReach))
      continue;
    // a burning flame before one that is out
    if(s.light>=0 && (isLit!=i.lit ? isLit : d>=best))
      continue;
    s.light = i.id;
    best    = d;
    isLit   = i.lit;
    }
  }

void LanternGlow::draw(Encoder<CommandBuffer>& cmd, WorldView& view, const Frustrum& frustrum,
                       const Vec3& camera, uint64_t tickCount) {
  if(owner!=&view) {
    owner = &view;
    state.clear();
    }
  view.findLanterns(list);
  if(list.empty())
    return;

  struct Lit {
    Vec3  pos;
    float power  = 0;
    float radius = 0;
    };
  static std::vector<Lit> far;
  far.clear();

  cmd.setDebugMarker("Lanterns");
  size_t asked = 0;
  for(auto& i:list) {
    auto& s = state[i.id];
    const bool moved = (s.pos-i.pos).quadLength()>10.f*10.f;
    if(moved || s.asked==0 || tickCount>=s.asked+askAgain) {
      if(asked<askPerCall) {
        ++asked;
        s.pos   = i.pos;
        s.asked = tickCount+1;
        match(view, s);
        }
      else if(moved) {
        // the number is now another object
        s = State();
        continue;
        }
      }
    if(s.light<0 || !frustrum.testPoint(i.pos, i.radius*4.f))
      continue;
    const float level = view.lights().flameLevel(uint32_t(s.light));
    if(level<=0)
      continue;
    const float flicker = view.lights().flameFlicker(uint32_t(s.light));
    const auto  byte    = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f)*255.f+0.5f); };
    // fret work stays open: the flame inside is its own (RealFire, or the sprites of the game). A glass is lit.
    // as unpackUnorm4x8: level, flicker/2, phase, free
    if(!i.open)
      view.drawLantern(cmd, i.id, byte(level) | (byte(flicker*0.5f)<<8) | (((i.id*97u)&0xFF)<<16));
    if((i.pos-camera).quadLength()>farFrom*farFrom)
      far.push_back({i.pos, level*flicker, i.radius});
    }

  if(far.empty())
    return;
  struct Push {
    Vec3  pos;
    float power    = 0;
    float radius   = 0;
    float fadeNear = 0;
    float fadeFar  = 0;
    };
  cmd.setBinding(0, view.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setPipeline(Shaders::inst().lanternFar);
  for(auto& i:far) {
    Push push{i.pos, i.power, i.radius, farFrom, farFull};
    cmd.setPushData(push);
    cmd.draw(nullptr, 0, 6);
    }
  }
