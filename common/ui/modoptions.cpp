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

// What the quality presets set, see docs/performance.md. Where a strength is a matter of taste, a preset only turns
// the effect off or on again, and leaves a strength that is not 0 as it is
static const struct { const char* section; const char* key; int value[3]; bool strength = false; } presets[] = {
  // key                                low  medium  high
  {"PATCHES", "drawDistance",         {100,  300,    500}},
  {"PATCHES", "clouds3d",             {0,    0,      1  }},
  {"PATCHES", "sunRays",              {0,    100,    100}, true},
  {"PATCHES", "lowClouds",            {0,    100,    100}, true},
  {"PATCHES", "groundFog",            {0,    100,    100}, true},
  {"PATCHES", "steam",                {0,    100,    100}, true},
  {"ENGINE",  "giMethod",             {0,    0,      3  }},
  {"ENGINE",  "zCloudShadowScale",    {0,    1,      1  }}, // SSAO, in the graphics menu of the game
  {"PATCHES", "bloom",                {0,    1,      1  }},
  {"PATCHES", "sharpen",              {0,    1,      1  }},
  {"PATCHES", "heatHaze",             {0,    100,    100}, true},
  {"ENGINE",  "bumpMapping",          {0,    1,      1  }, true},
  {"PATCHES", "normalMaps",           {0,    1,      1  }},
  {"PATCHES", "stainedGlass",         {0,    100,    100}, true},
  {"PATCHES", "lampShadowRange",      {30,   60,     60 }},
  {"PATCHES", "sunShadowRange",       {100,  300,    300}},
  };

static int currentPreset() {
  for(int level=0; level<3; ++level) {
    bool match = true;
    for(auto& i:presets) {
      const float value = Gothic::settingsGetF(i.section,i.key);
      const int   want  = i.value[level];
      match &= i.strength ? (value!=0.f)==(want!=0) : value==float(want);
      }
    if(match)
      return level;
    }
  return -1;
  }

static void applyPreset(int level) {
  for(auto& i:presets) {
    const int want = i.value[level];
    if(i.strength && want!=0 && Gothic::settingsGetF(i.section,i.key)!=0.f)
      continue;
    Gothic::settingsSetI(i.section,i.key,want);
    }
  }

static std::vector<int> steps(int from, int to, int step) {
  std::vector<int> ret;
  for(int i=from; i<=to; i+=step)
    ret.push_back(i);
  return ret;
  }

// An option that only has an effect while another one is on; it stands below that one, on the same page if it can
static Option under(const char* master, Option opt) {
  opt.needs = master;
  return opt;
  }

void ModOptions::presetValues(int level, const std::function<void(const char*, const char*, int)>& fn) {
  for(auto& i:presets)
    fn(i.section,i.key,i.value[level]);
  }

const Option& ModOptions::quality() {
  static const Option ret = {"quality", "", Kind::Preset, "Quality",
                             "Sets what costs speed all at once; each can still be changed afterwards."};
  return ret;
  }

const std::vector<Group>& ModOptions::groups() {
  static const std::vector<Group> ret = {
    {"OPENGOTHIC_MODOPTIONS_G_HELP", "Helps and inventory", "Displays, inventory, combined screen and comfort."},
    {"OPENGOTHIC_MODOPTIONS_G_HERO", "Hero and people", "Movement, combat and how people behave."},
    {"OPENGOTHIC_MODOPTIONS_G_LIGHT", "Light, fire and night", "Darkness, moon, flames and torches."},
    {"OPENGOTHIC_MODOPTIONS_G_WEATHER", "Sky and weather", "Sun, clouds and weather."},
    {"OPENGOTHIC_MODOPTIONS_G_WATER", "Water and wind", "Waves, wind and wet land."},
    {"OPENGOTHIC_MODOPTIONS_G_LAND", "Landscape", "Distant lands, meadows, windows and rock."},
    {"OPENGOTHIC_MODOPTIONS_G_PICTURE", "Picture and performance", "Draw distance, bloom, blur and sharpness."},
    };
  return ret;
  }

