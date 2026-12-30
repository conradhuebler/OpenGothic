#include "lightgroup.h"

#include <algorithm>
#include <cmath>

#include <Tempest/Dir>
#include <Tempest/Log>

#include <zenkit/Archive.hh>

#include "graphics/dynamic/frustrum.h"
#include "graphics/shaders.h"
#include "graphics/sceneglobals.h"
#include "physics/dynamicworld.h"
#include "graphics/worldview.h"
#include "utils/string_frm.h"
#include "world/world.h"
#include "utils/dbgpainter.h"
#include "gothic.h"

using namespace Tempest;

static float clampRange(float r) {
  return std::min(r, 3500.f); // lightReach 200 takes a torch to 31 m
  //return r;
  }

// Flames by kind. Gothic lit its world with a brightness that fell linearly up to the range, and the range was set for
// looks: candles and camp fires both have 3 to 5 meters. With the inverse square, which reaches the brightness of the
// color at a fixed part of the range, a candle then lights a room like a camp fire, and both like a small sun.
//   strength: distance in cm at which a surface gets as bright as under the bare inverse square of a light whose
//             range is that distance; the brightness of a flame grows with its square
//   typicalRange: the usual range of the kind in the world, flames with a larger one are somewhat stronger
//   lift:     the light is that far above its place in the world: camp fires have theirs among the logs
//   sway:     the flame moves by that many cm
//   flicker:  and its brightness by that part
//   reach:    the light ends at that many times its strength. The inverse square alone would go on for much longer,
//             but the cost of the shadow rays grows with the lit part of the picture, and towns have many lamps
struct FlameDesc {
  float strength = 0, typicalRange = 0, lift = 0, sway = 0, flicker = 0, reach = 0;
  };
static const FlameDesc flames[] = {
  {},
  { 200.f, 300.f,  0.f, 1.0f, 0.10f, 0.75f}, // candle: 3 m at its usual size, as bright as before up to there
  { 300.f, 400.f,  0.f, 1.5f, 0.06f, 1.4f}, // oil lamp
  { 500.f, 500.f,  0.f, 3.0f, 0.10f, 1.5f}, // torch, lantern on a post
  { 650.f, 500.f, 60.f, 6.0f, 0.12f, 2.9f}, // camp fire, hearth: about 19 m at its usual size
  {},
  };
// Lights the world had baked into its walls keep their range, at half of the brightness: they are up to 16 m
// wide, and several of them in a room lit it like daylight, at night too
static const float bakedStrength = 0.7f;
static const float bakedMaxLum   = 0.35f;
// no surface gets brighter than this part of the color of the flame, however close
static const float flameMaxLum = 0.4f;
// of torches, lanterns and lamps at [PATCHES] lightReach 100 (reachSmall is 2 there): 15 m, where a torch of some
// 100 candela, an estimate, still gives about half a lux (between 10 m for 1 lux and 22 m for the light of a full moon)
static const float PostReach   = 765.f;

static float hash01(uint32_t v) {
  v ^= v >> 16; v *= 0x7feb352du;
  v ^= v >> 15; v *= 0x846ca68bu;
  v ^= v >> 16;
  return float(v & 0xFFFFFF)/float(0xFFFFFF);
  }

// smooth noise in -1..1
static float noise1(float t, uint32_t seed) {
  const float fl = std::floor(t);
  const float a  = t-fl;
  const float k  = a*a*(3.f-2.f*a);
  const auto  i  = uint32_t(int64_t(fl));
  const float n0 = hash01(i*2654435761u + seed), n1 = hash01((i+1u)*2654435761u + seed);
  return (n0 + (n1-n0)*k)*2.f - 1.f;
  }

static float flickerOf(float part, float t, uint32_t seed) {
  return 1.f + part*(0.65f*noise1(t*3.1f, seed) + 0.35f*noise1(t*9.7f, seed+1u));
  }

LightGroup::Light::Light(LightGroup::Light&& oth):owner(oth.owner), id(oth.id) {
  oth.owner = nullptr;
  }

LightGroup::Light& LightGroup::Light::operator =(LightGroup::Light&& other) {
  std::swap(owner,other.owner);
  std::swap(id,other.id);
  return *this;
  }

LightGroup::Light::~Light() {
  if(owner!=nullptr)
    owner->free(id);
  }

void LightGroup::Light::setPosition(float x, float y, float z) {
  setPosition(Vec3(x,y,z));
  }

