#pragma once

#include "game/followtrail.h"
#include "game/traderpurse.h"
#include "graphics/mesh/pose.h"
#include "graphics/mesh/animation.h"
#include "graphics/meshobjects.h"
#include "graphics/mdlvisual.h"
#include "game/gametime.h"
#include "game/movealgo.h"
#include "game/inventory.h"
#include "game/visibility.h"
#include "game/fightalgo.h"
#include "game/gamescript.h"
#include "physics/dynamicworld.h"
#include "world/aiqueue.h"
#include "world/fplock.h"
#include "world/objects/sound.h"
#include "world/waypath.h"

#include <cstdint>
#include <utility>
#include <optional>
#include <string>

#include <zenkit/addon/daedalus.hh>

class Interactive;
class WayPoint;

class Barter;

class Npc final {
  public:
    using JumpStatus = MoveAlgo::JumpStatus;

    enum GoToHint : uint8_t {
      GT_No,
      GT_Way,
      GT_NextFp,
      GT_Enemy,
      GT_Item,
      GT_Point,
      GT_EnemyG, //deprecated
      GT_Flee,
      };

    enum HitSound : uint8_t {
      HS_NoSound = 0,
      HS_Dead    = 1
      };

    enum CastState : uint8_t {
      CS_NoCast      = 0,
      CS_Finalize    = 1,

      CS_Invest_0    = 16,
      CS_Invest_1    = 17,
      CS_Invest_2    = 18,
      CS_Invest_3    = 19,
      CS_Invest_4    = 20,
      CS_Invest_5    = 21,
      CS_Invest_6    = 22,
      CS_Invest_Last = 31,

      CS_Cast_0      = 32,
      CS_Cast_1      = 33,
      CS_Cast_2      = 34,
      CS_Cast_3      = 35,
      CS_Cast_Last   = 47,

      CS_Emit_0      = 48,
      CS_Emit_Last   = 63,
      };

    enum BeginCastResult : uint8_t {
      BC_No,
      BC_NoMana,
      BC_Cast,
      BC_Invest,
      };

    using Anim = AnimationSolver::Anim;

    Npc(World &owner, size_t instance, std::string_view waypoint, NpcProcessPolicy aiPolicy = NpcProcessPolicy::AiNormal);
    Npc(const Npc&)=delete;
    ~Npc();

    void       save(Serialize& fout, size_t id, std::string_view directory);
    void       load(Serialize& fout, size_t id, std::string_view directory);
    void       postValidate();

    void       drawVobBox(DbgPainter& p) const;
    void       drawVobRay(DbgPainter& p, const Npc& npc) const;

    bool       setPosition (float x,float y,float z);
    bool       setPosition (const Tempest::Vec3& pos);
    void       setDirection(const Tempest::Vec3& pos);
    void       setDirection(float rotation);
    void       setDirectionY(float rotation);
    void       setRunAngle  (float angle);

    auto       transform()  const -> Tempest::Matrix4x4;
    auto       position()   const -> Tempest::Vec3;
    auto       cameraBone(bool isFirstPerson = false) const -> Tempest::Vec3;
    auto       cameraMatrix(bool isFirstPerson = false) const -> Tempest::Matrix4x4;
    float      rotation() const;
    float      rotationRad() const;
    float      rotationY() const;
    float      rotationYRad() const;
    float      runAngle() const { return runAng; }
    float      fatness() const { return bdFatness; }
    Bounds     bounds() const;
    auto       bBox() const -> const Tempest::Vec3*;
    auto       bBoxCol() const -> const Tempest::Vec3*;

    void       stopDlgAnim();
    /// the hands stop talking, the mouth goes on
    void       stopDlgGestures();
    void       clearSpeed();
    void       placeAt(const Tempest::Vec3& pos);
    void       stopFall();
    void       rescueFromVoid();
    bool       isPursuitOutOfRange(const Npc& to) const;
    void       endFarPursuit();
    auto       drawTrouble() const -> const char*;
    void       logDrawTrouble();
    bool       resetPositionToTA(bool timeSkip);

    void       setProcessPolicy(NpcProcessPolicy t);
    auto       processPolicy() const -> NpcProcessPolicy { return aiPolicy; }
    void       setPoseInterval(uint64_t ms) { visual.setPoseInterval(ms); }
    // World streaming: a far character is ticked every few frames, with the time since its last tick.
    // False while it is held back
    static constexpr uint64_t SlowTickMs = 66;
    bool       gatherTick(uint64_t& dt, bool hold) {
      tickDebt += dt;
      if(hold && tickDebt<4*SlowTickMs)
        return false;
      dt = std::exchange(tickDebt,0);
      return true;
      }

    bool       isPlayer() const;

