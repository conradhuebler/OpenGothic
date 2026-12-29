#pragma once

#include <Tempest/VertexBuffer>
#include <Tempest/IndexBuffer>
#include <Tempest/Matrix4x4>
#include <string>
#include <functional>
#include <unordered_map>

#include <zenkit/World.hh>

#include "graphics/worldview.h"
#include "graphics/lightgroup.h"
#include "graphics/meshobjects.h"
#include "game/gamescript.h"
#include "physics/dynamicworld.h"
#include "fires.h"
#include "modworld.h"
#include "worldobjects.h"
#include "worldsound.h"
#include "zonefog.h"
#include "waypoint.h"
#include "waymatrix.h"
#include "waterflow.h"

class GameSession;
class RoofMap;
class SkyVis;
class SkyVisJob;
class MeadowMap;
class WorldMap;
class WindowData;
class WindowHoles;
class Focus;
class WayMatrix;
class VisualFx;
class GlobalEffects;
class ParticleFx;
class Interactive;
class TriggerUntouch;
class VersionInfo;
class GlobalFx;
class Vob;
class WorldStream;

class World final {
  public:
    // numbers the objects have in savegames written from the binary copy of the level, see WorldData
    std::unordered_map<uint32_t,uint32_t> vobIdCached;

    World()=delete;
    World(const World&)=delete;
    World(GameSession& game, std::string_view file, bool startup, std::function<void(int)> loadProgress);
    ~World();

    void                 createPlayer(std::string_view cls);
    void                 insertPlayer(std::unique_ptr<Npc>&& npc, std::string_view waypoint);
    void                 setPlayer(Npc* npc);
    bool                 startControl(Npc& caster, Npc& target);
    void                 endControl();
    bool                 isControlling(const Npc& npc) const { return npcControlCaster==&npc; }
    bool                 isControlled(const Npc& npc) const { return npcControlCaster!=nullptr && npcPlayer==&npc; }
    void                 postInit();
    std::string_view     name() const { return wname; }

    void                 load(Serialize& fin );
    void                 save(Serialize& fout);

    uint32_t             npcId(const Npc* ptr) const;
    Npc*                 npcById(uint32_t id);
    void                 forEachMobsi(const std::function<void(Interactive&)>& f) { for(size_t i=0; i<wobj.mobsiCount(); ++i) f(wobj.mobsi(i)); }
    void                 forEachTrigger(const std::function<void(AbstractTrigger&)>& f) { wobj.forEachTrigger(f); }
    void                 forEachPoint(const std::function<void(const WayPoint&)>& f) const;
    uint32_t             npcCount() const;

    uint32_t             mobsiId(const Interactive* ptr) const;
    Interactive*         mobsiById(uint32_t id);

    uint32_t             itmId(const void* ptr) const;
    Item*                itmById(uint32_t id);

    const WayPoint*      findPoint(std::string_view name, bool inexact=true) const;
    const WayPoint*      findWayPoint(std::string_view name) const;
    const WayPoint*      findWayPoint(const Tempest::Vec3& pos) const;
    const WayPoint*      findWayPoint(const Tempest::Vec3& pos, const std::function<bool(const WayPoint&)>& f) const;
    const WayPoint*      findWayPoint(const Tempest::Vec3& pos, std::string_view name) const;

    const WayPoint*      findFreePoint(const Npc& pos,           std::string_view name) const;
    const WayPoint*      findFreePoint(const Tempest::Vec3& pos, std::string_view name) const;

    const WayPoint*      findNextFreePoint(const Npc& pos, std::string_view name) const;
    const WayPoint*      findNextWayPoint(const Npc &npc) const;
    const WayPoint*      findNextPoint(const WayPoint& pos) const;

    const WayPoint&      startPoint() const;
    const WayPoint&      deadPoint() const;
    bool                 hasDeadPoint() const;

