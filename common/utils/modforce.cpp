#include "modforce.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <iterator>

// Left out on purpose: what suits the player's eyes, hands and disk (sizes of the interface, keys, autosave, logs),
// the other sections of the ini, and everything that names a file or a program
static const ModForce::Key allowed[] = {
  {"darkSight", 0, 100},
  {"fireDamage", 0, 1},
  {"noLevelChange", 0, 1},
  {"xpBar", 0, 1},
  {"stats", 0, 1},
  {"compass", 0, 1},
  {"itemLocator", 0, 1},
  {"itemLocatorLoot", 0, 1},
  {"locatorStyle", 0, 3},
  {"locatorColors", 0, 1},
  {"locatorSize", 50, 300},
  {"locatorRange", 5, 60},
  {"locatorOpacity", 20, 100},
  {"ownedHint", 0, 1},
  {"orderedLog", 0, 1},
  {"questNeeds", 0, 2},
  {"learnPreview", 0, 1},
  {"walkToUse", 0, 1},
  {"barterTrade", 0, 1},
  {"traderPurse", 0, 1},
  {"allView", 0, 1},
  {"allViewPause", 0, 1},
  {"numberSlots", 0, 1},
  {"questReady", 0, 1},
  {"quickLoot", 0, 1},
  {"quickLootItems", 0, 1},
  {"quickLootNoTheft", 0, 1},
  {"advInventory", 0, 1},
  {"itemPreview", 0, 1},
  {"speedFreak", 0, 1},
  {"speedFreakMultiplier", 2, 10},
  {"pickLockHelper", 0, 1},
  {"headerDive", 0, 1},
  {"generatedMap", 0, 1},
  {"sprint", 0, 1},
  {"sprintStrength", 0, 200},
  {"smoothCollision", 0, 1},
  {"smoothAnims", 0, 1},
  {"footIk", 0, 1},
  {"moveLean", 0, 1},
  {"lookAtPeople", 0, 1},
  {"drawInTalk", 0, 1},
  {"followDirect", 0, 1},
  {"pathShortcuts", 0, 1},
  {"skipUnseenWalk", 0, 1},
  {"npcPeaceRadius", 0, 50},
  {"freeAimAll", 0, 1},
  {"aimSpread", 0, 300},
  {"noFriendlyFire", 0, 1},
  {"attackBuffer", 0, 1},
  {"holdToShoot", 0, 1},
  {"meleeReach", 0, 80},
  {"dodgeByDistance", 0, 1},
  {"backParry", 0, 1},
  {"splash", 0, 1},
  {"splashEnemies", 1, 10},
  {"splashDistance", 100, 600},
  {"realFire", 0, 2},
  {"flameLightSmall", 0, 300},
  {"flameLightLarge", 0, 300},
  {"campfiresRest", 0, 1},
  {"lampsAtNight", 0, 1},
  {"homeLights", 0, 1},
  {"lanternGlow", 0, 1},
  {"lightReach", 50, 200},
  {"fireRadius", 0, 100},
  {"heatHaze", 0, 200},
  {"drawDistance", 100, 600},
  {"bloom", 0, 1},
  {"bloomStrength", 0, 100},
  {"dof", 0, 1},
  {"dofGameplay", 0, 1},
  {"dofStrength", 0, 100},
  {"sharpen", 0, 1},
  {"sharpenStrength", 0, 100},
  {"smoothTextures", 0, 1},
  {"nightBrightness", 0, 200},
  {"minBrightness", 0, 100},
  {"darkCaves", 0, 100},
  {"moonPhases", 0, 1},
  {"moonLight", 0, 200},
  {"dayLength", 8, 16},
  {"duskLength", 100, 300},
  {"npcTorches", 0, 1},
  {"torchInFight", 0, 1},
  {"spellGlow", 0, 1},
  {"mageLight", 0, 1},
  {"npcTorchDawn", 0, 180},
  {"npcTorchDusk", 0, 120},
  {"npcTorchShadowRadius", 0, 60},
  {"npcTorchLightDistance", 0, 30},
  {"rimBackFaces", 0, 1},
  {"rimSlopes", 0, 1},
  {"fixSmearedTextures", 0, 1},
  {"realWindows", 0, 1},
  {"realWindowsMode", 0, 1},
  {"innerWindows", 0, 1},
  {"windowRange", 50, 300},
  {"lampShadowRange", 0, 300},
  {"sunShadowRange", 0, 1000},
  {"stainedGlass", 0, 200},
  {"normalMaps", 0, 1},
  {"normalMapStrength", 0, 200},
  {"seaStrength", 0, 300},
  {"openSea", 0, 1},
  {"distantLands", 0, 1},
  {"farView", 0, 5},
  {"distantLandsDetail", 0, 1},
  {"distantLandsBarrier", 0, 1},
  {"distantLandsHaze", 0, 200},
  {"cloudsFromSky", 0, 1},
  {"clouds3d", 0, 1},
  {"cloudShadowExact", 0, 1},
  {"localFog", 0, 1},
  {"cloudsCoarse", 0, 1},
  {"cloudsSkipHidden", 0, 1},
  {"cloudSoft", 0, 100},
  {"fleeceClouds", 0, 100},
  {"lowClouds", 0, 200},
  {"hazeStrength", 0, 200},
  {"fogStrength", 0, 200},
  {"groundFog", 0, 200},
  {"sunRays", 0, 300},
  {"sunRayStep", 1, 20},
  {"grassDensity", 0, 200},
  {"flowerDensity", 0, 200},
  {"grassDistance", 20, 100},
  {"grassThinning", 0, 300},
  {"grassBend", 0, 1},
  {"windAllTrees", 0, 1},
  {"windStrength", 0, 200},
  {"wetness", 0, 1},
  {"wetnessStrength", 0, 200},
  {"hailLayer", 0, 1},
  {"boatRocking", 0, 1},
  {"footprints", 0, 1},
  {"weatherSteps", 0, 1},
  {"steam", 0, 200},
  {"weatherPace", 10, 200},
  {"weather", 0, 1},
  {"weatherOvercast", 0, 100},
  {"weatherRain", 0, 100},
  {"weatherStorm", 0, 100},
  {"weatherGale", 0, 100},
  {"weatherApril", 0, 100},
  {"weatherFog", 0, 100},
  {"weatherNowOvercast", 0, 1},
  {"weatherNowRain", 0, 1},
  {"weatherNowStorm", 0, 1},
  {"weatherNowGale", 0, 1},
  {"weatherNowApril", 0, 1},
  {"weatherNowFog", 0, 1},
  {"initOnLoad", 0, 1},
  {"stateLoopSecond", 0, 1},
  {"emptyTriggerIgnored", 0, 1},
  {"climbOnlyUp", 0, 1},
  {"carryStuckNpc", 0, 1},
  };

