#include "voblight.h"

#include <cctype>

#include "world/fires.h"
#include "world/objects/lensflare.h"
#include "physics/dynamicworld.h"
#include "world.h"

VobLight::VobLight(Vob* parent, World& world, const zenkit::VLight& vob, Flags flags)
  : Vob(parent,world,vob,flags) {
#if 0
  if(!(flags&Startup))
    return;
#endif

  // as in StaticObj: the light of a fire place that a script has put into a house is one of the world
  carried  = (flags & Flags::Carried)!=Flags::None;
  gameVob  = (flags & (Flags::Carried|Flags::Scripted))==Flags::None &&
             ((flags & (Flags::Static|Flags::Startup))!=Flags::None || !world.roomAt(position()).empty());
  light    = world.addLight(vob);
  preset   = vob.preset;
  range    = vob.range;
  warm     = int(vob.color.r)*10 > int(vob.color.b)*13; // more red than blue
  isStatic = vob.is_static;
  flare    = vob.lensflare_fx;
  for(auto& c:preset)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  for(auto& c:flare)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  if(!vob.is_static && vob.color_animation_list.size()>1 && vob.range>=250.f) {
    // a light that changes its color and is more red than blue
    int r = 0, b = 0;
    for(auto& c:vob.color_animation_list) {
      r += c.r;
      b += c.b;
      }
    warmFlicker = (r*10 > b*13);
    }
  if(parent==nullptr)
    setHost(vob, false);
  if(!vob.is_static && !vob.on) {
    light.setEnabled(false);
    return;
    }

  // the glow of a lens flare hangs as a white ball next to a carried torch, the original draws a corona there
  if((flags & Flags::Carried)!=Flags::None)
    light.setCarried();
  else if(!seenFlame && (!(warm || warmFlicker) || flare.find("TEMPLE")==0))
    // warm light has its flame somewhere close: no ring around it. Cold light of crystals and magic keeps its glow
    glow  = LensFlare::mkGlow(world, vob.lensflare_fx, transform());
  hasGlow = !glow.isEmpty();

  if(vob.is_static && !vob.on) {
    //light.setEnabled(false);
    //return;
    }

  if(vob.is_static &&
     (vob.preset=="NW_STANDART_DARKBLUE" ||
      vob.preset=="DEFAULTLIGHT_DARKBLUE" || vob.preset=="INROOM_DARKBLUE")) {
    // ambient light-spam in many caves/houses
    light.setEnabled(false);
    }
  if(vob.is_static && vob.preset.find("AMBIENCE_")==0) {
    light.setEnabled(false);
    }
  if(vob.is_static && vob.preset.find("_STATIC")!=std::string::npos) {
    //light.setEnabled(false);
    }
  if(vob.is_static && vob.preset=="SCHMUTZ") {
    light.setEnabled(false);
    }
  if(vob.is_static && vob.range>3000.0) {
    // unmotivated light blobs in old-mine ("MINE_DARK"/"MINE_DARKLIGHT")
    light.setEnabled(false);
    }
  }

VobLight::~VobLight() {
  if(isFire)
    world.fires().del(*this);
  }

void VobLight::setFire(bool, float level) {
  light.setDim(level);
  if(!hasGlow || glow.isEmpty()==(level<0.5f))
    return;
  if(level<0.5f)
    glow = PfxEmitter(); else
    glow = LensFlare::mkGlow(world, flare, transform());
  }

static bool has(std::string_view s, std::initializer_list<const char*> words) {
  for(auto w:words)
    if(s.find(w)!=std::string_view::npos)
      return true;
  return false;
  }

