#pragma once

#include <Tempest/Vec>

#include <cstdint>
#include <vector>

// Which objects of a large level exist, by the distance to the viewer (docs/seamless-world.md, world streaming).
// The objects lie in square tiles. A tile is wanted within a radius and given up beyond a larger one, so a viewer
// walking along a border changes nothing. Within a tile the objects come and go in a fixed order: the first `live`
// of them exist. This class holds no object itself, only its number: the level makes and removes them.
class StreamGrid final {
  public:
    struct View {
      Tempest::Vec3 eye;                // the camera: what is seen
      Tempest::Vec3 hero;               // the player: where collision is needed at once
      float         radius     = 0;     // cm, tiles nearer than this are wanted
      float         hysteresis = 0;     // cm, and given up beyond radius+hysteresis
      float         nearRadius = 0;     // cm around eye and hero: must exist before the next frame
      size_t        maxLive    = 0;     // objects; the radius shrinks to hold it. 0: no limit
      };

    struct Taken {
      uint32_t id   = 0;
      bool     live = false;
      };

    void   add(const Tempest::Vec3& pos, uint32_t id);
    void   build(float tileSize);

    size_t size()    const { return objCount;  }
    size_t live()    const { return liveCount; }
    size_t tiles()   const { return tile.size(); }
    // objects to make or to remove until the plan is met
    size_t backlog() const { return toMake+toRemove; }
    size_t urgent()  const { return toMakeUrgent; }
    float  radius()  const { return usedRadius; }
    // cm from the eye to the nearest tile that is wanted and not complete; a large number if there is none
    float  nearestMissing() const;

    void   plan(const View& v);
    // the farthest object that is not wanted any more; false if there is none
    bool   nextRemove(uint32_t& id);
    // the nearest object that is wanted and missing
    bool   nextMake(uint32_t& id, bool onlyUrgent);

    // The objects within a box leave the grid for good: who changes one of them keeps it from then on
    void   take(const Tempest::Vec3& lo, const Tempest::Vec3& hi, std::vector<Taken>& out);

  private:
    struct Obj {
      Tempest::Vec3 pos;
      uint32_t      id = 0;
      };

    struct Tile {
      Tempest::Vec2    lo, hi;      // of the objects in it
      std::vector<Obj> obj;
      uint32_t         live   = 0;
      float            dist   = 0;  // to the eye, of the last plan
      bool             want   = false;
      bool             urgent = false;
      };

    static float distance(const Tile& t, const Tempest::Vec3& at);
    void         dropQueues();

    std::vector<Obj>      pending;   // before build
    std::vector<Tile>     tile;
    std::vector<uint32_t> makeQueue, removeQueue; // tiles, the next one at the back
    std::vector<uint32_t> order;

    size_t objCount     = 0;
    size_t liveCount    = 0;
    size_t toMake       = 0;
    size_t toMakeUrgent = 0;
    size_t toRemove     = 0;
    float  usedRadius   = 0;
  };