    void                 detectNpcNear(std::function<void(Npc&)> f);
    void                 detectNpc (const Tempest::Vec3& p, const float r, const std::function<void(Npc&)>& f);
    void                 detectItem(const Tempest::Vec3& p, const float r, const std::function<void(Item&)>& f);
    /// does a zone that hurts cover the place
    bool                 isHazard  (const Tempest::Vec3& at) const;
    /// is there a door on or next to the straight way
    bool                 isDoorNear(const Tempest::Vec3& a, const Tempest::Vec3& b);
    void                 detectMob (const Tempest::Vec3& p, const float r, const std::function<void(Interactive&)>& f);

    WayPath              wayTo(const Npc& pos,const WayPoint& end) const;

    WorldView*           view()     const { return wview.get();    }
    WorldSound*          sound()          { return &wsound;        }
    Fires&               fires()          { return fireVobs;       }
    DynamicWorld*        physic()   const { return wdynamic.get(); }
    GlobalEffects*       globalFx() const { return globFx.get();   }
    const ZoneFog&       zoneFog()  const { return fogZones;       }

    GameScript&          script()   const;
    GameSession&         gameSession() const { return game; }
    auto                 version()  const -> const VersionInfo&;

    void                 assignRoomToGuild(std::string_view room, int32_t guildId);
    int32_t              guildOfRoom(const Tempest::Vec3& pos);
    int32_t              guildOfRoom(std::string_view portalName);
    // Whether the point lies in a room that a guild owns, so that taking from it is theft
    bool                 isPrivateRoom(const Tempest::Vec3& pos);
    // guild the scripts gave the room at pos, public rooms too; GIL_NONE outdoors and in rooms of nobody
    int32_t              assignedRoomGuild(const Tempest::Vec3& pos);

    void                 runEffect(Effect&& e);
    void                 stopEffect(const VisualFx& vfx);

    GlobalFx             addGlobalEffect(std::string_view what, uint64_t len, const std::string* argv, size_t argc);
    MeshObjects::Mesh    addView(std::string_view visual) const;
    MeshObjects::Mesh    addView(std::string_view visual, int32_t headTex, int32_t teetTex, int32_t bodyColor) const;
    MeshObjects::Mesh    addView(const zenkit::IItem& itm);
    MeshObjects::Mesh    addView(const ProtoMesh* visual);
    MeshObjects::Mesh    addAtachView (const ProtoMesh::Attach& visual, const int32_t version);
    MeshObjects::Mesh    addStaticView(const ProtoMesh* visual, bool staticDraw);
    MeshObjects::Mesh    addStaticView(std::string_view visual);
    MeshObjects::Mesh    addDecalView (const zenkit::VisualDecal& decal);
    LightGroup::Light    addLight(const zenkit::VLight& vob);
    LightGroup::Light    addLight(std::string_view preset);
    PfxEmitter           addPfxView(std::string_view visual);
    PfxEmitter           addPfxView(const ParticleFx* effect);
    PfxEmitter           addPfxView(const zenkit::VirtualObject& vob);

    void                 updateAnimation(uint64_t dt);
    void                 resetPositionToTA();

    auto                 takeHero() -> std::unique_ptr<Npc>;
    Npc*                 player() const { return npcPlayer; }
    Npc*                 hero() const { return npcControlCaster!=nullptr ? npcControlCaster : npcPlayer; }
    Npc*                 findNpcByInstance(size_t instance, size_t n = 0);
    Item*                findItemByInstance(size_t instance, size_t n = 0);
    std::string_view     roomAt(const Tempest::Vec3& arr);
    // How much of the wind of the weather reaches a place: 0 in rooms, caves and under roofs, 1 under the open sky
    float                windExposure(const Tempest::Vec3& at);
    // Light on a place, 0 none to 1 as by day: sky, lamps, fires, torches (world/lightestimate.cpp)
    float                lightAt(const Tempest::Vec3& at);
    // Whether snow of the level lies within reach of a place
    bool                 snowNear(const Tempest::Vec3& at, float reach) const;
    // The highest surface over each place, null for a level without one
    const RoofMap*       roofMap() const { return roof.get(); }
    // [PATCHES] skyLight: the light of the sky by place, nullptr while there is none (yet)
    auto                 skyVis() const -> std::shared_ptr<const SkyVis>;
    // Ground that may carry generated grass, see Grass
    std::shared_ptr<const MeadowMap> meadowMap() const { return meadow; }
    // what a top view of the level needs, see ui/generatedmap.h
    std::shared_ptr<const WorldMap>  worldMap() const { return topView; }
    // Places on the lava of the level, see RoofMap
    auto                 lavaPlaces() const -> const std::vector<Tempest::Vec3>&;
    // The windows of the level, see WindowGlass
    auto                 windowData() const -> const WindowData* { return windows.get(); }
    auto                 windowHoles() const -> const WindowHoles* { return holes.get(); }