    struct AnimLayer {
      std::string name;
      uint32_t    elapsed = 0;
      uint8_t     comb    = 0;
      uint32_t    bs      = 0;
      };
    std::vector<AnimLayer> animationLayers() const;
    void       debugUnconscious(bool on);
    /// oCNpc::DropUnconscious as the script of a mod calls it
    void       dropUnconscious(Npc* attacker);
    void       setWalkMode(WalkBit m);
    WalkBit    baseWalkMode() const { return wlkMode; }
    void       setWalkOverride(std::optional<bool> walk) { walkOverride = walk; }
    void       setWalkStopChasm(bool enabled) { walkStopChasmEnabled = enabled; }
    bool       walkStopChasm() const { return walkStopChasmEnabled; }
    MdlVisual& mdlVisual() { return visual; }
    WalkBit    walkMode() const;
    void       tick(uint64_t dt);
    void       tickAnimationTags();
    void       tickRandomAni();
    bool       startClimb(JumpStatus jump);

    auto       world() -> World&;

    auto       centerPosition() const -> Tempest::Vec3;
    auto       collosionCenter() const -> Tempest::Vec3;
    Npc*       lookAtTarget() const;
    auto       portalName() -> std::string_view;
    auto       formerPortalName() -> std::string_view;

    float      qDistTo(const Tempest::Vec3 pos) const;
    float      qDistTo(const WayPoint* p) const;
    float      qDistTo(const Npc& p) const;
    float      qDistTo(const Interactive& p) const;
    float      qDistTo(const Item& p) const;
    auto       fightDistanceTo(const Npc& npc) const -> Tempest::Vec3;

    void       updateAnimation(uint64_t dt, bool force = false);
    struct Presentation {
      float dist   = 0;     // to the camera, cm
      bool  smooth = false;
      bool  footIk = false;
      bool  lean   = false;
      bool  look   = false;
      // those who speak right now, and the hero
      const std::vector<const Npc*>* speakers = nullptr;
      const Npc*                     hero     = nullptr;
      };
    bool       isSpeaking() const;
    void       updatePresentation(uint64_t dt, const Presentation& pr);
    void       updateTransform();

    std::string_view displayName() const;
    auto       displayPosition() const -> Tempest::Vec3;
    void       setVisual    (std::string_view visual);
    void       setVisual    (const Skeleton*  visual);
    bool       hasOverlay   (std::string_view sk) const;
    bool       hasOverlay   (const Skeleton*  sk) const;
    void       addOverlay   (std::string_view sk, uint64_t time);
    void       addOverlay   (const Skeleton*  sk, uint64_t time);
    void       delOverlay   (std::string_view sk);
    void       delOverlay   (const Skeleton*  sk);

    bool       toggleTorch();
    void       setTorch(bool use);
    // the hero was told by script to walk off by the one he talks to: who is not to address him again on the way
    bool       leavesInPeace(Npc& animal); // [PATCHES] npcPeaceRadius
    void       noteSentAway();
    bool       hasSentAway(const Npc& pl);
    bool       isUsingTorch() const;
    uint64_t   busyHandsAt = 0; // tick at which the hands were last full, for the torch of the night
    // [PATCHES] npcTorchRadius: a torch for the night, only to be seen: none in the pack, none dropped or saved
    void       setNightTorch(bool use);
    void       setTorchShadowless(bool s) { visual.setTorchShadowless(s); visual.setMageLightShadowless(s); }
    // or the light in the hand which a mage or paladin has in its place ([PATCHES] mageLight)
    bool       isUsingNightTorch() const { return (nightTorch && isUsingTorch()) || visual.hasMageHandLight(); }
    // [PATCHES] mageLight: the light for a fight in the dark goes with the fight
    bool       hasMageFightLight() const { return visual.hasMageFightLight(); }
    void       tickMageLight();
    bool       isCastingMageLight() const { return mageCast!=MageCast::None; }

    void       setVisualBody (int32_t headTexNr, int32_t teethTexNr,
                              int32_t bodyVer, int32_t bodyColor,
                              std::string_view body, std::string_view head);
    void       updateArmor   ();
    void       setSword      (MeshObjects::Mesh&& sword);
    void       setRangedWeapon(MeshObjects::Mesh&& bow);
    void       setShield     (MeshObjects::Mesh&& shield);
    void       setMagicWeapon(Effect&& spell);
    void       setSlotItem   (MeshObjects::Mesh&& itm, std::string_view slot);
    void       setStateItem  (MeshObjects::Mesh&& itm, std::string_view slot);
    void       setAmmoItem   (MeshObjects::Mesh&& itm, std::string_view slot);
    void       setAmmoGlow   (const zenkit::IItem& item);
    void       clearSlotItem (std::string_view slot);
    void       setDecor      (MeshObjects::Mesh&& itm, std::string_view slot);
    void       clearDecor    (std::string_view slot);
    /// a thing that a script puts into the hand and that does not belong to the inventory (oCNpc::PutInSlot)
    void       setProp       (std::string_view slot, std::string_view visual);
    void       clearProp     (std::string_view slot);
    void       clearProps    ();
    void       setPhysic     (DynamicWorld::NpcItem&& item);
    void       setFatness    (float f);
    void       setScale      (float x,float y,float z);

