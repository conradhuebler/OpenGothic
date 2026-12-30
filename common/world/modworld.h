#pragma once

#include <functional>
#include <Tempest/Matrix4x4>
#include <Tempest/Vec>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "game/modtimers.h"
#include "game/shiplaunch.h"
#include "graphics/meshobjects.h"
#include "physics/physicmesh.h"

class Npc;
class Serialize;
class Vob;
class WayPoint;
class World;

// What the scripts of a mod have done to a world by the OG_ functions (game/modapi.cpp, docs/mod-api.md): objects,
// fires and lights they have placed, groups of characters, orders to walk, timers, torches, hidden parts of the level
// and the weather. All of it is saved with the world; a world no mod has touched stays as it is and saves nothing.
class ModWorld final {
  public:
    explicit ModWorld(World& world);
    ~ModWorld();

    enum Flags : uint8_t {
      Solid    = 1, // collides
      OnGround = 2, // dropped to the ground below the place asked for
      BlockWay = 4, // characters that look for a way go around it, if there is another one
      };

    // a place by a way point, cm and degrees as the way point faces
    struct Place {
      std::string_view point;
      int              right = 0, up = 0, forward = 0, yaw = 0;
      };

    bool   addObject   (std::string_view id, std::string_view visual, const Place& at, uint8_t flags);
    bool   addLight    (std::string_view id, const Place& at, int range, uint32_t rgb);
    bool   startFire   (std::string_view id, const Place& at, int size);
    // at a place of the level in cm, turned by yaw degrees around the vertical
    bool   addObjectAt (std::string_view id, std::string_view visual, const Tempest::Vec3& at, int yaw, uint8_t flags);
    void   removeObject(std::string_view id);

    // The way net while the game runs (WayMatrix, docs/seamless-world.md): points the characters walk between, spots
    // they stand at, and the ways between two points. All of it is saved with the world
    bool   wayAdd      (std::string_view name, const Tempest::Vec3& at, int yaw, bool spot);
    bool   wayRemove   (std::string_view name);
    bool   wayLink     (std::string_view a, std::string_view b, bool on);
    bool   hasObject   (std::string_view id) const;

    // what of the script's may stand in the sea (HullTracker): the ships with their parts, the solid objects placed
    struct BodyPart {
      std::string_view   visual;
      Tempest::Matrix4x4 local;
      };
    void   forEachBody (const std::function<void(const std::string& key, const Tempest::Matrix4x4& at,
                                                 const std::vector<BodyPart>& parts)>& f) const;

    // false: no vob of the level has this name
    bool   showVob     (std::string_view name, bool show, bool solid);
    void   setWeather  (int kind); // -1: as the day brings it
    /// STARTRAINNOW of CoM: rain, or none, for so many hours of the game
    void   setRain     (bool rain, int hours);
    void   setTorch    (Npc& npc, bool use);
    bool   holdsTorch  (const Npc& npc) const;

    bool   addMember   (std::string_view group, Npc& npc);
    bool   spawn       (std::string_view group, size_t instance, std::string_view at, std::string_view goal);
    void   march       (std::string_view group, std::string_view goal);
    int    alive       (std::string_view group) const;
    int    size        (std::string_view group) const;
    int    near        (std::string_view group, std::string_view point, int radius) const;
    void   removeGroup (std::string_view group, bool removeNpc);

    // A ship (modship.cpp): parts that move together, carry who stands on the deck, and sail. Places on board are
    // cm forward, up and right of its middle
    bool   shipNew     (std::string_view id, const Place& at);
    bool   shipFromVob (std::string_view id, std::string_view visual, std::string_view point, int radius);
    bool   shipMove    (std::string_view id, const Place& at);
    void   shipRemove  (std::string_view id);
    bool   shipPart    (std::string_view id, std::string_view part, std::string_view visual, int forward, int up,
                        int right, int yaw);
    void   shipPartRemove(std::string_view id, std::string_view part);
    bool   shipPut     (std::string_view id, Npc& npc, int forward, int up, int right, int yaw);
    void   shipRelease (Npc& npc);
    bool   shipAboard  (std::string_view id, const Npc& npc) const;
    void   shipSail    (std::string_view id, const Tempest::Vec3& to, int speed);
    void   shipStop    (std::string_view id);
    bool   shipSailing (std::string_view id) const;
    int    shipTraveled(std::string_view id) const;
    // a slipway from before the lip down to its foot, an object of the id <ID>_SLIP; then the ship slides down it
    bool   shipSlip    (std::string_view id, const Tempest::Vec3& lip, const Tempest::Vec3& foot);
    bool   shipLaunch  (std::string_view id, int speed);
    // what of the level stands in this box falls over and is gone
    int    vobsBreak   (const Tempest::Vec3& a, const Tempest::Vec3& b);
    // before the characters move, so that they stand on the deck where it now is
    void   tickShips   (uint64_t dt);

