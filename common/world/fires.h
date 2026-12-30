#pragma once

#include <Tempest/Vec>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class Vob;
class World;
class Npc;
class Serialize;

// The fires of a world burn only while somebody is near: [PATCHES] fireRadius, 0 lets them burn always.
// Flames, their light, glow and sound register here and are put together to fires by their place.
// A large fire that stands high above the land all around is a beacon (a lighthouse): it burns while somebody who
// does not mean harm to the hero is in its tower, however far off the hero is, and is seen from anywhere.
// The fires of a house that is the hero's own ([PATCHES] homeLights) burn at night and its hearths from the evening on,
// also with nobody there.
// Only when a fire was last tended is saved: it burns on for a while after its people are gone.
class Fires final {
  public:
    explicit Fires(World& world);

    enum Role : uint8_t {
      NoFire,
      Flame, // makes a fire: flames and smoke, the light of a flame
      Extra, // belongs to a flame close by, if there is one: sound, glow, a light without a visible flame
      Lone,  // a warm light without a flame: of a flame close by, else a fire of its own
      };
    static Role visualRole(std::string_view visual);
    static Role soundRole (std::string_view sound);

    // lamp: a lamp or lantern; out of doors these are lit for the night only, [PATCHES] lampsAtNight
    // camp: the flames of a camp fire; flame: particles that are the blaze itself, not its smoke or glow
    void add(Vob& vob, Role role, bool lamp=false, bool camp=false, bool flame=false);
    void del(Vob& vob);
    void addSound(size_t id, const Tempest::Vec3& pos);

    void tick(uint64_t dt);

    // [PATCHES] fireDamage (firedamage.cpp): flames of a particle effect, their reach and whether they burn
    void addBlaze  (Vob& vob, float radius);
    void delBlaze  (Vob& vob);
    void setBlazing(Vob& vob, bool burns);
    void burn(uint64_t dt);

    void save(Serialize& fout) const;
    void load(Serialize& fin);

    // The burning beacons, for their glow far off (Renderer)
    struct Beacon {
      Tempest::Vec3 pos;
      float         level = 0; // 0..1, fades
      };
    void beacons(std::vector<Beacon>& out) const;

    // Whether somebody who keeps a fire is behind a window of the level (WindowGlass), not farther than maxDist
    bool isInhabited(const Tempest::Vec3& window, const Tempest::Vec3& normal, float maxDist);

  private:
    struct Part {
      Vob*          vob   = nullptr; // nullptr for a sound of the world
      size_t        sound = 0;
      Tempest::Vec3 pos;             // of a sound; vobs may be moved
      Role          role  = NoFire;
      bool          lamp  = false;
      bool          camp  = false;
      bool          flame = false;
      };

    struct Fire {
      std::vector<Part> parts;
      bool              burns = true;
      bool              fresh = true; // no fade: nobody has seen it yet
      float             level = 1;
      int8_t            indoor = -1; // in a room of the level; -1 not looked up yet
      int8_t            covered = -1; // rock or a roof above: daylight rules do not hold there
      int8_t            raised  = -1; // on a post or a wall, not on the ground: a lantern or torch, whatever its flame
      int8_t            cooks  = -1; // a kettle or a spit stands at it
      int8_t            beacon = -1; // a large fire on a tower
      bool              rests  = false; // [PATCHES] campfiresRest: by day only its glow and smoke
      uint64_t          cooked = 0;     // tick up to which the fire the hero has cooked at stays lit
      int64_t           tended = -1;    // game time at which somebody last kept this fire lit
      int64_t           sat    = -1;    // game time at which somebody was last sitting at it
      };

    struct Ember {          // of a fire in a saved game
      Tempest::Vec3 at;
      int64_t       tended = 0;
      bool          rests  = false;
      };

    struct Home {           // a property of the hero, his once the variable of the scripts has the value
      std::string   symbol;
      int           value = 0;
      Tempest::Vec3 min, max; // the box of the house
      };

    struct Blaze {
      Vob*  vob    = nullptr;
      float radius = 0;
      bool  burns  = true;
      };

    bool          canBurn(const Npc& npc) const;
    Tempest::Vec3 place(const Part& p) const;
    Fire*         find (const Tempest::Vec3& at, float dist);
    void          assign();
    void          apply(const Part& p, const Fire& f);
    void          decide(float radius);
    bool          isPerson(const Npc& npc) const;
    void          resolveGuilds();
    void          resolveHomes();
    bool          isHome(const Tempest::Vec3& at, float margin) const;
    const Part*   beaconFlame(const Fire& f) const;
    bool          isBeacon(const Fire& f) const;
    bool          hasKeeper(const Tempest::Vec3& at);

    World&             world;
    std::vector<Blaze> blazes;
    uint64_t           burnTime = 0;
    bool               burning  = false; // somebody still has the flames on him
    std::vector<Fire>  fires;
    std::vector<Part>  pending;
    std::vector<Part>  loose;  // extras with no flame close by
    std::vector<Ember> embers; // of a loaded game
    float              radius  = 0;
    bool               lamps   = false; // lampsAtNight
    bool               rest    = false; // campfiresRest
    uint64_t           timeOut = 0;

    std::vector<Home>  homes;
    std::vector<Home>  owned;           // those that are the hero's now
    bool               homesKnown = false;
    bool               homeNight  = false; // the windows of an owned house are lit

    bool               guildsKnown = false;
    uint32_t           sepHuman    = 0;
    std::vector<int>   fireGuilds;
  };