    bool       setAnim(Anim a);
    /// [PATCHES] walkToUse, see MoveAlgo::canWalkToUse
    bool       canWalkToUse(const Tempest::Vec3& from, const Tempest::Vec3& to) const { return mvAlgo.canWalkToUse(from,to); }
    bool       canStepToUse(const Tempest::Vec3& to) const { return mvAlgo.canStepToUse(to); }
    auto       setAnimAngGet(Anim a) -> const Animation::Sequence*;
    auto       setAnimAngGet(Anim a, uint8_t comb) -> const Animation::Sequence*;
    void       setAnimRotate(int rot);
    bool       setAnimItem(std::string_view scheme, int state);
    void       stopAnim(std::string_view ani);
    void       startFaceAnim(std::string_view anim, float intensity, uint64_t duration);
    bool       stopItemStateAnim();
    bool       hasAnim(std::string_view scheme) const;
    bool       hasAnim(Anim a) const;
    bool       hasSwimAnimations() const;
    bool       isFinishingMove() const;

    auto       animMoveSpeed(uint64_t dt) const -> Tempest::Vec3;

    bool       isJumpAnim() const;
    bool       isFlyAnim() const;
    /// a script drives the character with commands of the queue (the cutscenes of the mods): the player does not control him. A queue
    /// that does not move for a minute does not hold him.
    bool       isScriptDriven();
    /// a jump of a cutscene of a mod (T_CUTSCENEJUMP_START): the character goes off the edge, the careful walk does not stop him
    bool       isCutsceneJump() const;
    bool       isFalling() const;
    bool       isFallingDeep() const;
    bool       isSlide() const;
    bool       isInAir() const;
    bool       isJump() const;
    bool       isJumpUp() const;
    bool       isStanding() const;
    bool       isSwim() const;
    bool       isInWater() const;
    bool       isDive() const;
    bool       isHeaderDive() const;
    bool       isCasting() const;

    void       setTalentSkill(Talent t,int32_t lvl);
    int32_t    talentSkill(Talent t) const;

    void       invalidateTalentOverlays(Talent t);
    void       invalidateTalentOverlays();

    void       setTalentValue(Talent t,int32_t lvl);
    int32_t    talentValue(Talent t) const;
    int32_t    hitChance(Talent t) const;

    void       setRefuseTalk(uint64_t milis);
    bool       isRefuseTalk() const;

    int32_t    mageCycle() const;
    bool       canSneak() const;
    int32_t    attribute (Attribute a) const;
    bool       changeAttribute(Attribute a, int32_t val);
    void       changeHitpoints(int32_t val, bool allowUnconscious = false);
    int32_t    protection(Protection p) const;
    void       changeProtection(Protection p, int32_t val);

    uint32_t   instanceSymbol() const;
    // the symbol dialog knowledge is stored under: stays the own one while transformed into a creature
    uint32_t   infoSymbol() const;
    uint32_t   guild() const;
    bool       isMonster() const;
    bool       isHuman() const;
    void       setTrueGuild(int32_t g);
    int32_t    trueGuild() const;
    int32_t    magicCyrcle() const;
    int32_t    level() const;
    int32_t    experience() const;
    int32_t    experienceNext() const;
    int32_t    learningPoints() const;
    int32_t    diveTime() const;
    int32_t    diveTimeLimit() const;
    void       setDiveBreath(int32_t limit, int32_t remaining);

    void      setAttitude(Attitude att);
    Attitude  attitude() const { return permAttitude; }

    bool      isFriend() const;

    void      setTempAttitude(Attitude att);
    Attitude  tempAttitude() const { return tmpAttitude; }

    void      startDialog(Npc& other);
    bool      startState(ScriptFn id, std::string_view wp);
    bool      startState(ScriptFn id, std::string_view wp, gtime endTime, bool noFinalize);
    void      clearState(bool noFinalize);
    BodyState bodyState() const;
    BodyState bodyStateMasked() const;
    bool      hasState(BodyState s) const;
    bool      hasStateFlag(BodyState flg) const;

    void      setToFightMode(const size_t item);
    void      setToFistMode();

    void      aiPush(AiQueue::AiAction&& a);
    void      aiWaitTillEnd(Npc& other);
    // the hero who is sent somewhere by a script walks off when his partner of the talk has finished what was queued
    void      aiWaitForTalk();
    void      resumeAiRoutine();

    bool      canSwitchWeapon() const;
    bool      closeWeapon(bool noAnim);
    bool      startWeaponAnim(WeaponState st);
    bool      drawWeaponFist();
    bool      drawWeaponMelee();
    bool      drawWeaponBow();
    bool      drawMage(uint8_t slot);
    bool      drawSpell(int32_t spell);
    auto      weaponState() const -> WeaponState;

    bool      canFinish(Npc &oth);
    void      fistShoot();
    bool      blockFist();
    bool      finishingMove();
    void      swingSword();
    bool      swingSwordL();
    bool      swingSwordR();
    bool      blockSword();
    // Milliseconds until a swing forward (0), left (-1) or right (1) is taken, see Pose::attackWait
    uint64_t  attackWait(int side, bool& inChain);
    auto      beginCastSpell() -> BeginCastResult;
    void      endCastSpell(bool playerCtrl = false);
    void      setActiveSpellInfo(int32_t info);
    int32_t   activeSpellLevel() const;
    bool      aimBow(const Interactive* focus = nullptr);
    bool      shootBow(Interactive* focOverride = nullptr);
    /// Diagnostic counter of projectiles actually created; resets on load.
    uint32_t  rangedShotCount() const { return rangedProjectiles; }
    bool      hasAmmunition() const;

