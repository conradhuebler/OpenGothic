#include "worldsound.h"

#include <Tempest/SoundEffect>
#include <Tempest/Log>

#include "camera.h"
#include "game/definitions/musicdefinitions.h"
#include "game/gamesession.h"
#include "game/serialize.h"
#include "world/triggers/abstracttrigger.h"
#include "world/objects/npc.h"
#include "world/fires.h"
#include "world/objects/sound.h"
#include "utils/string_frm.h"
#include "world.h"
#include "game/gamescript.h"
#include "gamemusic.h"
#include "resources.h"
#include "gothic.h"

#include <algorithm>
#include <cctype>

const float WorldSound::maxDist   = 7000; // 70 meters
const float WorldSound::talkRange = 2000;

// what is left of a sound that comes from another room, from under the ground or from above it
static const float separatedVolume = 0.1f;
// the wide sounds of coast and wind are placed without a care for rocks and are heard anywhere
static const float separatedRange  = 4000;

struct WorldSound::WSound final {
  Sound          current;
  std::string    eff0;
  std::string    eff1;
  bool           err0 = false;
  bool           err1 = false;

  std::string    vobName;
  Tempest::Vec3  pos;
  float          sndRadius      = 2500;

  bool           loop           = false;
  bool           birds          = false;   // silent by night
  bool           random         = false;   // comes back after a random pause
  bool           ambient        = false;   // not dampened by walls
  float          volume         = 1.f;
  float          fire           = 1.f;     // 0 to 1, of a fire that burns or not
  float          fullVolume     = 1.f;     // of the current effect
  bool           omni           = false;   // louder and quieter with the distance, but from no direction
  Tempest::Vec3  ellipsoid;                // half size of the space it is heard in, 0 for a sphere
  bool           active         = false;
  int8_t         switched       = -1;      // by a trigger: 1 on, 0 off
  uint64_t       delay          = 0;
  uint64_t       delayVar       = 0;
  uint64_t       restartTimeout = 0;

  gtime          sndStart;
  gtime          sndEnd;

  bool           isFirstSound(gtime time) const {
    if(sndStart<=sndEnd)
      return sndStart<=time && time<sndEnd;
    // over midnight: the tavern of Velaya is from 19 to 3 o'clock
    return sndStart<=time || time<sndEnd;
    }

  // 0 at the source, 1 where it is not heard any more
  float          distance(const Tempest::Vec3& to) const {
    auto d = to-pos;
    if(ellipsoid==Tempest::Vec3())
      return d.length()/std::max(sndRadius,1.f);
    return Tempest::Vec3(d.x/ellipsoid.x, d.y/ellipsoid.y, d.z/ellipsoid.z).length();
    }

  // The place that makes a sound with a spherical space and a direction out of the others
  Tempest::Vec3  sourceFor(const Tempest::Vec3& listener) const {
    if(!omni && ellipsoid==Tempest::Vec3())
      return pos;
    auto  dir = pos-listener;
    float l   = dir.length();
    if(omni || l<1.f)
      dir = Tempest::Vec3(0,1,0); else
      dir = dir/l;
    return listener + dir*(distance(listener)*sndRadius);
    }

  uint64_t       pause() const {
    // delay +/- delayVar
    const uint64_t lo   = delay>delayVar ? delay-delayVar : 0;
    const uint64_t span = delay+delayVar-lo;
    return lo + (span>0 ? uint64_t(std::rand())%span : 0);
    }
  };

