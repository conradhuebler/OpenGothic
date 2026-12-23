#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/Texture2d>

#include "graphics/lightsource.h"
#include "graphics/sceneglobals.h"
#include "resources.h"

class World;
class gtime;

class Sky final {
  public:
    struct State final {
      const Tempest::Texture2d* lay[2] = {};
      };

    Sky(std::string_view wname);
    ~Sky();

    void updateLight(const gtime gameTime);
    void setWeather(float clouds, float thickness, float lightning);

    const LightSource&        sunLight()         const { return sun;     }
    // The light that casts shadows: the sun, by night the moon while it gives light. The sky keeps to sunLight()
    const LightSource&        directLight()      const { return direct;  }
    Tempest::Vec3             moonLight()        const { return moonClr; }
    const Tempest::Vec3&      ambientLight()     const { return ambient; }
    float                     sunIntensity()     const { return GSunIntensity;  }
    float                     moonIntensity()    const { return GMoonIntensity; }
    // 0 new moon, 0.25 first quarter, 0.5 full
    float                     moonPhase()        const { return phase; }
    Tempest::Vec3             moonDirection()    const { return moonDir; }

    const Tempest::Texture2d& sunImage()  const { return *sunImg;  }
    const Tempest::Texture2d& moonImage() const { return *moonImg; }

    // A cloud picture of the game that shapes the deck of the weather: the rain clouds of the original sky, else the
    // clouds of the day. nullptr if the game data has neither
    const Tempest::Texture2d* cloudPicture() const { return cloudPic; }
    const State&              cloudsDay()   const { return clouds[0]; }
    const State&              cloudsNight() const { return clouds[1]; }
    Tempest::Vec2             cloudsOffset(int layer, uint64_t tickCount) const;
    float                     isNight() const;

  private:
    const Tempest::Texture2d*     skyTexture(std::string_view name, bool day, size_t id);
    const Tempest::Texture2d*     implSkyTexture(std::string_view name, bool day, size_t id);

    LightSource                   sun;
    LightSource                   direct;
    Tempest::Vec3                 moonClr;
    Tempest::Vec3                 ambient;

    State                         clouds[2]; //day, night;

    const Tempest::Texture2d*     cloudPic = nullptr;
    const Tempest::Texture2d*     sunImg   = &Resources::fallbackBlack();
    const Tempest::Texture2d*     moonImg  = &Resources::fallbackBlack();

    float                         GSunIntensity  = 0;
    float                         GMoonIntensity = 0;
    float                         phase          = 0.5f;
    Tempest::Vec3                 moonDir        = {-0.707f,0.707f,0.f};
    float                         cloudCover     = 0;
    float                         cloudThickness = 0;
    float                         lightning      = 0;
  };