static bool sameName(std::string_view a, std::string_view b) {
  return std::equal(a.begin(),a.end(),b.begin(),b.end(),[](char x, char y) {
    auto low = [](char c) { return ('A'<=c && c<='Z') ? char(c-'A'+'a') : c; };
    return low(x)==low(y);
    });
  }

const ModForce::Key* ModForce::keys(size_t& count) {
  static_assert(std::size(allowed)<=MaxKeys);
  count = std::size(allowed);
  return allowed;
  }

const ModForce::Key* ModForce::find(std::string_view name) {
  for(auto& k:allowed)
    if(sameName(k.name,name))
      return &k;
  return nullptr;
  }

void ModForce::Value::set(int v) {
  std::snprintf(text,sizeof(text),"%d",v);
  }

const ModForce::Entry* ModForce::entry(std::string_view name) const {
  auto k = find(name);
  return k==nullptr ? nullptr : &entries[size_t(k-allowed)];
  }

ModForce::Entry* ModForce::entry(std::string_view name) {
  auto k = find(name);
  return k==nullptr ? nullptr : &entries[size_t(k-allowed)];
  }

void ModForce::recount() {
  held = 0;
  for(auto& i:entries)
    held += (i.hasIni || i.hasScript) ? 1 : 0;
  }

ModForce::Result ModForce::setFromIni(std::string_view name, std::string_view value) {
  auto e = entry(name);
  if(e==nullptr)
    return Result::Unknown;
  int  v   = 0;
  auto ret = std::from_chars(value.data(),value.data()+value.size(),v);
  if(ret.ec!=std::errc() || ret.ptr!=value.data()+value.size())
    return Result::BadValue;
  auto&     k = *find(name);
  const int c = std::clamp(v,k.min,k.max);
  e->ini.set(c);
  e->hasIni = true;
  recount();
  return c==v ? Result::Ok : Result::Clamped;
  }

ModForce::Result ModForce::setFromScript(std::string_view name, int value) {
  auto e = entry(name);
  if(e==nullptr)
    return Result::Unknown;
  auto&     k = *find(name);
  const int c = std::clamp(value,k.min,k.max);
  e->script.set(c);
  e->hasScript = true;
  recount();
  return c==value ? Result::Ok : Result::Clamped;
  }

bool ModForce::release(std::string_view name) {
  auto e = entry(name);
  if(e==nullptr || !e->hasScript)
    return false;
  e->hasScript = false;
  recount();
  return true;
  }

void ModForce::releaseScript() {
  for(auto& i:entries)
    i.hasScript = false;
  recount();
  }

bool ModForce::forced(std::string_view name) const {
  if(held==0)
    return false;
  auto e = entry(name);
  return e!=nullptr && (e->hasIni || e->hasScript);
  }

std::string_view ModForce::value(std::string_view name) const {
  if(held==0)
    return "";
  auto e = entry(name);
  if(e==nullptr)
    return "";
  if(e->hasScript)
    return e->script.text;
  return e->hasIni ? std::string_view(e->ini.text) : std::string_view();
  }
