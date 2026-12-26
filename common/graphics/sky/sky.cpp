#include "sky.h"

#include <Tempest/Application>
#include <Tempest/CommandBuffer>
#include <Tempest/Platform>
#include <Tempest/Fence>

#include <cctype>
#include <cmath>

#include "utils/string_frm.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

// https://www.slideshare.net/LukasLang/physically-based-lighting-in-unreal-engine-4
// https://www.slideshare.net/DICEStudio/moving-frostbite-to-physically-based-rendering

/* https://physicallybased.info
 * The changing color of the Sun over the course of the day is mainly a result of the scattering of sunlight
 * and is not due to changes in black-body radiation. The solar illuminance constant is equal to 128 000 lux,
 * but atmospheric extinction brings the number of lux down to around 100 000 lux.
 *
 * clear sky    = 6000 lx
 * sky overcast = 2000 lx
 *
 * opaque       = (100'000/pi)*NdotL = 31'800*NdotL
 *
 */
static const float DirectSunLux  = 128'000.f;
static const float DirectMoonLux = 0.32f;
// The beam of a full moon, pale and a little blue. In the units of the sun above, but not physical: chosen to be seen
// with the exposure at its night-time limit
static const Vec3  MoonLightColor = {0.26f, 0.32f, 0.44f};

// static const float NightLight    = 0.36f;
// static const float ShadowSunLux  = 10'000.f;
// static const float StreetLight   = 10.f;

static float smoothstep(float edge0, float edge1, float x) {
  float t = std::min(std::max((x - edge0) / (edge1 - edge0), 0.f), 1.f);
  return t * t * (3.f - 2.f * t);
  };

static float linearstep(float edge0, float edge1, float x) {
  float t = std::min(std::max((x - edge0) / (edge1 - edge0), 0.f), 1.f);
  return t;
  };

Sky::Sky(std::string_view wname) {
  auto dot  = wname.rfind('.');
  auto name = dot==std::string::npos ? wname : wname.substr(0,dot);
  for(size_t i=0; i<2; ++i) {
    clouds[0].lay[i] = skyTexture(name,true, i);
    clouds[1].lay[i] = skyTexture(name,false,i);
    }

  // only the name is asked for: the picture is whatever the game or a mod has under it
  cloudPic = Resources::loadTexture("SKYRAINCLOUDS.TGA", true);
  if(cloudPic==nullptr || cloudPic==&Resources::fallbackTexture() || cloudPic==&Resources::fallbackBlack())
    cloudPic = clouds[0].lay[0];
  if(cloudPic==&Resources::fallbackBlack())
    cloudPic = nullptr;

  GSunIntensity  = DirectSunLux;
  GMoonIntensity = DirectMoonLux;

  /*
    zSunName=unsun5.tga
    zSunSize=200
    zSunAlpha=230
    zMoonName=moon.tga
    zMoonSize=400
    zMoonAlpha=255
    */
  sunImg  = Resources::loadTexture(Gothic::settingsGetS("SKY_OUTDOOR","zSunName"));
  moonImg = Resources::loadTexture(Gothic::settingsGetS("SKY_OUTDOOR","zMoonName"));
  if(sunImg==nullptr)
    sunImg = &Resources::fallbackBlack();
  if(moonImg==nullptr)
    moonImg = &Resources::fallbackBlack();
  }

Sky::~Sky() {
  }

float Sky::isNight() const {
  return 1.f - linearstep(-0.18f, 0.f, sun.dir().y);
  }

void Sky::setWeather(float clouds, float thickness, float flash) {
  cloudCover     = clouds;
  cloudThickness = thickness;
  lightning      = flash;
  }

