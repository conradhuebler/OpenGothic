#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/UniformBuffer>

#include <memory>
#include <list>

#include "world/objects/pfxemitter.h"
#include "graphics/visualobjects.h"

class SceneGlobals;
class ParticleFx;
class PfxBucket;
class WorldView;

class PfxObjects final {
  public:
    PfxObjects(WorldView& world, const SceneGlobals& scene, VisualObjects& visual);
    ~PfxObjects();

    static constexpr const float viewRage = 4000.f;
    // Flames, smoke and the other effects of places are made within this distance: 40 m as the game has it, more with
    // the longer draw distance ([PATCHES] drawDistance), else no camp fire is seen from afar
    static float range();

    void       setViewerPos(const Tempest::Vec3& pos);

    void       resetTicks();
    void       tick(uint64_t ticks);
    bool       isInPfxRange(const Tempest::Vec3& pos) const;
    // Flames that burn within maxDist*heat of the camera: where their foot is, how hot (1: a camp fire, as
    // LightSource::heat) and a number that stays with the emitter
    struct Hot {
      Tempest::Vec3 pos;
      float         power = 0;
      uint64_t      id    = 0;
      };
    void       hotEmitters(const Tempest::Vec3& camera, float maxDist, std::vector<Hot>& out) const;


    // Flames that RealFire can draw itself: torches, camp fires and candles that burn within maxDist. Their sprites
    // stay as they are until setFlameShare says otherwise
    enum class FlameKind : uint8_t {
      None,
      Candle,
      Torch,
      Fire,
      Smoke,  // over a torch or fire: no flame, but RealFire draws it with the flame below
      Large,  // a large animated flame: it keeps its sprite, except in an open lantern
      };
    struct Flame {
      Tempest::Vec3 pos;                 // of the emitter
      float         radius = 0;          // cm, of the flame
      float         height = 0;          // cm
      float         full   = 0;          // 0..1: a flame that starts or dies has few particles
      FlameKind     kind   = FlameKind::None;
      PfxBucket*    bucket = nullptr;    // until the next preFrameUpdate
      size_t        index  = 0;
      uint64_t      id     = 0;          // stays with the emitter
      };
    void       flames(const Tempest::Vec3& camera, float maxDist, std::vector<Flame>& out);
    // part of the sprites of a flame that is left, 0..1
    void       setFlameShare(const Flame& f, float share);
    void       resetFlameShares();

    void       preFrameUpdate(uint8_t fId);

    void       drawGBuffer    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);
    void       drawShadow     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId, int layer);
    void       drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t fId);

  private:
    struct SpriteEmitter {
      zenkit::SpriteAlignment     visualCamAlign = zenkit::SpriteAlignment::NONE;
      int32_t                     zBias          = 0;
      Tempest::Vec2               decalDim = {};
      std::unique_ptr<ParticleFx> pfx;
      };

    PfxBucket&                    getBucket(const ParticleFx& decl);
    PfxBucket&                    getBucket(const Material& mat, const zenkit::VirtualObject& vob);

    WorldView&                    world;
    const SceneGlobals&           scene;
    VisualObjects&                visual;
    mutable std::recursive_mutex  sync;

    std::list<PfxBucket>          bucket;
    std::vector<SpriteEmitter>    spriteEmit;

    Tempest::Vec3                 viewerPos={};
    uint64_t                      lastUpdate=0;

  friend class PfxEmitter;
  friend class TrlObjects;
  };
