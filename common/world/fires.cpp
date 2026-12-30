#include "fires.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include <Tempest/Log>

#include "game/constants.h"
#include "game/gamescript.h"
#include "game/serialize.h"
#include "world/objects/interactive.h"
#include "world/objects/npc.h"
#include "world/objects/vob.h"
#include "physics/dynamicworld.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

static const float    flameJoin = 250;  // cm: flames closer than this are one fire
static const float    extraJoin = 350;  // cm
static const float    seatReach = 400;  // cm: who sits this close to a camp fire sits at it
static const float    heroHold  = 600;  // cm: a fire does not go out while the hero stands at it
static const float    rockAbove = 800;  // cm: somebody this far above or below may be behind rock
// beacons: at all these distances around it, in eight directions, the land lies this far below the flame
static const float    beaconRing[] = {800.f, 1200.f, 2000.f}; // cm
static const float    beaconDrop   = 800;  // cm
// who keeps a beacon is in its tower: this close to the flame from above, and from that far below it to that far above
static const float    keeperReach  = 1200; // cm
static const float    keeperBelow  = 2500; // cm
static const float    keeperAbove  = 300;  // cm
static const uint64_t interval  = 500;  // ms between two looks for people
static const float    fadeTime  = 1500; // ms
// a fire left alone does not go out with the last man: it burns on for an hour of the game
static const int64_t  burnDown  = gtime(1,0).toInt();
// the hearths of a house of the hero's own are lit from this hour on
static const int64_t  homeHearth = gtime(17,0).toInt();
// windows are in the outer face of the walls, the box of a house may end at the inner one
static const float    homeWall   = 150;  // cm
// Houses of the hero that neither a room of the level nor an owner of its things tells to be his: only a variable of the
// scripts does. Gothic.ini [HOME], else [OPENGOTHIC_HOME] of the ini of the mod, replaces them for a level:
// <level>=<variable> <value> <x y z> <x y z>, any number of times
// The houses of the games and mods the fork knows are data: the files of scripts/homes, built in
static const char* const builtInHomes[] = {
#include "homes_builtin.inc"
  "",
  };
