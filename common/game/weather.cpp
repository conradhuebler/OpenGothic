#include "weather.h"

#include <Tempest/Log>
#include <Tempest/MemReader>
#include <Tempest/Sound>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "game/gamesession.h"
#include "world/world.h"
#include "camera.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static const int64_t hourMs = 60*60*1000;

static float hash01(uint64_t v) {
  // splitmix64 finalizer
  v += 0x9e3779b97f4a7c15ull;
  v  = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ull;
  v  = (v ^ (v >> 27)) * 0x94d049bb133111ebull;
  v ^= v >> 31;
  return float(v >> 40)/float(1ull << 24);
  }

// How much the air thickens under rain and in a thunderstorm, as a share of fog weather
static constexpr float rainMist  = 0.2f;
static constexpr float stormMist = 0.3f;

static float approach(float value, float target, float step) {
  return value + std::clamp(target-value, -step, step);
  }

static float smooth01(float a, float b, float x) {
  const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

// How much warmth and direct sun there is to steam the water off the land, 0..1: from noon to six, most early in the
// afternoon, the less the shorter the day is, and none under a closed sky
static float steamHeat(float hour, float clouds) {
  const int   length = std::clamp(Gothic::settingsGetI("PATCHES","dayLength"), 8, 16);
  const float window = smooth01(11.5f, 13.f, hour)*(1.f-smooth01(15.f, 18.f, hour));
  return window*smooth01(9.f, 14.f, float(length))*(1.f-smooth01(0.35f, 0.75f, clouds));
  }

Weather::Weather() {
  setupSettings();
  Gothic::inst().onSettingsChanged.bind(this,&Weather::setupSettings);
  }

Weather::~Weather() {
  Gothic::inst().onSettingsChanged.ubind(this,&Weather::setupSettings);
  }

void Weather::setupSettings() {
  const bool wasEnabled = enabled;
  float      before[7];
  std::copy(std::begin(chance), std::end(chance), before);
  enabled          = Gothic::settingsGetI("PATCHES","weather")!=0;
  Kind started = Clear;
  const std::pair<const char*,Kind> switches[] = {
    {"weatherNowOvercast",Overcast}, {"weatherNowRain",Rain}, {"weatherNowGale",Gale}, {"weatherNowStorm",Storm},
    {"weatherNowApril",April}};
  for(auto& [key,kind]:switches)
    if(Gothic::settingsGetI("PATCHES",key)!=0)
      started = kind;
  // fog comes on top of any of them
  const bool  misty    = Gothic::settingsGetI("PATCHES","weatherNowFog")!=0;
  const float density  = Gothic::settingsGetF("PATCHES","fogStrength");
  const float thickness = std::isfinite(density) ? std::clamp(density, 0.f, 200.f)*0.01f : 1.f;
  if(started!=now || misty!=fogNow || thickness!=fogStrength) {
    now         = started;
    fogNow      = misty;
    fogStrength = thickness;
    quick       = true;
    }
  chance[Overcast] = Gothic::settingsGetF("PATCHES","weatherOvercast");
  chance[Rain]     = Gothic::settingsGetF("PATCHES","weatherRain");
  chance[Storm]    = Gothic::settingsGetF("PATCHES","weatherStorm");
  chance[Fog]      = Gothic::settingsGetF("PATCHES","weatherFog");
  chance[Gale]     = Gothic::settingsGetF("PATCHES","weatherGale");
  chance[April]    = Gothic::settingsGetF("PATCHES","weatherApril");
  for(auto& c:chance)
    c = std::isfinite(c) ? std::clamp(c, 0.f, 100.f) : 0.f;
  // Changed in the menu: no waiting for an hour until the clouds have gathered
  if(wasEnabled!=enabled || !std::equal(std::begin(chance), std::end(chance), before))
    quick = true;
  const float speed = Gothic::settingsGetF("PATCHES","weatherPace");
  changeSpeed = std::isfinite(speed) && speed>0.f ? std::clamp(speed, 10.f, 200.f)*0.01f : 0.5f;
  const float strength = Gothic::settingsGetF("PATCHES","seaStrength");
  seaStrength = std::isfinite(strength) ? std::clamp(strength, 0.f, 300.f)*0.02f : 2.f;
  const float wet = Gothic::settingsGetF("PATCHES","wetnessStrength");
  wetStrength = Gothic::settingsGetI("PATCHES","wetness")!=0 && std::isfinite(wet) ? std::clamp(wet, 0.f, 200.f)*0.01f : 0.f;
  hailLayer = Gothic::settingsGetI("PATCHES","hailLayer")!=0;
  const float steam = Gothic::settingsGetF("PATCHES","steam");
  steamDry = std::isfinite(steam) ? std::clamp(steam, 0.f, 100.f)*0.01f : 1.f;
  const float blow = Gothic::settingsGetF("PATCHES","windStrength");
  windStrength = std::isfinite(blow) ? std::clamp(blow, 0.f, 200.f)*0.01f : 1.f;
  }

// Swell of storms far away, drawn from the day like the weather: mostly a little, on some days a lot
float Weather::swell(gtime time) const {
  auto of = [](int64_t day) {
    const float v = hash01(uint64_t(day)^0x5ea57a7e00000000ull);
    return 0.9f*v*v*v;
    };
  // From one day to the next in the four hours around midnight
  const float hour = float(time.timeInDay().toInt())/float(hourMs);
  const bool  late = hour>=12.f;
  const float k    = std::clamp((late ? hour-22.f : hour+2.f)/4.f, 0.f, 1.f);
  const auto  day  = late ? time.day() : time.day()-1;
  return of(day) + (of(day+1)-of(day))*k*k*(3.f-2.f*k);
  }

Weather::Day Weather::plan(int64_t day) const {
  Day ret;
  float pick = hash01(uint64_t(day)*4u)*100.f;
  for(Kind k:{Overcast, Rain, Storm, Fog, Gale, April}) {
    if(pick<chance[k]) {
      ret.kind = k;
      break;
      }
    pick -= chance[k];
    }
  // Fog comes in the morning, the rest at any time of the day
  const float start = ret.kind==Fog ? 4.f + 3.f*hash01(uint64_t(day)*4u+1u) : 5.f + 13.f*hash01(uint64_t(day)*4u+1u);
  // a thunderstorm passes in about an hour; the other weathers stay two to seven hours
  const float span  = hash01(uint64_t(day)*4u+2u);
  // April weather goes on for most of the day
  const float hours = ret.kind==Storm ? 0.75f + 0.5f*span : (ret.kind==April ? 8.f + 5.f*span : 2.f + 5.f*span);
  ret.begin = int64_t(start*float(hourMs));
  ret.end   = ret.begin + int64_t(hours*float(hourMs));
  ret.power = 0.6f + 0.4f*hash01(uint64_t(day)*4u+3u);
  return ret;
  }

// Seconds of the clock for a millisecond of the game's day, see GameSession::multTime
static constexpr float gameSpeed = 14.5f;

// April weather: one shower about every four minutes of play, carried by the wind
static const double showerPeriod = 240;  // s
static const float  showerSpeed  = 25.f; // m/s
// Started by hand, the middle of the first cloud is over the camera after this many seconds
static const double showerFirst  = 70;

static float smooth(float a, float b, float x) {
  const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

Weather::Shower Weather::showerAt(double sec) {
  // Every stretch of showerPeriod has its own cloud. It forms far upwind, passes and dissolves far downwind, and all
  // of it is a function of the time: it never turns back
  const double n    = std::floor(sec/showerPeriod);
  const auto   seed = uint64_t(int64_t(n))*8u + 8000000u;
  auto         h    = [seed](uint64_t i) { return hash01(seed+i); };
  const double pass = (n + 0.45 + 0.1*double(n==0 ? 0.5f : h(1)))*showerPeriod;
  const float  s    = float(sec-pass)*showerSpeed; // m the cloud is downwind of the camera

  Shower ret;
  ret.radius = 1100.f + 500.f*h(2);
  const float r = ret.radius;
  // one in five passes by at the side: seen, but dry here
  const float side  = (n!=0 && h(3)<0.2f) ? (h(4)<0.5f ? -2.2f : 2.2f)*r : (h(4)-0.5f)*0.8f*r;
  const float power = 0.7f + 0.3f*h(5);
  const float form  = 1.f - smooth(2000.f, 2700.f, std::abs(s));
  ret.at    = Vec2(side, s);
  ret.cover = form;
  ret.fall  = power*form;
  // The rain lags behind its cloud, so the sun is back while the last of it still falls (shader/sky/rain.frag)
  ret.rain = ret.fall*(1.f - smooth(0.7f, 1.f, Vec2(side*0.65f, s - 0.5f*r).length()/(1.2f*r)));
  ret.over = form*(1.f - smooth(0.55f, 1.f, Vec2(side*0.65f, s).length()/r));
  ret.hail = h(6)<0.35f ? smooth(0.f, 0.8f, ret.over) : 0.f; // graupel out of the thick middle only
  // a squall runs ahead of the cloud, and the air is never quite still
  const float squall = (s+r)/(0.6f*r);
  ret.gust = 0.3f*form*std::exp(-squall*squall) + 0.12f*float(std::sin(sec*0.37)*std::sin(sec*0.13+1.3));
  return ret;
  }

double Weather::aprilSec(gtime time, bool planned) const {
  const double ms = double(time.toInt());
  if(planned || aprilFrom<0)
    return ms/(1000.0*double(gameSpeed));
  return (ms - double(aprilFrom))/(1000.0*double(gameSpeed)) + 0.5*showerPeriod - showerFirst;
  }

// How dark a deck is that rains
static const float rainDark = 0.55f;
// Wind next to a gale: a breeze under clouds, fresh in rain, strong in a thunderstorm
static const float cloudWind = 0.15f;
static const float rainWind  = 0.35f;
static const float stormWind = 0.8f;

Weather::Level Weather::target(gtime time, bool& storm, bool planned) const {
  storm = false;
  if(forced && !planned)
    return {1.f, 0.9f, rainMist, 0.f, rainDark, 0.f, rainWind};
  // a script of a mod asks for a sky without any cloud, or for fog alone
  if(!planned && scripted==Clear)
    return {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.1f};
  if(!planned && scripted==Fog)
    return {0.6f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.05f};
  switch(planned ? Clear : (scripted>=0 ? Kind(scripted) : now)) {
    case Clear:
      break;
    case Overcast:
      return {1.f, 0.f, 0.f, 0.f, 0.f, 0.f, cloudWind};
    case Rain:
      return {1.f, 0.9f, rainMist, 0.f, rainDark, 0.f, rainWind};
    case Storm:
      storm = true;
      return {1.f, 1.f, stormMist, 1.f, 1.f, 1.f, stormWind};
    case Gale:
      // torn clouds racing over the land, no rain
      return {0.7f, 0.f, 0.f, 0.f, 0.3f, 0.f, 1.f};
    case Fog:
      break;
    case April: {
      // broken cumulus; the showers are clouds of their own (showerAt)
      Level ret = {0.38f, showerAt(aprilSec(time,planned)).rain, 0.f, 0.f, 0.15f, 0.f, 0.3f};
      ret.april = 1.f;
      return ret;
      }
    }
  if(!enabled)
    return {};

  const Day     day = plan(time.day());
  const int64_t now = time.timeInDay().toInt();
  // A sky without any cloud is the exception: one day in ten. Else some drift by, more and less over the hours
  Level       fair;
  const float sky = hash01(uint64_t(time.day())*4u+6000011u);
  if(sky>=0.1f) {
    const int64_t at    = int64_t(time.toInt());
    const int64_t block = 2*hourMs;
    const float   k     = float(at%block)/float(block);
    auto          more  = [](int64_t i) { return hash01(uint64_t(i)*4u+6000013u) - 0.5f; };
    const float   drift = more(at/block) + (more(at/block+1)-more(at/block))*k*k*(3.f-2.f*k);
    fair.clouds = std::clamp(0.1f + 0.3f*(sky-0.1f)/0.9f + 0.16f*drift, 0.05f, 0.45f);
    }
  // On two days in five fields of fleecy clouds pass over high up for some hours of the fair weather, a few on
  // one day and a sky full of them on another
  {
  const uint64_t seed  = uint64_t(time.day())*4u;
  const float    hour  = float(now)/float(hourMs);
  const float    begin = 3.f + 13.f*hash01(seed+6000042u);
  if(hash01(seed+6000041u)<0.4f && begin<=hour && hour<begin+4.f+8.f*hash01(seed+6000043u))
    fair.fleece = 0.4f + 0.6f*hash01(seed+6000044u);
  }
  if(day.kind==Clear) {
    // Fair weather is not always a bare sky: on one day in three heaps of cloud drift over the land around noon and
    // one of them towers up (cumulus congestus), without growing into a thunderstorm
    const float heaps = hash01(uint64_t(time.day())*4u+4000037u);
    const float hour  = float(now)/float(hourMs);
    const float from  = 9.f + 5.f*hash01(uint64_t(time.day())*4u+4000038u);
    if(heaps<0.33f && from<=hour && hour<from+3.f+3.f*heaps) {
      Level ret = {0.18f + 0.5f*heaps, 0.f, 0.f, 0.f, 0.1f, 0.30f + 0.9f*heaps, cloudWind};
      ret.fleece = fair.fleece;
      return ret;
      }
    return fair;
    }
  if(now<day.begin-hourMs || day.end<now)
    return fair;
  if(day.kind==April && now<day.begin)
    return fair;
  // The clouds gather an hour before anything falls from them
  const bool early = now<day.begin;
  switch(day.kind) {
    case Clear:
      break;
    case Overcast:
      return {0.75f + 0.25f*day.power, 0.f, 0.f, 0.f, 0.f, 0.f, cloudWind};
    case Rain:
      return {1.f, early ? 0.f : day.power, early ? 0.f : rainMist*day.power, 0.f, rainDark*day.power, 0.f,
              rainWind*(early ? 0.5f : day.power)};
    case Storm:
      storm = !early;
      return {1.f, early ? 0.f : 1.f, early ? 0.f : stormMist, early ? 0.f : 1.f, 1.f, 1.f, early ? 0.4f : stormWind};
    case Gale:
      {
      // the wind rises in the hour before; one gale in three closes the sky and brings rain, the others tear the clouds
      const float sky = hash01(uint64_t(time.day())*4u+3000017u);
      if(sky<0.33f)
        return {1.f, early ? 0.f : 0.6f, 0.f, 0.f, rainDark, 0.f, early ? 0.5f : day.power};
      return {0.45f + 0.5f*sky, 0.f, 0.f, 0.f, 0.3f, 0.f, early ? 0.5f : day.power};
      }
    case Fog:
      {
      // fog belongs to a grey day; a sunny morning with fog is the exception, one in ten
      const float sky = hash01(uint64_t(time.day())*4u+1000003u);
      return {sky<0.1f ? 0.f : 0.6f+0.4f*sky, 0.f, early ? 0.f : day.power};
      }
    case April: {
      Level ret = {0.38f, showerAt(aprilSec(time,planned)).rain, 0.f, 0.f, 0.15f, 0.f, 0.3f};
      ret.april = 1.f;
      return ret;
      }
    }
  return {};
  }

void Weather::soak(float sec, float rain, float hail, float clouds, float wind, gtime time) {
  const float hour  = float(time.timeInDay().toInt())/float(hourMs);
  const float sun   = std::clamp((hour-5.5f)/2.5f, 0.f, 1.f)*std::clamp((20.5f-hour)/2.5f, 0.f, 1.f)*(1.f-clouds);
  // Three quarters of a minute of heavy graupel cover the land. It melts within five minutes under a grey sky, within
  // two in the sun, and rain takes it away sooner. What melts wets the ground and fills the puddles
  if(hail>0.05f) {
    hailNow = std::min(hailNow + sec*hail/45.f, 1.f);
    hailFallen += sec*hail/45.f;
    }
  else if(hailNow>0.f) {
    const float melt = std::min(sec*(1.f + 1.5f*sun + rain)/300.f, hailNow);
    hailNow  -= melt;
    wetNow    = std::min(std::max(wetNow, std::min(hailNow*4.f, 1.f)) + melt, 1.f);
    soakedNow = std::min(soakedNow + melt, 1.f);
    puddleNow = std::min(puddleNow + 0.4f*melt, 1.f);
    }
  if(rain>0.05f) {
    // Wet through after forty seconds of heavy rain. The ground takes up water for three minutes before any stands;
    // then puddles take four minutes, and a drizzle never fills them
    wetNow    = std::min(wetNow + sec*rain/40.f, 1.f);
    soakedNow = std::min(soakedNow + sec*rain/180.f, 1.f);
    if(soakedNow>=1.f)
      puddleNow = approach(puddleNow, std::max(puddleNow, std::min(rain*1.15f, 1.f)), sec*rain/240.f);
    return;
    }
  // Drying is evaporation: faster under the sun and in moving air. Ten minutes under a still grey sky or at night,
  // a third of that on a sunny, windy day; puddles hold three times as long
  // nothing dries while graupel still lies on it
  if(hailNow>0.f)
    return;
  // what is seen to steam also leaves the ground sooner
  const float dryer = (1.f + 1.5f*sun + std::min(wind, 1.5f))*(1.f + 0.35f*steamDry*steamHeat(hour, clouds));
  wetNow    = std::max(wetNow    - sec*dryer/600.f,  0.f);
  puddleNow = std::max(puddleNow - sec*dryer/1800.f, 0.f);
  soakedNow = std::max(soakedNow - sec*dryer/900.f,  0.f);
  }

void Weather::soakFromDay(gtime time) {
  // The day before in steps of two minutes of its clock: long enough for any puddle to dry
  static const int64_t step = 2*60*1000;
  wetNow    = 0;
  puddleNow = 0;
  soakedNow = 0;
  hailNow   = 0;
  const int64_t now = time.toInt();
  for(int64_t at=std::max<int64_t>(now-24*hourMs, 0); at<now; at+=step) {
    bool        storm = false;
    const gtime t     = gtime(int64_t(0), int64_t(0), at/60000);
    const Level l     = target(t, storm, true);
    const float hail  = l.april>0 ? showerAt(aprilSec(t, true)).hail : 0.f;
    soak(float(step)*0.001f/gameSpeed, l.clouds>=0.9f || l.april>0 ? l.rain : 0.f, hail, l.clouds, l.wind*windStrength, t);
    }
  }

void Weather::setScripted(int kind) {
  if(kind==scripted)
    return;
  scripted = kind;
  quick    = true;
  }

void Weather::toggleRain() {
  forced = !forced;
  quick  = true;
  }

Vec3 Weather::stormCell() const {
  // one that has passed fades only at the end of its way, one that ends where it stands dissolves at once
  const float from = towerPassed ? 0.6f : 0.f;
  const float seen = 1.f - std::clamp((towerAway-from)/(1.f-from), 0.f, 1.f);
  return Vec3(cell.x, cell.y, cur.tower>0 ? seen : 0.f);
  }

float Weather::fleece() const {
  return cur.fleece*(1.f - std::clamp((cur.clouds-0.55f)/0.35f, 0.f, 1.f));
  }

Vec4 Weather::deck() const {
  // the wind of the vegetation blows along z (SceneGlobals), the clouds go with it
  // under a shower cloud the day is dim all round
  return Vec4(0.f, float(drift), std::min(cur.dark + 0.4f*shower.over, 1.f), cur.tower);
  }

// A desert knows sunshine only. Odyssee's two worlds of Varant are the ones met so far; a world is taken for a
// desert by its name, more of them can be listed in Gothic.ini as [PATCHES] dryWorlds
static bool isDryWorld(std::string_view world) {
  auto upper = [](std::string_view s) {
    std::string ret(s);
    for(auto& c:ret)
      c = char(std::toupper(uint8_t(c)));
    return ret;
    };
  const std::string name = upper(world);
  for(const char* k:{"DESERT","VARANT","WUESTE"})
    if(name.find(k)!=std::string::npos)
      return true;
  const std::string list = upper(Gothic::settingsGetS("PATCHES","dryWorlds"));
  for(size_t at=0; at<list.size();) {
    const size_t end  = std::min(list.find_first_of(",; ",at), list.size());
    const auto   item = std::string_view(list).substr(at,end-at);
    if(!item.empty() && name.find(item)!=std::string::npos)
      return true;
    at = end+1;
    }
  return false;
  }

void Weather::tick(GameSession& game, uint64_t dt) {
  if(now!=April)
    aprilFrom = -1;
  else if(aprilFrom<0)
    aprilFrom = int64_t(game.time().toInt());
  bool        storm = false;
  Level       to    = target(game.time(), storm);
  const bool  dry   = game.world()!=nullptr && isDryWorld(game.world()->name());
  if(dry) {
    // Not even weather asked for by hand, and nothing of what was in the sky of the world before
    storm     = false;
    to        = Level();
    to.wind   = cloudWind;
    cur       = to;
    towerAway = 0;
    }
  // Fog drifts in thicker and thinner banks, a new level every quarter of an hour
  if(fogNow && !dry)
    to.fog = std::max(to.fog, 1.f);
  if(to.fog>0) {
    const int64_t quarter = hourMs/4;
    const int64_t at      = int64_t(game.time().toInt());
    const float   k       = float(at%quarter)/float(quarter);
    auto          level   = [](int64_t i) { return 0.45f + 0.55f*hash01(uint64_t(i)*4u+2000003u); };
    const float   bank    = level(at/quarter) + (level(at/quarter+1)-level(at/quarter))*k*k*(3.f-2.f*k);
    to.fog = std::min(to.fog*bank*fogStrength, 1.f);
    }

  // Under a roof it does not rain. Rooms are the closed parts of the world the scripts know by name
  bool indoor = false;
  if(auto w = game.world())
    indoor = !w->roomAt(game.camera().originLwc()).empty();

  if(first) {
    // A loaded game starts in the middle of its weather
    cur         = to;
    outdoor     = indoor ? 0.f : 1.f;
    first       = false;
    towerAway   = 0;
    towerPassed = to.tower>0 && to.clouds>=0.98f;
    // in the middle of a storm its cloud is on the way out
    cell        = Vec2(0, 6000);
    }
  const float sec  = float(dt)*0.001f;
  // how fast the weather changes is the user's choice; clouds, wind and lightning keep their own speed
  const float pace = sec*(quick ? 3.f : 1.f)*changeSpeed;
  // A thunderstorm shows itself first: its towers grow on the horizon, and only when they stand the sky closes
  // The cloud of a storm takes its time, also when the storm was asked for by hand: a good minute
  // the wind blows along +z (SceneGlobals): the clouds, the storm cloud and the rain all go that way
  const Vec2 downwind = Vec2(0,1);
  if(cur.tower<=0.f && to.tower>0.f) {
    // A new storm cloud: its number and the place of the sky it starts at, some kilometers off on any side or
    // nearly overhead. From the day for the weather of the day, new every time it is asked for by hand
    const bool    hand = quick || now!=Clear;
    const uint64_t day = uint64_t(game.time().day())*4u;
    towerSeed = hand ? float(rnd()%4096)/4096.f : hash01(day+5000011u);
    const float bearing = (hand ? float(rnd()%4096)/4096.f : hash01(day+5000012u))*2.f*float(M_PI);
    const float range   = 2500.f + 10500.f*(hand ? float(rnd()%4096)/4096.f : hash01(day+5000013u));
    cell = Vec2(std::sin(bearing), std::cos(bearing))*range;
    }
  const float towerPace = sec*(quick ? 1.5f : 1.f)*changeSpeed;
  if(to.tower>=cur.tower) {
    cur.tower   = approach(cur.tower, to.tower, towerPace/100.f);
    towerAway   = 0;
    // under a closed sky the storm is overhead; from then on it is seen on the side it leaves to
    if(to.tower<=0.f)
      towerPassed = false;
    else if(cur.clouds>=0.98f && cur.tower>=0.9f)
      towerPassed = true;
    // it drifts with the wind as fast as the clouds around it; under the closed sky, where nobody sees it, the
    // storm is taken to be overhead and on its way out
    cell += downwind*(sec*cloudSpeed());
    if(towerPassed && Vec2::dotProduct(cell, downwind)<6000.f)
      cell = Vec2(std::clamp(cell.x, -5000.f, 5000.f), 6000.f);
    } else {
    // one that has passed leaves with the wind, four times as far in a minute and a half; one that never
    // arrived dissolves where it stands
    if(towerPassed)
      cell += downwind*(towerPace*33000.f/90.f);
    // A storm cloud never shrinks back into the horizon: it moves off with the wind or dissolves, as large as it was
    towerAway = std::min(towerAway + towerPace/90.f, 1.f);
    if(towerAway>=1.f) {
      cur.tower   = to.tower;
      towerAway   = 0;
      towerPassed = false;
      }
    }
  // a sky that is to close waits for the cloud; the heaps of a fair day come as they like
  const bool building = to.clouds>=0.9f && cur.tower+0.2f<to.tower;
  const float cloudsTo = building ? std::min(cur.clouds, to.clouds) : to.clouds;
  // which side changes first: the one the wind comes from, whether the clouds come or go
  if(cloudsTo>cur.clouds)
    frontNow = approach(frontNow,  1.f, sec*changeSpeed/6.f);
  else if(cloudsTo<cur.clouds)
    frontNow = approach(frontNow, -1.f, sec*changeSpeed/6.f);
  // weather comes on faster than it goes: what was stirred up takes its time to settle
  const auto ease = [pace](float value, float target, float time) {
    return approach(value, target, pace/(target<value ? time*2.5f : time));
    };
  cur.clouds = ease(cur.clouds, cloudsTo, 75.f);
  cur.dark   = ease(cur.dark,   to.dark,  75.f);
  // Rain falls from a closed sky only, and stops before the sky has opened again
  cur.rain   = ease(cur.rain,   cur.clouds>=0.9f ? to.rain : 0.f, 40.f);
  cur.rain   = std::min(cur.rain,   std::clamp((cur.clouds-0.5f)/0.4f, 0.f, 1.f));
  cur.fog    = approach(cur.fog,    to.fog,    pace/90.f);
  cur.storm  = ease(cur.storm,  cur.rain>0.3f ? to.storm : 0.f, 60.f);
  cur.wind   = ease(cur.wind,   to.wind,   60.f);
  // the fields form and dissolve where they are, over a quarter of an hour
  cur.fleece = approach(cur.fleece, to.fleece, pace/400.f);
  // April weather comes and goes within a quarter of a minute; its showers keep their own times
  cur.april  = approach(cur.april, to.april, sec/15.f);
  shower     = Shower();
  if(cur.april>0) {
    shower        = showerAt(aprilSec(game.time(), false));
    shower.cover *= cur.april;
    shower.fall  *= cur.april;
    shower.rain  *= cur.april;
    shower.over  *= cur.april;
    shower.hail  *= cur.april;
    shower.gust  *= cur.april;
    }
  // ordinary rain that stops here has moved on and still falls afar for a while
  afterRain  = dry ? 0.f : std::max(cur.rain, afterRain - sec/150.f);
  outdoor    = approach(outdoor, indoor ? 0.f : 1.f, sec/1.5f);
  {
  // The clock was set, by sleeping or by a script: the hours in between happened all the same
  const int64_t at = game.time().toInt();
  if(dry) {
    wetNow    = 0;
    puddleNow = 0;
    soakedNow = 0;
    hailNow   = 0;
    }
  else if(soakedAt==0 || std::abs(at-soakedAt)>20*60*1000)
    soakFromDay(game.time()); else
    soak(sec, rainNow(), shower.hail, cur.clouds, wind(), game.time());
  soakedAt = dry ? 0 : at;
  }
  // weather asked for by hand keeps its pace until all of it is there, not to crawl over the last part
  // (the showers of April weather do not count: they fall from an open sky, outside of cur.rain)
  if(cur.tower==to.tower && cur.clouds==to.clouds && cur.dark==to.dark && (cur.rain==to.rain || to.april>0) && cur.fog==to.fog &&
     cur.wind==to.wind && cur.storm==to.storm)
    quick = false;

  // not while it rains, and fog takes the sun away
  const float hour = float(game.time().timeInDay().toInt())/float(hourMs);
  steamNow = dry ? 0.f : steamHeat(hour, cur.clouds)*(1.f-smooth01(0.02f, 0.2f, rainNow()))*
                         (1.f-std::clamp(cur.fog*2.f, 0.f, 1.f));
  lowFogOf(game.time(), dry);
  // the low clouds creep, a period of their noise (shader/sky/low_fog.frag) after 1024 meters of 100
  lowDriftNow = std::fmod(lowDriftNow - double(sec*(1.5f + 6.f*cur.wind*windStrength))*100.0 + 10240000.0, 10240000.0);

  // Clouds travel about 10 m/s on a calm day and race at 40 in a gale; 500 m is a cell of their noise, which
  // repeats after 512
  drift    = std::fmod(drift - double(sec*cloudSpeed())/500.0 + 512.0, 512.0);
  // The gusts cross the land faster the harder it blows; shader/wind.glsl takes the phase and its double
  gustAt   = std::fmod(gustAt + double(sec*(0.3f + 0.5f*cur.wind)), 2.0*M_PI);
  windTime = std::fmod(windTime + double(sec), 3600.0);

  const float wind = 0.15f*cur.clouds + 0.15f*cur.rain + 0.9f*cur.wind*windStrength;
  // the slider scales the whole sea, so it shows on a calm day too
  sea = std::min(seaStrength*(1.f + wind + swell(game.time())), 6.f);

  // distant flashes already from the towers, before the first drop
  if(storm && (cur.rain>0.6f || cur.tower>0.5f))
    tickLightning(dt, cur.rain>0.6f); else
    flashIn = 0;
  lightning *= std::exp(-sec/0.12f);
  // every bolt has its own thunder on the way; the far ones arrive long after the next flash
  for(size_t i=0; i<thunder.size();) {
    if(thunder[i]>dt) {
      thunder[i] -= dt;
      ++i;
      continue;
      }
    thunder.erase(thunder.begin()+std::ptrdiff_t(i));
    Gothic::inst().emitGlobalSoundWav("NEARTHUNDER.WAV");
    }
  tickSound(game,sec);
  tickWindSound(game,sec);
  }

void Weather::lowFogOf(gtime time, bool dry) {
  if(dry) {
    groundFogNow = 0;
    lowCloudNow  = 0;
    return;
    }
  const float hour = float(time.toInt()%(24*hourMs))/float(hourMs);
  // every day has its own measure of both, going over into the next one in the night
  const float at = float(time.day()) + (hour-2.f)/24.f;
  const float k  = at-std::floor(at);
  auto  drawn = [&](uint64_t salt) {
    const auto  d = uint64_t(std::max(std::floor(at), 0.f));
    const float a = hash01(d*4u + salt), b = hash01((d+1)*4u + salt);
    return a + (b-a)*k*k*(3.f-2.f*k);
    };
  auto  smooth = [](float a, float b, float x) {
    const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
    return t*t*(3.f-2.f*t);
    };
  const float sunrise = 13.f - float(std::clamp(Gothic::settingsGetI("PATCHES","dayLength"), 8, 16))*0.5f;
  const float morning = smooth(sunrise-3.f, sunrise-0.5f, hour)*(1.f-smooth(sunrise+1.5f, sunrise+4.f, hour));
  const float mist    = morning*smooth(0.2f, 0.65f, drawn(7000001u));
  // between April showers the ground steams a little only
  const float soaked  = wetNow*(1.f-rainNow())*(1.f-0.7f*cur.april);

  groundFogNow = std::max({0.8f*mist, 0.7f*soaked, cur.fog, 0.3f*rainNow()});
  lowCloudNow  = std::clamp(0.15f + 0.45f*drawn(7000003u) + 0.2f*cur.clouds + 0.25f*mist + 0.25f*soaked +
                            0.2f*cur.fog, 0.f, 1.f);
  }

void Weather::tickLightning(uint64_t dt, bool overhead) {
  if(flashIn==0)
    flashIn = 6000 + rnd()%20000;
  if(flashIn>dt) {
    flashIn -= dt;
    return;
    }
  lightning = 1.f;
  if(strikes>0) {
    // A bolt flickers: one or two strikes follow the first
    --strikes;
    flashIn = 90 + rnd()%160;
    return;
    }
  strikes   = uint8_t(rnd()%3);
  flashIn   = strikes>0 ? 90 + rnd()%160 : 0;

  // A new bolt, the strikes that follow run down the same channel. Never closer than 700 m: nothing is hit.
  // One in four stays between the clouds.
  const float unit    = 1.f/float(rnd.max());
  const float bearing = float(rnd())*unit*2.f*float(M_PI);
  const float spread  = overhead ? 700.f + 4300.f*float(rnd())*unit*float(rnd())*unit + 600.f*float(rnd())*unit
                                 : 2500.f*float(rnd())*unit;
  // overhead the storm is all around; before that the bolts come out of its cloud, wherever that stands
  Vec2 at = Vec2(std::sin(bearing), std::cos(bearing))*spread;
  if(!overhead)
    at += cell;
  if(at.length()<700.f)
    at = (at.length()>1.f ? at/at.length() : Vec2(1,0))*700.f;
  const float meters  = at.length();
  const bool  inCloud = rnd()%4==0;
  boltNow = Vec4(at.x*100.f, at.y*100.f, float(rnd()%4096)/64.f, inCloud ? 2.f : 1.f);
  // sound takes three seconds for a kilometer
  thunder.push_back(uint64_t(meters*3.f));
  }

// Keeps the first seconds of a RIFF sound, cut at a block of its data
static void shortenWav(std::vector<uint8_t>& data, float seconds) {
  auto u32 = [&](size_t at) { uint32_t v=0; std::memcpy(&v,data.data()+at,4); return v; };
  uint32_t bytesPerSec=0, block=1;
  for(size_t at=12; at+8<=data.size();) {
    const uint32_t size = u32(at+4);
    if(std::memcmp(data.data()+at,"fmt ",4)==0 && at+24<=data.size()) {
      uint16_t align=1;
      bytesPerSec = u32(at+16);
      std::memcpy(&align,data.data()+at+20,2);
      block = std::max<uint32_t>(1,align);
      }
    else if(std::memcmp(data.data()+at,"data",4)==0) {
      uint32_t keep = uint32_t(float(bytesPerSec)*seconds)/block*block;
      if(keep==0 || keep>=size || at+8+keep>data.size())
        return;
      std::memcpy(data.data()+at+4,&keep,4);
      data.resize(at+8+keep);
      const uint32_t riff = uint32_t(data.size()-8);
      std::memcpy(data.data()+4,&riff,4);
      return;
      }
    at += 8+size+(size&1);
    }
  }

// no sound starts or ends at once: a full swing takes about three seconds
static float fadeTo(float value, float target, float sec) {
  return value + std::clamp(target-value, -sec/3.f, sec/3.f);
  }

void Weather::tickWindSound(GameSession& game, float sec) {
  // Heard from a fresh wind on, swelling and falling with the gusts, muffled under a roof
  const float t      = float(windTime);
  const float gust   = 0.75f + 0.15f*std::sin(t*0.61f) + 0.1f*std::sin(t*1.57f + 1.f);
  const float wanted = std::clamp((wind()-0.25f)/0.75f, 0.f, 1.f)*gust*(0.4f + 0.6f*outdoor);
  windVolume = fadeTo(windVolume, wanted>0.01f ? wanted : 0.f, sec);
  const float volume = windVolume;
  if(volume<=0.f || windSoundMissing) {
    windSound = SoundEffect();
    return;
    }
  if(windSound.isEmpty() || windSound.isFinished()) {
    // Sounds of the game itself, whichever of them this installation has
    std::vector<uint8_t> data;
    for(auto name:{"WIND_HURRICANE.WAV", "WIND_HEAVY01.WAV", "WIND_HEAVY02.WAV", "WIND_HIGH.WAV"}) {
      if(Resources::getFileData(name, data))
        break;
      data.clear();
      }
    if(data.empty()) {
      windSoundMissing = true;
      return;
      }
    try {
      MemReader rd(data);
      windSound = game.loadSound(Tempest::Sound(rd));
      windSound.setVolume(volume);
      windSound.play();
      }
    catch(...) {
      Log::e("unable to load the sound of the wind");
      windSoundMissing = true;
      return;
      }
    }
  windSound.setVolume(volume);
  }

void Weather::tickSound(GameSession& game, float sec) {
  // Muffled under a roof
  const float wanted = rainNow()*(0.35f + 0.65f*outdoor);
  rainVolume = fadeTo(rainVolume, wanted>0.01f ? wanted : 0.f, sec);
  const float volume = rainVolume;
  if(volume<=0.f) {
    rainSound = SoundEffect();
    return;
    }
  // The rain of the game has rumbles of thunder in its second half: plain rain plays the calm beginning only
  const bool rumble = cur.storm>0.2f;
  if(rumble!=soundRumbles) {
    soundRumbles = rumble;
    rainSound    = SoundEffect();
    rainVolume   = 0.f; // the other recording comes in from silence
    }
  if(rainSound.isEmpty() || rainSound.isFinished()) {
    try {
      std::vector<uint8_t> data;
      if(!Resources::getFileData("RAIN_01.WAV", data))
        return;
      if(!rumble)
        shortenWav(data,8.f);
      MemReader rd(data);
      rainSound = game.loadSound(Tempest::Sound(rd));
      rainSound.setVolume(volume);
      rainSound.play();
      }
    catch(...) {
      Log::e("unable to load sound \"RAIN_01.WAV\"");
      return;
      }
    }
  rainSound.setVolume(volume);
  }
