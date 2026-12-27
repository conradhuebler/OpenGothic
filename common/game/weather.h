#pragma once

#include <Tempest/SoundEffect>
#include <Tempest/Vec>
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

#include "game/gametime.h"

class GameSession;

// Clouds, rain, thunderstorms, gales and fog. What a day brings is drawn from its number, so a savegame needs no weather:
// the same day has the same weather after loading.
class Weather final {
  public:
    enum Kind : uint8_t {
      Clear,
      Overcast,
      Rain,
      Storm,
      Fog,
      Gale,   // a storm of wind, without thunder
      April,  // broken clouds, short heavy showers passing through, sun in between
      };

    Weather();
    ~Weather();
    Weather(const Weather&) = delete;

    void  tick(GameSession& game, uint64_t dt);
    // Console: rain, or back to what the day brings
    void  toggleRain();
    // Weather a script of a mod asks for (OG_Weather): a Kind, or -1 for what the day brings
    void  setScripted(int kind);
    bool  isForced() const { return forced; }

    float rain()   const { return rainNow()*outdoor; }
    float clouds() const { return cur.clouds;       }
    float fog()    const { return cur.fog;          }
    float flash()  const { return lightning;        }
    // The bolt of that flash: where it strikes, from the camera (x, z in cm), its seed, and its kind: 1 to the
    // ground, 2 from cloud to cloud, 0 for sheet lightning only
    auto  bolt()   const -> Tempest::Vec4 { return lightning>0.02f ? boltNow : Tempest::Vec4(); }
    // Wind for the sway of the plants and the slant of the rain: 0 on a calm day, 1 in a gale, more with the slider
    float wind()      const { return (cur.wind + shower.gust)*windStrength; }
    // Phase of the gusts that run over the land (shader/wind.glsl)
    float gustPhase() const { return float(gustAt); }
    // For the clouds in the sky (shader/sky/cloud_deck.glsl): how far the wind has carried them, in cells of their
    // noise (xy), how thick and dark the deck is, and how high the towers of a thunderstorm stand on the horizon
    auto  deck()   const -> Tempest::Vec4;
    // A number in 0..1 drawn for the storm cloud that is growing: how many there are and where they stand
    float stormSeed() const { return towerSeed; }
    // Weather passes through with the wind and never turns back. 1 while the cover grows, -1 while it goes: the side
    // the wind comes from changes first
    float front()   const { return frontNow; }
    // Fields of fleecy clouds (altocumulus) high above the deck, on some fair days: 0 for none, 1 for a sky full of
    // them. They are not seen through a sky that closes
    float fleece()  const;
    // The storm cloud: where it stands, in meters from the camera (x, z), and how much of it is left to see (1..0).
    // It starts at a place of the sky drawn for the storm and goes with the wind from there
    auto  stormCell() const -> Tempest::Vec3;
    // Height of the waves of the sea: 2 on a calm day at 100 % of seaStrength, at most 6. Only partly the weather, some days bring a swell from afar
    float seaState() const { return sea; }
    // How much of the extra waves of a heavy sea: by the setting alone, none up to 100 % of seaStrength, all at 300 %
    float seaRich() const { return std::clamp((seaStrength-2.f)*0.25f, 0.f, 1.f); }
    bool  isRaining() const { return rainNow()>0.3f; }
    // The shower cloud of April weather (shader/sky/cloud_deck.glsl): where it is, in meters from the camera (x, z),
    // its radius and how much of it there is
    auto  showerCell() const -> Tempest::Vec4 { return Tempest::Vec4(shower.at.x, shower.at.y, shower.radius, shower.cover); }
    // x: the rain falling from that cloud, as seen from outside, y: graupel in it, z: rain that still falls in the
    // distance after it has stopped here, for the rainbow
    auto  showerFall() const -> Tempest::Vec3 { return Tempest::Vec3(shower.fall*outdoor, shower.hail, afterRain*outdoor); }
    // Fog on the ground (mornings, after rain, fog weather) and low clouds over the valleys, 0..1 of the thickest,
    // and how far the wind has carried them, in cm (shader/sky/low_fog.frag)
    float groundFog() const { return groundFogNow*outdoor; }
    float lowClouds() const { return lowCloudNow*outdoor;  }
    auto  lowDrift()  const -> Tempest::Vec2 { return Tempest::Vec2(0.f, float(lowDriftNow)); }
    // How wet the land is under the open sky, 0..1: within a minute of rain, dry again some ten minutes after it,
    // sooner in sun and wind. And how full the puddles are: they need minutes of rain and outlast it by half an hour.
    // Not saved: after loading and after sleeping both are worked out from the weather of the last day
    float wetness() const { return wetStrength>0 ? wetNow    : 0.f; }
    float puddles() const { return wetStrength>0 ? puddleNow : 0.f; }
    // Graupel lying as a thin white layer on the open ground, 0..1: it gathers while it falls and melts into wetness
    // and puddles afterwards, sooner in sun. Worked out like the wetness, so nothing of it is saved
    float hailCover() const { return hailLayer ? hailNow : 0.f; }
    // graupel fallen so far, in layers of full cover: fresh grains fill the footprints
    float hailFall () const { return hailFallen; }
    // How strongly wet land steams, 0..1: in warm sunshine only, early in the afternoon of a long day. Where, and
    // only while water is left there, is up to the shader (shader/sky/steam.vert)
    float steam() const { return steamNow*outdoor; }
    // of the wet look, 0 for none
    float wetnessStrength() const { return wetStrength; }

