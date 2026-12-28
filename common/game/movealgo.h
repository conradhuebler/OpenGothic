#pragma once

#include <array>
#include <cstdint>
#include <limits>

#include <zenkit/Material.hh>

#include <Tempest/Point>

#include "physics/dynamicworld.h"
#include "graphics/mesh/animationsolver.h"

class Npc;
class World;
class WayPoint;
class Serialize;

class MoveAlgo final {
  public:
    static const float closeToPointThreshold;
    static const float climbMove;

    MoveAlgo(Npc& unit);

    struct JumpStatus {
      AnimationSolver::Anim anim    = AnimationSolver::Anim::Jump;
      float                 height  = 0;
      bool                  noClimb = false;
      float                 back    = 0; // step back before the take-off, see Npc::tryJump
      float                 reach   = 0; // ledge further ahead than climbMove, see Npc::ledgeBeyondFace
      };

    enum MvFlags {
      NoFlag   = 0,
      FaiMove  = 1,
      WaitMove = 1<<1,
      };

    enum State : uint32_t {
      Run = 0,
      InAir,
      Falling,
      Slide,
      Jump,
      JumpUp,
      ClimbUp,
      InWater,
      Swim,
      Dive,
      };

    static bool isClose(const Npc& npc, const Npc& p, float dist);
    static bool isClose(const Npc& npc, const WayPoint& p);
    static bool isClose(const Npc& npc, const WayPoint& p, float dist);
    static bool isClose(const Npc& npc, const Tempest::Vec3& p, float dist);

    void    load(Serialize& fin);
    void    save(Serialize& fout) const;

    void    tick(uint64_t dt, MvFlags fai=NoFlag);

    void    multSpeed(float s){ mulSpeed=s; }
    void    clearSpeed();
    bool    stopFall();   // the body was put somewhere else: the old fall does not go on there
    float   fallHeight() const; // how far it has fallen, 0 if it does not fall
    bool    accessDamFly(float dx, float dz, char hitType);

    bool    testSlide(const Tempest::Vec3& p, DynamicWorld::CollisionTest& out) const;
    bool    testSlide(const Tempest::Vec3& pos, const Tempest::Vec3& norm, DynamicWorld::CollisionTest& out) const;

    bool    startClimb(JumpStatus ani);
    void    startDive();

    bool    isFalling() const;
    bool    isSlide()   const;
    bool    isInAir()   const;
    bool    isJumpUp()  const;
    bool    isClimb()   const;
    bool    isInWater() const;
    bool    isSwim()    const;
    float   waveSwimFactor(const Tempest::Vec3& dp) const;
    bool    isDive()    const;

    auto    state() const { return flags; }

    zenkit::MaterialGroup groundMaterial() const;
    auto    groundNormal() const -> Tempest::Vec3;

    auto    portalName() -> std::string_view;
    auto    formerPortalName() -> std::string_view;
    int32_t diveTime() const;

    float   waterDepthKnee()  const;
    float   waterDepthChest() const;
    float   falldownHeight()  const;
    bool    canFlyOverWater() const;
    bool    canFallByGravity() const;

    bool    checkLastBounce() const;

    /// May the way point `via` be left out and `to`, the one after it, be walked to straight (see pathshortcut.cpp)
    /// The hero dives head first; the player has no control meanwhile
    bool    isHeaderDive() const { return header!=H_None; }
    bool    headerTilt(float& pitch, float& pivot) const;
    bool    canCutCorner(const WayPoint& via, const WayPoint& to) const;
    /// Walks a straight line in thought (see pathshortcut.cpp)
    bool    testWalk(const Tempest::Vec3& from, const Tempest::Vec3& to, bool body, float& water, Tempest::Vec3& end,
                     bool people = true) const;
    /// May a follower walk straight from where he stands to `to` ([PATCHES] followDirect)
    bool    canFollowTo(const Tempest::Vec3& to) const;
    /// May the hero be walked straight from `from` to `to` without his doing ([PATCHES] walkToUse)
    bool    canWalkToUse(const Tempest::Vec3& from, const Tempest::Vec3& to) const;
    /// The last step up to a place of use, next to furniture: the ground only, collision stops the walker
    bool    canStepToUse(const Tempest::Vec3& to) const;

  private:
    enum Roll : uint8_t {
      R_None,
      R_Moved,
      R_Blocked,
      };

    // head first into deep water, see movealgo.cpp
    enum Header : uint8_t {
      H_None,
      H_Takeoff,
      H_Air,
      H_Water,
      };
    bool    willHitDeepWater(const Animation::Sequence* takeoff, uint64_t at) const;
    bool    startHeaderPose(std::string_view name);
    void    tickHeaderPose();
    void    startHeaderTakeoff(uint64_t dt);
    void    tickHeaderAir(uint64_t dt);
    void    startHeaderGlide(float water);
    void    tickHeader(uint64_t dt);
    void    endHeader();
    void    setHeaderPitch(float a);

    void    tickMobsi (uint64_t dt);
    void    tickClimb (uint64_t dt);
    void    tickJumpup(uint64_t dt);
    bool    implTick  (uint64_t dt, MvFlags fai);
    void    guardVoid ();

