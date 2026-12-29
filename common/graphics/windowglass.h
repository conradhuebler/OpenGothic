#pragma once

#include <Tempest/CommandBuffer>
#include <Tempest/Device>
#include <Tempest/Encoder>
#include <Tempest/Vec>

#include <cstdint>
#include <vector>

#include "resources.h"
#include "windowdata.h"
#include "windowholes.h"

class SceneGlobals;
class World;
class WorldView;

// Windows that behave as windows, see WindowData. Decides what each pane near the camera shows and draws it:
//  - real glass with nothing behind it glows as if light stood there, real glass with a room behind reflects,
//  - painted windows ([PATCHES] realWindows) show a made up room seen from the street, lit at night while somebody
//    lives there, or the sky seen from a room,
//  - coloured light falls from them onto floor and walls.
// With ray query ([PATCHES] realRooms) a painted window with a room of the level behind its wall shows that room, traced
// from behind the wall and lit by its lamps; seen from that room it shows the street. See findRoom.
// With [PATCHES] innerWindows a real room without a window on the inside of that wall gets one, see addInner.
// The glass is not a caster of shadows, so sunlight passes real glass as it did; its colour is added on top.
class WindowGlass final {
  public:
    static constexpr size_t MaxPanes = 1024;

    enum Kind : uint8_t {
      Backlit,  // real glass, nothing behind it
      Real,     // real glass with a room behind
      Street,   // painted window seen from outside
      Room,     // painted window seen from a room
      Ignore,   // real glass under the open sky: as the level has it
      };

    void update(World& world, const WorldView& view, const Tempest::Vec3& camera, float strength, bool painted, bool rooms, bool innerWindows,
                float range); // range: how far painted windows have their rooms, cm
    // Which face of a wall is inside, where the names of the frames do not tell
    static std::shared_ptr<const WindowData> fixSides(World& world, std::shared_ptr<const WindowData> data);
    // The windows that are openings ([PATCHES] realWindowsMode 1), chosen while the level loads
    static std::shared_ptr<const WindowHoles> findHoles(World& world, const WindowData& data, const zenkit::Mesh& mesh);
    void clear() { draws.clear(); paneGpu.clear(); vert.clear(); figures.clear(); }

    bool isEmpty() const { return paneGpu.empty(); }

    // Characters and other things that move are not part of the traced scene. Those in a room behind a pane, or out
    // in front of the window of a room, are drawn once more into a layer of their own, which drawPanes reads
    struct FigureLayer {
      Tempest::Attachment albedo, normal, distance;
      Tempest::ZBuffer    depth;
      };
    bool hasFigures() const { return !figures.empty(); }
    void drawFigures(Tempest::Encoder<Tempest::CommandBuffer>& cmd, WorldView& view, FigureLayer& layer);

    // coloured light onto the surfaces around the windows; added to the lit picture
    struct LightInput {
      const Tempest::StorageBuffer& scene;
      const Tempest::Attachment&    diffuse;
      const Tempest::Attachment&    normal;
      const Tempest::ZBuffer&       depth;
      Tempest::Vec3                 originLwc;
      // for the shadows, with ray query: the traced scene and the capsules of characters, else null
      const Tempest::AccelerationStructure* tlas     = nullptr;
      const Tempest::StorageBuffer*         capsules = nullptr;
      };
    void drawLight(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const LightInput& in);
    // flames, fireNoise: RealFire::seen and the noise of the flames, for the rooms and streets behind panes
    // the panes themselves, on top of the walls and in place of the translucent glass of the level; before the other
    // translucent things, so that flames, smoke and rays of light stay in front
    void drawPanes(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, const SceneGlobals& scene,
                   const Tempest::Attachment& skyLut, const Tempest::StorageImage& irradiance,
                   const FigureLayer& figureLayer,
                   const Tempest::StorageBuffer* flames, const Tempest::StorageImage* fireNoise,
                   Tempest::Attachment& color, Tempest::ZBuffer& depth);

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
      Tempest::Vec4 more;     // x: how far the light goes, y: figures, z: glow of the pane far off
      Tempest::Vec4 boxLo;    // the room behind: x along the wall, y up, z into it; w: cm to the far face of the wall
      Tempest::Vec4 boxHi;    // w: 1 if the level has something real behind the wall
      Tempest::Vec4 lamps;    // ids of the lamps behind the wall, -1 for none
      };

    // what the level has behind the wall of a painted window
    struct Behind {
      uint32_t      pane  = 0;
      bool          found = false;
      float         wall  = 0;     // from the pane to the far face of its wall
      Tempest::Vec3 lo, hi;        // the room, as Gpu::boxLo; for a window seen from a room, unused
      Tempest::Vec3 out;           // a place in front of that face
      float         lamps[4] = {-1,-1,-1,-1};
      bool          lit      = false;
      uint32_t      lampsAt  = 0;  // frame the lamps were chosen
      };

    // a pane in sight that shows the level as it is, and so may show somebody
    struct Aperture {
      Tempest::Vec3 center, side, into;
      Tempest::Vec3 lo, hi;          // where to look for them: along side, up, into
      float         radius = 0;
      };

    struct State {
      int8_t   kind      = -1;
      float    sun       = -1;
      float    lamp      = 0;
      float    height    = 0; // of the pane above the floor
      bool     inhabited = false;
      uint32_t seen      = 0;
      int32_t  behind    = -1;    // in behind
      };

    struct Draw {
      uint16_t texture    = 0;
      uint32_t firstPane  = 0, paneCount   = 0;
      uint32_t firstVert  = 0, vertexCount = 0;
      };

    Kind classify(World& world, const WindowData::Pane& pane) const;
    void look(World& world, size_t pane);
    void findRooms(World& world);
    void addInner(World& world);
    void addFilters(const WindowHoles& holes);
    void addShutters(World& world);
    // panes of the level, then those of addInner
    const WindowData::Pane& pane(size_t i) const;
    bool isBareHole(size_t i) const;
    const Tempest::Vec3*    paneVertices(const WindowData::Pane& pane, size_t i) const;
    size_t                  paneCount() const { return data->panes.size() + inner.size(); }
    static bool findRoom(World& world, const WindowData::Pane& pane, Kind kind, bool paired, Behind& out,
                         float thickest = 120.f);
    void findFigures(const WorldView& view, const Tempest::Vec3& camera);
    void chooseLamps(const WorldView& view, const WindowData::Pane& pane, Kind kind, Behind& b) const;
    void upload(uint8_t fId);

    const WindowData*          data   = nullptr;
    uint64_t                   serial = 0;
    std::vector<State>         state;
    std::vector<Behind>        behind;
    std::vector<WindowData::Pane> inner;       // first the glass over the openings, then those of addInner
    size_t                     filters = 0;   // then those of addShutters, then those of addInner
    size_t                     shutters = 0;
    std::vector<Tempest::Vec3> innerVert;
    bool                       roomsKnown = false;
    bool                       roomsUsed  = false;
    std::vector<Gpu>           paneGpu;
    std::vector<Tempest::Vec4> vert;     // w: pane
    std::vector<Draw>          draws;
    std::vector<Aperture>      apertures;
    std::vector<uint32_t>      figures;    // of VisualObjects, this frame
    std::vector<const Tempest::Texture2d*> textures;
    uint32_t                   frame    = 0;
    uint64_t                   lastTick = 0;
    bool                       uploaded = false;

    Tempest::StorageBuffer     paneSsbo[Resources::MaxFramesInFlight];
    Tempest::StorageBuffer     vertSsbo[Resources::MaxFramesInFlight];
  };