struct WorldSound::Zone final {
  Tempest::Vec3 bbox[2]={};
  std::string   name;
  int32_t       priority = 0;
  bool          enabled = true;
  bool          ellipsoid = false;
  bool          checkPos(const Tempest::Vec3& v) const { return checkPos(v.x, v.y, v.z); }
  bool          checkPos(float x, float y, float z) const {
    const bool inside =
        bbox[0].x <= x && x<bbox[1].x &&
        bbox[0].y <= y && y<bbox[1].y &&
        bbox[0].z <= z && z<bbox[1].z;
    if(!inside || !ellipsoid)
      return inside;
    const auto half = (bbox[1]-bbox[0])*0.5f;
    if(half.x<=0.f || half.y<=0.f || half.z<=0.f)
      return false;
    const auto offset = Tempest::Vec3(x,y,z)-(bbox[1]+bbox[0])*0.5f;
    return offset.x*offset.x/(half.x*half.x) +
           offset.y*offset.y/(half.y*half.y) +
           offset.z*offset.z/(half.z*half.z) <= 1.f;
    }
  };

void WorldSound::Effect::setOcclusion(float v) {
  occ = v;
  eff.setVolume(occ*vol);
  }

void WorldSound::Effect::setVolume(float v) {
  vol = v;
  eff.setVolume(occ*vol);
  }

WorldSound::WorldSound(GameSession &game, World& owner)
  :game(game), owner(owner) {
  plPos = {-1000000,-1000000,-1000000};
  effect.reserve(256);
  }

WorldSound::~WorldSound() {
  }

void WorldSound::setDefaultZone(const zenkit::VZoneMusic &vob) {
  def.reset(new Zone());
  def->bbox[0] = {vob.bbox.min.x, vob.bbox.min.y, vob.bbox.min.z};
  def->bbox[1] = {vob.bbox.max.x, vob.bbox.max.y, vob.bbox.max.z};
  def->name    = vob.vob_name;
  def->enabled = vob.enabled && vob.s_local_enabled;
  }

void WorldSound::addZone(const zenkit::VZoneMusic &vob) {
  Zone z;
  z.bbox[0]   = {vob.bbox.min.x, vob.bbox.min.y, vob.bbox.min.z};
  z.bbox[1]   = {vob.bbox.max.x, vob.bbox.max.y, vob.bbox.max.z};
  z.name      = vob.vob_name;
  z.priority  = vob.priority;
  z.enabled   = vob.enabled && vob.s_local_enabled;
  z.ellipsoid = vob.ellipsoid;

  auto at = std::upper_bound(zones.begin(), zones.end(), z.priority, [](int32_t prio, const Zone& z){ return prio > z.priority; });
  zones.insert(at, std::move(z));
  currentZone = nullptr; // just in case
  }

size_t WorldSound::setZoneEnabled(std::string_view name, bool enabled) {
  auto matches = [name](std::string_view candidate) {
    if(candidate.size()!=name.size())
      return false;
    for(size_t i=0; i<name.size(); ++i)
      if(std::toupper(uint8_t(candidate[i]))!=std::toupper(uint8_t(name[i])))
        return false;
    return true;
    };
  size_t count = 0;
  auto apply = [&](Zone& zone) {
    if(!matches(zone.name))
      return;
    if(zone.enabled!=enabled)
      nextSoundUpdate = 0;
    zone.enabled = enabled;
    ++count;
    };
  for(auto& zone:zones)
    apply(zone);
  if(def!=nullptr)
    apply(*def);
  return count;
  }

void WorldSound::save(Serialize& fout) const {
  fout.setEntry("worlds/",owner.name(),"/music-zones");
  fout.write(uint32_t(zones.size()+(def!=nullptr ? 1 : 0)));
  for(auto& zone:zones)
    fout.write(zone.name,uint8_t(zone.enabled));
  if(def!=nullptr)
    fout.write(def->name,uint8_t(def->enabled));

  fout.setEntry("worlds/",owner.name(),"/sound-zones");
  fout.write(uint32_t(worldEff.size()));
  for(auto& sound:worldEff) {
    const uint64_t remaining = sound.restartTimeout>owner.tickCount() ? sound.restartTimeout-owner.tickCount() : 0;
    // A random sound that is off is marked as 2: older versions switched them off after the first time
    const uint8_t  state     = sound.active ? 1 : (sound.random ? 2 : 0);
    fout.write(sound.vobName,state,remaining);
    }
  }