    bool      isEnemy(const Npc& other) const;
    bool      isDead() const;
    bool      isAtDeadPoint() const;
    // kept out of the story at the dead point, waiting for his part or written off: no torch and no fire is for him
    bool       isParked() const;
    bool      isLie() const;
    bool      isUnconscious() const;
    bool      isDown() const;
    bool      isAttack() const;
    bool      isTalk() const;

    bool      isAttackAnim() const;
    bool      isPrehit() const;
    bool      isImmortal() const;

    void      setPerceptionTime   (uint64_t time);
    void      setPerceptionEnable (PercType t, size_t fn);
    void      setPerceptionDisable(PercType t);

    bool      perceptionProcess(Npc& pl);
    bool      perceptionProcess(Npc& pl, Npc *victim, float quadDist, PercType perc);
    bool      hasPerc(PercType perc) const;
    uint64_t  percNextTime() const;

    auto      interactive() const -> Interactive* { return currentInteract; }
    bool      setInteraction(Interactive* id, bool quick=false);
    void      quitInteraction();
    bool      meansIt(Npc& other);
    void      tickFoodInHand(uint64_t dt);
    float     modelTimeScale() const;
    void      processDefInvTorch();

    auto      detectedMob() const -> Interactive*;
    void      setDetectedMob(Interactive* id);

    bool      isInState  (ScriptFn stateFn) const;
    /// the state is running or waits in the queue
    bool      isInStateOrQueued(ScriptFn stateFn) const;
    bool      isInRoutine(ScriptFn stateFn) const;
    bool      wasInState (ScriptFn stateFn) const;
    uint64_t  stateTime() const;
    void      setStateTime(int64_t time);

    void      addRoutine(gtime s, gtime e, uint32_t callback, std::string_view point);
    void      excRoutine(size_t callback);
    void      multSpeed(float s);

    bool      testMove(const Tempest::Vec3& pos);
    /// could the body step from `from` to `pos`; the character stays where it is
    bool      testMove(const Tempest::Vec3& pos, const Tempest::Vec3& from);
    float     bodyRadius() const { return physic.bodyRadius(); }
    /// no room for a step forward (Npc_IsWayBlocked)
    bool      isWayBlocked();
    bool      tryMove(const Tempest::Vec3& dp);
    bool      tryMove     (const Tempest::Vec3& dp, DynamicWorld::CollisionTest& out);
    bool      tryTranslate(const Tempest::Vec3& to);
    bool      tryTranslate(const Tempest::Vec3&         to,
                           DynamicWorld::CollisionTest& out);

    JumpStatus tryJump();
    bool       ledgeBeyondFace(const Tempest::Vec3& pos0, const Tempest::Vec3& fwd, float probeY, float minY, float& len, float& height);
    JumpStatus implTryJump(const Tempest::Vec3& pos0, bool& overhang);
    bool       isWalledIn(float dist);
    bool      hasCollision() const { return physic.hasCollision(); }

    void      startDive();
    void      transformBack();
    bool      isTransformed() const { return transformSpl!=nullptr; }

    auto      dialogChoices(Npc &player, const std::vector<uint32_t> &except, bool includeImp) -> std::vector<GameScript::DlgChoice>;

    zenkit::INpc&                        handle() { return *hnpc; }
    const std::shared_ptr<zenkit::INpc>& handlePtr() const { return hnpc; }

    auto      inventory() const -> const Inventory& { return invent; }
    size_t    itemCount  (size_t id) const;
    Item*     activeWeapon();
    Item*     getItem    (size_t id);
    Item*     addItem    (size_t id, size_t amount);
    Item*     addItem    (std::unique_ptr<Item>&& i);
    Item*     takeItem   (Item& i, bool animate = true);
    void      onWldItemRemoved(const Item& itm);
    void      delItem    (size_t id, uint32_t amount);
    // food and potions, without the animation in the world (Inventory::consume)
    bool      consumeItem(size_t item) { return invent.consume(item,*this); }
    void      useItem    (size_t item);
    void      useItem    (size_t item, uint8_t slotHint, bool force);
    void      equipItem  (size_t item);
    void      equipBestWeapon(ItmFlags category);
    void      setCurrentItem(size_t item);
    void      unequipItem(size_t item);
    void      addItem    (size_t id, Interactive& chest, size_t count=1);
    void      addItem    (size_t id, Npc& from,          size_t count=1);
    void      moveItem   (size_t id, Interactive& to,    size_t count=1);
    void      sellItem   (size_t id, Npc& to,            size_t count=1);
    void      buyItem    (size_t id, Npc& from,          size_t count=1);
    // [PATCHES] barterTrade: carries out a confirmed exchange. False if the offers do not add up (nothing happens then)
    // With "limited" the trader pays no more change than his purse holds, and the hero's money goes into it
    bool      barter     (Npc& trader, const Barter& offer, bool limited);
    // [PATCHES] traderPurse: fills the till at the first visit and in a new chapter
    void      openPurse();
    int64_t   purseValue() const { return purse.available(int64_t(invent.goldCount())); }
    void      dropItem   (size_t id,                     size_t count=1);
    Item*     itemInSlot (std::string_view slot);
    bool      dropFromSlot(std::string_view slot);
    bool      isSpellActive(int32_t spell) const;
    const std::shared_ptr<zenkit::IItem>& torchItem() const;
    void      clearInventory();
    void      notifyItemTaken(Item* it);
    Item*     currentArmor();
    Item*     currentMeleeWeapon();
    Item*     currentRangedWeapon();
    Item*     currentShield();
    auto      mapWeaponBone() const -> Tempest::Vec3;
    auto      mapHeadBone() const -> Tempest::Vec3;
    auto      mapBone(std::string_view bone) const -> Tempest::Vec3;
    auto      mapBoneAt(size_t id) const -> Tempest::Vec3 { return visual.mapBone(id); }
    auto      visualSkeleton() const -> const Skeleton* { return visual.visualSkeleton(); }
    void      shadowCapsules(std::vector<Tempest::Vec4>& out) const { visual.shadowCapsules(out); }