  private:
    struct Level {
      float clouds = 0;
      float rain   = 0;
      float fog    = 0;
      float storm  = 0;
      float dark   = 0;
      float tower  = 0;
      float wind   = 0;
      float fleece = 0;
      float april  = 0;
      };

    struct Day {
      Kind    kind  = Clear;
      int64_t begin = 0;
      int64_t end   = 0;
      float   power = 1;
      };

    struct Shower {
      Tempest::Vec2 at;             // m from the camera, x and z; the wind blows along +z
      float         radius = 1000;
      float         cover  = 0;     // of the cloud
      float         fall   = 0;     // of the rain under it
      float         rain   = 0;     // of that at the camera
      float         over   = 0;     // how far the cloud is overhead
      float         hail   = 0;
      float         gust   = 0;     // added to the wind
      };

    auto  plan(int64_t day) const -> Day;
    static auto showerAt(double sec) -> Shower;
    // s of play, the measure of the showers: since April weather was started by hand, else since the first day
    double aprilSec(gtime time, bool planned) const;
    float  rainNow() const { return std::max(cur.rain, shower.rain); }
    // planned: what the day brings, whatever was started by hand
    auto  target(gtime time, bool& storm, bool planned = false) const -> Level;
    void  soak(float sec, float rain, float hail, float clouds, float wind, gtime time);
    void  soakFromDay(gtime time);
    float swell(gtime time) const;
    void  setupSettings();
    void  tickSound(GameSession& game, float sec);
    void  tickWindSound(GameSession& game, float sec);
    void  tickLightning(uint64_t dt, bool overhead);
    void  lowFogOf(gtime time, bool dry);

    bool     enabled = false;
    bool     forced  = false;
    int      scripted = -1;
    Kind     now     = Clear;   // started from the menu, Clear for the weather of the day
    bool     first   = true;
    bool     quick   = false;   // asked for by hand: in the sky within a minute, not within the hour of the day's weather
    float    chance[7] = {};

    Level    cur;
    Shower   shower;
    float    afterRain = 0;
    int64_t  aprilFrom = -1; // game time April weather was started by hand, -1 if it was not
    float    outdoor   = 1;
    float    wetNow      = 0;
    float    puddleNow   = 0;
    float    soakedNow   = 0; // water taken up by the ground, puddles stand only when it is full
    float    wetStrength = 1;
    float    hailNow     = 0;
    float    hailFallen  = 0; // only ever grows
    float    steamNow    = 0;
    float    steamDry    = 1; // [PATCHES] steam, as far as it also dries the ground
    bool     hailLayer   = true;
    int64_t  soakedAt    = 0;
    float    lightning = 0;
    float    groundFogNow = 0;
    float    lowCloudNow  = 0;
    double   lowDriftNow  = 0;
    Tempest::Vec4 boltNow;
    double   drift     = 0;
    float    towerSeed = 0;
    float    towerAway = 0;
    Tempest::Vec2 cell;
    bool     towerPassed = false;
    float    frontNow  = 1;
    double   gustAt    = 0;
    double   windTime  = 0;
    float    windStrength = 1;
    float    sea         = 1;
    float    seaStrength = 1;
    uint64_t flashIn   = 0;
    std::vector<uint64_t> thunder; // ms until the thunder of a bolt is heard
    uint8_t  strikes   = 0;

    std::minstd_rand     rnd;
    Tempest::SoundEffect rainSound;
    Tempest::SoundEffect windSound;
    float                windVolume = 0; // as heard now, following what the weather asks for
    float                rainVolume = 0;
    bool                 windSoundMissing = false;
    bool                 fogNow      = false; // fog started from the menu
    float                fogStrength = 1;
    float                changeSpeed = 0.5f; // of coming and going
    // m/s of everything that drifts: the deck and the cloud of a storm
    float                cloudSpeed() const { return 10.f + 30.f*cur.wind*windStrength; }
    bool                 soundRumbles = false;
  };