    bool    tryMove   (float x, float y, float z);
    bool    tryMove   (float x, float y, float z, DynamicWorld::CollisionTest& out);
    bool    tryMove   (const Tempest::Vec3& dp, DynamicWorld::CollisionTest& out);

    void    setState(State f);
    void    assertStateChange(State f);

    bool    slideDir() const;
    bool    isForward(const Tempest::Vec3& dp) const;
    bool    isBackward(const Tempest::Vec3& dp) const;
    bool    testMoveDirection(const Tempest::Vec3& dp, const Tempest::Vec3& dir) const;
    void    applyRotation(Tempest::Vec3& out, const Tempest::Vec3& in) const;
    void    applyRotation(Tempest::Vec3& out, const Tempest::Vec3& in, float radians) const;
    auto    animMoveSpeed(uint64_t dt) const -> Tempest::Vec3;
    auto    npcMoveSpeed (uint64_t dt, MvFlags moveFlg) -> Tempest::Vec3;
    auto    npcFallSpeed (uint64_t dt) -> Tempest::Vec3;
    auto    go2NpcMoveSpeed (const Tempest::Vec3& dp, const Npc &tg) -> Tempest::Vec3;
    auto    go2WpMoveSpeed  (Tempest::Vec3 dp, const Tempest::Vec3& to) -> Tempest::Vec3;

    bool    canStepTo(const Tempest::Vec3& pos, const Tempest::Vec3& dp, bool rolling) const;
    float   freePart (const Tempest::Vec3& from, const Tempest::Vec3& dp, bool rolling, DynamicWorld::CollisionTest& out,
                      float precision = 0.1f) const;
    auto    rollAlong(Tempest::Vec3& dp, DynamicWorld::CollisionTest& info) const -> Roll;
    bool    isNpcClose(const Tempest::Vec3& dp) const;
    auto    passEdge (const Tempest::Vec3& pos, const Tempest::Vec3& dp, float soft) const -> Tempest::Vec3;
    void    touchMob (const DynamicWorld::CollisionTest& info);
    auto    keepBackFree(const Tempest::Vec3& dp) const -> Tempest::Vec3;
    void    onMoveFailed(const Tempest::Vec3& dp, const DynamicWorld::CollisionTest& info, uint64_t dt);
    void    onGravityFailed(const DynamicWorld::CollisionTest& info, uint64_t dt);

    float   stepHeight()  const;
    bool    isSteepObject(const Tempest::Vec3& pos, const Tempest::Vec3& dp) const;
    bool    hasHeadroom(const Tempest::Vec3& pos, float lift) const;
    float   slideAngle()  const;
    float   slideAngle2() const;

    void    emitWaterSplash(float y);

    void    rayMain  (const Tempest::Vec3& pos) const;
    float   dropRay  (const Tempest::Vec3& pos, bool& hasCol) const;
    float   waterRay (const Tempest::Vec3& pos) const;
    auto    normalRay(const Tempest::Vec3& pos) const -> Tempest::Vec3;

    struct CacheLand : DynamicWorld::RayLandResult {
      float x=0, y=0, z=std::numeric_limits<float>::infinity();
      };
    struct CacheWater : DynamicWorld::RayWaterResult {
      float x=0, y=0, z=std::numeric_limits<float>::infinity();
      };

    struct VelocityEstimate {
      void add(const Tempest::Vec3& dp, float dt);
      void set(const Tempest::Vec3& dp);
      auto resolve() -> Tempest::Vec3;

      Tempest::Vec3 speed = {};
      float         count = 0;
      };

    // where the hero stood last, see guardVoid. Not saved
    struct Rescue {
      const World*                world     = nullptr;
      std::array<Tempest::Vec3,8> safe      = {};
      size_t                      count     = 0;
      uint64_t                    next      = 0;
      uint64_t                    voidSince = 0;
      uint64_t                    last      = 0;
      };

    Npc&                npc;
    Rescue              rescue;
    // the dive into deep water. Not saved
    Header              header      = H_None;
    float               headerPitch = 0;
    uint64_t            headerTime  = 0;
    float               headerFrom  = 0;
    float               headerSpeed = 0;
    Tempest::Vec3       headerDir   = {};
    const Animation::Sequence* takeoffSeq  = nullptr; // of the plain jump
    uint64_t                   takeoffTime = 0;
    uint64_t                   poseUntil   = 0;
    mutable CacheLand   cache;
    mutable CacheWater  cacheW;

    std::string_view    portal;
    std::string_view    formerPortal;
    State               flags = Run;

    float               mulSpeed  = 1.f;
    VelocityEstimate    fall;
    float               fallTop   = 0.f; // highest point of the current fall

    uint64_t            climbStart=0;
    Tempest::Vec3       climbPos0={};
    float               climbHeight=0.f;
    // way forward which a climb over a slanted face adds, spread over the animation. Not saved: climbPos0 has it already
    float               climbReach=0.f, climbSpeed=0.f;
    uint8_t             jmp=0;

    uint64_t            diveStart  = 0;
    uint64_t            lastBounce = 0;

    static const float   gravity;
    static const float   eps;
    static const int32_t flyOverWaterHint;
    static const float   waterPadd;
  };