void LightGroup::Light::setPosition(const Vec3& p) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setPosition(p);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setEnabled(bool e) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setEnabled(e);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setCarried() {
  if(owner!=nullptr)
    owner->lightSourceDesc[id].setCarried();
  }

void LightGroup::Light::setShadowless(bool s) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  if(data.isShadowless()==s)
    return;
  data.setShadowless(s);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setDim(float d) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setDim(d);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setRange(float r) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setRange(r);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setColor(const Vec3& c) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setColor(c);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setColor(const std::vector<Vec3>& c, float fps, bool smooth) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setColor(c,fps,smooth);

  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurty(id);
  }

void LightGroup::Light::setFlame(LightSource::Flame f, float dataRange) {
  if(owner==nullptr)
    return;
  std::lock_guard<std::mutex> guard(owner->sync);
  auto& data = owner->lightSourceDesc[id];
  // how large the world makes this flame among its kind; a part of it is kept
  const float typical = flames[size_t(f)].typicalRange;
  const float size    = typical>0 ? std::clamp(std::sqrt(dataRange/typical), 0.5f, 1.3f) : 1.f;
  data.setFlame(f, size);
  if(f!=LightSource::Flame::None && f!=LightSource::Flame::Baked)
    owner->animatedLights.insert(id);
  owner->lightSourceData[id] = owner->mkSsbo(data,id);
  owner->markAsDurtyNoSync(id);
  }

void LightGroup::Light::setHeatOffset(const Vec3& off) {
  if(owner==nullptr)
    return;
  std::lock_guard<std::mutex> guard(owner->sync);
  owner->lightSourceDesc[id].setHeatOffset(off);
  }

void LightGroup::Light::setTimeOffset(uint64_t t) {
  if(owner==nullptr)
    return;
  auto& data = owner->lightSourceDesc[id];
  data.setTimeOffset(t);
  }

uint64_t LightGroup::Light::effectPrefferedTime() const {
  if(owner==nullptr)
    return 0;
  auto& data = owner->lightSourceDesc[id];
  return data.effectPrefferedTime();
  }

LightGroup::LightGroup(const SceneGlobals& scene) {
  try {
    std::unique_ptr<zenkit::Read> read;
    auto zen = Resources::openReader("LIGHTPRESETS.ZEN", read);

    zenkit::ArchiveObject obj {};
    auto count = zen->read_int();
    for(int i = 0; i < count; ++i) {
      zen->read_object_begin(obj);

      zenkit::LightPreset preset {};
      preset.load(*zen, Gothic::inst().version().game == 1 ? zenkit::GameVersion::GOTHIC_1
                                                           : zenkit::GameVersion::GOTHIC_2);
      presets.emplace_back(std::move(preset));

      if(!zen->read_object_end()) {
        zen->skip_object(true);
        }
      }
    }
  catch(...) {
    Log::e("unable to load Zen-file: \"LIGHTPRESETS.ZEN\"");
    }
  setupSettings();
  Gothic::inst().onSettingsChanged.bind(this,&LightGroup::setupSettings);
  }

LightGroup::~LightGroup() {
  Gothic::inst().onSettingsChanged.ubind(this,&LightGroup::setupSettings);
  }

LightGroup::Light LightGroup::add(const zenkit::LightPreset& vob) {
  LightSource l;
  l.setPosition(Vec3(0, 0, 0));
  l.setDebugName(vob.preset);

  if(!vob.is_static && !vob.range_animation_scale.empty()) {
    l.setRange(vob.range_animation_scale,vob.range,vob.range_animation_fps,vob.range_animation_smooth);
    } else {
    l.setRange(vob.range);
    }

  // if(!vob.color_animation_list.empty()) {
  if(!vob.is_static) {
    l.setColor(vob.color_animation_list,vob.color_animation_fps,vob.color_animation_smooth);
    } else {
    l.setColor(Vec3(vob.color.r / 255.f, vob.color.g / 255.f, vob.color.b / 255.f));
    }

  std::lock_guard<std::mutex> guard(sync);
  size_t id = alloc(l.isDynamic());
  auto   lx = Light(*this, id);

  auto& data = lightSourceDesc[lx.id];
  data = std::move(l);
  data.update(tickCount);
  lightSourceData[lx.id] = mkSsbo(data, lx.id);

  markAsDurtyNoSync(lx.id);
  return lx;
  }