const std::vector<Page>& ModOptions::pages() {
  static const char* P = "PATCHES";
  static const char* E = "ENGINE";
  static const char* G = "GAME";
  static const auto  percent = steps(0,100,5);

  static const std::vector<Page> ret = {
    {"OPENGOTHIC_MODOPTIONS_DISPLAY", 0, "Display", "Size of the interface and what it shows.", {
      {"interfaceSize", P, Kind::Range, "Interface size",     "Size of menus, journal, inventory, dialogs and displays, as far as there is room.", steps(70,250,10), " %"},
      {"xpBar",       P, Kind::Switch, "Experience bar",      "Shows the experience towards the next level at the top right."},
      {"stats",       P, Kind::Switch, "Show stats",          "Shows time, learning points, experience, gold and ammunition all the time.", {}, "", "", "SAIS_GOLD-C.TEX"},
      {"compass",     P, Kind::Switch, "Compass",             "Shows a compass in the top right corner.", {}, "", "", "PATCH_COMPASS_BACK-C.TEX"},
      {"orderedLog",  P, Kind::Switch, "Sort quest log",      "Quests with new entries come first and are colored."},
      under("orderedLog", {"logColor", P, Kind::Color, "Color of new entries", "The color of quests with new entries."}),
      {"questNeeds",  P, Kind::Choice, "Quest items",         "The journal says what a quest still wants you to bring.", {0,1,2}, "",
       "Off|Mentioned only|All"},
      }},
    {"OPENGOTHIC_MODOPTIONS_INVENTORY", 0, "Inventory and loot", "Quick loot, inventory and item pictures.", {
      {"quickLoot",      P, Kind::Switch, "Quick loot",         "G takes everything from the body or open chest in focus."},
      under("quickLoot",      {"quickLootItems",   P, Kind::Switch, "Loose items too", "G also picks up what lies around."}),
      under("quickLoot",      {"quickLootNoTheft", P, Kind::Switch, "Leave property",  "G never takes what belongs to somebody, from the floor or from chests."}),
      under("quickLoot",      {"quickLootMouse",   P, Kind::Switch, "Right mouse button", "The right mouse button loots too while the weapon is put away."}),
      {"advInventory",   P, Kind::Switch, "Inventory tabs",     "Tabs with Q and E, search with F and your own stock while trading."},
      {"inventoryScale", P, Kind::Range,  "Inventory size",     "Size of slots, tabs and texts, as far as the screen has room.", steps(70,200,10), " %"},
      {"invMaxColumns",  G, Kind::Range,  "Inventory columns",  "Number of items side by side, as far as the screen has room.", steps(3,15,1)},
      {"itemPreview",    P, Kind::Switch, "Large item picture", "The selected item turns large in front of the world."},
      under("itemPreview", {"itemPreviewSize", P, Kind::Range, "Size of the picture", "Share of the height of the screen the picture takes.", steps(20,90,5), " %"}),
      }},
    {"OPENGOTHIC_MODOPTIONS_MARKERS", 0, "Item markers", "What holding V shows of the things around.", {
      {"itemLocator",    P, Kind::Switch, "Locate items",  "Hold V to mark the items nearby."},
      under("itemLocator", {"itemLocatorLoot", P, Kind::Switch, "Locate loot", "Holding V also marks chests and bodies with loot."}),
      under("itemLocator", {"locatorStyle",   P, Kind::Choice, "Kind of mark",  "Point, point with the name, a frame around the item, or the old wire ball.", {0,1,2,3}, "",
       "Point|Name|Frame|Ball"}),
      under("itemLocator", {"locatorColors",  P, Kind::Choice, "Colors of marks", "By owner: green is free, red belongs to somebody, gold is for a quest.", {0,1}, "",
       "By kind|By owner"}),
      under("itemLocator", {"locatorSize",    P, Kind::Range,  "Size of marks",   "Size of the marks and names.", steps(50,300,25), " %"}),
      under("itemLocator", {"locatorRange",   P, Kind::Range,  "Range of marks",  "How far away things are marked, also behind walls.", {5,10,15,20,30,40,60}, " m"}),
      under("itemLocator", {"locatorOpacity", P, Kind::Range,  "Opacity of marks", "Lower lets the world show through.", steps(20,100,10), " %"}),
      {"ownedHint",      P, Kind::Switch, "Show property",  "What belongs to somebody is red and says so when you look at it."},
      }},
    {"OPENGOTHIC_MODOPTIONS_OVERVIEW", 0, "Combined screen", "Inventory, journal, character and crafting on one screen.", {
      {"allView",         P, Kind::Switch, "One screen for all",  "The keys for inventory, character and journal open one screen with all of them and crafting."},
      under("allView", {"allViewPause", P, Kind::Switch, "Game waits", "The game stands still while the combined screen is open."}),
      {"questReady",      P, Kind::Switch, "Say when gathered", "A message once all items a running quest needs are in the inventory."},
      {"numberSlots",     P, Kind::Switch, "Items on number keys", "Put items on 1 to 0 (Shift and a number in the inventory). A used slot takes over its key."},
      }},
    {"OPENGOTHIC_MODOPTIONS_SAVING", 0, "Saving", "Autosave and the save lock of mods.", {
      {"autosave",       P, Kind::Switch, "Autosave",           "Saves on its own, but never during fights and dialogs."},
      under("autosave", {"autosaveMinutes", P, Kind::Range,  "Minutes between",   "Time between two autosaves.", {1,2,3,5,10,15,20,30,45,60}, " min"}),
      under("autosave", {"autosaveSlots",   P, Kind::Range,  "Autosave slots",    "So many autosaves are kept before the oldest one is overwritten.", steps(1,10,1)}),
      under("autosave", {"autosaveEvents",  P, Kind::Switch, "Save after quests", "Saves also after a solved quest and at a new chapter."}),
      {"saveLock",       P, Kind::Switch, "Save lock of mods",  "No saving in the scenes and fights where the mod forbids it."},
      }},
    {"OPENGOTHIC_MODOPTIONS_COMFORT", 0, "Comfort", "Fast forward, locks, maps and teachers.", {
      {"speedFreak",     P, Kind::Switch, "Fast forward",       "Y switches the faster game speed on and off."},
      under("speedFreak", {"speedFreakMultiplier", P, Kind::Range, "Fast forward speed", "So many times faster than normal.", steps(2,10,1), "x"}),
      {"pickLockHelper", P, Kind::Switch, "Lockpicking help",   "Arrows above show the turns of the lock known to be right."},
      {"generatedMap",   P, Kind::Choice, "Maps",               "Drawn: maps of the world and town are made from the level itself.", {0,1}, "",
       "Original|Drawn"},
      {"learnPreview",   P, Kind::Switch, "Teacher preview",    "At teachers each choice shows the new value, the cost and the learning points left."},
      {"walkToUse",      P, Kind::Switch, "Walk there",         "The hero walks to what he would use instead of saying too far or jumping there; any move stops him."},
      {"barterTrade",    P, Kind::Switch, "Barter",             "Trading as in Gothic I: both sides build an offer, then you confirm the exchange."},
      under("barterTrade", {"traderPurse", P, Kind::Switch, "Trader's purse", "A trader only pays out what he has: a budget, renewed each chapter, and what you paid him."}),
      }},
    {"OPENGOTHIC_MODOPTIONS_FIXES", 0, "Fixes", "Fixes for everyone; turning one off restores the behaviour from before it was added.", {
      {"initOnLoad",         P, Kind::Switch, "Init scripts on load", "Init_Global and Init_<World> run again after loading a save; off: only for mods with Ikarus."},
      {"stateLoopSecond",    P, Kind::Switch, "State loop each second", "A state loop runs at least once a second; off: once per perception time, 5 s for most NPCs."},
      {"emptyTriggerIgnored",P, Kind::Switch, "Empty triggers hit nobody", "A trigger event with an empty target reaches nothing; off: every unnamed object."},
      {"climbOnlyUp",        P, Kind::Switch, "Climb only upwards",   "On the way, figures climb only if their way point is more than 1 m above them."},
      {"carryStuckNpc",      P, Kind::Switch, "Carry stuck walkers",  "Someone who does not get closer to his way point for 20 s is moved there."},
      }},
    {"OPENGOTHIC_MODOPTIONS_MOVEMENT", 1, "Movement", "Sprinting, diving and smooth movement.", {
      {"sprint",         P, Kind::Switch, "Sprint",             "Hold a shift key to run faster, and companions keep up."},
      under("sprint", {"sprintLeftShift", P, Kind::Switch, "Sprint on left shift", "Sprinting on the left shift key, walking on the right one."}),
      under("sprint", {"sprintStrength", P, Kind::Range, "Strength to sprint", "The hero needs this much strength to sprint.", steps(0,200,10)}),
      {"smoothCollision",P, Kind::Switch, "Roll past edges",    "The hero slides along walls and around corners instead of sticking."},
      {"diveByLook",     P, Kind::Switch, "Dive by looking down", "Off: the hero dives with C or the jump key only."},
      {"headerDive",     P, Kind::Switch, "Head first dive",    "A jump into deep water goes head first, without acrobatics."},
      {"smoothAnims",    P, Kind::Switch, "Smooth animations",  "Animations blend into each other instead of jumping."},
      {"footIk",         P, Kind::Switch, "Feet on the ground", "Feet stand on stairs and slopes instead of floating or sinking."},
      {"moveLean",       P, Kind::Switch, "Lean while moving",  "Characters lean into turns, when setting off and when braking."},
      }},
    {"OPENGOTHIC_MODOPTIONS_COMBAT", 1, "Melee combat", "Sword and axe.", {
      {"noFriendlyFire", P, Kind::Switch, "Spare friends",      "A first blow does not hurt friends; a second one at the same friend counts."},
      {"attackBuffer",   P, Kind::Switch, "Remember attacks",   "A strike pressed while staggered or parrying follows right after."},
      {"meleeReach",     P, Kind::Range,  "Extra melee reach",  "The hero's blows reach this much further than in the game.", steps(0,80,10), " cm"},
      {"dodgeByDistance", P, Kind::Switch, "Dodge by distance",  "A blow dodges only by getting out of reach."},
      {"backParry",      P, Kind::Switch, "Backing off parries", "With a sword or axe, blows are parried while the hero steps back."},
      {"splash",         P, Kind::Switch, "Sweeping blows",     "Blows hit several enemies, which changes the balance."},
      under("splash", {"splashEnemies",  P, Kind::Range, "Extra enemies",      "So many more enemies are hit by one blow.", steps(1,10,1)}),
      under("splash", {"splashDistance", P, Kind::Range, "Reach of the sweep", "How far away the other enemies may be.", steps(100,600,50), " cm"}),
      }},
    {"OPENGOTHIC_MODOPTIONS_AIMING", 1, "Bow and crossbow", "Aiming and shooting.", {
      {"freeAimAll",     P, Kind::Switch, "Free aiming",        "Bow and crossbow with a camera over the shoulder and a crosshair."},
      under("freeAimAll", {"aimSpread", P, Kind::Range, "Aim scatter", "Scatter of the arrows: about 86 % land inside the circle around the crosshair. Smaller with talent.", steps(0,300,10), " %"}),
      {"holdToShoot",    P, Kind::Switch, "Keep shooting",      "While aiming, holding the forward key shoots one arrow or spell after another."},
      }},
    {"OPENGOTHIC_MODOPTIONS_PEOPLE", 1, "People", "How the people of the world behave.", {
      {"lookAtPeople",   P, Kind::Switch, "Eye contact",        "In a talk heads and shoulders turn to the other one."},
      {"drawInTalk",     P, Kind::Switch, "Weapons in a talk",  "While lines are spoken, weapons and spells can be drawn and put away; not while the answers are shown."},
      {"followDirect",   P, Kind::Switch, "Followers go direct", "Whoever follows you walks straight or in your steps where that is free."},
      {"pathShortcuts",  P, Kind::Switch, "Cut corners",        "People skip a corner of their way if the straight walk is free."},
      {"skipUnseenWalk", P, Kind::Switch, "Skip unseen walks",  "People you cannot see are moved ahead on their way."},
      {"npcPeaceRadius",  P, Kind::Range,  "Peace radius",      "People leave animals alone that are farther off and trouble nobody; 0 as in the game.",
                          {0,5,8,10,15,20,30,50}, " m"},
      {"darkSight",       P, Kind::Range,  "Hiding in the dark", "Enemies and witnesses see less far into the dark; 0 as in the game.",
                          {0,25,50,75,100}, " %"},
      {"homeLights",      P, Kind::Switch, "Lights at home",    "In a house of the hero's own the lamps burn at night, the hearth from the evening on."},
      }},
    // everything that says how light or dark the world is without a lamp; the lamps are on the page of the fires
    {"OPENGOTHIC_MODOPTIONS_LIGHT", 2, "Light and darkness", "Nights, moonlight, indirect light and the length of the day.", {
      {"nightBrightness", P, Kind::Range,  "Night brightness",  "Light at night; 200 % is half of what the game has, less makes darker nights.", steps(0,200,10), " %"},
      {"minBrightness",   P, Kind::Range,  "Minimum brightness","Nights and cellars never get darker than this; 0 leaves them as they are.", percent, " %"},
      {"darkCaves",       P, Kind::Range,  "Dark caves",        "Underground the light from all around goes, lamps and fires stay; 0 leaves it as it is.", percent, " %"},
      {"skyLight",        P, Kind::Switch, "Computed sky light", "How far daylight reaches into caves and houses is computed per level, at its first load."},
      {"moonPhases",      P, Kind::Switch, "Moon phases",       "The moon waxes and wanes, and thin moons give darker nights."},
      under("moonPhases", {"moonLight", P, Kind::Range, "Moonlight", "Strength of light and shadows of the moon.", steps(0,200,10), " %"}),
      // the probe grid is the method that is kept up; the others are left to Gothic.ini and -gi, see giOther
      {"giMethod",        E, Kind::Choice, "Indirect light",    "Light of the sky by place, needs ray tracing. Other methods only by Gothic.ini.", {0,3}, "",
       "Off|Probe grid"},
      {"dayLength",       P, Kind::Range,  "Day length",        "Hours from sunrise to sunset.", steps(8,16,1), " h"},
      {"duskLength",      P, Kind::Range,  "Length of dusk and dawn", "How long the sky takes to get dark and light; 100 % is the game.", steps(100,300,25), " %"},
      }},
    {"OPENGOTHIC_MODOPTIONS_FIRE", 2, "Fire", "Flames, their light and the hot air above them.", {
      {"realFire",        P, Kind::Choice, "Real fire",         "Flames of torches, camp fires and candles are computed in place of the pictures.", {0,1,2}, "",
       "Original|Volume|Volume and flow"},
      {"flameLightSmall", P, Kind::Range,  "Candles and lamps", "How brightly candles, oil lamps and lanterns shine.", steps(0,300,10), " %"},
      {"flameLightLarge", P, Kind::Range,  "Torches and fires", "How brightly torches, camp fires and hearths shine.", steps(0,300,10), " %"},
      {"campfiresRest",   P, Kind::Switch, "Camp fires rest by day", "Camp fires without a kettle or spit only glow and smoke until sunset."},
      {"lampsAtNight",    P, Kind::Switch, "Lanterns at night", "Lamps, lanterns and torches out of doors are lit from sunset to sunrise."},
      {"lightReach",     P, Kind::Range,  "Lamp reach", "How far torches, lanterns, lamps and candles light; farther costs some speed.", steps(50,200,10), " %"},
      {"fireRadius",      P, Kind::Range,  "Fires only near people", "Fires burn only with somebody this close; 0 means they always burn.",
                          {0,5,10,15,20,25,30,40,50,60,80,100}, " m"},
      {"fireDamage",      P, Kind::Switch, "Fire burns",         "Flames hurt the hero, and others while they fight; armor against fire protects."},
      {"heatHaze",        P, Kind::Range,  "Heat haze",         "Hot air over flames, lava and sun-baked desert ground; 0 for none.", steps(0,200,10), " %"},
      }},
    {"OPENGOTHIC_MODOPTIONS_TORCHES", 2, "Torches at night", "Who carries a torch at night, and when.", {
      {"torchInFight",    P, Kind::Switch, "Torch in a fight", "With a one-handed weapon the hero keeps the torch in the left hand."},
      {"spellGlow",       P, Kind::Switch, "Light of spells in the hand", "A glowing spell held ready sheds some light, less than a torch; so do fire and magic arrows."},
      {"npcTorches",      P, Kind::Switch, "Torches at night", "People out of doors carry a torch at night."},
      {"mageLight",       P, Kind::Switch, "Light of mages and paladins", "They hold the Light spell instead of a torch and cast it before a fight in the dark."},
      under("npcTorches", {"npcTorchDawn", P, Kind::Range, "Out before sunrise", "So long before sunrise the torches are put away.", {0,30,45,60,75,90,120,180}, " min"}),
      under("npcTorches", {"npcTorchDusk", P, Kind::Range, "Lit after sunset", "So long after sunset torches and lanterns are lit.", {0,15,30,45,60,75,90,120}, " min"}),
      under("npcTorches", {"npcTorchShadowRadius", P, Kind::Range, "Torch shadows", "Torches this close cast shadows; farther ones only give light.",
                               {0,5,10,15,20,30,40,60}, " m"}),
      under("npcTorches", {"npcTorchLightDistance", P, Kind::Range, "No torch near lights", "No torch this close to a light; up to 2.5 times as far some carry one; 0 ignores lights.",
                               {0,4,6,8,10,15,20,30}, " m"}),
      {"lanternGlow",     P, Kind::Switch, "Flames in lanterns", "A small flame flickers in lit street and wall lanterns; the closed glass of oil lamps glows."},
      }},
    {"OPENGOTHIC_MODOPTIONS_SKY", 3, "Haze and sun", "Haze, fog and sun rays.", {
      {"hazeStrength",    P, Kind::Range,  "Distance haze",     "Strength of the bluish haze far away.", steps(0,200,10), " %"},
      {"fogStrength",     P, Kind::Range,  "Fog density",       "Thickness of fog and of the mist in rain; 0 for none.", steps(0,200,10), " %"},
      {"groundFog",       P, Kind::Range,  "Ground fog",        "Fog in the hollows in the morning and after rain; 0 for none.", steps(0,200,10), " %"},
      {"sunRays",         P, Kind::Range,  "Sun rays",          "Rays of light through trees, doors and gaps; 0 for none.", steps(0,300,25), " %"},
      under("sunRays", {"sunRayStep", P, Kind::Range, "Sun ray steps", "Fine tuning: a smaller value moves the rays more smoothly.", steps(1,20,1)}),
      {"localFog",        P, Kind::Switch, "Fog stays in place", "Swamp fog lies over the swamp: seen from outside, and no shorter view out of it."},
      }},
    {"OPENGOTHIC_MODOPTIONS_CLOUDS", 3, "Clouds", "What the clouds look like.", {
      {"cloudsFromSky",   P, Kind::Switch, "Clouds from the game", "Clouds take their shape from the sky pictures of the game."},
      {"clouds3d",        P, Kind::Switch, "3D clouds",         "Clouds with height and depth, at the cost of speed."},
      under("clouds3d", {"cloudShadowExact", P, Kind::Switch, "Exact cloud shadows", "The shadows of 3D clouds fall where the clouds you see stand; costs some speed."}),
      under("clouds3d", {"cloudsCoarse", P, Kind::Switch, "Coarse cloud steps", "Long steps through empty air: faster, thin wisps come out weaker."}),
      under("clouds3d", {"cloudsSkipHidden", P, Kind::Switch, "Skip hidden clouds", "Clouds behind land are marched less often: faster, the sky differs a little."}),
      under("clouds3d", {"cloudSoft", P, Kind::Range, "Soft clouds", "3D clouds with soft rims, less white and closer to the color of the sky; 0 for none.", steps(0,100,10), " %"}),
      {"fleeceClouds",    P, Kind::Range,  "Fleecy clouds",     "A high sheet of many small clouds on some days; 0 for none.", steps(0,100,10), " %"},
      {"lowClouds",       P, Kind::Range,  "Low clouds",        "Clouds over the valleys and along the horizon; 0 for none.", steps(0,200,10), " %"},
      }},
    {"OPENGOTHIC_MODOPTIONS_WEATHER", 3, "Weather chances", "How often which weather comes.", {
      {"weatherPace",     P, Kind::Range,  "Weather pace",      "How fast clouds gather and storms come and go.", steps(10,200,10), " %"},
      {"weather",         P, Kind::Switch, "Random weather",    "Every day brings its own weather, drawn from the shares below."},
      under("weather", {"weatherOvercast", P, Kind::Range, "Overcast days", "Share of cloudy days; all six together are 100 % at most.", percent, " %"}),
      under("weather", {"weatherRain",     P, Kind::Range, "Rainy days",    "Share of rainy days; all six together are 100 % at most.", percent, " %"}),
      under("weather", {"weatherStorm",    P, Kind::Range, "Thunderstorms", "Share of days with a thunderstorm; all six together are 100 % at most.", percent, " %"}),
      under("weather", {"weatherGale",     P, Kind::Range, "Gales",         "Share of days with a storm of wind; all six together are 100 % at most.", percent, " %"}),
      under("weather", {"weatherApril",    P, Kind::Range, "April days",    "Share of days with showers and sunshine; all six together are 100 % at most.", percent, " %"}),
      under("weather", {"weatherFog",      P, Kind::Range, "Foggy days",    "Share of days with morning fog; all six together are 100 % at most.", percent, " %"}),
      }},
    {"OPENGOTHIC_MODOPTIONS_WEATHERNOW", 3, "Weather now", "Start a kind of weather at once.", {
      {"weatherNowOvercast", P, Kind::Switch, "Overcast",      "Clouds come up within a minute and stay until switched off."},
      {"weatherNowRain",     P, Kind::Switch, "Rain",          "Rain comes up within a minute, though not indoors."},
      {"weatherNowStorm",    P, Kind::Switch, "Thunderstorm",  "A thunderstorm comes up within a minute."},
      {"weatherNowGale",     P, Kind::Switch, "Gale",          "A storm of wind comes up within a minute."},
      {"weatherNowApril",    P, Kind::Switch, "April weather", "Showers and sunshine start within a minute."},
      {"weatherNowFog",      P, Kind::Switch, "Fog",           "Fog comes up within a minute, also together with other weather."},
      }},
    {"OPENGOTHIC_MODOPTIONS_WATER", 4, "Water", "Waves, foam and ripples.", {
      {"waterCoast",      E, Kind::Switch, "Coastal waves",     "The waves of the sea run to the shore and break there."},
      under("waterCoast", {"waveSwim", E, Kind::Switch, "Waves carry you", "Waves push a swimmer along; with them he is faster. Needs coastal waves."}),
      {"boatRocking",     P, Kind::Switch, "Rocking boats",     "Small boats move a little with the sea, more in a storm."},
      {"seaStrength",     P, Kind::Range,  "Rough sea",         "How much weather and swell raise the waves of the sea.", steps(0,300,10), " %"},
      {"waterFoam",       E, Kind::Switch, "Foam",              "Foam at the shore and on high waves."},
      {"waterRipples",    E, Kind::Switch, "Ripples",           "Small ripples on the water."},
      {"openSea",         P, Kind::Switch, "Open sea",          "Past the edge of an island world the sea goes on to the horizon."},
      }},
    {"OPENGOTHIC_MODOPTIONS_WIND", 4, "Wind and wetness", "Wind and wet land.", {
      {"windStrength",    P, Kind::Range,  "Wind strength",     "How hard the wind blows; 0 for a calm.", steps(0,200,10), " %"},
      {"windAllTrees",    P, Kind::Switch, "All trees sway",    "In a gale all trees and bushes move, not only some."},
      {"wetness",         P, Kind::Switch, "Wet land",          "Rain leaves the land dark and glossy, with puddles."},
      under("wetness", {"wetnessStrength", P, Kind::Range, "Wetness strength", "How dark and glossy wet land gets and how large the puddles grow.", steps(0,200,10), " %"}),
      {"hailLayer",       P, Kind::Switch, "Lying hail",        "Graupel stays as a thin white layer until it melts."},
      under("hailLayer", {"footprints", P, Kind::Switch, "Prints in the hail", "Characters and animals leave their footprints in lying graupel."}),
      {"weatherSteps",    P, Kind::Switch, "Weather underfoot",   "Steps crunch on graupel and snow and splash in puddles and mud."},
      {"steam",           P, Kind::Range,  "Steaming land",     "Wet land steams in warm sunshine after noon; 0 for none.", steps(0,200,10), " %"},
      }},
    {"OPENGOTHIC_MODOPTIONS_FARLANDS", 5, "Distant lands", "What is seen beyond the draw distance, and the neighbouring lands.", {
      {"distantLands",    P, Kind::Switch, "Distant lands",     "Khorinis, the Valley of Mines and Jharkendar see each other afar."},
      under("distantLands", {"walkAcross", P, Kind::Switch, "Walk across", "Walking or swimming off your own land into a neighbour land you have been to loads it where you are."}),
      under("distantLands", {"distantLandsBarrier", P, Kind::Switch, "Near land as a wall", "Where a neighbouring land lies close (L'Hiver), it stands there itself behind a cliff, and a wall nobody sees keeps one out."}),
      under("distantLands", {"distantLandsDetail", P, Kind::Choice, "Detail of distant lands", "High draws their land finer and with trees, low coarser and bare.", {0,1}, "", "Low|High"}),
      {"farView",         P, Kind::Choice, "Far view",          "How far land beyond the draw distance and the neighbouring lands are shown, in outlines.", {0,1,2,3,4,5}, "", "Off|1 km|2 km|4 km|8 km|All"},
      under("farView", {"distantLandsHaze", P, Kind::Range, "Haze over distant lands", "How soon land is lost in the haze; near land stays clear, more leaves outlines.", steps(0,200,10), " %"}),
      }},
    {"OPENGOTHIC_MODOPTIONS_PLANTS", 5, "Meadows and plants", "Grass and flowers on the meadows.", {
      {"grassDensity",    P, Kind::Range,  "Grass",             "Dense grass and nettles on the meadows, made by the engine; 0 for none.", steps(0,200,25), " %"},
      {"flowerDensity",   P, Kind::Range,  "Flowers",           "Daisies, poppies, cornflowers, buttercups, bellflowers, clover, yarrow, dandelions and more on the meadows; 0 for none.", steps(0,200,25), " %"},
      {"grassDistance",   P, Kind::Range,  "Grass view distance", "How far this grass and the flowers are drawn; farther costs some speed.", steps(20,100,10), " m"},
      {"grassThinning",   P, Kind::Range,  "Thinning far away", "Fewer plants far off, drawn wider for it: more is faster. 100 % is the usual, 0 none.", steps(0,300,25), " %"},
      {"grassBend",       P, Kind::Switch, "Grass gives way",   "Grass and bushes bend away from characters walking through them."},
      }},
    {"OPENGOTHIC_MODOPTIONS_WINDOWS", 5, "Windows", "Painted windows and church glass.", {
      {"realWindows",     P, Kind::Switch, "Real windows",      "Painted windows get a room behind the pane and light up at night."},
      under("realWindows", {"realWindowsMode", P, Kind::Choice, "Kind of window", "Takes effect when a save is loaded.", {0,1}, "", "Computed|Hole with pane"}),
      under("realWindows", {"innerWindows", P, Kind::Switch, "Windows inside too", "Rooms get a window where only the facade has one. Needs ray tracing."}),
      under("realWindows", {"windowRange", P, Kind::Range, "Window range", "How far windows show their rooms; farther off lit ones glow. Farther costs some speed.", steps(50,300,10), " m"}),
      {"stainedGlass",    P, Kind::Range,  "Stained glass",     "Church windows of mods glow and throw their colors into the room; 0 for none.", steps(0,200,10), " %"},
      }},
    {"OPENGOTHIC_MODOPTIONS_SURFACES", 5, "Relief and rock", "Relief and gaps in the rock.", {
      {"bumpMapping",     E, Kind::Switch, "Texture relief",    "Gives walls and ground depth from their textures."},
      {"normalMaps",      P, Kind::Switch, "Normal maps",       "Surfaces catch the light in detail, if a texture pack brings normal maps."},
      under("normalMaps", {"normalMapStrength", P, Kind::Range, "Normal map strength", "How deep the normal maps look.", steps(0,200,10), " %"}),
      {"rimBackFaces",    P, Kind::Switch, "Rock from behind",  "Thin rock shows rock from behind, not sky. Takes effect when a save is loaded."},
      {"fixSmearedTextures", P, Kind::Switch, "No texture streaks", "Rock the level smears a texture over gets it laid on anew. Takes effect when a save is loaded."},
      {"rimSlopes",       P, Kind::Switch, "Added slopes",      "Slopes below open edges of far mountains. Takes effect when a save is loaded."},
      }},
    {"OPENGOTHIC_MODOPTIONS_PICTURE", 6, "Picture and performance", "Draw distance, bloom, blur and sharpness.", {
      {"drawDistance",    P, Kind::Range,  "Draw distance",     "How far the world is drawn, compared with the game's own limit.", steps(100,600,50), " %"},
      {"bloom",           P, Kind::Switch, "Bloom",             "Bright surfaces glow."},
      under("bloom", {"bloomStrength", P, Kind::Range, "Bloom strength", "How strongly bright surfaces glow.", percent, " %"}),
      {"dof",             P, Kind::Switch, "Depth of field",    "Blurs the background in dialogs and cutscenes."},
      under("dof", {"dofGameplay", P, Kind::Switch, "Also while playing", "Blurs the distance while playing too."}),
      under("dof", {"dofStrength", P, Kind::Range,  "Blur strength",      "How strong the blur is.", percent, " %"}),
      {"sharpen",         P, Kind::Switch, "Sharpen",           "Sharpens the picture, but not together with TAA, FSR or DLSS."},
      under("sharpen", {"sharpenStrength", P, Kind::Range, "Sharpen strength", "How strongly the picture is sharpened.", percent, " %"}),
      {"smoothTextures",  P, Kind::Switch, "Smooth textures",   "Walls and ground seen from very close show no blocks, but a fine grain."},
      }},
    {"OPENGOTHIC_MODOPTIONS_SHADOWS", 6, "Shadows far off", "How far from the eye shadows are computed in full.", {
      {"lampShadowRange", P, Kind::Range,  "Lamp shadows",      "Lamps and fires this close cast shadows; farther ones only give light. Farther costs speed.",
                          {20,30,40,60,80,100,150,200,300}, " m"},
      {"sunShadowRange",  P, Kind::Range,  "Sun shadows of small things", "Farther off only land, houses and large things cast sun shadows. Farther costs speed.",
                          steps(100,1000,100), " m"},
      }},
    };
  return ret;
  }