    bool      turnTo  (float dx, float dz, bool noAnim, uint64_t dt);
    bool      rotateTo(float dx, float dz, float speed, AnimationSolver::TurnType anim, uint64_t dt);
    bool      whirlTo(float dx, float dz, float step, uint64_t dt);
    bool      isRotationAllowed() const;
    auto      playAnimByName(std::string_view name, BodyState bs) -> const Animation::Sequence*;

    /// Mdl_ApplyRandomAni / Mdl_ApplyRandomAniFreq: while the animation `base` plays, one of its random animations
    /// is started from time to time (the average distance is `seconds`); they have to lead back to `base`.
    void      setRandomAni(std::string_view base, std::string_view ani);
    void      setRandomAniFreq(std::string_view base, float seconds);

    bool      checkGoToNpcdistance(const Npc& other);

    bool      isAiQueueEmpty() const;
    bool      isAiQueueTalkOnly() const { return aiQueue.isTalkOnly(); }
    bool      isAiBusy() const;
    std::string debugAiQueue() const;
    /// The developer tool of the dialogs: the commands of the queue go through at once, without the waiting. The functions of the scripts
    /// that the queue calls (AI_Function) are called, the lines and the animations are checked.
    struct DrainReport final {
      int                      outputs = 0;
      int                      actions = 0;
      std::vector<std::string> issues;
      };
    void        debugDrainQueue(DrainReport& rep, int maxActions = 600);
    void      setOutputPipe(AiOuputPipe* p) { outputPipe = p; }
    bool      haveOutputPipe(const AiOuputPipe* p) const { return outputPipe==p; }
    void      clearAiQueue();

    auto      currentWayPoint() const -> const WayPoint* { return currentFp; }
    auto      currentTaPoint() const -> const WayPoint*;
    void      attachToPoint(const WayPoint* p);
    GoToHint  moveHint() const { return go2.flag; }
    // on board of a ship (OG_ShipPut): does not walk off, whatever its day says
    void      setHeld(bool h);
    bool      isHeld() const { return held; }
    // on the way to this point (OG_GroupMarch)
    bool      isWalkingTo(const WayPoint& to) const { return go2.flag==GoToHint::GT_Way && (go2.wp==&to || wayPath.last()==&to); }
    void      clearGoTo();
    void      stopWalking();

    bool      canSeeNpc(const Npc& oth, bool freeLos) const;
    bool      canSeeItem(const Item& it, bool freeLos) const;
    bool      canSeeSource() const;
    bool      canRayHitPoint(const Tempest::Vec3 pos, bool freeLos = true, float extRange=0.f) const;
    bool      canRayHitPoint(const Tempest::Vec3 pos, float angOverride, float extRange=0.f) const;
    bool      canRayHitPoint(const Tempest::Vec3 self, const Tempest::Vec3 pos, float angOverride, float extRange=0.f) const;

    auto      canSenseNpc(const Npc& oth, bool freeLos, float extRange=0.f) const -> SensesBit;
    // [PATCHES] darkSight, for noticing enemies and thieves only: canSenseNpc without sight where the dark hides
    auto      canDetectNpc(const Npc& oth, bool freeLos) const -> SensesBit;
    bool      visibleInDark(const Npc& oth) const;
    // the light on this character, looked up a few times a second
    float     lightExposure() const;
    // [PATCHES] fireDamage, not saved: next hit, next cry, end of the flames on the body (0: none)
    uint64_t  burnNext  = 0;
    uint64_t  burnShout = 0;
    uint64_t  burnUntil = 0;
    auto      eyes() const -> Visibility::Eyes;
    auto      canSenseNpc(const Tempest::Vec3 pos, bool freeLos, bool isNoisy, float extRange=0.f) const -> SensesBit;

    void      setTarget(Npc* t);
    Npc*      target() const;

