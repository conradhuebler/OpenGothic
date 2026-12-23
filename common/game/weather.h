#pragma once

#include <Tempest/SoundEffect>
#include <Tempest/Vec>
#include <cstdint>
#include <random>

#include "game/gametime.h"

class GameSession;

// Clouds, rain, thunderstorms and fog. What a day brings is drawn from its number, so a savegame needs no weather:
// the same day has the same weather after loading.
class Weather final {
  public:
    enum Kind : uint8_t {
      Clear,
      Overcast,
      Rain,
      Storm,
      Fog,
      };

    Weather();
    ~Weather();
    Weather(const Weather&) = delete;

    void  tick(GameSession& game, uint64_t dt);
    // Console: rain now, or back to what the day brings
    void  toggleRain();
    bool  isForced() const { return forced; }

    float rain()   const { return cur.rain*outdoor; }
    float clouds() const { return cur.clouds;       }
    float fog()    const { return cur.fog;          }
    float flash()  const { return lightning;        }
    // Height of the waves of the sea: 1 on a calm day, at most 2. Only partly the weather, some days bring a swell from afar
    float seaState() const { return sea; }
    bool  isRaining() const { return cur.rain>0.3f; }

  private:
    struct Level {
      float clouds = 0;
      float rain   = 0;
      float fog    = 0;
      float storm  = 0;
      };

    struct Day {
      Kind    kind  = Clear;
      int64_t begin = 0;
      int64_t end   = 0;
      float   power = 1;
      };

    auto  plan(int64_t day) const -> Day;
    auto  target(gtime time, bool& storm) const -> Level;
    float swell(gtime time) const;
    void  setupSettings();
    void  tickSound(GameSession& game);
    void  tickLightning(uint64_t dt);

    bool     enabled = false;
    bool     forced  = false;
    Kind     now     = Clear;   // started from the menu, Clear for the weather of the day
    bool     first   = true;
    float    chance[5] = {};

    Level    cur;
    float    outdoor   = 1;
    float    lightning = 0;
    float    sea         = 1;
    float    seaStrength = 1;
    uint64_t flashIn   = 0;
    uint64_t thunderIn = 0;
    uint8_t  strikes   = 0;

    std::minstd_rand     rnd;
    Tempest::SoundEffect rainSound;
  };
