#pragma once

#include <Tempest/CommandBuffer>
#include <Tempest/Device>
#include <Tempest/Encoder>
#include <Tempest/Vec>

#include <cstdint>
#include <vector>

#include "resources.h"
#include "windowdata.h"

class World;
class WorldView;

// Windows that behave as windows, see WindowData. Decides what each pane near the camera shows and draws it:
//  - real glass with nothing behind it glows as if light stood there, real glass with a room behind reflects,
//  - painted windows ([PATCHES] realWindows) show a made up room seen from the street, lit at night while somebody
//    lives there, or the sky seen from a room,
//  - coloured light falls from them onto floor and walls.
// The glass is not a caster of shadows, so sunlight passes real glass as it did; its colour is added on top.
class WindowGlass final {
  public:
    static constexpr size_t MaxPanes = 192;

    enum Kind : uint8_t {
      Backlit,  // real glass, nothing behind it
      Real,     // real glass with a room behind
      Street,   // painted window seen from outside
      Room,     // painted window seen from a room
      Ignore,   // real glass under the open sky: as the level has it
      };

    void update(World& world, const WorldView& view, const Tempest::Vec3& camera, float strength, bool painted);
    void clear() { draws.clear(); paneGpu.clear(); vert.clear(); }

    bool isEmpty() const { return paneGpu.empty(); }

    // coloured light onto the surfaces around the windows; added to the lit picture
    struct LightInput {
      const Tempest::StorageBuffer& scene;
      const Tempest::Attachment&    diffuse;
      const Tempest::Attachment&    normal;
      const Tempest::ZBuffer&       depth;
      Tempest::Vec3                 originLwc;
      };
    void drawLight(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const LightInput& in);
    // the panes themselves, on top of the walls and in place of the translucent glass of the level; before the other
    // translucent things, so that flames, smoke and rays of light stay in front
    void drawPanes(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const Tempest::StorageBuffer& scene,
                   const Tempest::Attachment& skyLut, Tempest::Attachment& color, Tempest::ZBuffer& depth);

  private:
    // as shader/window/window.glsl reads it
    struct Gpu {
      Tempest::Vec4 center;   // w: kind
      Tempest::Vec4 u;        // w: style
      Tempest::Vec4 v;        // w: part of the sun or moon that reaches the pane
      Tempest::Vec4 normal;   // w: lamp of the people behind it, 0..1
      Tempest::Vec4 uv;       // uv, uvU
      Tempest::Vec4 uvV;      // uvV, seed, strength
      Tempest::Vec4 light;    // xyz: direction of the light that falls out of the pane, w: its mode
      Tempest::Vec4 more;     // x: how far the light goes
      };

    struct State {
      int8_t   kind      = -1;
      float    sun       = -1;
      float    lamp      = 0;
      float    height    = 0; // of the pane above the floor
      bool     inhabited = false;
      uint32_t seen      = 0;
      };

    struct Draw {
      uint16_t texture    = 0;
      uint32_t firstPane  = 0, paneCount   = 0;
      uint32_t firstVert  = 0, vertexCount = 0;
      };

    Kind classify(World& world, const WindowData::Pane& pane) const;
    void upload(uint8_t fId);

    const WindowData*          data   = nullptr;
    uint64_t                   serial = 0;
    std::vector<State>         state;
    std::vector<Gpu>           paneGpu;
    std::vector<Tempest::Vec4> vert;     // w: pane
    std::vector<Draw>          draws;
    std::vector<const Tempest::Texture2d*> textures;
    uint32_t                   frame    = 0;
    uint64_t                   lastTick = 0;
    bool                       uploaded = false;

    Tempest::StorageBuffer     paneSsbo[Resources::MaxFramesInFlight];
    Tempest::StorageBuffer     vertSsbo[Resources::MaxFramesInFlight];
  };
