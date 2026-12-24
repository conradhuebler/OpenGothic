#include "modoptions.h"

#include <algorithm>
#include <charconv>
#include <cstdio>

#include "game/gamesession.h"
#include "utils/uitext.h"
#include "gothic.h"
#include "resources.h"

using namespace ModOptions;

static const int NoColor = -1;

static const struct { int rgb; const char* name; } colors[] = {
  {NoColor,  "None"},
  {0xFFC040, "Gold"},
  {0xFF9030, "Orange"},
  {0xFF6060, "Red"},
  {0x70E070, "Green"},
  {0x70B8FF, "Blue"},
  };

static std::vector<int> steps(int from, int to, int step) {
  std::vector<int> ret;
  for(int i=from; i<=to; i+=step)
    ret.push_back(i);
  return ret;
  }

const std::vector<Page>& ModOptions::pages() {
  static const char* P = "PATCHES";
  static const char* E = "ENGINE";
  static const char* G = "GAME";
  static const auto  percent = steps(0,100,5);

  static const std::vector<Page> ret = {
    {"OPENGOTHIC_MODOPTIONS_DISPLAY", "Display", "Size of the interface, experience bar, stats, compass and quest log.", {
      {"interfaceSize", P, Kind::Range, "Interface size",     "Menus, journal, inventory, dialogs and displays, if there is room.", steps(70,250,10), " %"},
      {"xpBar",       P, Kind::Switch, "Experience bar",      "Shows the experience towards the next level."},
      {"stats",       P, Kind::Switch, "Show stats",          "Time, learning points, experience, gold and ammunition.", {}, "", "", "SAIS_GOLD-C.TEX"},
      {"compass",     P, Kind::Switch, "Compass",             "Compass in the top right corner.", {}, "", "", "PATCH_COMPASS_BACK-C.TEX"},
      {"itemLocator", P, Kind::Switch, "Locate items",        "Hold V to mark the items nearby."},
      {"itemLocatorLoot", P, Kind::Switch, "Locate loot",       "Holding V also marks chests and bodies with loot."},
      {"orderedLog",  P, Kind::Switch, "Sort quest log",      "Quests with new entries come first and are colored."},
      {"logColor",    P, Kind::Color,  "Color of new entries","Color of quests with new entries, needs the sorted quest log."},
      }},
    {"OPENGOTHIC_MODOPTIONS_INVENTORY", "Loot and inventory", "Quick loot, size of the inventory and large item pictures.", {
      {"quickLoot",      P, Kind::Switch, "Quick loot",         "G takes everything from the body or open chest in focus."},
      {"quickLootItems", P, Kind::Switch, "Loose items too",    "G also picks up what lies around. Owners notice a theft."},
      {"quickLootNoTheft",P, Kind::Switch, "Leave property",     "Loose items that belong to somebody are not picked up."},
      {"quickLootMouse", P, Kind::Switch, "Right mouse button", "The right mouse button loots too, with the weapon put away."},
      {"advInventory",   P, Kind::Switch, "Inventory tabs",     "Tabs with Q and E, search with F, your own stock while trading."},
      {"inventoryScale", P, Kind::Range,  "Inventory size",     "Size of slots, tabs and texts, as far as the screen has room.", steps(70,200,10), " %"},
      {"invMaxColumns",  G, Kind::Range,  "Inventory columns",  "Items side by side, as far as the screen has room.", steps(3,15,1)},
      {"itemPreview",    P, Kind::Switch, "Large item picture", "The selected item turns large in front of the world."},
      {"itemPreviewSize",P, Kind::Range,  "Size of the picture","Percent of the height of the screen, if there is room.", steps(20,90,5), " %"},
      {"pickLockHelper", P, Kind::Switch, "Lockpicking help",   "Shows the turns of the lock that were right so far."},
      }},
    {"OPENGOTHIC_MODOPTIONS_COMFORT", "Convenience", "Autosave and fast forward.", {
      {"autosave",       P, Kind::Switch, "Autosave",           "Saves on its own, never during fights and dialogs."},
      {"autosaveMinutes",P, Kind::Range,  "Minutes between",    "Time between two autosaves.", {1,2,3,5,10,15,20,30,45,60}, " min"},
      {"autosaveSlots",  P, Kind::Range,  "Autosave slots",     "So many autosaves are kept, the oldest one is overwritten.", steps(1,10,1)},
      {"autosaveEvents", P, Kind::Switch, "Save after quests",  "Autosaves also after a solved quest and at a new chapter."},
      {"speedFreak",     P, Kind::Switch, "Fast forward",       "Y switches the faster game speed on and off."},
      {"speedFreakMultiplier", P, Kind::Range, "Fast forward speed", "So many times faster than normal.", steps(2,10,1), "x"},
      }},
    {"OPENGOTHIC_MODOPTIONS_PLAY", "Gameplay", "Sprinting, fighting and swimming.", {
      {"sprint",         P, Kind::Switch, "Sprint",             "Hold the right shift key to run faster, companions keep up."},
      {"sprintStrength", P, Kind::Range,  "Strength to sprint", "The hero needs this much strength to sprint.", steps(0,200,10)},
      {"smoothCollision",P, Kind::Switch, "Roll past edges",    "The hero slides along walls and around corners instead of sticking."},
      {"freeAimAll",     P, Kind::Switch, "Free aiming",        "Bow and crossbow: camera over the shoulder and crosshair."},
      {"noFriendlyFire", P, Kind::Switch, "Spare friends",      "The hero does not hurt friends unless they attack."},
      {"attackBuffer",   P, Kind::Switch, "Remember attacks",   "A strike pressed while staggered or parrying follows right after."},
      {"aimSpread",      P, Kind::Range,  "Aim scatter",        "Free aiming without a mod: the circle around the crosshair, smaller with talent.", steps(0,300,10), " %"},
      {"meleeReach",     P, Kind::Range,  "Extra melee reach",  "The hero's blows reach this much further. 0 as before.", steps(0,80,10), " cm"},
      {"splash",         P, Kind::Switch, "Sweeping blows",     "Blows hit several enemies. Changes the balance."},
      {"splashEnemies",  P, Kind::Range,  "Extra enemies",      "So many more enemies are hit by one blow.", steps(1,10,1)},
      {"splashDistance", P, Kind::Range,  "Reach of the sweep", "How far away the other enemies may be.", steps(100,600,50), " cm"},
      {"diveAngle",      P, Kind::Range,  "Angle to dive",      "The hero dives when you look down steeper than this.", steps(20,85,5), " degrees"},
      {"waveSwim",       E, Kind::Switch, "Waves carry you", "Swimming with the waves is faster. Needs coastal waves."},
      }},
    {"OPENGOTHIC_MODOPTIONS_GRAPHICS", "Graphics", "Bloom, depth of field, sharpening, relief and light.", {
      {"drawDistance",    P, Kind::Range,  "Draw distance",     "How far the world and its objects are drawn, next to the game's own limit.", steps(100,500,50), " %"},
      {"bloom",           P, Kind::Switch, "Bloom",             "Bright surfaces glow."},
      {"bloomStrength",   P, Kind::Range,  "Bloom strength",    "How strongly bright surfaces glow.", percent, " %"},
      {"dof",             P, Kind::Switch, "Depth of field",    "Blurs the background in dialogs and cutscenes."},
      {"dofGameplay",     P, Kind::Switch, "Also while playing","Blurs the distance while playing too."},
      {"dofStrength",     P, Kind::Range,  "Blur strength",     "How strong the blur of the depth of field is.", percent, " %"},
      {"sharpen",         P, Kind::Switch, "Sharpen",           "Sharpens the picture. Not with TAA, FSR and DLSS."},
      {"sharpenStrength", P, Kind::Range,  "Sharpen strength",  "How strongly the picture is sharpened.", percent, " %"},
      {"bumpMapping",     E, Kind::Switch, "Texture relief",    "Gives walls and ground depth from their textures."},
      {"normalMaps",      P, Kind::Switch, "Normal maps",       "Surfaces catch the light in detail. Needs a texture pack with normal maps."},
      {"normalMapStrength",P,Kind::Range,  "Normal map strength","How deep the normal maps of the texture pack look.", steps(0,200,10), " %"},
      {"flameLightSmall", P, Kind::Range,  "Candles and lamps", "How brightly candles, oil lamps and lanterns light their surroundings.", steps(0,300,10), " %"},
      {"flameLightLarge", P, Kind::Range,  "Torches and fires", "How brightly torches, camp fires and hearths light their surroundings.", steps(0,300,10), " %"},
      {"fireRadius",      P, Kind::Range,  "Fires only near people", "A camp fire, torch or candle burns only if a person, orc or goblin is this close. 0: fires always burn.",
                          {0,5,10,15,20,25,30,40,50,60,80,100}, " m"},
      {"heatHaze",        P, Kind::Range,  "Heat haze",         "Hot air wavers over fires, torches, candles, lava and the flames of spells, and leans with the wind. 0 for none.", steps(0,200,10), " %"},
      {"stainedGlass",    P, Kind::Range,  "Stained glass",     "Church windows of mods glow as if light stood behind them and throw its colours onto floor and walls. 0 for none.", steps(0,200,10), " %"},
      {"realWindows",     P, Kind::Switch, "Real windows",      "Windows painted on houses get a room behind the pane, mirror the sky and glow at night where someone is at home."},
      {"smoothAnims",     P, Kind::Switch, "Smooth animations", "Changes between animations are eased instead of jumping."},
      {"footIk",          P, Kind::Switch, "Feet on the ground", "Feet stand on stairs and slopes instead of floating or sinking."},
      {"moveLean",        P, Kind::Switch, "Lean while moving", "Characters lean into turns, when setting off and when braking."},
      {"lookAtPeople",    P, Kind::Switch, "People look at you", "Heads and shoulders turn to a speaker or to the hero nearby."},
      {"nightBrightness", P, Kind::Range,  "Night brightness",  "The light from all around at night. 100 % as the game, less for darker nights.", steps(0,200,10), " %"},
      {"minBrightness",   P, Kind::Range,  "Minimum brightness","Nights and cellars never get darker than this. 0 leaves them as they are.", percent, " %"},
      {"giMethod",        E, Kind::Choice, "Indirect light",    "Needs ray tracing. Default: as set by GI in the graphics menu.", {-1,0,1,2,3,4}, "",
       "Default|Off|Method 1|Method 2|Method 3|Method 4"},
      }},
    {"OPENGOTHIC_MODOPTIONS_WATER", "Sea and water", "Waves, foam and ripples.", {
      {"waterRipples",    E, Kind::Switch, "Ripples",           "Small ripples on the water."},
      {"waterFoam",       E, Kind::Switch, "Foam",              "Foam at the shore and on high waves."},
      {"waterCoast",      E, Kind::Switch, "Coastal waves",     "The waves of the sea run to the shore and break there."},
      {"seaStrength",     P, Kind::Range,  "Rough sea",         "Height of the waves of the sea, with weather and swell.", steps(0,200,10), " %"},
      }},
    {"OPENGOTHIC_MODOPTIONS_SKY", "Clouds, haze and wind", "How the weather looks.", {
      {"cloudsFromSky",   P, Kind::Switch, "Clouds from the game", "The clouds take their shape from the sky pictures of the game. Off: computed."},
      {"clouds3d",        P, Kind::Switch, "3D clouds",         "Clouds with height and depth instead of a flat deck. Costs speed."},
      {"moonPhases",      P, Kind::Switch, "Moon phases",       "The moon waxes, wanes, rises and sets; thin moons give darker nights."},
      {"moonLight",       P, Kind::Range,  "Moonlight",         "Light and shadows of the moon at night. Needs moon phases.", steps(0,200,10), " %"},
      {"dayLength",       P, Kind::Range,  "Day length",        "Hours from sunrise to sunset, around one o'clock at noon.", steps(8,16,1), " h"},
      {"hazeStrength",    P, Kind::Range,  "Distance haze",     "Strength of the bluish haze far away. Fog weather stays.", steps(0,200,10), " %"},
      {"sunRays",         P, Kind::Range,  "Sun rays",          "Rays of light through trees, doors and gaps. 0 for none.", steps(0,300,25), " %"},
      {"sunRayStep",     P, Kind::Range,  "Sun ray steps",      "How far the sun moves before the rays follow, in 1/100 degree. Small is smoother.", steps(1,20,1)},
      {"fogStrength",     P, Kind::Range,  "Fog density",       "Thickness of fog and of the mist in rain. 0 for none.", steps(0,200,10), " %"},
      {"lowClouds",       P, Kind::Range,  "Low clouds",        "Clouds that drift over the valleys and along the horizon. 0 for none.", steps(0,200,10), " %"},
      {"groundFog",       P, Kind::Range,  "Ground fog",        "Fog in the hollows in the morning, after rain and in fog weather. 0 for none.", steps(0,200,10), " %"},
      {"windStrength",    P, Kind::Range,  "Wind strength",     "How hard the wind of the weather blows. 0 for a calm.", steps(0,200,10), " %"},
      {"windAllTrees",    P, Kind::Switch, "All trees sway",     "In a gale also the trees and bushes move that the world keeps still."},
      {"grassBend",       P, Kind::Switch, "Grass gives way",    "Grass and bushes bend away from characters walking through them."},
      {"wetness",         P, Kind::Switch, "Wet land",          "Rain leaves the land dark and glossy, with puddles. Not under a roof."},
      {"wetnessStrength", P, Kind::Range,  "Wetness strength",  "How dark and glossy wet land gets and how large the puddles grow.", steps(0,200,10), " %"},
      {"hailLayer",       P, Kind::Switch, "Lying hail",        "Graupel of April showers stays on the ground and roofs as a thin white layer until it melts."},
      }},
    {"OPENGOTHIC_MODOPTIONS_WEATHER", "Weather", "Random weather and starting it at once.", {
      {"weatherPace",     P, Kind::Range,  "Weather pace",      "How fast clouds gather and storms come and go.", steps(10,200,10), " %"},
      {"weather",         P, Kind::Switch, "Random weather",    "Every day brings its own weather, with the chances below."},
      {"weatherOvercast", P, Kind::Range,  "Overcast days",     "Days with clouds. All six together 100 % at most.", percent, " %"},
      {"weatherNowOvercast",  P, Kind::Switch, "  start now",       "This weather comes up now, within a minute. No rain indoors."},
      {"weatherRain",     P, Kind::Range,  "Rainy days",        "Days with rain. All six together 100 % at most.", percent, " %"},
      {"weatherNowRain",  P, Kind::Switch, "  start now",       "This weather comes up now, within a minute. No rain indoors."},
      {"weatherStorm",    P, Kind::Range,  "Thunderstorms",     "Days with a thunderstorm. All six together 100 % at most.", percent, " %"},
      {"weatherNowStorm",  P, Kind::Switch, "  start now",       "This weather comes up now, within a minute. No rain indoors."},
      {"weatherGale",     P, Kind::Range,  "Gales",             "Days with a storm of wind. All six together 100 % at most.", percent, " %"},
      {"weatherNowGale",  P, Kind::Switch, "  start now",       "This weather comes up now, within a minute. No rain indoors."},
      {"weatherApril",    P, Kind::Range,  "April days",        "Days of April weather: showers and sunshine. All six together 100 % at most.", percent, " %"},
      {"weatherNowApril", P, Kind::Switch, "  start now",       "This weather comes up now, within a minute. No rain indoors."},
      {"weatherFog",      P, Kind::Range,  "Foggy days",        "Days with morning fog. All six together 100 % at most.", percent, " %"},
      {"weatherNowFog",  P, Kind::Switch, "  start now",       "This weather comes up now, within a minute. No rain indoors."},
      }},
    };
  return ret;
  }