void WorldSound::load(Serialize& fin) {
  // Optional entry keeps older saves valid; ZEN defaults apply when absent.
  if(fin.setEntry("worlds/",owner.name(),"/music-zones")) {
    uint32_t count = 0;
    fin.read(count);
    for(uint32_t i=0; i<count; ++i) {
      std::string name;
      uint8_t enabled = 0;
      fin.read(name,enabled);
      setZoneEnabled(name,enabled!=0);
      }
    }
  if(fin.setEntry("worlds/",owner.name(),"/sound-zones")) {
    uint32_t count = 0;
    fin.read(count);
    for(uint32_t i=0; i<count; ++i) {
      std::string name;
      uint8_t active = 0;
      uint64_t remaining = 0;
      fin.read(name,active,remaining);
      // ZEN order disambiguates duplicate names; do not apply an old slot to
      // an unrelated sound after a changed world file.
      if(i>=worldEff.size() || worldEff[i].vobName!=name)
        continue;
      if(worldEff[i].random && active==0) {
        worldEff[i].restartTimeout = owner.tickCount()+worldEff[i].pause();
        continue;
        }
      worldEff[i].active = active==1;
      const auto now = owner.tickCount();
      worldEff[i].restartTimeout = now+std::min(remaining,UINT64_MAX-now);
      }
    }
  nextSoundUpdate = 0;
  }

size_t WorldSound::addSound(const zenkit::VSound &vob) {
  WSound s;
  s.vobName   = vob.vob_name;
  s.loop      = vob.mode==zenkit::SoundMode::LOOP;
  s.random    = vob.mode==zenkit::SoundMode::RANDOM;
  s.ambient   = !vob.obstruction;
  s.volume    = std::clamp(vob.volume/100.f,0.f,1.f);
  s.active    = vob.initially_playing;
  s.delay     = uint64_t(vob.random_delay * 1000);
  s.delayVar  = uint64_t(vob.random_delay_var * 1000);
  s.eff0      = vob.sound_name;
  {
  std::string name = s.eff0;
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  // songbirds, crows and the birds of the day of the game; owls are another name
  s.birds = name.starts_with("BIRD") || name.starts_with("CROW") || name.find("BIRDS")!=std::string::npos;
  }
  if(s.random && s.delay+s.delayVar>0) // not all birds of the forest at once
    s.restartTimeout = owner.tickCount() + uint64_t(std::rand())%(s.delay+s.delayVar);

  s.pos       = {vob.position.x,vob.position.y,vob.position.z};
  s.sndRadius = vob.radius;
  s.omni      = vob.ambient3d;
  if(vob.volume_type==zenkit::SoundTriggerVolumeType::ELLIPSOIDAL) {
    const Tempest::Vec3 half = {std::abs(vob.bbox.max.x-vob.bbox.min.x)*0.5f,
                                std::abs(vob.bbox.max.y-vob.bbox.min.y)*0.5f,
                                std::abs(vob.bbox.max.z-vob.bbox.min.z)*0.5f};
    if(half.x>1.f && half.y>1.f && half.z>1.f)
      s.ellipsoid = half;
    }

  if(vob.type==zenkit::VirtualObjectType::zCVobSoundDaytime) {
    auto& prDay = (const zenkit::VSoundDaytime&) vob;
    float b     = prDay.start_time;
    float e     = prDay.end_time;

    s.sndStart = gtime(int(b),int(b*60)%60);
    s.sndEnd   = gtime(int(e),int(e*60)%60);
    s.eff1     = prDay.sound_name2;
    } else {
    s.sndStart = gtime(0,0);
    s.sndEnd   = gtime(24,0);
    }

  if(Fires::soundRole(s.eff0)!=Fires::NoFire)
    owner.fires().addSound(worldEff.size(), s.pos);
  worldEff.emplace_back(std::move(s));
  return worldEff.size()-1;
  }

