#pragma once

#include <Tempest/Vec>
#include <vector>

#include <zenkit/vobs/Zone.hh>

/// Fog of places: zCZoneZFog, and zCZoneZFogDefault where the level gives it a color of its own.
/// The haze the sky model draws over a level stands for the plain default zone, only what goes beyond it is added.
class ZoneFog final {
  public:
    struct Fog {
      Tempest::Vec3 color;        // linear, 1 is the grey of the default zone
      float         density2 = 0; // of the squared distance in cm, transmittance is exp(-density2*d*d)
      float         sky      = 0; // how much of the sky disappears
      bool          isEmpty() const { return density2<=0 && sky<=0; }
      };

    void add(const zenkit::VZoneFog& zone);
    Fog  at(const Tempest::Vec3& camera) const;

  private:
    struct Zone {
      Tempest::Vec3 center, half;
      float         inner = 0;
      Fog           fog;
      float         range = 0;
      bool          colored = false;
      };

    static float weight(const Zone& z, const Tempest::Vec3& p);
    static Fog   mkFog(const Zone& z, float defaultRange);

    std::vector<Zone> zones;
    Zone              base;              // the default zone, if colored
    bool              hasBase      = false;
    float             defaultRange = 0;
  };