const Page* ModOptions::find(std::string_view menu) {
  for(auto& p:pages())
    if(p.menu==menu)
      return &p;
  return nullptr;
  }

bool ModOptions::isMenu(std::string_view menu) {
  return menu==MenuName || find(menu)!=nullptr;
  }

static int readColor(const Option& opt) {
  const auto hex = Gothic::settingsGetS(opt.section,opt.key);
  int        rgb = 0;
  if(hex.size()!=6 || std::from_chars(hex.data(),hex.data()+hex.size(),rgb,16).ptr!=hex.data()+hex.size())
    return NoColor;
  return rgb;
  }

State ModOptions::read(const Option& opt) {
  State ret;
  int   value = 0;
  switch(opt.kind) {
    case Kind::Switch:
      // relief and water also take strengths in the ini, any of them is on
      ret.values = {0,1};
      ret.text   = UiText::tr("Off|On");
      value      = Gothic::settingsGetF(opt.section,opt.key)!=0.f ? 1 : 0;
      break;
    case Kind::Range:
      ret.values = opt.values;
      value      = Gothic::settingsGetI(opt.section,opt.key);
      if(std::find(ret.values.begin(),ret.values.end(),value)==ret.values.end())
        ret.values.insert(std::lower_bound(ret.values.begin(),ret.values.end(),value),value);
      break;
    case Kind::Choice:
      ret.values = opt.values;
      ret.text   = UiText::tr(opt.names);
      value      = std::clamp(Gothic::settingsGetI(opt.section,opt.key),opt.values.front(),opt.values.back());
      break;
    case Kind::Color: {
      value = readColor(opt);
      for(auto& c:colors) {
        ret.values.push_back(c.rgb);
        ret.text += (ret.text.empty() ? "" : "|");
        ret.text += UiText::tr(c.name);
        }
      if(std::find(ret.values.begin(),ret.values.end(),value)==ret.values.end()) {
        char hex[16] = {};
        std::snprintf(hex,sizeof(hex),"|%06X",unsigned(value));
        ret.values.push_back(value);
        ret.text += hex;
        }
      break;
      }
    }
  ret.index = int(std::find(ret.values.begin(),ret.values.end(),value)-ret.values.begin());
  return ret;
  }