    void      clearNearestEnemy();
    int32_t   lastHitSpellId() const { return lastHitSpell; }

    void      setOther(Npc* ot);
    void      setVictim(Npc* ot);

    bool      haveOutput() const;
    void      setOutputSound(Sound&& s) { outputSound = std::move(s); }
    /// cuts the line spoken outside of a dialog window, and the wait of the queue for it
    void      breakOffSpeech();
    void      setAiOutputBarrier(uint64_t dt, bool overlay);

    bool      doAttack(Anim anim, BodyState bs);
    void      commitSpell();
    void      takeDamage(Npc& other, const Bullet* b);
    void      takeDamage(Npc& other, const Bullet* b, const VisualFx* vfx, int32_t splId);
    bool      isTargetableBySpell(TargetType t) const;

    void      emitSoundEffect(std::string_view sound, float range, bool freeSlot);
    void      emitSoundGround(std::string_view sound, float range, bool freeSlot);
    // back on the ground after a jump or a fall: heard on graupel, snow, puddles and soaked earth only
    void      emitSoundLanding();
    void      emitSoundSVM   (std::string_view sound);

    void      startEffect(Npc& to, const VisualFx& vfx);
    void      stopEffect (const VisualFx& vfx);
    void      runEffect  (Effect&& e);

  private:
    // the sound of a step on what the weather left, or on the snow of the level; false: the usual one is wanted
    bool      emitWeatherStep(std::string_view event, float range, bool freeSlot, float volume);
    struct Routine final {
      gtime            start;
      gtime            end;
      ScriptFn         callback;
      const WayPoint*  point = nullptr;
      std::string      fallbackName;

      std::string_view wayPointName() const;
      };

    enum TransformBit : uint8_t {
      TR_Pos  =1,
      TR_Rot  =1<<1,
      TR_Scale=1<<2,
      };

    struct AiState final {
      ScriptFn funcIni;
      ScriptFn funcLoop;
      ScriptFn funcEnd;
      uint64_t sTime   =0;
      gtime    eTime   =gtime::endOfTime();
      bool     started =false;
      uint64_t loopNextTime=0;
      const char* hint="";
      };

    struct Perc final {
      ScriptFn func;
      };

    struct GoTo final {
      GoToHint         flag = GoToHint::GT_No;
      Npc*             npc  = nullptr;
      const WayPoint*  wp   = nullptr;
      Tempest::Vec3    pos  = {};
      const WayPoint*  via  = nullptr; // on the way to `npc`: the way point to walk to first, from Npc::wayPath
      Tempest::Vec3    crumb     = {};    // or a point of the trail of `npc`, if hasCrumb
      bool             hasCrumb  = false;

      void             save(Serialize& fout) const;
      void             load(Serialize&  fin);
      Tempest::Vec3    target() const;
      bool             isClose(const Npc& self, float dist) const;

      bool             empty() const;
      void             clear();
      void             set(Npc* to, GoToHint hnt = GoToHint::GT_Way);
      void             set(const WayPoint* to, GoToHint hnt = GoToHint::GT_Way);
      void             set(const Item* to);
      void             set(const Tempest::Vec3& to);
      void             setFlee();
      };

    void      updateWeaponSkeleton();
    void      tickTimedEvt(Animation::EvCount &ev);
    void      tickRegen(int32_t& v,const int32_t max,const int32_t chg, const uint64_t dt);
    void      setViewPosition(const Tempest::Vec3& pos);
    bool      tickCast(uint64_t dt);

    int       aiOutputOrderId() const;
    bool      performOutput(const AiQueue::AiAction &ai);

    auto      currentRoutine(bool assertWp = false) const -> const Routine&;
    gtime     endTime(const Routine& r) const;

    bool      implPointAt(const Tempest::Vec3& to);
    bool      implLookAtWp(uint64_t dt);
    bool      implLookAtNpc(uint64_t dt);
    auto      attention(const Presentation& pr) const -> const Npc*;
    bool      implLookAt (float dx, float dy, float dz, uint64_t dt);
    bool      implTurnAway(const Npc& oth, uint64_t dt);
    bool      implTurnToFai(const Npc& oth, uint64_t dt);
    bool      implTurnTo (const Npc& oth, uint64_t dt);
    bool      implTurnTo (const Npc& oth, AnimationSolver::TurnType anim, uint64_t dt);
    bool      implTurnTo (const WayPoint* wp, AnimationSolver::TurnType anim, uint64_t dt);
    bool      implTurnTo (float dx, float dz, AnimationSolver::TurnType anim, uint64_t dt);
    bool      implWhirlTo(const Npc& oth, uint64_t dt);
    void      implCutCorners();
    void      implSkipUnseenWalk();
    bool      implFarRoutine();
    void      implWayToNpc(uint64_t dt);
    bool      isWayOpenTo(const Npc& to) const;
    bool      implFollowDirect();
    bool      implCarryUnseen(const Tempest::Vec3& to);
    bool      isSeenByPlayer(const Tempest::Vec3& feet) const;
    bool      implGoTo   (uint64_t dt);
    bool      implGoTo   (uint64_t dt, float destDist);
    bool      implAttack (uint64_t dt);
    bool      implAiTick (uint64_t dt);
    void      implAiWait (uint64_t dt);
    void      implAniWait(uint64_t dt);
    void      implFaiWait(uint64_t dt);
    void      implSetFightMode(const Animation::EvCount& ev);
    bool      implAiFlee(uint64_t dt);

