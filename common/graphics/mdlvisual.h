#pragma once

#include <Tempest/Matrix4x4>

#include "graphics/itemglow.h"
#include "graphics/mesh/animationsolver.h"
#include "graphics/mesh/posedisplay.h"
#include "game/constants.h"
#include "meshobjects.h"
#include "effect.h"

class Serialize;
class ObjVisual;
class Npc;
class Item;

class MdlVisual final {
  public:
    MdlVisual();
    MdlVisual(const MdlVisual&)=delete;
    MdlVisual(MdlVisual&&) = default;
    MdlVisual& operator = (MdlVisual&&) = default;
    ~MdlVisual();

    void                           save(Serialize& fout, const Npc& npc) const;
    void                           save(Serialize& fout, const Interactive& mob) const;
    void                           load(Serialize& fin,  Npc& npc);
    void                           load(Serialize& fin,  Interactive &mob);

    void                           setVisual(const Skeleton *visual);

    void                           setObjMatrix(const Tempest::Matrix4x4 &m, bool syncAttach = true);

    void                           setHeadRotation(float dx, float dz);
    Tempest::Vec2                  headRotation() const;
    void                           setYTranslationEnable(bool e);
    void                           setVisualBody(World& owner, MeshObjects::Mesh&& body);
    void                           setVisualBody(WorldView& owner, MeshObjects::Mesh&& body);
    void                           setVisualBody(Npc& npc, MeshObjects::Mesh&& h, MeshObjects::Mesh&& body, int32_t version);
    void                           syncAttaches();
    /// the body and what is worn and carried, for the picture of the character; the body comes first
    // for the combined screen: what the model is made of, with the bone each piece hangs on (size_t(-1) for the body)
    void                           dollParts(std::vector<std::pair<const MeshObjects::Mesh*,size_t>>& out) const;
    const AnimationSolver&         animationSolver() const { return solver; }
    // if the animation of an item use exists, and if it takes the item away at its end
    bool                           itemUseAnim(std::string_view scheme, bool& destroys) const;
    // draw the body and what hangs on it with the presentation extras of p; nullptr: as the pose is
    void                           present(const PoseDisplay::Params* p);
    const Skeleton*                visualSkeleton() const;
    std::string_view               visualSkeletonScheme() const;

    bool                           hasOverlay(const Skeleton*  sk) const;
    void                           addOverlay(const Skeleton*  sk, uint64_t time);
    void                           delOverlay(std::string_view sk);
    void                           delOverlay(const Skeleton*  sk);
    void                           clearOverlays();

    void                           setArmor      (Npc& npc, MeshObjects::Mesh&& armor);
    void                           setBody       (Npc& npc, MeshObjects::Mesh&& body, const int32_t version);
    void                           setSword      (MeshObjects::Mesh&& sword);
    void                           setRangedWeapon(MeshObjects::Mesh&& bow);
    void                           setShield     (MeshObjects::Mesh&& shield);
    void                           setHelmet     (MeshObjects::Mesh&& helmet);
    void                           setAmmoItem   (MeshObjects::Mesh&& ammo, std::string_view bone);
    // flame and light of the ammunition just set; shown while the bow or crossbow is drawn
    void                           setAmmoGlow   (World& owner, const zenkit::IItem& item);
    void                           setSlotItem   (MeshObjects::Mesh&& itm,  std::string_view bone);
    void                           setStateItem  (MeshObjects::Mesh&& itm,  std::string_view bone);
    void                           clearSlotItem (std::string_view bone);
    void                           setDecor      (MeshObjects::Mesh&& itm,  std::string_view bone);
    void                           clearDecor    (std::string_view bone);
    bool                           setFightMode  (zenkit::MdsFightMode mode);
    void                           dropWeapon    (Npc& owner);
    void                           dropShield    (Npc& owner);

    void                           setMagicWeapon(Effect&& spell, World& owner);
    void                           setMagicWeaponKey(World& owner, SpellFxKey key, int32_t keyLvl=0);