void WorldSound::moveSound(size_t id, const Tempest::Vec3& pos) {
  std::lock_guard guard(sync);
  if(id>=worldEff.size())
    return;
  auto& s = worldEff[id];
  s.pos = pos;
  // the running effect follows with the next tick, its way through the walls from here
  if(s.current.val!=nullptr) {
    s.current.val->pos    = pos;
    s.current.val->inRoom = -1;
    }
  }

void WorldSound::setFireLevel(size_t id, float level) {
  std::lock_guard guard(sync);
  if(id>=worldEff.size())
    return;
  auto& s = worldEff[id];
  s.fire = level;
  if(s.current.isEmpty())
    return;
  if(level>0) {
    s.current.setVolume(s.fullVolume*level);
    return;
    }
  // like a trigger that stops it, but the sound stays switched on
  s.current.val->active = false;
  s.current.val->loop   = false;
  s.current.val->eff    = Tempest::SoundEffect();
  s.current             = Sound();
  }

Sound WorldSound::addDlgSound(const Tempest::Sound& snd, const Tempest::Vec3& pos, float range) {
  if(snd.isEmpty() || !isInListenerRange(pos,range))
    return Sound();

  auto ret = implAddSound(game.loadSound(snd,true), pos, range);
  if(ret.isEmpty())
    return Sound();

  //WA for https://github.com/Try/OpenGothic/issues/922
  static float fixupMultiplyer = 2.f;

  std::lock_guard guard(sync);
  ret.val->walls = false; // the one you talk to is heard, wherever the camera is
  initSlot(*ret.val);
  ret.setVolume(fixupMultiplyer);
  effect.emplace_back(ret.val);
  return ret;
  }

bool WorldSound::hasFreeSoundSlot(const std::string& name) const {
  std::lock_guard guard(sync);
  auto slot = this->freeSlot.find(name);
  if(slot != this->freeSlot.end() && !slot->second->eff.isFinished())
    return false;
  return true;
  }

Sound WorldSound::addSound(SoundType type, const Tempest::Sound& snd, const Tempest::Vec3& pos, float range,
                           bool freeSlot, std::string_view slot, float volumeMul, bool loop) {
  if(!isInListenerRange(pos, range))
    return Sound();

  auto name = freeSlot ? std::string(slot) : std::string();
  if(freeSlot && !hasFreeSoundSlot(name))
    return Sound();

  auto ret = implAddSound(game.loadSound(snd), pos, range);
  if(ret.isEmpty())
    return ret;

  std::lock_guard guard(sync);
  ret.val->ambient = type==SoundType::T_Ambient;
  ret.val->walls   = type!=SoundType::T_Ambient;
  initSlot(*ret.val);

  switch(type) {
    case SoundType::T_Ambient:
    case SoundType::T_Vob:
    case SoundType::T_Regular: {
      if(freeSlot) {
        this->freeSlot[std::move(name)] = ret.val;
        } else {
        effect.emplace_back(ret.val);
        }
      break;
      }
    case SoundType::T_3D: {
      effect3d.emplace_back(ret.val);
      break;
      }
    }

  ret.setVolume(ret.volume() * volumeMul);
  ret.setLooping(loop);
  ret.play();
  return ret;
  }

Sound WorldSound::implAddSound(Tempest::SoundEffect&& eff, const Tempest::Vec3& pos, float rangeMax) {
  if(eff.isEmpty())
    return Sound();
  auto ex = std::make_shared<Effect>();
  eff.setPosition(pos);
  eff.setMaxDistance(rangeMax);

  ex->eff     = std::move(eff);
  ex->pos     = pos;
  ex->vol     = ex->eff.volume();
  ex->maxDist = rangeMax;
  ex->setOcclusion(0);

  return Sound(ex, pos);
  }