void ModOptions::write(const Option& opt, State& state, int index) {
  index = std::clamp(index,0,int(state.values.size())-1);
  if(index==state.index)
    return;
  state.index = index;
  const int value = state.values[size_t(index)];
  if(opt.kind==Kind::Color) {
    char hex[16] = "off";
    if(value!=NoColor)
      std::snprintf(hex,sizeof(hex),"%06X",unsigned(value));
    Gothic::settingsSetS(opt.section,opt.key,hex);
    return;
    }
  // one weather at a time
  if(value!=0 && std::string_view(opt.key).starts_with("weatherNow") && std::string_view(opt.key)!="weatherNowFog")
    for(auto other:{"weatherNowOvercast","weatherNowRain","weatherNowStorm","weatherNowGale","weatherNowApril"})
      if(std::string_view(other)!=opt.key)
        Gothic::settingsSetI(opt.section,other,0);
  Gothic::settingsSetI(opt.section,opt.key,value);
  // the key that ends the fast forward is gone with the switch
  if(std::string_view(opt.key)=="speedFreak" && value==0)
    if(auto g = Gothic::inst().gameSession())
      g->setTimeMultiplyer(1.f);
  }

std::string ModOptions::valueText(const Option& opt, const State& state) {
  return std::to_string(state.values[size_t(state.index)])+std::string(UiText::tr(opt.unit));
  }

std::string ModOptions::help(const Option& opt) {
  if(opt.file!=nullptr && !Resources::hasFile(opt.file))
    return std::string(UiText::tr("Pictures missing: switch on, restart with the mod starter."));
  return std::string(UiText::tr(opt.help));
  }

bool ModOptions::color(const State& state, int& rgb) {
  rgb = state.values[size_t(state.index)];
  return rgb!=NoColor;
  }