static const Option* findOption(std::string_view key) {
  for(auto& page:ModOptions::pages())
    for(auto& opt:page.options)
      if(opt.key==key)
        return &opt;
  return nullptr;
  }

bool ModOptions::active(const Option& opt) {
  for(const Option* i=&opt; i->needs!=nullptr;) {
    i = findOption(i->needs);
    if(i==nullptr)
      break;
    if(Gothic::settingsGetF(i->section,i->key)==0.f)
      return false;
    }
  return true;
  }

int ModOptions::depth(const Page& page, const Option& opt) {
  if(opt.needs==nullptr)
    return 0;
  for(auto& i:page.options)
    if(std::string_view(i.key)==opt.needs)
      return depth(page,i)+1;
  return 0;
  }

const Group* ModOptions::findGroup(std::string_view menu) {
  for(auto& g:groups())
    if(g.menu==menu)
      return &g;
  return nullptr;
  }

const Page* ModOptions::find(std::string_view menu) {
  for(auto& p:pages())
    if(p.menu==menu)
      return &p;
  return nullptr;
  }

bool ModOptions::isMenu(std::string_view menu) {
  return menu==MenuName || findGroup(menu)!=nullptr || find(menu)!=nullptr;
  }

// The methods of indirect light the menu does not offer. One of them that is set stays listed until another is
// picked, so that opening the menu switches nobody
static const char* giOther(int method) {
  switch(method) {
    case -1: return "Default";
    case 1:  return "1 Traced probes";
    case 2:  return "2 Surfels";
    case 4:  return "4 Screen probes";
    }
  return nullptr;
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
      if(std::string_view(opt.key)=="giMethod") {
        value = std::clamp(Gothic::settingsGetI(opt.section,opt.key),-1,int(GiMethod::Count)-1);
        if(auto name = giOther(value)) {
          ret.values.push_back(value);
          ret.text += "|";
          ret.text += UiText::tr(name);
          }
        }
      break;
    case Kind::Preset: {
      // custom is only listed while no preset matches
      value = currentPreset();
      if(value<0) {
        ret.values = {-1,0,1,2};
        ret.text   = UiText::tr("Custom|Low|Medium|High");
        } else {
        ret.values = {0,1,2};
        ret.text   = UiText::tr("Low|Medium|High");
        }
      break;
      }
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
  if(index==state.index || forced(opt))
    return;
  state.index = index;
  const int value = state.values[size_t(index)];
  if(opt.kind==Kind::Preset) {
    if(value>=0)
      applyPreset(value);
    return;
    }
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

bool ModOptions::forced(const Option& opt) {
  return Gothic::settingsForced(opt.section,opt.key);
  }

std::string ModOptions::help(const Option& opt) {
  if(forced(opt))
    return std::string(UiText::tr("Set by the mod, not changeable while it runs."));
  if(opt.file!=nullptr && !Resources::hasFile(opt.file))
    return std::string(UiText::tr("Pictures missing: switch on, restart with the mod starter."));
  return std::string(UiText::tr(opt.help));
  }

bool ModOptions::color(const State& state, int& rgb) {
  rgb = state.values[size_t(state.index)];
  return rgb!=NoColor;
  }