LightGroup::Light LightGroup::add(const zenkit::VLight& vob) {
  auto l = add(static_cast<const zenkit::LightPreset&>(vob));
  l.setPosition(Vec3(vob.position.x,vob.position.y,vob.position.z));
  return l;
  }

LightGroup::Light LightGroup::add(std::string_view preset) {
  return add(findPreset(preset));
  }

Vec3 LightGroup::presetColor(std::string_view preset) const {
  auto& p = findPreset(preset);
  if(p.is_static || p.color_animation_list.empty())
    return Vec3(p.color.r, p.color.g, p.color.b)/255.f;
  Vec3 sum;
  for(auto& c:p.color_animation_list)
    sum += Vec3(c.r, c.g, c.b);
  return sum/(255.f*float(p.color_animation_list.size()));
  }

void LightGroup::hotLights(const Vec3& camera, float maxDist, std::vector<Hot>& out) const {
  std::lock_guard<std::mutex> guard(sync);
  for(size_t i:animatedLights) {
    auto&       l     = lightSourceDesc[i];
    const float power = l.heat()*l.dim();
    if(power<=0.01f || !l.isEnabled() || l.range()<=0)
      continue;
    const float d = maxDist*std::min(l.heat(), 1.f);
    if((l.position()-camera).quadLength()>d*d)
      continue;
    // camp fires have their light among the logs
    const float lift = l.flame()==LightSource::Flame::Campfire ? 25.f : 0.f;
    out.push_back({l.position()+l.heatOffset()+Vec3(0,lift,0), power, i});
    }
  }

void LightGroup::lightsNear(const Vec3& at, float maxDist, std::vector<Near>& out) const {
  std::lock_guard<std::mutex> guard(sync);
  for(size_t i=0; i<lightSourceDesc.size(); ++i) {
    auto& l = lightSourceDesc[i];
    if((l.position()-at).quadLength()>maxDist*maxDist)
      continue;
    // a freed slot has a range of 0 as a lamp that is out, and no preset
    const bool flame = l.flame()!=LightSource::Flame::None && l.flame()!=LightSource::Flame::Baked;
    out.push_back({l.position(), uint32_t(i), lightSourceData[i].range>0, flame, l.isCarried(), lightSourceData[i].range});
    }
  }

float LightGroup::flameFlicker(uint32_t id) const {
  std::lock_guard<std::mutex> guard(sync);
  if(id>=lightSourceDesc.size())
    return 1.f;
  const auto& l = lightSourceDesc[id];
  if(l.flame()==LightSource::Flame::None || l.flame()==LightSource::Flame::Baked)
    return 1.f;
  // as mkShadowed
  const float t = float(tickCount%(1u<<22))*0.001f;
  return flickerOf(flames[size_t(l.flame())].flicker, t, uint32_t(id)*7919u);
  }

float LightGroup::flameLevel(uint32_t id) const {
  std::lock_guard<std::mutex> guard(sync);
  if(id>=lightSourceDesc.size() || lightSourceData[id].range<=0)
    return 0.f;
  const auto& l = lightSourceDesc[id];
  if(l.flame()==LightSource::Flame::None || l.flame()==LightSource::Flame::Baked)
    return 0.f;
  return std::clamp(l.dim(), 0.f, 1.f);
  }

