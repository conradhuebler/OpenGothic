#pragma once

#include <Tempest/CommandBuffer>
#include <Tempest/Vec>

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "graphics/visualobjects.h"

class Frustrum;
class WorldView;

// [PATCHES] lanternGlow: the closed glass of a lit lamp glows warm and flickers as its light does. Lanterns of fret work
// stay open, one sees the flame inside (its size and shelter: RealFire). A lantern is lit while a
// flame of the world burns at its glass, so it follows the rules of the fires (Fires) and fades with them. Far off a
// point of at least a few pixels stands for it, as for a beacon. No light of its own.
class LanternGlow final {
  public:
    // drawn into the picture of the scene, tested against and written to its depth
    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view, const Frustrum& frustrum,
              const Tempest::Vec3& camera, uint64_t tickCount);

  private:
    struct State {
      Tempest::Vec3 pos;
      uint64_t      asked = 0;
      int64_t       light = -1;
      };
    void match(const WorldView& view, State& s);

    const WorldView*                    owner = nullptr;
    std::unordered_map<uint32_t,State>  state; // by object
    std::vector<VisualObjects::Lantern> list;
  };