    void                 scaleTime(uint64_t& dt);
    void                 tick(uint64_t dt);
    uint64_t             tickCount() const;
    void                 setDayTime(int32_t h,int32_t min);
    gtime                time() const;
    bool                 isLampNight() const;

    Focus                validateFocus(const Focus& def);
    Focus                findFocus(const Npc& pl, const Focus &def, bool unarmed = false);
    Focus                findFocus(const Focus& def);
    bool                 testFocusNpc(Npc *def);
    void                 setMeleeFocusRangeScale(float scale) { meleeFocusRangeScale=scale; }

    void                 triggerOnStart(bool firstTime);
    void                 triggerEvent(const TriggerEvent& e);
    void                 triggerChangeWorld(std::string_view world, std::string_view wayPoint);
    void                 execTriggerEvent(const TriggerEvent& e);
    void                 enableDefTrigger(AbstractTrigger& t);
    void                 enableTicks (AbstractTrigger& t);
    void                 disableTicks(AbstractTrigger& t);
    void                 setCurrentCs(CsCamera* cs);
    CsCamera*            currentCs() const;
    bool                 isCutsceneLock() const;
    void                 enableCollizionZone (CollisionZone& z);
    void                 disableCollizionZone(CollisionZone& z);

    Interactive*         availableMob(const Npc &pl, std::string_view name);
    Interactive*         findInteractive(const Npc& pl);
    void                 setMobRoutine(gtime time, std::string_view scheme, int32_t state);

    void                 marchInteractives(DbgPainter& p) const;
    void                 marchPoints      (DbgPainter& p) const;
    void                 marchCsCameras   (DbgPainter& p) const;
    void                 drawVobBoxNpcNear(DbgPainter& p) const;

    AiOuputPipe*         openDlgOuput(Npc &player, Npc &npc);
    void                 aiOutputSound(Npc &player, std::string_view msg);
    bool                 isInDialog() const;

    bool                 isTargeted (Npc& npc);
    Npc*                 addNpc     (std::string_view name, std::string_view     at);
    Npc*                 addNpc     (size_t npcInstance,    std::string_view     at);
    Npc*                 addNpc     (size_t npcInstance,    const Tempest::Vec3& at);
    void                 removeNpc  (Npc& npc);
    void                 addRespawn (Npc& npc, size_t npcInstance, std::string_view at, int32_t delayHours);

    Item*                addItem    (size_t itemInstance,   std::string_view     at);
    Vob*                 addObject  (std::string_view visual, std::string_view at);
    Item*                addItem    (const zenkit::VItem& vob);
    Item*                addItem    (size_t itemInstance, const Tempest::Vec3&      pos);
    Item*                addItemDyn (size_t itemInstance, const Tempest::Matrix4x4& pos, size_t owner);
    auto                 takeItem   (Item& it) -> std::unique_ptr<Item>;
    void                 removeItem (Item& it);
    size_t               hasItems(std::string_view tag, size_t itemCls);