void LightGroup::dbgLights(DbgPainter& p) const {
  static bool ddraw=false;
  if(!ddraw)
    return;

  //p.setPen(Color(1,0,0,0.01f));
  p.setPen(Color(1,0,0,1.f));

  for(auto& i:lightSourceDesc) {
    auto pt = i.position();
    p.drawText(pt, i.debugName());

    float l = 10;
    p.drawLine(pt-Vec3(l,0,0),pt+Vec3(l,0,0));
    p.drawLine(pt-Vec3(0,l,0),pt+Vec3(0,l,0));
    p.drawLine(pt-Vec3(0,0,l),pt+Vec3(0,0,l));
    /*
    float r  = i.range();
    auto  pt = i.position();
    Vec3 px[9] = {};
    px[0] = pt+Vec3(-r,-r,-r);
    px[1] = pt+Vec3( r,-r,-r);
    px[2] = pt+Vec3( r, r,-r);
    px[3] = pt+Vec3(-r, r,-r);
    px[4] = pt+Vec3(-r,-r, r);
    px[5] = pt+Vec3( r,-r, r);
    px[6] = pt+Vec3( r, r, r);
    px[7] = pt+Vec3(-r, r, r);
    px[8] = pt;

    for(auto& i:px) {
      p.mvp.project(i.x,i.y,i.z);
      i.x = (i.x+1.f)*0.5f;
      i.y = (i.y+1.f)*0.5f;
      }

    int x = int(px[8].x*float(p.w));
    int y = int(px[8].y*float(p.h));

    int x0 = x, x1 = x;
    int y0 = y, y1 = y;
    float z0=px[8].z, z1=px[8].z;

    for(auto& i:px) {
      int x = int(i.x*float(p.w));
      int y = int(i.y*float(p.h));
      x0 = std::min(x0, x);
      y0 = std::min(y0, y);
      x1 = std::max(x1, x);
      y1 = std::max(y1, y);
      z0 = std::min(z0, i.z);
      z1 = std::max(z1, i.z);
      }

    if(z1<0.f || z0>1.f)
      continue;
    if(x1<0 || x0>int(p.w))
      continue;
    if(y1<0 || y0>int(p.h))
      continue;

    cnt++;
    p.painter.drawRect(x0,y0,x1-x0,y1-y0);
    p.painter.drawRect(x0,y0,3,3);
    */
    }

  string_frm name("light count = ", lightSourceDesc.size());
  p.drawText(10,50,name);
  }

size_t LightGroup::alloc(bool dynamic) {
  if(freeList.size()>0) {
    auto ret = freeList.back();
    freeList.pop_back();
    insideAsked[ret].known = false;
    if(dynamic)
      animatedLights.insert(ret);
    markAsDurtyNoSync(ret);
    return ret;
    }
  lightSourceData.emplace_back();
  lightSourceDesc.emplace_back();
  duryBit.resize((lightSourceData.size()+32u-1u)/32u);
  insideAsked.resize(lightSourceData.size());
  if(insideBit.size()<duryBit.size()) {
    insideBit.resize(duryBit.size());
    insideDurty = true;
    }

  auto ret = lightSourceData.size()-1;
  if(dynamic)
    animatedLights.insert(ret);
  markAsDurtyNoSync(ret);
  return ret;
  }

void LightGroup::free(size_t id) {
  std::lock_guard<std::mutex> guard(sync);
  markAsDurtyNoSync(id);
  animatedLights.erase(id);
  if(id+1==lightSourceData.size()) {
    lightSourceData.pop_back();
    lightSourceDesc.pop_back();
    insideAsked.pop_back();
    duryBit.resize((lightSourceData.size()+32u-1u)/32u);
    } else {
    lightSourceDesc[id].setRange(0);
    lightSourceData[id] = LightSsbo();
    freeList.push_back(id);
    }
  }

void LightGroup::markAsDurty(size_t id) {
  std::lock_guard<std::mutex> guard(sync);
  markAsDurtyNoSync(id);
  }

void LightGroup::markAsDurtyNoSync(size_t id) {
  duryBit[id/32] |= (1u << (id%32));
  }

void LightGroup::resetDurty() {
  std::memset(duryBit.data(), 0, duryBit.size()*sizeof(duryBit[0]));
  }

const zenkit::LightPreset& LightGroup::findPreset(std::string_view preset) const {
  for(auto& i:presets) {
    if(i.preset!=preset)
      continue;
    return i;
    }
  Log::e("unknown light preset: \"",preset,"\"");
  static zenkit::LightPreset zero {};
  return zero;
  }

LightGroup::LightSsbo LightGroup::mkSsbo(const LightSource& l, size_t id) const {
  LightSsbo ssbo = mkShadowed(l,id);
  if(l.isShadowless())
    ssbo.nearCap = -ssbo.nearCap;
  return ssbo;
  }