void WorldSound::tick(Npc& player) {
  std::lock_guard lock(sync);

  auto cx = game.camera().listenerPosition();
  plPos      = cx.pos;
  heroPos    = player.position() + Tempest::Vec3(0,160,0);
  plInRoom   = !owner.roomAt(plPos).empty();
  heroInRoom = !owner.roomAt(heroPos).empty();
  rooms      = Gothic::settingsGetI("PATCHES","soundRooms")!=0;

  game.updateListenerPos(cx);

  // birds are up with the first light and quiet once the dusk is over, as the lights of the night are
  const bool  night = owner.isLampNight();

  for(auto& i:worldEff) {
    if(!i.current.isEmpty())
      i.current.setPosition(i.sourceFor(plPos));
    if(i.birds && night) {
      if(!i.current.isEmpty()) {
        i.current.val->active = false;
        i.current.val->loop   = false;
        i.current.val->eff    = Tempest::SoundEffect();
        i.current             = Sound();
        }
      continue;
      }
    if(!i.active || !i.current.isFinished())
      continue;
    if(i.random && !i.current.isEmpty())
      i.restartTimeout = owner.tickCount() + i.pause();
    i.current.setLooping(false);
    i.current = Sound();

    if((i.restartTimeout>owner.tickCount() && !i.loop) || i.fire<=0)
      continue;

    if(!isInListenerRange(i.pos,i.sndRadius))
      continue;

    auto time = owner.time();
    time = gtime(0,time.hour(),time.minute());

    const bool first = i.isFirstSound(time);
    bool&      err   = first ? i.err0 : i.err1;
    if(err)
      continue;

    std::string_view name = first ? i.eff0 : i.eff1;
    if(name.empty())
      continue;

    i.current        = Gothic::inst().emitWorldSound(T_Vob, name, i.pos, i.sndRadius, false, i.volume, &owner);
    i.current.setAmbient(i.ambient);
    if(!i.current.isEmpty())
      initSlot(*i.current.val);
    i.fullVolume = i.current.volume();
    if(i.fire<1)
      i.current.setVolume(i.fullVolume*i.fire);
    i.current.setPosition(i.sourceFor(plPos));
    i.restartTimeout = owner.tickCount() + (i.random ? i.pause() : i.delay);

    if(!i.loop && !i.random)
      i.active = false;

    if(i.current.isEmpty())
      err = true;
    }

  tickSlot(effect);
  tickSlot(effect3d);
  for(auto& i:freeSlot)
    tickSlot(*i.second);
  tickSoundZone(player);
  }

void WorldSound::stopAllSounds() {
  std::lock_guard guard(sync);
  auto stop = [](Effect& sound) {
    // NPCs, vobs and effects may still own a Sound sharing this slot. Clearing
    // only the world's vectors would leave those sounds playing (or looping).
    sound.active = false;
    sound.loop   = false;
    sound.eff    = Tempest::SoundEffect();
    };
  for(auto& sound:effect)
    stop(*sound);
  for(auto& sound:effect3d)
    stop(*sound);
  for(auto& sound:freeSlot)
    stop(*sound.second);
  for(auto& sound:worldEff) {
    if(sound.current.val!=nullptr)
      stop(*sound.current.val);
    sound.current = Sound();
    }
  effect.clear();
  effect3d.clear();
  freeSlot.clear();
  }

int WorldSound::soundSwitch(size_t id) {
  std::lock_guard guard(sync);
  return id<worldEff.size() ? worldEff[id].switched : -1;
  }

void WorldSound::setSoundSwitch(size_t id, bool on) {
  std::lock_guard guard(sync);
  if(id>=worldEff.size())
    return;
  auto& s = worldEff[id];
  s.switched = on ? 1 : 0;
  // a sound that was played once by its trigger is not played again after loading
  s.active   = on && (s.loop || s.random);
  }

