#pragma once

#include <unordered_map>
#include <Tempest/Matrix4x4>
#include <Tempest/Vec>

#include <zenkit/world/VobTree.hh>

#include <functional>

class World;
class Serialize;
class WorldView;

class Vob {
  public:
    enum Flags:uint8_t {
      None    = 0,
      Startup = 0x1 << 0,
      Static  = 0x1 << 1,
      Carried = 0x1 << 2, // part of an item, such as a burning torch: never a fire of the world
      Scripted= 0x1 << 3, // placed by an OG_ function of a mod: burns until it is removed, with people near or not
      };
    friend Flags operator | (Flags a, Flags b) { return Flags(uint8_t(a) | uint8_t(b)); }
    friend Flags operator & (Flags a, Flags b) { return Flags(uint8_t(a) & uint8_t(b)); }
    friend Flags operator ~ (Flags a)          { return Flags(~uint8_t(a));             }

    Vob(World& owner);
    Vob(Vob* parent, World& owner, const zenkit::VirtualObject& vob, Flags flags);
    virtual ~Vob();
    static std::unique_ptr<Vob> load(Vob* parent, World& world, const zenkit::VirtualObject& vob, Flags flags);

    void          saveVobTree(Serialize& fin) const;
    virtual void  save(Serialize& fout) const;

    void          loadVobTree(Serialize& fin);
    // how many objects of this tree the savegame does not know under these numbers, or knows as something else
    size_t        saveMismatch(Serialize& fin, const std::unordered_map<uint32_t,uint32_t>* ids) const;
    void          renumber(const std::unordered_map<uint32_t,uint32_t>& ids);
    virtual void  load(Serialize& fin);

    Tempest::Vec3 position() const;
    auto          transform() const -> const Tempest::Matrix4x4& { return pos; }
    void          setGlobalTransform(const Tempest::Matrix4x4& p);
    /// Where to draw the visual. Levels park things high above the land until a mover brings them down (the ship of the
    /// dead and two work tables of Velaya), the original does not see that far. Those are drawn far below instead
    auto          viewTransform() const -> Tempest::Matrix4x4;
    /// above everything of the land: what a level parks there is not drawn
    static bool   isAboveLand(const WorldView& view, float y);

    auto          localTransform() const -> const Tempest::Matrix4x4& { return local; }
    void          setLocalTransform(const Tempest::Matrix4x4& p);
    virtual bool  setMobState(std::string_view scheme, int32_t st);

    virtual bool  isDynamic() const;

    /// zCVob.showVisual and the dynamic collision, a script of a mod changes them (CHANGEVOBCOLLISION of CoM)
    virtual void  setVobVisual(bool show, bool collideDynamic);
    /// draw the visual somewhere else than the vob is, as a boat rocking on the water; its collision stays
    /// false while a script has hidden the visual
    virtual bool  isShown() const { return true; }
    virtual void  drawAt(const Tempest::Matrix4x4& view) { (void)view; }
    /// an animation of a morph mesh, once, see World::holdVobMorph
    virtual void  holdMorph(std::string_view anim) { (void)anim; }
    /// the same for the vob and all that hangs at it
    void          setTreeVisual(bool show, bool collideDynamic);
    void          forTree(const std::function<void(Vob&)>& f);
    /// name of the mesh or effect the vob shows, empty for none
    virtual std::string_view visualName() const { return ""; }
    /// whether it may be moved from outside to fall over (OG_VobsBreak); a mover keeps its own way
    virtual bool  canTopple() const { return false; }
    void          moveTo(const Tempest::Matrix4x4& global);
    /// a part of a fire of the world (see Fires): whether it burns, level fades from 0 to 1
    virtual void  setFire(bool burns, float level);
    /// a torch flame of the level that no light of the level belongs to gets one
    virtual void  lightBareFlame() {}
    /// lights of the vob and its parts cast no shadows
    virtual void  setShadowless(bool s);
    virtual float extendedSearchRadius() const;

  protected:
    World&                            world;
    zenkit::VirtualObjectType         vobType     = zenkit::VirtualObjectType::UNKNOWN;
    uint32_t                          vobObjectID = uint32_t(-1);

    virtual void  moveEvent();

  private:
    std::vector<std::unique_ptr<Vob>> child;

    Tempest::Matrix4x4                pos, local;
    Vob*                              parent = nullptr;
    std::string                       registeredName;

    void          recalculateTransform();
  };

