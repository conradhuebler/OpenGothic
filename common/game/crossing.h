#pragma once

#include <Tempest/Vec>

#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <string>

#include "crossingmap.h"

class GameSession;
class World;

// [PATCHES] walkAcross: the hero walks or swims across the border into a neighbour land of the far view (docs/crossing.md)
class Crossing final {
  public:
    struct Request final {
      std::string   zen, way;
      Tempest::Vec3 pos;
      float         rotation = 0;
      bool          swim     = false; // pos is on the water
      };

    // true once the hero is to be taken across
    bool tick(GameSession& game, World& world, uint64_t dt, Request& out);

    // puts the hero next to `pos`, if the loaded level has ground there from which the way point can be walked to
    static bool settle(World& world, std::string_view way, Tempest::Vec3& pos);
    // puts the swimmer into the water next to `pos`, if the loaded level has deep water there under the open sky
    static bool settleSwim(World& world, Tempest::Vec3& pos);

  private:
    auto map(const std::string& zen) -> const CrossingMap*;

    struct Entry final {
      std::future<std::unique_ptr<CrossingMap>> work;
      std::unique_ptr<CrossingMap>              map;
      };
    std::map<std::string,Entry> maps;

    const World* at      = nullptr;
    uint64_t     wait    = 0;
    uint64_t     since   = 0;     // how long the notice is up
    float        offered = 0;     // way distance when it came up
    float        armAt   = 0;     // the hero has to be this near to a way before the notice comes again
    bool         armed   = false;
    bool         told    = false; // that the land ahead is closed
    bool         landed  = false; // stood on ground in this level
    std::string  pending;
  };