bool WorldSound::execTriggerEvent(const TriggerEvent& e) {
  if(e.type!=TriggerEvent::T_Trigger && e.type!=TriggerEvent::T_Untrigger)
    return false;
  if(e.target.empty()) // most sounds have no name
    return false;
  std::lock_guard guard(sync);
  bool emitted=false;
  for(auto& i:worldEff)
    if(i.vobName==e.target) {
      i.active = e.type==TriggerEvent::T_Trigger;
      i.switched = i.active ? 1 : 0;
      i.restartTimeout = 0;
      if(!i.active) {
        // The effect vector shares the slot. Releasing just current would
        // leave the source playing until its natural end (or forever in a loop).
        if(i.current.val!=nullptr) {
          i.current.val->active = false;
          i.current.val->loop = false;
          i.current.val->eff = Tempest::SoundEffect();
          }
        i.current = Sound();
        }
      emitted = true;
      }
  return emitted;
  }

void WorldSound::tickSoundZone(Npc& player) {
  if(owner.tickCount()<nextSoundUpdate)
    return;
  nextSoundUpdate = owner.tickCount()+5*1000;

  Zone* zone = nullptr;
  if(currentZone!=nullptr && currentZone!=def.get() && currentZone->enabled && currentZone->checkPos(plPos)) {
    zone = currentZone;
    }
  if(currentZone!=nullptr && !hasMusic(*currentZone))
    zone = nullptr;
  // Re-evaluate overlapping zones even while still inside the previous one.
  // Preserve the current zone only for ties, avoiding boundary oscillation.
  for(auto& z:zones)
    if(z.enabled && z.checkPos(plPos) && (zone==nullptr || z.priority>zone->priority) && hasMusic(z))
      zone = &z;
  if(zone==nullptr && def!=nullptr && def->enabled)
    zone = def.get();

  gtime time  = owner.time().timeInDay();
  bool  isDay = (gtime(4,0)<=time && time<=gtime(21,0));
  bool  isFgt = owner.isTargeted(player) || player.isDead();

  GameMusic::Tags mode = GameMusic::Std;
  if(isFgt) {
    if(player.weaponState()==WeaponState::NoWeapon) {
      mode  = GameMusic::Thr;
      } else {
      mode = GameMusic::Fgt;
      }
    }
  GameMusic::Tags tags = GameMusic::mkTags(isDay ? GameMusic::Day : GameMusic::Ngt,mode);

  if(zoneInitialized && currentZone==zone && currentTags==tags)
    return;

  if(currentZone!=zone)
    Tempest::Log::i("music zone: ", zone!=nullptr ? zone->name : std::string("none"));
  if(currentZone!=zone && zone!=nullptr)
    owner.script().dmaZoneMusic(zone->name); // mods of Ikarus and LeGo: the player has entered a place
  currentZone = zone;
  currentTags = tags;
  zoneInitialized = true;
  if(zone==nullptr) {
    // Silence only the zone track; explicit CoM track overrides still play.
    GameMusic::inst().clearZoneMusic();
    return;
    }

  Zone*           zTry[]    = {zone, def.get()};
  GameMusic::Tags dayTry[]  = {isDay ? GameMusic::Day : GameMusic::Ngt, GameMusic::Day};
  GameMusic::Tags modeTry[] = {mode, mode==GameMusic::Thr ? GameMusic::Fgt : GameMusic::Std, GameMusic::Std};

  // multi-fallback strategy
  for(auto zone:zTry)
    for(auto day:dayTry)
      for(auto mode:modeTry) {
        if(zone==nullptr || !zone->enabled)
          continue;
        const size_t sep = zone->name.find('_');
        const char*  tag = zone->name.c_str();
        if(sep!=std::string::npos)
          tag = tag+sep+1;

        tags = GameMusic::mkTags(day,mode);
        if(setMusic(tag,tags))
          return;
        }
  }

void WorldSound::tickSlot(std::vector<PEffect>& effect) {
  for(size_t i=0;i<effect.size();) {
    auto& e = *effect[i];
    if(e.eff.isFinished() && !(e.loop && e.active)){
      effect[i]=std::move(effect.back());
      effect.pop_back();
      } else {
      ++i;
      }
    }
  for(auto& i:effect) {
    tickSlot(*i);
    }
  }

