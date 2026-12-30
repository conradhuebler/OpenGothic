#pragma once

#include <Tempest/Matrix4x4>

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "graphics/hullmap.h"

class Vob;
class World;

// Keeps the map of the hulls (HullMap) with what the world does to them: movers that bring a ship down or away, ships
// of mods (OG_Ship), things a script places or hides. Looked at a few times a second; the map is only put together
// anew when the outline of a body at the sea has changed.
class HullTracker final {
  public:
    explicit HullTracker(World& world);
    ~HullTracker();

    // movers: fills in the movers and what hangs at them, asked only when the map is looked at
    void tick(const std::function<void(std::vector<Vob*>&)>& movers);

  private:
    // the outline of a body; while a job runs only its thread touches it
    struct Slot {
      HullMap::Cells cells;
      };
    // where a body was when its outline was taken, and where it was last time
    struct State {
      Tempest::Matrix4x4    used, seen;
      bool                  shown = false, known = false;
      bool                  sea   = false; // the outline was taken at the sea, and may be one
      uint32_t              parts = 0;     // of a ship
      uint32_t              pass  = 0;
      std::shared_ptr<Slot> slot  = std::make_shared<Slot>();
      };
    struct Fixed {
      Vob*   vob = nullptr; // not found: it stays as the level file has it
      State  state;
      };
    struct Change {
      std::shared_ptr<Slot>                 slot;
      std::shared_ptr<const HullMap::Shape> shape; // null: nothing there anymore
      Tempest::Matrix4x4                    at;
      };
    using Shape = std::shared_ptr<const HullMap::Shape>;

    void  findObjects();
    bool  moved (State& s, const Tempest::Matrix4x4& at, bool shown, uint32_t parts);
    void  update(State& s, Shape shape, const Tempest::Matrix4x4& at);
    bool  nearSea(std::string_view visual, const Tempest::Matrix4x4& at) const;
    auto  shapeOf(std::string_view visual) -> Shape;
    void  start(bool always);
    void  finish();

    World&                                        world;
    std::shared_ptr<const HullMap>                level; // as loaded
    std::vector<Fixed>                            fixed; // the bodies of `level`, in its order
    std::unordered_map<const Vob*,State>          vobs;
    std::unordered_map<std::string,State>         scripted;
    std::unordered_map<std::string,Shape>          shapes;
    std::vector<Change>                           changes;
    std::future<std::shared_ptr<const HullMap>>   job;
    std::shared_ptr<const HullMap>                applied;
    uint64_t                                      next  = 0;
    uint32_t                                      pass  = 0;
    bool                                          first = true;
  };