void Sky::updateLight(const gtime gameTime) {
  const int64_t now = gameTime.timeInDay().toInt();

  // [PATCHES] dayLength: hours of sunshine, the same before and after one o'clock
  const int     hours        = std::clamp(Gothic::settingsGetI("PATCHES","dayLength"),8,16);
  const int64_t meridian     = gtime(13,0).toInt();
  const int64_t rise         = meridian - gtime(hours,0).toInt()/2;
  const int64_t set          = meridian + gtime(hours,0).toInt()/2;
  const int64_t midnight     = gtime(1,0,0).toInt();
  const float   shadowLength = 0.56f;

  // [PATCHES] duskLength in percent: dawn and dusk take that much longer than the game lets them
  const float dusk = float(std::clamp(Gothic::settingsGetI("PATCHES","duskLength"),100,300))*0.01f;

  float pulse = 0.f;
  if(rise<=now && now<meridian){
    pulse =  0.f + float(now-rise)/float(meridian-rise);
    }
  else if(meridian<=now && now<set){
    pulse =  1.f - float(now-meridian)/float(set-meridian);
    }
  else if(set<=now){
    // the sun leaves the horizon as slowly as it came to it, the dusk lasts
    pulse = -std::pow(float(now-set)/(float(midnight-set)*dusk), 1.7f);
    }
  else if(now<rise){
    pulse = -(1.f - float(now)/float(rise))/dusk;
    }

  /**
   * central EU, mid day, sun at 60deg:
   * sun = 70'000 lux
   * sky = 20'000 lux
   * all = 90'000 lux
   * expected DirectSunLux = all/(cos(60)*sunClr) = 185'000
   * */
  //pulse = 0.5;

  {
    float k   = float(now)/float(midnight);
    float ax  = 360-360*std::fmod(k+0.25f,1.f);
    ax = ax*float(M_PI/180.0);
    sun.setDir(-std::sin(ax)*shadowLength, pulse, std::cos(ax)*shadowLength);
    //sun.setDir(0, 1, 0); //debug
  }

  static float sunMul = 1;
  static float ambMul = 1;
  // static auto  groundAlbedo = Vec3(0.34f, 0.42f, 0.26f); // Foliage(MacBeth)
  // static auto  groundAlbedo = Vec3(0.39f, 0.40f, 0.33f);
  static auto  groundAlbedo = Vec3(0.3f); // aligned to sky-shading

  // const float dirY = sun.dir().y;
  // float dayTint = std::max(dirY+0.01f, 0.f);

  // const  float aDirect    = linearstep(-0.0f, 0.8f, dirY);
  const  float sunOcclude = smoothstep(-0.05f, 0.1f, sun.dir().y);

  Vec3 sunClr;
  sunClr  = DirectSunLux * Vec3(1.0f);

  ambient  = DirectSunLux  * float(1.0/M_PI) * groundAlbedo * sunOcclude;
  // [PATCHES] moonPhases: a month of 29.5 days; the night before the first day of a new game shows a waxing moon
  phase = 0.5f;
  if(Gothic::settingsGetI("PATCHES","moonPhases")!=0) {
    const float days = float(gameTime.day()) + float(gameTime.timeInDay().toInt())/float(gtime(1,0,0).toInt());
    phase = std::fmod((days+8.f)/29.53f, 1.f);
    }
  // The moon takes the path of the sun, later by its phase: a new moon goes with the sun, a full one rises as the sun
  // sets, about 50 minutes later from day to day. Its orbit is tilted, so it stands higher and lower over the month
  moonDir = Vec3::normalize({-1,1,0});
  if(Gothic::settingsGetI("PATCHES","moonPhases")!=0) {
    // Culmination moves once round the clock in a month. A new moon stays up as long as the sun, a full one as long
    // as the night lasts, so that it rises as the sun sets and sets as the sun rises
    const float day   = float(midnight);
    const float full  = 0.5f - 0.5f*std::cos(2.f*float(M_PI)*phase);
    const float up    = float(set-rise)*(1.f-full) + (day-float(set-rise))*full;
    const float half  = 0.5f*up;
    // time from culmination, within half a day to either side
    float       h     = std::fmod(float(now) - float(meridian) - phase*day + 3.f*day, day);
    if(h>0.5f*day)
      h -= day;
    const float high  = std::abs(h)<half ? (1.f - std::abs(h)/half)*(1.f-0.4f*full)
                                         : -(std::abs(h)-half)/(0.5f*day-half);
    const float month = (float(gameTime.day())+float(now)/day)*2.f*float(M_PI)/27.3f;
    const float az    = 2.f*float(M_PI)*(1.f - std::fmod((float(meridian)+h)/day+1.25f, 1.f));
    moonDir = Vec3::normalize({-std::sin(az)*shadowLength, high + 0.12f*std::sin(month), std::cos(az)*shadowLength});
    }
  // a thin moon, or one below the horizon, lights the night less, but never so little that nothing is left to see
  const float lit = (0.5f - 0.5f*std::cos(2.f*float(M_PI)*phase))*smoothstep(-0.05f, 0.15f, moonDir.y);
  ambient += DirectMoonLux * (0.5f + 0.5f*lit) * float(1.0/M_PI) * groundAlbedo;
  // ambient *= 0.78f; // atmosphere transmission is in shader
  ambient *= 0.68f;           // NdotL prediction
  ambient *= 0.5;             // maybe in shadow or maybe not
  ambient *= 2.0*float(M_PI); // 2*pi (hermisphere integral)
  ambient *= float(1.0/M_PI); // predivide by lambertian lobe

  ambient *= 0.3f;            // tuneup

  // The sun over the whole land, clouds and gaps taken together: cloudSunAverage in shader/sky/cloud_deck.glsl, which
  // must stay the same formula. Where the shadow of a cloud is drawn, the shaders turn it back into the sun of the place.
  // A closed deck lets next to nothing through as a beam, what arrives is the light of the deck itself (the sky LUT)
  const float leak = 0.004f*(1.f - cloudThickness)*(1.f - cloudThickness);
  const float overcast = std::max(1.f - cloudCover*(1.f - leak), 0.001f);
  sun.setColor(sunClr*sunMul*overcast);

  // [PATCHES] moonLight, percent: the moon as a light with shadows. It comes in once the sun gives no direct light any
  // more (sky_exposure.comp: none at sun.y<=0) and only well above the horizon, so the direction changes while the
  // light it replaces is dark. Without moonlight the direction stays that of the sun, and nothing is drawn or traced
  moonClr = Vec3();
  if(Gothic::settingsGetI("PATCHES","moonPhases")!=0) {
    // the user likes dark nights: halved twice, 200 % is half of what 100 % was at the start
    const float percent = float(std::clamp(Gothic::settingsGetI("PATCHES","moonLight"),0,200))*0.0025f;
    const float share   = 0.5f - 0.5f*std::cos(2.f*float(M_PI)*phase);
    const float fade    = smoothstep(0.f, 0.1f, -sun.dir().y) * smoothstep(0.02f, 0.2f, moonDir.y);
    // a moon of partial phase gives much less than its lit share: the ground of the moon throws the light back towards
    // the sun. The square is a gentler curve than the real one
    moonClr = MoonLightColor*(percent*share*share*fade*overcast);
    }
  // a copy by day: a direction normalized a second time may differ in the last bits, the shaders compare the two
  direct = sun;
  if(moonClr.z>0.f) {
    direct.setDir(moonDir);
    direct.setColor(moonClr);
    }
  // the light thrown back by the land falls with the light that reaches it
  ambient = ambient*ambMul*(1.f + cloudCover*(0.2f*std::exp(-2.f*cloudThickness) - 1.f));
  // Lightning lights the whole land for an instant
  ambient += Vec3(0.8f,0.85f,1.f)*(DirectSunLux*0.004f*lightning);
  }

