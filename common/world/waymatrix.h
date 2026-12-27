#pragma once

#include <Tempest/Painter>
#include <Tempest/Matrix4x4>

#include <zenkit/world/WayNet.hh>

#include <deque>
#include <string>
#include <vector>
#include <functional>

#include "waypath.h"
#include "waypoint.h"

class World;
class Serialize;
class DbgPainter;

class WayMatrix final {
  public:
    // owner may be null (tests): then no point is set on the ground and there are no ladders
    WayMatrix(World* owner, const zenkit::WayNet& dat);

    // places that a way goes around if it can (objects of OG_ObjectAdd): center and radius in cm
    void            setBlocks(std::vector<std::pair<Tempest::Vec3,float>>&& b) { blocks = std::move(b); }
    const WayPoint* findWayPoint (const Tempest::Vec3& at, const std::function<bool(const WayPoint&)>& filter) const;
    const WayPoint* findFreePoint(const Tempest::Vec3& at, std::string_view name, const std::function<bool(const WayPoint&)>& filter) const;
    const WayPoint* findNextPoint(const Tempest::Vec3& at) const;

    void            addFreePoint (const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name);
    void            addStartPoint(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name);

    /// Every point of the world with a name: the way points and the free points
    void            forEachPoint(const std::function<void(const WayPoint&)>& f) const;

    const WayPoint& startPoint() const;
    const WayPoint& deadPoint() const;
    bool            hasDeadPoint() const;
    void            buildIndex();

    const WayPoint* findWayPoint(std::string_view name) const;
    const WayPoint* findPoint(std::string_view name, bool inexact) const;
    void            marchPoints(DbgPainter& p) const;

    WayPath         wayTo(const WayPoint** begin, size_t beginSz, const Tempest::Vec3 exactBegin, const WayPoint& end) const;

    // Changes while the game runs (docs/seamless-world.md), saved with the world. A point that is removed loses its
    // name and its ways but stays in memory: characters may still hold it.
    const WayPoint* addWayPoint(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name);
    const WayPoint* addSpot    (const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name);
    bool            removePoint(std::string_view name);
    bool            connect    (std::string_view a, std::string_view b);
    bool            disconnect (std::string_view a, std::string_view b);
    bool            hasChanges () const;
    void            save(Serialize& fout, std::string_view world) const;
    void            load(Serialize& fin,  std::string_view world);

  private:
    struct WayEdge {
      size_t a = 0;
      size_t b = 0;
      };

    World*                 world = nullptr;
    // scripting doc says 20m, but number seems to be incorrect
    // Vatras requires at least 8.1 meters; Vatras is broken in vanilla
    // Keroloth requires less than 8.18 meters
    // Abuyin requires less than 10 meters
    // Harry(CoM) requires less(!) than 8 meters (~7.96)
    // Gothic 1 range is identical
    // Vanilla is buggy here as Vatras can't reach his praying spot from teaching location
    float                  distanceThreshold = 800.f;

    std::vector<WayEdge>   edges;

    std::vector<std::pair<Tempest::Vec3,float>> blocks;
    int32_t                wayLength(const WayPoint& a, const WayPoint& b, int32_t len) const;
    // deques: a point keeps its address when others are added
    std::deque<WayPoint>   wayPoints;
    std::deque<WayPoint>   freePoints, startPoints;
    std::vector<WayPoint*> indexPoints;
    bool                   indexed = false;

    // The points by place, seen from above: cells of a square grid, the points of cell i are
    // item[first[i]] .. item[first[i+1]]. Way points are found by their number, to keep the order of the level.
    struct Grid {
      float                 cell = 1000.f;
      float                 x0 = 0, z0 = 0;
      int                   w = 0, h = 0;
      std::vector<uint32_t> first;
      std::vector<uint32_t> item;
      void build(const std::vector<Tempest::Vec3>& at);
      int  cellX(float x) const;
      int  cellZ(float z) const;
      };
    Grid                   wayGrid;  // numbers in wayPoints
    Grid                   allGrid;  // numbers in indexPoints
    void                   buildGrids();

    struct Added {
      std::string   name;
      Tempest::Vec3 pos, dir;
      bool          spot = false;
      };
    using Link = std::pair<std::string,std::string>;
    std::vector<Added>       added;
    std::vector<std::string> removed;          // points of the level
    std::vector<Link>        linked, unlinked; // unlinked: ways of the level

    WayPoint*              findExact(std::string_view name);
    void                   setOnGround(WayPoint& w);
    void                   insertIndex(WayPoint& w);
    const WayPoint*        implAdd(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name, bool spot);
    bool                   implRemove(std::string_view name);
    bool                   implConnect(std::string_view a, std::string_view b, bool on);

    struct FpIndex {
      std::string                  key;
      std::vector<const WayPoint*> index;
      };
    mutable std::vector<FpIndex>          fpIndex;

    mutable uint16_t                      pathGen=0;
    /// open list of wayTo: (length from the goal, point), a heap with the shortest on top
    mutable std::vector<std::pair<int32_t,const WayPoint*>> heap;

    void                   adjustWaypoints(std::deque<WayPoint> &wp);
    void                   calculateLadderPoints();

    const FpIndex&         findFpIndex(std::string_view name) const;
    const WayPoint*        findFreePoint(const Tempest::Vec3& at, const FpIndex &ind,
                                         const std::function<bool(const WayPoint&)>& filter) const;
  };