    // What the centre of the screen points at, for free aiming
    struct FreeAim {
      Tempest::Vec3 point;
      Npc*          npc = nullptr;
      // camera position and axes, and the distance of the point from the camera
      Tempest::Vec3 eye, forward, right, up;
      float         distance = 0;
      };
    auto                 freeAimPoint() const -> std::optional<FreeAim>;
    // Scatter of free aiming without the configuration of a mod, as radius per distance from the camera; else 0
    float                freeAimSpread() const;
    Bullet&              shootBullet(const Item &itmId, const Npc& npc, const Npc* target, const Interactive* inter);
    Bullet&              shootSpell(const Item &itm, const Npc &npc, const Npc *target);

    void                 sendPassivePerc  (Npc& self, Npc& other, int32_t perc);
    void                 sendPassivePerc  (Npc& self, Npc& other, Npc& victim, int32_t perc);
    void                 sendPassivePerc  (Npc& self, Npc& other, Item& item, int32_t perc);
    void                 sendPassivePerc  (Npc& self, Npc& other, Npc& victim, Item& item, int32_t perc);

    void                 sendImmediatePerc(Npc& self, Npc& other, Npc& victim, int32_t perc);
    void                 sendImmediatePerc(Npc& self, Npc& other, Npc& victim, Item& item, int32_t perc);

    bool                 isInSfxRange(const Tempest::Vec3& pos) const;
    bool                 canSeeSoundSource(const Tempest::Vec3& pos) const;
    bool                 isInPfxRange(const Tempest::Vec3& pos) const;

    Sound                addDlgSound(const Tempest::Sound& snd, const Tempest::Vec3& pos, float range);

    void                 addWeaponHitEffect(Npc& src, const Bullet* srcArrow, Npc& reciver);
    void                 addWeaponBlkEffect(ItemMaterial src, ItemMaterial reciver, const Tempest::Matrix4x4& pos);
    void                 addLandHitEffect  (ItemMaterial src, zenkit::MaterialGroup reciver, const Tempest::Matrix4x4& pos,
                                            float volumeMul = 1.f);

    void                 addTrigger    (AbstractTrigger* trigger);
    void                 addUntouch    (TriggerUntouch* trigger);
    void                 addFogZone    (const zenkit::VZoneFog& zone) { fogZones.add(zone); }
    void                 addInteractive(Interactive* inter);
    void                 addStartPoint (const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name);
    void                 addFreePoint  (const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name);
    /// id of a sound vob for moveSound, size_t(-1) for a music zone
    size_t               addSound      (const zenkit::VirtualObject& vob);
    void                 moveSound     (size_t id, const Tempest::Vec3& pos);
    int                  soundSwitch   (size_t id);
    void                 setSoundSwitch(size_t id, bool on);
    void                 addSound      (WorldSound::SoundType type, std::string_view s, const Tempest::Vec3& pos, float range, bool freeSlot,
                                        float volumeMul = 1.f);
    Sound                addSound      (WorldSound::SoundType type, const Tempest::Sound& s, const Tempest::Vec3& pos, float range, bool freeSlot,
                                        std::string_view slot, float volumeMul, bool loop);
    Sound                addSoundHandle(WorldSound::SoundType type, std::string_view s, const Tempest::Vec3& pos, float range, bool freeSlot,
                                        float volumeMul = 1.f);

    void                 invalidateVobIndex();

    /// the vobs of the world by name (upper case): a script of a mod shows, hides or changes the collision of them
    void                 registerVob  (std::string_view name, Vob* vob);
    void                 unregisterVob(std::string_view name, Vob* vob);
    size_t               setVobVisual (std::string_view name, bool show, bool collide);
    // as above, with all that hangs at the vob
    /// plays an animation of the morph meshes of that name once, its last frame stays
    size_t               holdVobMorph    (std::string_view name, std::string_view anim);
    size_t               setVobTreeVisual(std::string_view name, bool show, bool collide);