Vec2 Sky::cloudsOffset(int layer, uint64_t tickCount) const {
  auto t0 = float(tickCount%90000 )/90000.f;
  auto t1 = float(tickCount%270000)/270000.f;

  Vec2 ret = {};
  if(layer==0)
    ret.x = t0; else
    ret.x = t1;
  return ret;
  }

const Texture2d* Sky::skyTexture(std::string_view name, bool day, size_t id) {
  if(auto t = implSkyTexture(name,day,id))
    return t;
  if(auto t = implSkyTexture("",day,id))
    return t;
  return &Resources::fallbackBlack();
  }

const Texture2d* Sky::implSkyTexture(std::string_view name, bool day, size_t id) {
  string_frm tex("");
  if(name.empty()) {
    if(day)
      tex = string_frm("SKYDAY_LAYER",  int(id),"_A0.TGA"); else
      tex = string_frm("SKYNIGHT_LAYER",int(id),"_A0.TGA");
    } else {
    if(day)
      tex = string_frm("SKYDAY_",  name,"_LAYER",int(id),"_A0.TGA"); else
      tex = string_frm("SKYNIGHT_",name,"_LAYER",int(id),"_A0.TGA");
    }
  for(auto& i:tex)
    i = char(std::toupper(i));

  auto r = Resources::loadTexture(tex, true);
  if(r==&Resources::fallbackTexture())
    return &Resources::fallbackBlack(); //format error
  return r;
  }
