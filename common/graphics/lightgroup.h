#pragma once

#include <Tempest/CommandBuffer>
#include <mutex>
#include <unordered_set>
#include <zenkit/vobs/Light.hh>

#include "lightsource.h"
#include "resources.h"

class DbgPainter;
class Frustrum;
class SceneGlobals;
class World;

class LightGroup final {
  public:
    LightGroup(const SceneGlobals& scene);
    ~LightGroup();

    class Light final {
      public:
        Light() = default;
        Light(Light&& other);
        Light& operator = (Light&& other);
        ~Light();

        void     setPosition(float x, float y, float z);
        void     setPosition(const Tempest::Vec3& p);

        void     setEnabled(bool e);
        void     setDim(float d);
        void     setShadowless(bool s);
        void     setCarried();

        void     setRange (float r);
        void     setColor (const Tempest::Vec3& c);
        void     setColor (const std::vector<Tempest::Vec3>& c, float fps, bool smooth);
        void     setTimeOffset(uint64_t t);
        void     setFlame(LightSource::Flame f, float dataRange);
        void     setHeatOffset(const Tempest::Vec3& off);

        uint64_t effectPrefferedTime() const;

      private:
        Light(LightGroup& l, size_t id):owner(&l), id(id) {}
        LightGroup* owner = nullptr;
        size_t      id    = 0;

      friend class LightGroup;
      };

    Light  add(const zenkit::LightPreset& vob);
    Light  add(const zenkit::VLight& vob);
    Light  add(std::string_view preset);
    size_t size() const { return lightSourceData.size(); }
    // mean color of a preset of LIGHTPRESETS.ZEN, 0..1
    Tempest::Vec3 presetColor(std::string_view preset) const;

    void   tick(uint64_t time);
    bool   updateLights();
    auto&  lightsSsbo() const { return lightSourceSsbo; }
    // One bit per light: the level closes around it, as in a room or a cave. [PATCHES] lampShadowRange: such a light,
    // too far from the camera for its shadows, gives nothing to places under the open sky
    auto&  insideLights() const { return insideSsbo; }

    void   prepareGlobals(Tempest::Encoder<Tempest::CommandBuffer> &cmd, uint8_t fId);

    void   dbgLights(DbgPainter& p) const;

    // Whether the sphere of any light touches the view
    bool   isAnyInView(const Frustrum& view) const;

    // Lit lights with hot air above them, not farther than maxDist*heat from the camera
    struct Hot {
      Tempest::Vec3 pos;
      float         power = 0;
      size_t        id    = 0;
      };
    void   hotLights(const Tempest::Vec3& camera, float maxDist, std::vector<Hot>& out) const;

    // Lights whose source is not farther than maxDist from a place, burning or not (WindowGlass)
    struct Near {
      Tempest::Vec3 pos;
      uint32_t      id  = 0; // in lightsSsbo
      bool          lit   = false;
      bool          flame = false; // a candle, torch or fire burns there
      bool          carried = false;
      float         range   = 0;
      };
    void   lightsNear(const Tempest::Vec3& at, float maxDist, std::vector<Near>& out) const;

    // Brightness of the light of a flame against its mean at this moment, 1 for a light that is none (RealFire: the
    // flame that is drawn rises and sinks with its light)
    float  flameFlicker(uint32_t id) const;

    // How much of a flame burns in a light, 0 for one that is out or no flame (LanternGlow)
    float  flameLevel(uint32_t id) const;

  private:
    using Vertex = Resources::VertexL;

    struct Path {
      uint32_t dst;
      uint32_t src;
      uint32_t size;
      };

    struct LightSsbo {
      Tempest::Vec3 pos;
      float         range  = 0;
      Tempest::Vec3 color;
      float         nearCap = 0.1f; // see lightFalloff in shader/common.glsl
      };

    struct VsmSsbo {
      uint32_t mask[6];
      };

    size_t                     alloc(bool dynamic);
    void                       free(size_t id);

    void                       markAsDurty(size_t id);
    void                       markAsDurtyNoSync(size_t id);
    void                       resetDurty();

    const zenkit::LightPreset& findPreset(std::string_view preset) const;

    LightSsbo                  mkSsbo(const LightSource& l, size_t id) const;
    LightSsbo                  mkShadowed(const LightSource& l, size_t id) const;
    void                       setupSettings();
    void                       updateInside();

    uint64_t                         tickCount  = 0;
    float                            flameSmall = 1;
    float                            reachSmall = 1; // [PATCHES] lightReach: how far candles and lamps light
    float                            flameLarge = 1;

    std::vector<zenkit::LightPreset> presets;

    mutable std::mutex               sync;
    std::vector<size_t>              freeList;
    std::vector<LightSource>         lightSourceDesc;
    std::vector<LightSsbo>           lightSourceData;
    std::unordered_set<size_t>       animatedLights;
    std::vector<uint32_t>            duryBit;

    struct Asked {
      Tempest::Vec3 at;
      bool          known = false;
      };
    std::vector<Asked>               insideAsked; // where each light stood when it was asked last
    std::vector<uint32_t>            insideBit;
    size_t                           insideNext  = 0;
    bool                             insideDurty = true;
    Tempest::StorageBuffer           insideSsbo;

    Tempest::StorageBuffer           lightSourceSsbo;
    Tempest::StorageBuffer           patchSsbo[Resources::MaxFramesInFlight];
  };