    bool      setGoToLadder();

    bool      isPlayerEnabledState(const ::AiState& st) const;
    void      tickRoutine();
    bool      isInDailyRoutine() const;
    void      nextAiAction(AiQueue& queue, uint64_t dt);
    void      commitDamage();
    Npc*      updateNearestEnemy();
    Npc*      updateNearestBody();
    void      checkHealth(bool allowUnconscious = false, HitSound sndMask = HS_Dead);
    void      onNoHealth(bool death = true, HitSound sndMask = HS_Dead);
    bool      hasAutoroll() const;
    bool      prepareTurn();
    void      stopWalkAnimation();
    void      takeDamage(Npc& other, const Bullet* b, const CollideMask bMask, int32_t splId, bool isSpell);
    void      takeFallDamage(const Tempest::Vec3& fallSpeed, float fallHeight);

    void      dropTorch(bool burnout = false, bool vanish = false);

    void      saveAiState(Serialize& fout) const;
    void      loadAiState(Serialize& fin);
    void      saveTrState(Serialize& fout) const;
    void      loadTrState(Serialize& fin);

    static float angleDir(float x,float z);

    // where bow and crossbow point, for the pose of the archer; nothing for an archer without a mark
    void      tickAimPose();
    uint8_t   calcAniComb() const;
    uint64_t  perceptionTimeClampt() const;

    bool               isAlignedToGround() const;
    Tempest::Vec3      groundNormal() const;
    Tempest::Matrix4x4 mkPositionMatrix() const;

    World&                         owner;
    // main props
    std::shared_ptr<zenkit::INpc>  hnpc={};
    bool                           held=false; // not saved: ModWorld keeps who is held
    float                          x=0.f;
    float                          y=0.f;
    float                          z=0.f;
    float                          angle    = 0.f;
    float                          sz[3]={1.f,1.f,1.f};

    // visual props
    std::string                    body,head;
    int32_t                        vHead = 0, vTeeth = 0, vColor = 0;
    int32_t                        bdColor = 0;
    float                          bdFatness = 0;
    MdlVisual                      visual;

    // visual props (cache)
    uint8_t                        durtyTranform=0;
    Tempest::Vec3                  lastGroundNormal;
    float                          seaBob = 0;   // height of the wave under a swimmer, drawn only
    float                          strokeLift = 0;

    DynamicWorld::NpcItem          physic;

    WalkBit                        wlkMode                 =WalkBit::WM_Run;
    std::optional<bool>            walkOverride;
    bool                           walkStopChasmEnabled     =true;
    // endless effects of a loaded game, started at the first tick: the world's screen effects are loaded after the characters
    std::vector<std::string>       restoreEffects;
    int32_t                        compatDiveLimit          =-1;
    int32_t                        compatDiveRemaining      =0;

    struct RandomAni {
      std::string              base;                 // upper case name of the animation that the random ones belong to
      std::vector<std::string> list;                 // upper case names
      float                    freq    = 1.f;        // seconds
      std::string              playing;              // the random animation that runs now
      uint64_t                 nextAt  = 0;          // 0: not planned (the base animation does not play)
      };
    std::vector<RandomAni>         randomAni;

    struct Prop {
      std::string slot;
      std::string visual;
      };
    std::vector<Prop>              props;
    int32_t                        trGuild                 =GIL_NONE;
    int32_t                        talentsSk[TALENT_MAX_G2]={};
    int32_t                        talentsVl[TALENT_MAX_G2]={};
    uint64_t                       refuseTalkMilis         =0;

    // attitude
    Attitude                       permAttitude=ATT_NULL;
    Attitude                       tmpAttitude =ATT_NULL;

    // perception
    uint64_t                       perceptionTime    =0;
    uint64_t                       perceptionNextTime=0;
    Perc                           perception[PERC_Count];

    // inventory
    Inventory                      invent;
    TraderPurse                    purse;
    bool                           invTorch = false;
    bool                           nightTorch = false;
    // [PATCHES] mageLight: cast as the hero would, before the weapon is drawn: spell out, cast, spell away
    enum class MageCast : uint8_t { None, Draw, Cast, PutAway };
    MageCast                       mageCast      = MageCast::None;
    bool                           mageCastAnim  = false; // the animation of the step runs
    bool                           mageCastTried = false; // once a fight
    uint64_t                       mageCastStep  = 0, mageCastTimeout = 0;
    uint64_t                       mageLightUntil = 0, mageFightSeen = 0;
    const VisualFx*                mageLightFx() const;
    std::string_view               mageLightAnim() const;
    bool                           mageLightAllowed();
    bool                           mageCastFirst();
    bool                           tickMageCast(uint64_t dt);
    void                           endMageCast();
    uint64_t                       sentAwayAt  = 0;
    float                          sentAwayFar = 0;
    int32_t                        sparedNpc  = -1; // the friend a blow of the hero passed last, and when
    uint64_t                       sparedAt   = 0;
    uint64_t                       foodIdle = 0; // ms food has been in the hand without being eaten