LightGroup::LightSsbo LightGroup::mkShadowed(const LightSource& l, size_t id) const {
  LightSsbo ssbo;
  ssbo.pos   = l.position();
  ssbo.color = l.currentColor()*l.dim();
  ssbo.range = l.isEnabled() && l.dim()>0 ? clampRange(l.currentRange()) : 0;
  if(l.flame()==LightSource::Flame::None || ssbo.range<=0)
    return ssbo;

  const auto& f     = flames[size_t(l.flame())];
  const bool  small = (l.flame()==LightSource::Flame::Candle || l.flame()==LightSource::Flame::Lamp || l.flame()==LightSource::Flame::Baked);
  const float gain  = small ? flameSmall : flameLarge;
  if(gain<=0) {
    ssbo.range = 0;
    return ssbo;
    }
  if(l.flame()==LightSource::Flame::Baked) {
    const float d0 = bakedStrength*std::sqrt(0.25f/float(M_PI)/bakedMaxLum);
    ssbo.color  *= bakedStrength*bakedStrength*gain;
    ssbo.nearCap = d0*d0;
    return ssbo;
    }
  // the shader has color*Fd_Lambert*0.25 * range^2/distance^2, see lightFalloff; here the same with strength^2
  // Torches, carried or fixed, lanterns and lamps light alike, whatever their size: the same strength and the same
  // circle. Candles and camp fires stay what their size makes them
  const bool  post     = l.flame()==LightSource::Flame::Lamp || l.flame()==LightSource::Flame::Torch;
  const float strength = post ? flames[size_t(LightSource::Flame::Torch)].strength : f.strength*l.flameSize();
  // the inverse square under the longer reach is the same, only the edge of the circle moves out
  const float reach    = clampRange(post ? PostReach*reachSmall : strength*f.reach*(small ? reachSmall : 1.f));
  // an animated range of the world stays as a breathing of the flame
  const float breath   = l.range()>0 ? l.currentRange()/l.range() : 1.f;
  const float t        = float(tickCount%(1u<<22))*0.001f;
  const auto  seed     = uint32_t(id)*7919u;
  const float flick    = flickerOf(f.flicker, t, seed);
  const float ratio    = strength/reach;

  ssbo.range   = reach;
  ssbo.color  *= (ratio*ratio)*(breath*breath)*gain*flick;
  // distance below which the brightness stays at flameMaxLum: 0.25*Fd_Lambert*strength^2/d^2 = flameMaxLum
  const float d0 = strength*std::sqrt(0.25f/float(M_PI)/flameMaxLum);
  ssbo.nearCap = (d0*d0)/(reach*reach);
  ssbo.pos    += Tempest::Vec3(f.sway*noise1(t*1.7f, seed+2u),
                               f.lift + f.sway*0.5f*noise1(t*2.3f, seed+3u),
                               f.sway*noise1(t*1.9f, seed+4u));
  return ssbo;
  }

void LightGroup::setupSettings() {
  const auto percent = [](const char* key) {
    return float(std::clamp(Gothic::settingsGetI("PATCHES",key),0,400))/100.f;
    };
  const float small = percent("flameLightSmall"), large = percent("flameLightLarge");
  // 100 % is twice the reach of before, chosen by the user
  const float reach = 2.f*std::max(percent("lightReach"), 0.25f);
  if(small==flameSmall && large==flameLarge && reach==reachSmall)
    return;
  std::lock_guard<std::mutex> guard(sync);
  flameSmall = small;
  reachSmall = reach;
  flameLarge = large;
  for(size_t i=0; i<lightSourceDesc.size(); ++i) {
    if(lightSourceDesc[i].flame()==LightSource::Flame::None)
      continue;
    lightSourceData[i] = mkSsbo(lightSourceDesc[i], i);
    markAsDurtyNoSync(i);
    }
  }

// A light is inside if the level closes around it: something above it and to all sides at a slant upwards, as in a
// room or a cave. A lantern under an eave, in a gateway or on a square is not. The sectors of the level do not tell:
// they are made of leaves that reach out of the houses, lanterns on a square stood in them. Asked by rays against the
// mesh of the level, once per light and again when it has moved; a few per frame
static bool isLightInside(const DynamicWorld& physic, const Vec3& p) {
  if(!physic.rayLand(p, p+Vec3(0,2000,0)).hasCol)
    return false;
  int open = 0;
  for(int i=0; i<8; ++i) {
    const float a = float(i)*float(M_PI)*0.25f;
    if(!physic.rayLand(p, p+Vec3(std::cos(a)*0.866f, 0.5f, std::sin(a)*0.866f)*1200.f).hasCol && ++open>1)
      return false;
    }
  return true;
  }