// in the saved time of tending: the fire was only glowing then (campfiresRest)
static const uint64_t restingBit = uint64_t(1)<<63;

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(char& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

Fires::Fires(World& world) : world(world) {
  }

Fires::Role Fires::visualRole(std::string_view visual) {
  const auto name = upper(visual);
  if(name.ends_with(".PFX")) {
    for(auto i:{"FIRE","TORCH","COALGLOW","CAMPFIRE"})
      if(name.starts_with(i))
        return Flame;
    return NoFire;
    }
  if(name.starts_with("FIRE_COMPLETE")) // animated flame of candles
    return Flame;
  if(name.starts_with("ZFLARE"))        // glow of torches
    return Extra;
  return NoFire;
  }

Fires::Role Fires::soundRole(std::string_view sound) {
  const auto name = upper(sound);
  for(auto i:{"FIRE","TORCH","CAMPFIRE"})
    if(name.starts_with(i))
      return Extra;
  return NoFire;
  }

void Fires::add(Vob& vob, Role role, bool lamp, bool camp, bool flame) {
  if(role!=NoFire)
    pending.push_back({&vob, 0, Vec3(), role, lamp, camp, flame});
  }

void Fires::del(Vob& vob) {
  auto is = [&vob](const Part& p) { return p.vob==&vob; };
  std::erase_if(pending, is);
  std::erase_if(loose,   is);
  for(auto& f:fires) {
    if(std::erase_if(f.parts, is)==0)
      continue;
    // a fire is where its first flame is; what is left without one burns as it did before
    auto flame = std::find_if(f.parts.begin(), f.parts.end(), [](const Part& p) { return p.role==Flame || p.role==Lone; });
    if(flame!=f.parts.end()) {
      std::iter_swap(f.parts.begin(), flame);
      continue;
      }
    f.burns = true;
    f.level = 1;
    for(auto& p:f.parts) {
      apply(p, f);
      loose.push_back(p);
      }
    f.parts.clear();
    }
  std::erase_if(fires, [](const Fire& f) { return f.parts.empty(); });
  }

void Fires::addSound(size_t id, const Vec3& pos) {
  pending.push_back({nullptr, id, pos, Extra});
  }

Vec3 Fires::place(const Part& p) const {
  return p.vob!=nullptr ? p.vob->position() : p.pos;
  }

Fires::Fire* Fires::find(const Vec3& at, float dist) {
  Fire* ret  = nullptr;
  float best = dist*dist;
  for(auto& i:fires) {
    const float d = (place(i.parts[0])-at).quadLength();
    if(d<=best) {
      best = d;
      ret  = &i;
      }
    }
  return ret;
  }

void Fires::assign() {
  if(pending.empty())
    return;
  bool added = false;
  for(auto& p:pending) {
    if(p.role!=Flame)
      continue;
    if(auto* f = find(place(p), flameJoin)) {
      f->parts.push_back(p);
      if(p.camp)
        f->beacon = -1;
      apply(p, *f);
      } else {
      Fire nf;
      nf.parts.push_back(p);
      fires.push_back(std::move(nf));
      added = true;
      }
    }
  std::erase_if(pending, [](const Part& p) { return p.role==Flame; });
  if(added) {
    pending.insert(pending.end(), loose.begin(), loose.end());
    loose.clear();
    }
  // warm lights first: what has no flame close by makes a fire of its own, which sounds and glows can join
  std::stable_partition(pending.begin(), pending.end(), [](const Part& p) { return p.role==Lone; });
  for(auto& p:pending) {
    if(auto* f = find(place(p), extraJoin)) {
      f->parts.push_back(p);
      apply(p, *f);
      }
    else if(p.role==Lone) {
      Fire nf;
      nf.parts.push_back(p);
      fires.push_back(std::move(nf));
      }
    else {
      loose.push_back(p);
      }
    }
  pending.clear();
  }

void Fires::apply(const Part& p, const Fire& f) {
  if(f.fresh)
    return; // decide() does it
  // a resting camp fire: no blaze, a red glow of light, a faint crackle; smoke stays
  const bool  rests = f.rests && f.burns;
  const float level = rests && !p.flame ? f.level*0.25f : f.level;
  if(p.vob!=nullptr)
    p.vob->setFire(f.burns && !(rests && p.flame), rests && p.flame ? 0.f : level);
  else
    world.sound()->setFireLevel(p.sound, level);
  }

void Fires::save(Serialize& fout) const {
  const int64_t gameNow = world.time().toInt();
  std::vector<Ember> list;
  for(auto& f:fires)
    if(f.tended>=0 && gameNow-f.tended<burnDown)
      list.push_back({place(f.parts[0]), f.tended, f.rests});
  // fires nobody has come near since loading are not built yet
  for(auto& e:embers)
    if(gameNow-e.tended<burnDown &&
       std::none_of(list.begin(), list.end(), [&e](const Ember& i) { return (i.at-e.at).quadLength()<=flameJoin*flameJoin; }))
      list.push_back(e);
  fout.setEntry("worlds/",world.name(),"/fires");
  fout.write(uint32_t(list.size()));
  for(auto& i:list)
    fout.write(i.at, uint64_t(i.tended) | (i.rests ? restingBit : 0));
  }

void Fires::load(Serialize& fin) {
  embers.clear();
  // older saves have no such entry
  if(!fin.setEntry("worlds/",world.name(),"/fires"))
    return;
  uint32_t count = 0;
  fin.read(count);
  for(uint32_t i=0; i<count; ++i) {
    Vec3     at;
    uint64_t when = 0;
    fin.read(at, when);
    embers.push_back({at, int64_t(when & ~restingBit), (when & restingBit)!=0});
    }
  }

void Fires::resolveGuilds() {
  if(guildsKnown)
    return;
  guildsKnown = true;
  // by the constants of the script, mods may count their guilds differently
  auto& sc    = world.script();
  auto  value = [&sc](std::string_view name, int fallback) {
    auto* s = sc.findSymbol(name);
    if(s==nullptr || s->type()!=zenkit::DaedalusDataType::INT)
      return fallback;
    return int(s->get_int());
    };

  const bool g2 = world.version().game==2;
  sepHuman = uint32_t(value("GIL_SEPERATOR_HUM", GIL_SEPERATOR_HUM));
  // goblins, orcs and lizard men keep fires too; their skeletons and the undead orcs do not
  fireGuilds = {value("GIL_GOBBO", GIL_GOBBO)};
  if(g2) {
    fireGuilds.push_back(value("GIL_ORC",          GIL_ORC));
    fireGuilds.push_back(value("GIL_FRIENDLY_ORC", GIL_FRIENDLY_ORC));
    fireGuilds.push_back(value("GIL_DRACONIAN",    GIL_DRACONIAN));
    } else {
    fireGuilds.push_back(value("GIL_ORCSHAMAN",  GIL_G1_ORCSHAMAN));
    fireGuilds.push_back(value("GIL_ORCWARRIOR", GIL_G1_ORCWARROIR));
    fireGuilds.push_back(value("GIL_ORCSCOUT",   GIL_G1_ORCSCOUT));
    fireGuilds.push_back(value("GIL_ORCSLAVE",   GIL_G1_ORCSLAVE));
    }
  }

void Fires::resolveHomes() {
  if(homesKnown)
    return;
  homesKnown = true;

  auto stem = upper(world.name());
  if(auto at = stem.find('.'); at!=std::string::npos)
    stem.resize(at);
  std::string text(Gothic::settingsGetS("HOME",stem));
  if(text.empty())
    text = std::string(Gothic::modSettingsGetS("OPENGOTHIC_HOME",stem));
  if(text.empty())
    for(std::string_view file:builtInHomes)
      for(size_t at=0; at<file.size(); ) {
        const size_t end  = std::min(file.find('\n',at),file.size());
        const auto   line = file.substr(at,end-at);
        const size_t gap  = line.find(' ');
        if(!line.empty() && line[0]!='#' && gap!=std::string_view::npos && upper(line.substr(0,gap))==stem)
          text += std::string(line.substr(gap+1)) + ' ';
        at = end+1;
        }

  for(size_t at=0; at<text.size(); ) {
    char symbol[128] = {};
    Home h;
    int  used = 0;
    if(std::sscanf(text.c_str()+at, "%127s %d %f %f %f %f %f %f%n", symbol, &h.value,
                   &h.min.x, &h.min.y, &h.min.z, &h.max.x, &h.max.y, &h.max.z, &used)!=8)
      break;
    at += size_t(used);
    h.symbol = symbol;
    homes.push_back(std::move(h));
    }
  }

bool Fires::isHome(const Vec3& at, float margin) const {
  return std::any_of(owned.begin(), owned.end(), [&at,margin](const Home& h) {
    return at.x>=h.min.x-margin && at.x<=h.max.x+margin && at.y>=h.min.y-margin && at.y<=h.max.y+margin &&
           at.z>=h.min.z-margin && at.z<=h.max.z+margin;
    });
  }

bool Fires::isPerson(const Npc& npc) const {
  if(npc.isDead() || npc.isParked())
    return false;
  // ghosts carry the guild of the living they were (NPC_FLAG_GHOST of the scripts)
  if((uint32_t(const_cast<Npc&>(npc).handle().flags) & 4u)!=0)
    return false;
  const uint32_t g = npc.guild();
  return npc.isPlayer() || g<sepHuman || std::find(fireGuilds.begin(), fireGuilds.end(), int(g))!=fireGuilds.end();
  }

bool Fires::isInhabited(const Vec3& window, const Vec3& normal, float maxDist) {
  // the windows of the hero's own house are lit at night, whoever is in
  if(homeNight && isHome(window,homeWall))
    return true;
  resolveGuilds();
  bool ret = false;
  world.detectNpc(window, maxDist, [&](Npc& npc) {
    if(ret || npc.isPlayer() || !isPerson(npc))
      return;
    const Vec3 d = npc.position()-window;
    ret = Vec3::dotProduct(d,normal)<0 && std::abs(d.y)<300.f;
    });
  return ret;
  }

const Fires::Part* Fires::beaconFlame(const Fire& f) const {
  for(auto& p:f.parts)
    if(p.camp)
      return &p;
  return nullptr;
  }

bool Fires::isBeacon(const Fire& f) const {
  const Part* p = beaconFlame(f);
  if(p==nullptr)
    return false;
  const Vec3 at = place(*p);
  for(const float r:beaconRing)
    for(int i=0; i<8; ++i) {
      const float a    = float(i)*float(M_PI)*0.25f;
      const Vec3  from = at + Vec3(std::cos(a)*r, 0, std::sin(a)*r);
      const auto  hit  = world.physic()->landRay(from, 100000.f);
      if(!hit.hasCol || from.y-hit.v.y<beaconDrop)
        return false;
      }
  Log::i("beacon: fire at ", int(at.x), " ", int(at.y), " ", int(at.z));
  return true;
  }

bool Fires::hasKeeper(const Vec3& at) {
  const Npc* pl = world.player();
  if(pl==nullptr)
    return false;
  bool ret = false;
  world.detectNpc(at, std::sqrt(keeperReach*keeperReach + keeperBelow*keeperBelow), [&](Npc& npc) {
    if(ret || npc.isPlayer() || !isPerson(npc) || npc.isUnconscious())
      return;
    const Vec3 d = npc.position()-at;
    if(d.x*d.x+d.z*d.z>keeperReach*keeperReach || d.y<-keeperBelow || d.y>keeperAbove)
      return;
    // bandits who have taken the tower light nothing for the hero
    ret = world.script().personAttitude(npc,*pl)!=ATT_HOSTILE;
    });
  return ret;
  }

void Fires::beacons(std::vector<Beacon>& out) const {
  out.clear();
  for(auto& f:fires)
    if(f.beacon>0 && !f.fresh && f.level>0)
      if(const Part* p = beaconFlame(f))
        out.push_back({place(*p), f.level});
  }

void Fires::decide(float r) {
  std::vector<Vec3> people;
  std::vector<Vec3> sitting;
  Vec3              hero;
  bool              hasHero = false;
  if(r>0) {
    resolveGuilds();
    world.detectNpc(Vec3(), 1e9f, [&](Npc& npc) {
      if(!isPerson(npc))
        return;
      // somebody knocked out keeps no fire
      if(!npc.isPlayer() && npc.isUnconscious())
        return;
      if(npc.isPlayer()) {
        // the hero lights no fire: a deserted place stays dark. One that burns does not go out next to him
        hero    = npc.position();
        hasHero = true;
        return;
        }
      people.push_back(npc.position());
      if(npc.bodyStateMasked()==BS_SIT)
        sitting.push_back(npc.position());
      });
    std::sort(people.begin(), people.end(), [](const Vec3& a, const Vec3& b) { return a.x<b.x; });
    }

  const bool  night = world.isLampNight();
  // the houses that are the hero's by now
  resolveHomes();
  owned.clear();
  if(Gothic::settingsGetI("PATCHES","homeLights")!=0)
    for(auto& h:homes) {
      auto* s = world.script().findSymbol(h.symbol);
      if(s!=nullptr && s->type()==zenkit::DaedalusDataType::INT && s->get_int()==h.value)
        owned.push_back(h);
      }
  homeNight = night && !owned.empty();
  const bool evening = night || world.time().timeInDay().toInt()>=homeHearth;
  // the lights of a house burn for who is at home, not for somebody at the other end of the land
  static const float indoorReach = 2000.f;
  // a pan or spit left alone is cold unless somebody stands about it; the hero who cooks there lights it
  static const float    hearthReach = 1000.f;
  static const uint64_t stayLit     = 3*60*1000;
  const uint64_t now    = world.tickCount();
  const auto     isHearth = [](std::string_view scheme) {
    const auto name = upper(scheme);
    for(auto i:{"BARBQ","CAULDRON","PAN","STOVE"})
      if(name.find(i)!=std::string::npos)
        return true;
    return false;
    };
  const Npc*        pl      = world.player();
  const Interactive* used   = pl!=nullptr ? const_cast<Npc*>(pl)->interactive() : nullptr;
  const bool        cooking = used!=nullptr && isHearth(used->schemeName());
  for(auto& f:fires) {
    const Vec3 at    = place(f.parts[0]);
    if(f.beacon<0)
      f.beacon = isBeacon(f) ? 1 : 0;
    if(f.beacon>0) {
      // no distance to the hero, no burning on after the keeper is gone; by day out, as lamps are
      const bool burns = (r<=0 || hasKeeper(at)) && !(lamps && !night);
      f.tended = -1;
      if(f.burns==burns && !f.rests && !f.fresh)
        continue;
      f.rests = false;
      f.burns = burns;
      if(f.fresh) {
        f.fresh = false;
        f.level = burns ? 1.f : 0.f;
        }
      for(auto& p:f.parts)
        apply(p, f);
      continue;
      }
    if(f.indoor<0)
      f.indoor = world.roomAt(at).empty() ? 0 : 1;
    // a cave is no room of the level, but no sun comes in: its lamps and fires are needed by day as by night
    if(f.covered<0)
      f.covered = world.physic()->ray(at+Vec3(0,120,0), at+Vec3(0,4000,0)).hasCol ? 1 : 0;
    const bool openSky = f.indoor==0 && f.covered==0;
    if(f.raised<0)
      f.raised = world.physic()->ray(at+Vec3(0,10,0), at-Vec3(0,110,0)).hasCol ? 0 : 1;
    // a camp fire burns on the ground; the street lamps and torches of some places show the same flames
    const bool campFire = f.raised==0 &&
                          std::any_of(f.parts.begin(), f.parts.end(), [](const Part& p) { return p.camp; });
    if(f.cooks<0) {
      f.cooks = 0;
      world.detectMob(at, 250.f, [&f,&isHearth](Interactive& m) {
        if(isHearth(m.schemeName()))
          f.cooks = 1;
        });
      }
    if(cooking && f.cooks!=0 && (used->position()-at).quadLength()<250.f*250.f)
      f.cooked = now+stayLit;
    float reach = f.indoor!=0 ? std::min(r, indoorReach) : r;
    if(f.cooks!=0)
      reach = std::min(reach, hearthReach);
    // a fire place in a house is for who is in the house, not for somebody who passes or sleeps behind its walls:
    // who is in its room, however large that is, or in another room close by
    const bool  chimney = f.indoor!=0 &&
                          std::any_of(f.parts.begin(), f.parts.end(), [](const Part& p) { return p.camp; });
    if(chimney)
      reach = std::min(r, indoorReach);
    const auto  room = chimney ? world.roomAt(at) : std::string_view();
    const auto  atHome = [&](const Vec3& who) {
      const auto own = world.roomAt(who+Vec3(0,50,0));
      return own==room || (!own.empty() && (who-at).quadLength()<=hearthReach*hearthReach);
      };
    // somebody on the hill over a cave does not keep its torches burning through the rock
    const auto  apart = [&](const Vec3& who) {
      return std::abs(who.y-at.y)>rockAbove && world.physic()->ray(who+Vec3(0,150,0), at+Vec3(0,100,0)).hasCol;
      };
    const float hold  = reach + std::max(300.f, reach*0.2f);
    const int64_t gameNow = world.time().toInt();
    if(f.tended<0) {
      for(auto& e:embers)
        if((e.at-at).quadLength()<=flameJoin*flameJoin) {
          f.tended = e.tended;
          f.rests  = e.rests;
          }
      }
    bool        burns = r<=0;
    bool        manned = false; // somebody keeps it; the hero alone does not
    if(!burns) {
      // a lit fire goes out only farther away than it was lit, else one at the border would flicker
      const float d = (f.burns && !f.fresh) ? hold : reach;
      auto it = std::lower_bound(people.begin(), people.end(), at.x-d, [](const Vec3& a, float x) { return a.x<x; });
      for(; !manned && it!=people.end() && it->x<=at.x+d; ++it)
        manned = (*it-at).quadLength()<=d*d && (!chimney || atHome(*it)) && !apart(*it);
      burns = manned;
      if(!burns && f.burns && !f.fresh && hasHero)
        burns = (hero-at).quadLength()<=heroHold*heroHold;
      }
    // after the last one is defeated or gone, camp fires, torches and lamps alike burn on for a while
    const bool lingers = r>0 && !manned && f.tended>=0 && gameNow-f.tended<burnDown;
    burns |= lingers;
    // the lamps of the streets and the torches in their holders: lit at sunset, out before sunrise. Camp fires
    // have their own rule
    if(lamps && !night && openSky && !campFire &&
       std::any_of(f.parts.begin(), f.parts.end(), [](const Part& p) { return p.lamp; }))
      burns = false;
    if(manned && burns)
      f.tended = gameNow;
    const bool fried = f.cooked>now;
    burns |= fried;
    // at home: lamps and candles burn through the night, hearths from the evening on, with nobody there
    const bool hearth = f.cooks!=0 || std::any_of(f.parts.begin(), f.parts.end(), [](const Part& p) { return p.camp; });
    const bool home   = (hearth ? evening : night) && isHome(at,0);
    burns |= home;
    bool rests = false;
    if(rest && !night && openSky &&
       std::any_of(f.parts.begin(), f.parts.end(), [](const Part& p) { return p.camp; })) {
      // whoever sits down at it wants the blaze, and it burns on for a while after they have got up and gone
      if(std::any_of(sitting.begin(), sitting.end(), [&at](const Vec3& a) { return (a-at).quadLength()<=seatReach*seatReach; }))
        f.sat = gameNow;
      rests = f.cooks==0 && !fried && !home && !(f.sat>=0 && gameNow-f.sat<burnDown);
      }
    // left alone it stays as it was: what blazed does not sink to the glow of the day, what glowed does not flare up
    if(rest && lingers && !fried && !home)
      rests = f.rests;
    if(f.burns==burns && f.rests==rests && !f.fresh)
      continue;
    f.rests = rests;
    f.burns = burns;
    if(f.fresh) {
      f.fresh = false;
      f.level = burns ? 1.f : 0.f;
      }
    for(auto& p:f.parts)
      apply(p, f);
    }
  }

void Fires::tick(uint64_t dt) {
  timeOut += dt;
  const bool look = (timeOut>=interval);
  if(look) {
    timeOut = 0;
    const float r = float(std::clamp(Gothic::settingsGetI("PATCHES","fireRadius"),0,100))*100.f;
    const bool  l = Gothic::settingsGetI("PATCHES","lampsAtNight")!=0;
    const bool  c   = Gothic::settingsGetI("PATCHES","campfiresRest")!=0;
    const bool  off = (r<=0 && radius>0) || (!l && lamps) || (!c && rest);
    radius = r;
    lamps  = l;
    rest   = c;
    if(off) {
      // switched off: everything burns again
      for(auto& f:fires)
        f.fresh = true;
      decide(radius);
      }
    }
  const bool news = !pending.empty();
  assign();
  // also with every rule off: which fires are beacons is wanted for their glow
  if(look || news)
    decide(radius);

  const float step = float(dt)/fadeTime;
  for(auto& f:fires) {
    const float to = f.burns ? 1.f : 0.f;
    if(f.level==to)
      continue;
    f.level = f.burns ? std::min(to, f.level+step) : std::max(to, f.level-step);
    for(auto& p:f.parts)
      apply(p, f);
    }
  }
