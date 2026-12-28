#pragma once

#include <Tempest/SoundDevice>
#include <Tempest/SoundEffect>
#include <Tempest/Point>

#include <zenkit/vobs/Zone.hh>
#include <zenkit/vobs/Sound.hh>

#include <mutex>

#include "gamemusic.h"

class GameSession;
class TriggerEvent;
class World;
class Npc;
class Sound;
class Serialize;

class WorldSound final {
  public:
    WorldSound(GameSession& game, World& world);
    ~WorldSound();

    enum SoundType : uint8_t {
      T_Regular,
      T_Ambient,
      T_3D,
      T_Vob,
      };

    void    setDefaultZone(const zenkit::VZoneMusic& vob);
    void    addZone       (const zenkit::VZoneMusic& vob);
    /// returns the id of the sound, for moveSound
    size_t  addSound      (const zenkit::VSound&     vob);
    /// for a sound vob that hangs on something that moves
    void    moveSound     (size_t id, const Tempest::Vec3& pos);
    /// what a trigger has made of a sound, for the savegame: 1 on, 0 off, -1 never triggered
    int     soundSwitch   (size_t id);
    void    setSoundSwitch(size_t id, bool on);
    /// the sound of a fire that nobody is near is silent, see Fires
    void    setFireLevel  (size_t id, float level);
    size_t  setZoneEnabled(std::string_view name, bool enabled);
    void    save(Serialize& fout) const;
    void    load(Serialize& fin);

    bool    hasFreeSoundSlot(const std::string& name) const;

    void    aiOutput(const Tempest::Vec3& pos, std::string_view outputname);
    Sound   addDlgSound(const Tempest::Sound& snd, const Tempest::Vec3& pos, float range);

    Sound   addSound(SoundType type, const Tempest::Sound& snd, const Tempest::Vec3& pos, float range, bool freeSlot,
                     std::string_view slot, float volumeMul, bool loop);

    void    stopAllSounds();

    void    tick(Npc& player);
    bool    execTriggerEvent(const TriggerEvent& e);

    bool    isInListenerRange(const Tempest::Vec3& pos, float sndRgn) const;
    bool    canSeeSource(const Tempest::Vec3& npc) const;

    static const float talkRange;

  private:
    struct WSound;
    struct Zone;

    struct Effect {
      Tempest::SoundEffect eff;
      Tempest::Vec3        pos;
      float                vol     = 1.f;
      float                occ     = 1.f;
      float                maxDist = 0.f;
      uint64_t             occTime = 0;
      bool                 loop    = false;
      bool                 active  = true;
      bool                 ambient = false;
      bool                 walls   = true;  // muffled from outside of its room, see soundSeparated
      int8_t               inRoom  = -1;    // of pos, -1 while not looked up

      void setOcclusion(float occ);
      void setVolume(float v);
      };

    using PEffect = std::shared_ptr<Effect>;

    void    tickSoundZone(Npc& player);
    void    tickSlot(std::vector<PEffect>& eff);
    void    tickSlot(Effect& slot);
    void    initSlot(Effect& slot);
    float   audibility(Effect& slot) const;
    bool hasMusic(const Zone& zone) const;
    bool    setMusic(std::string_view zone, GameMusic::Tags tags);

    Sound   implAddSound(Tempest::SoundEffect&& s, const Tempest::Vec3& pos, float rangeMax);

    GameSession&                            game;
    World&                                  owner;

    std::vector<Zone>                       zones;
    std::unique_ptr<Zone>                   def;

    uint64_t                                nextSoundUpdate=0;
    Zone*                                   currentZone = nullptr;
    bool                                    zoneInitialized = false;
    GameMusic::Tags                         currentTags = GameMusic::Tags::Std;

    Tempest::Vec3                           plPos;
    Tempest::Vec3                           heroPos;
    bool                                    plInRoom   = false;
    bool                                    heroInRoom = false;
    bool                                    rooms      = true; // [PATCHES] soundRooms

    std::unordered_map<std::string,PEffect> freeSlot;
    std::vector<PEffect>                    effect;
    std::vector<PEffect>                    effect3d; // snd_play3d
    std::vector<WSound>                     worldEff;

    mutable std::recursive_mutex sync;

    static const float maxDist;

  friend class Sound;
  };