    // [PATCHES] mageLight: the Light spell of a mage or paladin, only to be seen: held in the hand as a drawn spell
    // (in place of the night torch), or cast, floating above (for a fight). Neither is a spell to the game, nor saved
    void                           setMageHandLight (World& owner, Npc& npc, const VisualFx* vfx);
    void                           setMageFightLight(World& owner, Npc& npc, const VisualFx* vfx);
    bool                           hasMageHandLight () const { return mageHand .handle()!=nullptr; }
    bool                           hasMageFightLight() const { return mageFight.handle()!=nullptr; }
    void                           setMageLightShadowless(bool s);
    void                           startEffect (World& owner, Effect&& pfx, int32_t slot, bool noSlot);
    void                           stopEffect  (const VisualFx& vfx);
    void                           stopEffect  (int32_t slot);
    // names of the running effects which last until Wld_StopEffect
    std::vector<std::string>       endlessEffects() const;
    bool                           isSpellActive(int32_t spell, uint64_t now) const;
    uint64_t                       spellRemainingTime(int32_t spell, uint64_t now) const;
    void                           restoreLightSpell(World& world, Npc& npc, int32_t spell, uint64_t remaining);
    void                           setNpcEffect(World& owner, Npc& npc, std::string_view s, zenkit::NpcFlag flags);
    void                           setFatness  (float f);
    void                           emitBlockEffect(Npc& dst, Npc& src);

    bool                           setToFightMode(const WeaponState ws);
    void                           updateWeaponSkeleton(const Item *sword, const Item *bow);

    void                           setTorch(bool t, World& owner);
    bool                           isUsingTorch() const;
    void                           setTorchShadowless(bool s);
    const std::shared_ptr<zenkit::IItem>& torchItem() const { return torch.item; }

    const Pose&                    pose() const { return *skInst; }
    float                          runSpeed() const;
    void                           setPoseInterval(uint64_t ms) { poseInterval = ms; }
    Pose&                          pose() { return *skInst; }
    bool                           updateAnimation(Npc* npc, Interactive* mobsi, World& world, uint64_t dt, bool force);
    void                           processLayers  (World& world);
    bool                           processEvents(World& world, uint64_t &barrier, Animation::EvCount &ev);
    auto                           mapBone(const size_t boneId) const -> Tempest::Vec3;
    // a capsule along each bone, for shadows the ray tracing scene can not give: pairs of (start, radius), (end, 0)
    void                           shadowCapsules(std::vector<Tempest::Vec4>& out) const;
    auto                           mapWeaponBone() const -> Tempest::Vec3;
    auto                           mapHeadBone() const -> Tempest::Vec3;

    bool                           isStanding() const;

    bool                           hasAnim(AnimationSolver::Anim a, WeaponState st, WalkBit wlk) const;
    bool                           hasAnim(std::string_view scheme) const;
    /// false when the model has no animation to change to this weapon state from the current one
    bool                           hasAnim(WeaponState st) const;
    const Animation::Sequence*     findAnim(std::string_view name) const;

    const Animation::Sequence*     startAnimAndGet(std::string_view name, uint64_t tickCount, bool forceAnim = false);
    const Animation::Sequence*     startAnimAndGet(Npc& npc, std::string_view      name, uint8_t comb, BodyState bs);
    const Animation::Sequence*     startAnimAndGet(Npc& npc, AnimationSolver::Anim    a, uint8_t comb, WeaponState st, WalkBit wlk);

