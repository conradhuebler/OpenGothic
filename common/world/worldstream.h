#pragma once

#include <Tempest/Vec>
#include <zenkit/World.hh>
#include <zenkit/vobs/VirtualObject.hh>

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "world/streamgrid.h"

class Vob;
class World;

// World streaming (docs/seamless-world.md): in a large level, the plants and the decoration without collision exist
// only around the viewer. They come and go in small portions between the frames, the nearest first. What they are
// drawn from (meshes, textures, ray tracing structures of a mesh) is loaded with the level and stays: nothing of the
// graphics device is released while the game runs, only places in the lists of the scene.
class WorldStream final {
  public:
    // of [ENGINE] worldStreaming
    enum Mode : int {
      Off    = 0,
      Auto   = 1, // levels that ask for it or are large
      Always = 2, // any level, to test with
      };

    // A level is streamed from this size on. Every level of the games and of the known mods stays below both
    static constexpr float  AutoExtent  = 500000.f; // cm, the longer side
    static constexpr size_t AutoObjects = 100000;   // objects that could be streamed

    static bool isStreamable(const zenkit::VirtualObject& vob);
    static bool isPlant(std::string_view visual);
    static size_t countStreamable(const zenkit::World& world);
    // extent: cm, the longer side of the level. Not taken from the mesh of the level file: the engine has emptied
    // it by the time the objects are made
    static bool isWanted(std::string_view worldName, const zenkit::World& world, float extent);
    // far people are ticked less often in a streamed level; cm from the player, 0: never
    static float slowNpcDistance();

    explicit WorldStream(World& owner);
    ~WorldStream();

    void   add(const std::shared_ptr<zenkit::VirtualObject>& vob);
    void   build();
    void   tick();
    // The objects in the box become ordinary ones of the level and stay for good; made first, if they are not there
    void   adopt(const Tempest::Vec3& lo, const Tempest::Vec3& hi, std::vector<std::unique_ptr<Vob>>& out);

    bool   isEmpty() const { return source.empty(); }
    size_t size() const { return grid.size(); }
    size_t live() const { return grid.live(); }

  private:
    void   readSettings();
    void   make(uint32_t id);
    auto   view() const -> StreamGrid::View;

    World&                                               owner;
    StreamGrid                                           grid;
    std::vector<std::shared_ptr<zenkit::VirtualObject>>  source;
    std::vector<std::unique_ptr<Vob>>                    vobs;

    float    radius      = 0; // cm, 0: as far as the view goes
    size_t   maxLive     = 0;
    uint64_t settingsAt  = 0;
    uint64_t nextStep    = 0;
    uint64_t reportAt    = 0;
    bool     filled      = false;
    Tempest::Vec3 lastEye;
    // for the log at the end of the level
    uint64_t made = 0, removed = 0, longest = 0, longestFill = 0, jumps = 0;
  };