    // last hit
    Npc*                           lastHit          = nullptr;
    char                           lastHitType      = 'A';
    int32_t                        lastHitSpell     = 0;

    // spell cast
    CastState                      castLevel        = CS_NoCast;
    int32_t                        manaInvested     = 0;
    int32_t                        aiExpectedInvest = 1;
    size_t                         currentSpellCast = size_t(-1);
    uint64_t                       castNextTime     = 0;
    uint64_t                       castFeedbackTime = 0;
    int32_t                        spellInfo        = 0;

    // transform-backshape
    struct TransformBack;
    std::unique_ptr<TransformBack> transformSpl;

    // ai state
    uint64_t                       aniWaitTime=0;
    bool                           inOwnState     = false;   // a function of the own state runs now
    uint64_t                       animRetrySince = 0;   // an animation of the queue that cannot start
    size_t                         aiLockSize = 0;    // the commands of a script that hold the player
    uint64_t                       aiLockTime = 0;
    size_t                         aiWatchSize = 0;   // progress of the queue seen by the characters that wait for it
    uint32_t                       aiWatchSync = 0;
    uint64_t                       aiWatchTime = 0;
    Tempest::Vec3                  jumpFrom = {};
    uint64_t                       jumpUntil = 0;     // the jump of a cutscene lasts until then (ms of the world)     // where a jump of a cutscene started (AI_ForceFall)
    uint8_t                        drawTroubleCount = 0;
    static constexpr float         FarPursuit = 6000.f; // cm, where NpcProcessPolicy::AiFar2 begins
    static constexpr float         FallOutOfWorld = 20000.f; // cm
    uint64_t                       goStuckTime=0;     // how long a walking character has not moved (the scenes of the mods)
    Tempest::Vec3                  goStuckPos = {};
    uint64_t                       cutCornerTime = 0; // next test of a shortcut on the way net
    uint64_t                       skipWalkTime  = 0; // next test whether the way can be skipped unseen
    uint64_t                       unseenSince   = 0; // 0 while the player can see the character
    uint64_t                       farRtnSince   = 0; // on a far walk of the routine since then
    uint64_t                       farRtnLast    = 0; // last tick of that walk
    bool                           cutTaken      = false; // a shortcut was taken on the current way
    uint64_t                       cutOffUntil   = 0;     // no shortcuts after one that led nowhere
    struct {                                              // walk to a character, see implWayToNpc
      const Npc*    to    = nullptr;
      Tempest::Vec3 pos   = {};
      uint64_t      still = 0, worse = 0, check = 0, since = 0;
      float         best  = 0;
      // [PATCHES] followDirect, see implFollowDirect
      Tempest::Vec3 crumb   = {};
      uint64_t      look    = 0, blocked = 0;
      bool          direct  = false, onTrail = false;
      } npcWay;
    FollowTrail                    followTrail; // the hero only
    const WayPoint*                goBestWp   = nullptr; // the way point of a walk, the nearest he has been to it and for how long not nearer
    float                          goBestDist = 0;
    uint64_t                       goBestTime = 0;
    uint64_t                       waitTime=0;
    uint64_t                       faiWaitTime=0;
    uint64_t                       outWaitTime=0;

    uint64_t                       aiOutputBarrier=0;
    Sound                          outputSound;
    uint64_t                       tickDebt=0;
    NpcProcessPolicy               aiPolicy=NpcProcessPolicy::AiNormal;
    AiState                        aiState;
    ScriptFn                       aiPrevState;
    AiQueue                        aiQueue;
    AiQueue                        aiQueueOverlay;
    std::vector<Routine>           routines;

    Interactive*                   currentInteract=nullptr;
    Npc*                           currentOther   =nullptr;
    Npc*                           currentVictim  =nullptr;

    const WayPoint*                currentLookAt=nullptr;
    Npc*                           currentLookAtNpc=nullptr;
    Npc*                           currentTarget  =nullptr;
    // the thing the hero shoots at with the classic controls
    const Interactive*             bowMark        =nullptr;
    Npc*                           nearestEnemy   =nullptr;
    mutable float                  exposure       =1.f;
    mutable uint64_t               exposureAt     =0;
    AiOuputPipe*                   outputPipe     =nullptr;

    Tempest::Vec3                  moveMobCacheKey={};
    Interactive*                   moveMob        =nullptr;

    GoTo                           go2;
    const WayPoint*                currentFp      =nullptr;
    FpLock                         currentFpLock;
    WayPath                        wayPath;

    MoveAlgo                       mvAlgo;
    FightAlgo                      fghAlgo;
    uint64_t                       lastEventTime=0;

    uint32_t                       rangedProjectiles = 0;

    float                          angleY   = 0.f;
    float                          runAng   = 0.f;

    Sound                          sfxWeapon;

  friend class MoveAlgo;
  };