    /// A sequence of an overlay that is not put on, as the acrobatic jump for the dive into water
    bool                           startOverlayAnim(Npc& npc, const Animation::Sequence* sq, BodyState bs);
    bool                           startAnim      (Npc& npc, WeaponState st);
    const Animation::Sequence*     startAnimItem  (Npc& npc, std::string_view scheme, int state);
    const Animation::Sequence*     startAnimSpell (Npc& npc, std::string_view scheme, bool invest);
    // the animation that draws a spell or puts it away, the fight mode left to the events
    const Animation::Sequence*     startAnimSpellStance(Npc& npc, bool draw);
    bool                           startAnimDialog(Npc& npc);
    void                           startMMAnim    (Npc& npc, std::string_view anim, std::string_view node);
    void                           holdBodyMMAnim (std::string_view anim) { view.holdMMAnim(anim); }
    void                           startFaceAnim  (Npc& npc, std::string_view anim, float intensity, uint64_t duration);
    void                           stopDlgAnim    (Npc& npc, bool face=true);
    void                           stopAnim       (Npc& npc, std::string_view anim);
    bool                           stopItemStateAnim(Npc &npc);
    void                           stopWalkAnim   (Npc &npc);
    void                           setAnimRotate  (Npc &npc, int dir);
    void                           setAnimWhirl   (Npc &npc, int dir);

    void                           interrupt();
    WeaponState                    fightMode() const { return fgtMode; }
    Tempest::Vec3                  displayPosition() const;
    const Tempest::Matrix4x4&      transform() const { return pos; }
    bool                           bodyMissing() const { return view.isEmpty(); }
    float                          viewDirection() const;

    const Animation::Sequence*     continueCombo(Npc& npc, AnimationSolver::Anim a, BodyState bs, WeaponState st, WalkBit wlk);
    uint16_t                       comboLength() const;
    // see Pose::attackWait
    uint64_t                       attackWait(Npc& npc, AnimationSolver::Anim a, WeaponState st, WalkBit wlk, bool& inChain) const;

    Bounds                         bounds() const;

  private:
    template<class View>
    struct Attach {
      size_t           boneId=size_t(-1);
      View             view;
      std::string_view bone;
      };
    using MeshAttach = Attach<MeshObjects::Mesh>;
    using PfxAttach  = Attach<Effect>;

    struct PfxSlot {
      Effect      view;
      uint64_t    timeUntil=0;
      int         id=0;
      bool        noSlot = false;
      };

    struct TorchSlot {
      std::unique_ptr<ObjVisual> view;
      std::shared_ptr<zenkit::IItem> item;
      size_t                     boneId=size_t(-1);
      };

    void implSetBody(Npc* npc, WorldView& world, MeshObjects::Mesh&& body, const int32_t version);
    void setSlotAttachment(MeshObjects::Mesh&& itm, std::string_view bone);

    void bind(MeshAttach& slot, MeshObjects::Mesh&&   itm, std::string_view bone);
    void bind(PfxAttach&  slot, Effect&& itm, std::string_view bone);

    template<class View>
    void bind(Attach<View>& slot, std::string_view bone);
    template<class View>
    void syncAttaches(Attach<View>& mesh);
    void syncAmmoGlow();

    template<class View>
    void rebindAttaches(Attach<View>& mesh, const Skeleton& to);
    void rebindAttaches(const Skeleton& to);

    bool                           ofCharacter = false;
    Tempest::Matrix4x4             pos;
    MeshObjects::Mesh              view;

    MeshAttach                     head, helmet, sword, bow, shield;
    MeshAttach                     ammunition, stateItm;
    ItemGlow                       ammoGlow;
    std::vector<MeshAttach>        item;
    std::vector<MeshAttach>        decor;   // visuals that scripts of mods hang on the model (quivers), not dropped by a hit
    std::vector<MeshAttach>        attach;

    std::vector<PfxSlot>           effects;
    PfxSlot                        pfx;

    TorchSlot                      torch;
    Effect                         mageHand, mageFight;

    std::string                    hnpcVisualName;
    bool                           hnpcFlagGhost = false;
    PfxSlot                        hnpcVisual;

    const Skeleton*                skeleton=nullptr;

    std::unique_ptr<PoseDisplay>   display;
    const Tempest::Matrix4x4*      shown = nullptr; // bones of display, set only within present
    bool                           presented = false;

    WeaponState                    fgtMode=WeaponState::NoWeapon;
    AnimationSolver                solver;
    std::unique_ptr<Pose>          skInst;
    uint64_t                       poseInterval = 0;
    uint64_t                       poseUpdated  = 0;
  };