void LightGroup::updateInside() {
  static const size_t perFrame = 48;
  auto* world = Gothic::inst().world();
  if(world==nullptr || world->physic()==nullptr || world->view()==nullptr || &world->view()->lights()!=this)
    return;
  std::lock_guard<std::mutex> guard(sync);
  const size_t count = lightSourceDesc.size();
  size_t       asked = 0;
  for(size_t i=0; i<count && asked<perFrame; ++i) {
    const size_t id = (insideNext+i)%count;
    auto&        l  = lightSourceDesc[id];
    auto&        a  = insideAsked[id];
    if(l.range()<=0 || (a.known && (l.position()-a.at).quadLength()<200.f*200.f))
      continue;
    ++asked;
    const bool inside = isLightInside(*world->physic(), l.position());
    a.at    = l.position();
    a.known = true;
    const uint32_t bit = 1u << (id%32);
    if(((insideBit[id/32] & bit)!=0)!=inside) {
      insideBit[id/32] ^= bit;
      insideDurty = true;
      }
    if(asked==perFrame)
      insideNext = (id+1)%count;
    }
  }

void LightGroup::tick(uint64_t time) {
  tickCount = time;
  updateInside();
  for(size_t i : animatedLights) {
    auto& light = lightSourceDesc[i];
    light.update(time);

    const LightSsbo ssbo = mkSsbo(light, i);

    auto& dst = lightSourceData[i];
    if(std::memcmp(&dst, &ssbo, sizeof(ssbo))==0)
      continue;
    dst = ssbo;
    markAsDurtyNoSync(i);
    }
  }

bool LightGroup::isAnyInView(const Frustrum& view) const {
  // same test as rtsm_cull_lights.comp, with a margin for the other rounding
  for(auto& i:lightSourceData)
    if(i.range>0 && view.testPoint(i.pos, i.range*1.01f+10.f))
      return true;
  return false;
  }

bool LightGroup::updateLights() {
  auto& device = Resources::device();

  if(insideDurty || insideSsbo.isEmpty()) {
    // changes while the level settles after loading and when a carried light goes in or out of a door
    static const uint32_t none[1] = {};
    Resources::recycle(std::move(insideSsbo));
    insideSsbo  = insideBit.empty() ? device.ssbo(none, sizeof(none)) : device.ssbo(insideBit);
    insideDurty = false;
    }

  if(lightSourceSsbo.byteSize()<lightSourceData.size()*sizeof(LightSsbo)) {
    Resources::recycle(std::move(lightSourceSsbo));
    lightSourceSsbo = device.ssbo(lightSourceData);
    resetDurty();
    return true;
    }
  return false;
  }

void LightGroup::prepareGlobals(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId) {
  std::vector<Path>      patchBlock;
  std::vector<LightSsbo> patchData;

  for(size_t i=0; i<lightSourceDesc.size(); ++i) {
    if(i%32==0 && duryBit[i/32]==0) {
      i+=31;
      continue;
      }
    if((duryBit[i/32] & (1u<<i%32))==0)
      continue;

    patchData.push_back(lightSourceData[i]);

    Path p;
    p.dst  = uint32_t(i);
    p.src  = uint32_t(patchData.size()-1);
    p.size = 1;
    if(patchBlock.size()>0) {
      auto& b = patchBlock.back();
      const uint32_t maxBlockSize = 16;
      if(b.dst+b.size==p.dst && b.size<maxBlockSize) {
        b.size++;
        continue;
        }
      }
    patchBlock.push_back(p);
    }

  if(patchBlock.empty())
    return;
  resetDurty();

  const size_t headerSize = patchBlock.size()*sizeof(Path);
  const size_t dataSize   = patchData .size()*sizeof(LightSsbo);
  for(auto& i:patchBlock) {
    i.dst  *= uint32_t(sizeof(LightSsbo));
    i.src  *= uint32_t(sizeof(LightSsbo));
    i.size *= uint32_t(sizeof(LightSsbo));

    i.src  += uint32_t(headerSize);

    // uint's in shader
    i.dst  /= sizeof(uint32_t);
    i.src  /= sizeof(uint32_t);
    i.size /= sizeof(uint32_t);
    }

  auto& device  = Resources::device();
  auto& patch   = patchSsbo[fId];
  if(patch.byteSize()<headerSize+dataSize) {
    Resources::recycle(std::move(patch));
    patch = device.ssbo(Tempest::BufferHeap::Upload, Tempest::Uninitialized, headerSize+dataSize);
    }
  patch.update(patchBlock.data(), 0,          headerSize);
  patch.update(patchData.data(),  headerSize, dataSize);

  cmd.setFramebuffer({});
  cmd.setBinding(0, lightSourceSsbo);
  cmd.setBinding(1, patch);
  cmd.setPipeline(Shaders::inst().patch);
  cmd.dispatch(patchBlock.size());
  }
