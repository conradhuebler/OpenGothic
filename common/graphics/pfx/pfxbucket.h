#pragma once

#include <Tempest/VertexBuffer>
#include <vector>
#include <random>

#include "graphics/pfx/pfxobjects.h"
#include "resources.h"

class ParticleFx;
class VisualObjects;

class PfxBucket {
  public:
    using Vertex = Resources::Vertex;

    PfxBucket(const ParticleFx &decl, PfxObjects& parent, const SceneGlobals& scene, VisualObjects& visual);
    ~PfxBucket();

    enum AllocState: uint8_t {
      S_Free,
      S_Fade,
      S_Inactive,
      S_Active,
      };

    struct ImplEmitter final {
      AllocState    st           = S_Free;
      size_t        block        = size_t(-1);

      Tempest::Vec3 pos          = {};
      Tempest::Vec3 direction[3] = {{1,0,0}, {0,1,0}, {0,0,1}};
      bool          isLoop       = false;

      const Npc*    targetNpc    = nullptr;

      const PfxEmitterMesh* mesh = nullptr;
      const Pose*           pose = nullptr;

      uint64_t      waitforNext = 0;

      // part of the wind of the weather that reaches the emitter, where that was looked up; negative: not yet
      float         windExposure = -1;
      Tempest::Vec3 windAt       = {};
      std::unique_ptr<PfxEmitter> next;
      // part of the sprites that is drawn, the rest of the flame is RealFire's
      float         share = 1;
      };

    struct PfxState {
      Tempest::Vec3 pos;
      uint32_t      color  = 0;
      Tempest::Vec3 size;
      uint32_t      bits0  = 0;
      Tempest::Vec3 dir;
      uint32_t      colorB = 0;
      };

    const ParticleFx&           decl;
    PfxObjects&                 parent;

    bool                        isEmpty() const;

    void                        preFrameUpdate(const SceneGlobals& scene, uint8_t fId);
    void                        drawGBuffer    (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals &scene, uint8_t fId);
    void                        drawShadow     (Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals &scene, uint8_t fId, int layer);
    void                        drawTranslucent(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals &scene, uint8_t fId);

    size_t                      allocEmitter();
    void                        freeEmitter(size_t& id);

    ImplEmitter&                get(size_t id) { return impl[id]; }
    void                        tick(uint64_t dt, const Tempest::Vec3& viewPos);
    void                        buildSsbo();

    // see PfxObjects::hotEmitters
    void                        hotEmitters(const Tempest::Vec3& camera, float maxDist, std::vector<PfxObjects::Hot>& out) const;

    // see PfxObjects::flames
    void                        flames(const Tempest::Vec3& camera, float maxDist, std::vector<PfxObjects::Flame>& out);
    void                        setFlameShare(size_t emitter, float share);
    void                        resetFlameShares();

  private:
    enum UboLinkpackage : uint8_t {
      L_Scene    = 0,
      L_Payload  = 1,
      L_Instance = 2,
      L_Pfx      = L_Instance,
      L_Bucket   = 3,
      L_Ibo      = 4,
      L_Vbo      = 5,
      L_Diffuse  = 6,
      L_Sampler  = 7,
      L_Shadow0  = 8,
      L_Shadow1  = 9,
      L_MorphId  = 10,
      L_Morph    = 11,
      L_SceneClr = 12,
      L_GDepth   = 13,
      };

    struct Block final {
      bool          allocated = false;
      uint64_t      timeTotal = 0;

      size_t        offset    = 0;
      size_t        count     = 0;

      Tempest::Vec3 pos       = {};
      float         wind      = 0; // cm per ms the air moves along +z
      float         share     = 1; // of ImplEmitter
      };

    struct Trail final {
      Tempest::Vec3 pos;
      uint64_t      time = 0;
      };

    struct ParState final {
      uint16_t      life=0, maxLife=1;
      Tempest::Vec3 pos, dir;
      float         drift = 0; // speed the wind has given it, along +z

      std::vector<Trail> trail;

      float         lifeTime() const;
      };

    struct Draw {
      const Tempest::RenderPipeline* pMain   = nullptr;
      const Tempest::RenderPipeline* pShadow = nullptr;

      Tempest::StorageBuffer         pfxGpu;
      uint64_t                       timeShift = 0;

      bool                           isEmpty() const;
      };

    void                        drawCommon(Tempest::Encoder<Tempest::CommandBuffer>& cmd, const SceneGlobals &scene, const Draw& itm,
                                           SceneGlobals::VisCamera view, Material::AlphaFunc func, bool trl);

    void                        tickEmit(Block& p, ImplEmitter& emitter, uint64_t emited);
    bool                        shrink();

    size_t                      allocBlock();
    void                        freeBlock(size_t& s);

    static float                randf();
    static float                randf(float base, float var);

    Block&                      getBlock(ImplEmitter& emitter);
    Block&                      getBlock(PfxEmitter&  emitter);

    void                        init     (Block& block, ImplEmitter& emitter, size_t particle);
    void                        finalize (size_t particle);
    void                        tick     (Block& sys, ImplEmitter& emitter, size_t particle, uint64_t dt);
    void                        tickTrail(ParState& ps, ImplEmitter& emitter, uint64_t dt);

    void                        classify(std::string_view name);
    void                        classifyFlame(std::string_view name);
    void                        tickWind(Block& p, ImplEmitter& emitter, float storm, float gustPhase);
    void                        implTickCommon(uint64_t dt, const Tempest::Vec3& viewPos);
    void                        implTickDecals(uint64_t dt, const Tempest::Vec3& viewPos);

    void                        buildSsboTrails();
    void                        buildBilboard(PfxState& v, const Block& p, const ParState& ps, const uint32_t color,
                                              float szX, float szY, float szZ);
    void                        buildTrailSegment(PfxState& v, const Trail& a, const Trail& b, float maxT);
    uint32_t                    mkTrailColor(float clA) const;

    VisualObjects&              visual;

    Draw                        item  [Resources::MaxFramesInFlight];
    std::vector<PfxState>       pfxCpu;

    Draw                        itemTrl[Resources::MaxFramesInFlight];
    std::vector<PfxState>       trlCpu;

    // Flames, smoke and sparks drift with the wind of the weather: 1 for fires, less for what spells leave, 0 else
    float                       windShare  = 0;
    // Hot air over its flames (HeatHaze), by the size of the flame: 0 for none, also for smoke and sparks
    float                       heatPower  = 0;
    // Flame that RealFire can draw: what it is and its size
    PfxObjects::FlameKind       flameKind   = PfxObjects::FlameKind::None;
    float                       flameRadius = 0;
    float                       flameHeight = 0;
    uint64_t                    maxTrlTime = 0;
    size_t                      blockSize = 0;

    std::vector<ParState>       particles;
    std::vector<ImplEmitter>    impl;
    std::vector<Block>          block;
    bool                        forceUpdate[Resources::MaxFramesInFlight] = {};

    static std::mt19937         rndEngine;

    friend class PfxEmitter;
  };