void WorldSound::tickSlot(Effect& slot) {
  if(slot.eff.isFinished()) {
    if(!slot.loop)
      return;
    slot.eff.play();
    }

  // The occlusion rays are costly and change slowly, so they are refreshed at 10 Hz
  const uint64_t now = owner.tickCount();
  if(now<slot.occTime)
    return;
  slot.occTime = now+100;

  // a step behind a wall or out of its shadow is heard as a swell, not as a switch
  const float want = audibility(slot);
  slot.setOcclusion(slot.occ + std::clamp(want-slot.occ, -0.15f, 0.15f));
  }

void WorldSound::initSlot(WorldSound::Effect& slot) {
  slot.setOcclusion(audibility(slot));
  }

// How much of a sound arrives at the camera, 0 to 1
float WorldSound::audibility(Effect& slot) const {
  auto  dyn  = owner.physic();
  float gain = 1;
  // sounds that the world does not dampen (sndObstruction) go without the ray through the walls
  if(!slot.ambient) {
    float occ = 1;
    if((slot.pos-plPos).quadLength()<slot.maxDist*slot.maxDist)
      occ = dyn->soundOclusion(plPos, slot.pos);
    gain = std::max(0.f,1.f-occ);
    }

  // The floor of a crypt is a single surface and many sounds are never dampened: keep rooms and the underground
  // apart from the outside. What is next to the hero is his own, even with the camera behind a wall
  if(gain<=separatedVolume || !slot.walls || slot.maxDist>separatedRange ||
     (slot.pos-heroPos).quadLength()<300.f*300.f || !rooms)
    return gain;
  if(slot.inRoom<0)
    slot.inRoom = owner.roomAt(slot.pos).empty() ? 0 : 1;
  if(dyn->soundSeparated(slot.pos, slot.inRoom==1, plPos,   plInRoom) &&
     dyn->soundSeparated(slot.pos, slot.inRoom==1, heroPos, heroInRoom))
    return separatedVolume;
  return gain;
  }

// A zone whose piece is in no file must not take the music over: the huge zone INTRO_INV of Gothic 2
// names "Leer.sgt", which does not exist, and after loading a game inside it there was no music at all
bool WorldSound::hasMusic(const Zone& zone) const {
  const size_t sep = zone.name.find('_');
  const char*  tag = zone.name.c_str();
  if(sep!=std::string::npos)
    tag += sep+1;
  string_frm name(tag,"_DAY_STD");
  auto* theme = Gothic::musicDef()[name];
  if(theme==nullptr)
    return true; // nothing is known about it, tickSoundZone has its fallbacks
  return Gothic::musicDef().recordedTrack(theme->file)!=nullptr || Resources::hasFile(theme->file);
  }

bool WorldSound::setMusic(std::string_view zone, GameMusic::Tags tags) {
  bool             isDay = (tags&GameMusic::Ngt)==0;
  std::string_view smode = "STD";
  if(tags&GameMusic::Thr)
    smode = "THR";
  if(tags&GameMusic::Fgt)
    smode = "FGT";

  string_frm name(zone,'_',(isDay ? "DAY" : "NGT"),'_',smode);
  if(auto* theme = Gothic::musicDef()[name]) {
    GameMusic::inst().setMusic(*theme,tags);
    return true;
    }
  return false;
  }

bool WorldSound::isInListenerRange(const Tempest::Vec3& pos, float sndRgn) const {
  float dist = sndRgn+800;
  return (pos-plPos).quadLength()<dist*dist;
  }

bool WorldSound::canSeeSource(const Tempest::Vec3& p) const {
  auto dyn = owner.physic();
  for(auto& i:effect3d) {
    auto rc = dyn->ray(p, i->pos);
    if(!rc.hasCol)
      return true;
    }
  return false;
  }

void WorldSound::aiOutput(const Tempest::Vec3& pos, std::string_view outputname) {
  if(isInListenerRange(pos,talkRange)){
    std::lock_guard guard(sync);
    Gothic::inst().emitGlobalSoundWav(string_frm(outputname,".WAV"),true);
    }
  }