    /// What the scripts of a mod have done to this world (OG_ functions)
    ModWorld&            modApi() { return modState; }
    void                 setWayBlocks(std::vector<std::pair<Tempest::Vec3,float>>&& blocks);
    WayMatrix*           wayNet() { return wmatrix.get(); }
    // cm/s the water carries what swims at this place ([ENGINE] waterCurrent)
    Tempest::Vec3        waterFlow(const Tempest::Vec3& pos) const;
    void                 setScriptedWeather(int kind);
    // shows or hides what of the level has this mesh within radius of a place, gives the transform of the first
    bool                 setVobsAt(std::string_view visual, const Tempest::Vec3& at, float radius, bool show, Tempest::Matrix4x4* found=nullptr);
    float                seaState() const;
    void                 forEachVob(const std::function<void(Vob&)>& f);
    // world streaming: what a mod changes in the box stays in the level for good, far from the player or not
    void                 adoptVobs(const Tempest::Vec3& lo, const Tempest::Vec3& hi);
    bool                 isStreamed() const;
    bool                 takeForStream(const std::shared_ptr<zenkit::VirtualObject>& vob);
    bool                 vobPosition  (std::string_view name, Tempest::Vec3& pos) const;

  private:
    void                 applyNearLand();
    const zenkit::IFocus& searchPolicy(const Npc& pl, TargetCollect& collAlgo, TargetType& collType, WorldObjects::SearchFlg& opt, bool unarmed = false) const;
    float                npcFocusRange(const Npc& pl, float range, bool unarmed = false) const;
    float                meleeFocusRangeScale=1.f;
    std::string                           wname;
    GameSession&                          game;
    std::unordered_multimap<std::string,Vob*> vobNames;   // declared before the objects: they unregister while they are destroyed

    std::unique_ptr<WayMatrix>            wmatrix;
    std::unique_ptr<WaterFlow>            wflow; // none while [ENGINE] waterCurrent is off or no water flows

    struct BspSector final {
      int32_t guild=GIL_NONE;
      };

    struct {
      std::vector<zenkit::BspNode>        nodes;
      std::vector<zenkit::BspSector>      sectors;
      std::vector<std::uint64_t>          leaf_node_indices;
      std::vector<BspSector>              sectorsData;
      } bsp;

    Npc*                                  npcPlayer=nullptr;
    Npc*                                  npcControlCaster=nullptr;
    int32_t                               controlCasterHp=0;
    bool                                  controlRangeWarning=false;

    std::unique_ptr<DynamicWorld>         wdynamic;
    std::unique_ptr<WorldView>            wview;
    std::unique_ptr<PhysicMeshShape>      barrierShape; // [PATCHES] distantLandsBarrier
    DynamicWorld::Item                    barrierWall;
    std::unique_ptr<ProtoMesh>            barrierProto;
    MeshObjects::Mesh                     barrierLand;
    std::vector<MeshObjects::Mesh>        barrierTrees;
    std::shared_ptr<const RoofMap>        roof;
    std::shared_ptr<SkyVisJob>            skyLight;
    std::shared_ptr<const MeadowMap>      meadow;
    std::shared_ptr<const WorldMap>       topView;
    std::shared_ptr<const WindowData>     windows;
    std::shared_ptr<const WindowHoles>    holes;
    std::unique_ptr<GlobalEffects>        globFx;
    Fires                                 fireVobs{*this}; // before wobj: its vobs leave it when they die
    WorldSound                            wsound;
    ZoneFog                               fogZones;
    WorldObjects                          wobj;
    ModWorld                              modState{*this}; // after wobj: its vobs die first
    std::unique_ptr<WorldStream>          wstream;         // none in a level that is held whole
    bool                                  wstreamCollects = false; // while the objects of the level are made
    std::unique_ptr<Npc>                  lvlInspector;

    auto         roomAt(const zenkit::BspNode &node) -> std::string_view;
    auto         portalAt(std::string_view tag) -> BspSector*;

    void         initScripts(bool firstTime);

    void         addHitEffect(std::string_view src, std::string_view reciver, std::string_view scheme,
                              const Tempest::Matrix4x4& pos, float volumeMul = 1.f);
    };