    ModTimers timers;

    void   tick(uint64_t dt);
    void   save(Serialize& fout) const;
    void   load(Serialize& fin);

  private:
    struct Object {
      std::string           id;
      std::string           visual; // empty for a light
      Tempest::Matrix4x4    transform;
      uint8_t               flags  = 0;
      float                 range  = 0; // of the light, 0 for none
      uint32_t              color  = 0;
      bool                  flicker = false;
      std::unique_ptr<Vob>  vob;
      };
    struct Member {
      Npc*            npc     = nullptr;
      const WayPoint* goal    = nullptr;
      bool            arrived = false;
      };
    struct Group {
      std::string         name;
      uint32_t            total = 0; // ever added
      std::vector<Member> members;
      };
    struct Hidden {
      std::string name;
      bool        show  = true;
      bool        solid = true;
      };

    struct Part {
      std::string         name, visual;
      Tempest::Matrix4x4  local;
      MeshObjects::Mesh   view;
      PhysicMesh          physic;
      };
    struct Leg {
      Tempest::Vec3 to;
      float         speed = 0; // cm/s
      };
    struct Ship {
      std::string        id;
      Tempest::Vec3      pos;
      Tempest::Vec3      heading{1,0,0}; // where the length of the ship points, level
      float              speed    = 0;
      float              tilt     = 0;   // of the bow over a slope, radians
      float              traveled = 0;
      std::vector<Leg>   route;
      std::vector<Part>  parts;
      Tempest::Matrix4x4 transform;      // with the swell
      bool               afloat   = false;
      // the slip, and the way down it
      Tempest::Vec3      lip, foot;
      bool               hasSlip   = false;
      bool               launching = false;
      bool               splashed  = false;
      ShipLaunch::Slip   slip;
      float              at        = 0;   // along the slip, from the lip
      float              aside     = 0;   // beside it when it started
      float              ran       = 0;
      float              maxSpeed  = 0;
      uint64_t           wetAt     = 0;   // tick it came to float, for the rocking after
      uint64_t           noiseAt   = 0;
      // the object of the level this ship has taken over
      std::string        takenVisual;
      Tempest::Vec3      takenAt;
      };

    struct Topple {
      Vob*               vob = nullptr;
      Tempest::Matrix4x4 from;
      Tempest::Vec3      axis;
      float              t = 0; // s
      };
    struct Box {
      Tempest::Vec3 lo, hi;
      };

    void        launch(Ship& s, float sec);
    void        burst(const char* pfx, const Tempest::Vec3& at);
    void        breakBox(const Box& b, bool show, int* count);
    void        tickTopple(float sec);

    Ship*       findShip(std::string_view id);
    const Ship* findShip(std::string_view id) const;
    bool        buildPart(const Ship& s, Part& p);
    void        placeShip(Ship& s);
    bool        onDeck(const Ship& s, const Tempest::Vec3& at) const;
    bool        waterAt(const Tempest::Vec3& at, float& y) const;
    void        moveShip(Ship& s, const Tempest::Matrix4x4& from);
    bool        holdsOnBoard(const Npc& npc) const;
    void        saveShips(Serialize& fout) const;
    void        loadShips(Serialize& fin);

    bool        transformAt(const Place& at, bool onGround, Tempest::Matrix4x4& out) const;
    bool        build(Object& o);
    void        updateWayBlocks();
    void        applyWeather();
    Group*      findGroup(std::string_view name);
    const Group* findGroup(std::string_view name) const;
    bool        isAlive(const Npc* npc) const;
    void        walk(Member& m);
    bool        empty() const;

    World&              world;
    std::vector<Object> objects;
    std::vector<Group>  groups;
    std::vector<Hidden> hidden;
    std::vector<Npc*>   torches;
    std::vector<Ship>   ships;
    std::vector<Box>    broken;
    std::vector<Topple> toppling;
    std::vector<Npc*>   held;     // on board: they stay where they are put
    int                 weather = -1;
    uint64_t            weatherUntil = 0; // game time, 0: until it is changed
    uint64_t            look    = 0; // ms since the last round over groups and torches
  };