void VobLight::setHost(const zenkit::VirtualObject& host, bool dynamicSibling) {
  using Flame = LightSource::Flame;
  std::string vis = (host.visual!=nullptr && host.type!=zenkit::VirtualObjectType::zCVobLight) ? host.visual->name : "";
  for(auto& c:vis)
    c = char(std::toupper(static_cast<unsigned char>(c)));

  Flame f = Flame::None;
  bool  byVisual = true;
  if(has(vis, {"CANDLE","KERZE","PENTAGRAMM"}))
    f = Flame::Candle;
  else if(has(vis, {"LAMP","LANTERN","LATERN"}))
    f = Flame::Lamp;
  else if(has(vis, {"FIREPLACE","BARBQ","STOVE","OFEN","FIRE.PFX","FIRE_MEDIUM.PFX","FIRE_BIG"}))
    f = Flame::Campfire;
  else if(has(vis, {"TORCH","FACKEL","LIGHTER","FIRE_COMPLETE"}))
    f = Flame::Torch;
  else
    byVisual = false;

  if(!byVisual && range>=250.f) {
    // a light of the world mesh or one that stands alone: its preset has to tell. Smaller ones stay as they are:
    // towns have dozens with a range of 15 cm, only there for their glow
    if(has(preset, {"TORCH","FACKEL"}) || has(flare, {"TORCH"}))
      f = Flame::Torch;
    else if(has(preset, {"FIRE","FEUER"}) && !isStatic)
      f = Flame::Lamp; // a flame of unknown size
    else if(warmFlicker)
      f = range<450.f ? Flame::Lamp : Flame::Torch;
    }
  // for Fires: a flame one can see makes a fire; other fire light belongs to a flame close by. Crystals flicker warm too
  const bool firePreset = has(preset, {"FIRE","FEUER","FACKEL","TORCH"});
  auto       role       = Fires::NoFire;
  if((byVisual && f!=Flame::None) || (firePreset && !isStatic))
    role = Fires::Flame;
  else if(firePreset || warmFlicker || f==Flame::Torch)
    role = Fires::Extra;
  // The levels light deserted caves with warm lamps that have no flame: they go out with the fires. Cold and coloured
  // light of crystals and magic stays. Small ones are only there for a glow
  if(role==Fires::NoFire && (warm || warmFlicker) && range>=250.f)
    role = Fires::Lone;
  if(f==Flame::None && isStatic)
    f = Flame::Baked;
  if(isStatic && dynamicSibling && byVisual) {
    // the baked light of a flame that has a dynamic one as well: both lit would count the flame twice
    light.setEnabled(false);
    return;
    }
  if(gameVob && role!=Fires::NoFire && !isFire) {
    world.fires().add(*this, role, f==Flame::Lamp || f==Flame::Torch);
    isFire = true;
    }
  if(f!=Flame::None)
    light.setFlame(f, range);
  if(vis.starts_with("FIRE.") && !world.roomAt(position()).empty()) {
    // the light of a fire place in a house hangs where its flame is: some are set back into the wall, and shine
    // out through its joints
    const Tempest::Vec3 flame(host.position.x, position().y, host.position.z);
    if((flame-position()).length()>50.f) {
      toFlame = flame-position();
      light.setPosition(flame);
      }
    }
  if(f!=Flame::None && f!=Flame::Baked) {
    // the glow of the lens flare stood as a ball or ring around the torches; the flame is light enough.
    // Also for lights which only their preset or flare tells to be a flame
    seenFlame = true;
    glow      = PfxEmitter();
    hasGlow   = false;
    }
  if(byVisual && (f==Flame::Candle || f==Flame::Lamp)) {
    // hot air rises from the candle or lamp, not from where its light hangs
    const auto&         b = host.bbox;
    const Tempest::Vec3 top((b.min.x+b.max.x)*0.5f, b.max.y, (b.min.z+b.max.z)*0.5f);
    const Tempest::Vec3 off = top-position();
    if(b.max.y>b.min.y && off.length()<250.f)
      light.setHeatOffset(off);
    }
  }

void VobLight::moveEvent() {
  auto at = position()+toFlame;
  // A torch that lies on the ground has its light in the ground: nothing flat gets any of it, and the ground
  // counts as a wall around the light. The flame is a hand above, put the light there
  if(carried) {
    auto hit = world.physic()->ray(at+Tempest::Vec3(0,60,0), at-Tempest::Vec3(0,45,0));
    if(hit.hasCol && at.y<hit.v.y+45.f)
      at.y = hit.v.y+45.f;
    }
  light.setPosition(at);
  glow.setObjMatrix(transform());
  }
