#pragma once

#include <string_view>
#include <memory>

#include <zenkit/vobs/VirtualObject.hh>
#include <zenkit/World.hh>
#include <filesystem>

#include "physics/physicmesh.h"
#include "graphics/mdlvisual.h"
#include "graphics/lightgroup.h"
#include "graphics/meshobjects.h"
#include "graphics/mesh/pose.h"
#include "graphics/objvisual.h"
#include "world/objects/pfxemitter.h"
#include "command.h"

class DynamicWorld;
class WorldView;

class WorldEdit {
  public:
    WorldEdit(std::string_view wname);
    ~WorldEdit();

    std::string_view name() const { return wname; }
    WorldView& view() { return *wview; }
    const DynamicWorld& dynamic() const { return *physics; }

    class Vob {
      public:
        Vob() { orig = std::make_shared<zenkit::VirtualObject>(); orig->type=zenkit::VirtualObjectType::zCVob; }
        Vob(std::shared_ptr<zenkit::VirtualObject> vob);

        // Way points are shown as objects of their own group, so that selecting, moving, renaming and undo work alike
        enum Kind : uint8_t {
          Object,
          WayGroup,
          WayPoint,
          };
        Kind kind() const { return vkind; }
        void markWayPoint() { vkind = WayPoint; }
        // A copy with all properties and children, not yet part of the level
        auto clone() const -> std::unique_ptr<Vob>;

        const zenkit::VirtualObject* get() const { return orig.get(); }
        const zenkit::VirtualObject& operator *  () const { return *orig; }
        const zenkit::VirtualObject* operator -> () const { return orig.get(); }

        size_t size() const { return child.size(); }
        auto& operator[](size_t i) const { return *child[i]; }
        auto& operator[](size_t i)       { return *child[i]; }

        auto release(size_t i) -> std::unique_ptr<Vob>;
        void insert(size_t i, std::unique_ptr<Vob> v);

        Tempest::Vec3 position() const;
        zenkit::Mat3  rotation() const;

        void setPosition(const Tempest::Vec3& pos);
        void setRotation(const zenkit::Mat3&  rot);

        void setVisual(WorldEdit& owner, std::string_view vis);
        void setCollision(WorldEdit& owner, bool cd);

      private:
        void clearView();
        void initView(WorldEdit& owner);

        std::vector<std::unique_ptr<Vob>>      child;
        std::shared_ptr<zenkit::VirtualObject> orig;
        std::shared_ptr<zenkit::WayPoint>      way;
        Kind                                   vkind   = Object;
        bool                                   physics = true;

        PhysicMesh        phys;
        MeshObjects::Mesh mesh;
        MdlVisual         mdl;
        LightGroup::Light light;
        PfxEmitter        pfx;
        PfxEmitter        pfxCtrl;

      friend class WorldEdit;

      friend class CmdNewVob;
      friend class CmdDeleteVob;

      friend class CmdSetProperty;
      };

    const Vob& root() const { return rootVob; }
    Vob&       root() { return rootVob; }

    bool       isValidVob(const Vob* v) const;
    Vob*       parentOf(const Vob* v);

    // Writes the level with its mesh, BSP tree, objects and way net into a new file
    void       save(const std::filesystem::path& zen);

    using Way = std::pair<const Vob*,const Vob*>;
    Vob*       wayNet() { return wayGroup; }
    auto       ways() const -> const std::vector<Way>& { return wayEdges; }
    bool       hasWay(const Vob* a, const Vob* b) const;
    void       setWay(const Vob* a, const Vob* b, bool connected);
    auto       uniqueName(std::string_view base) const -> std::string;

  private:
    void load(Vob& out, std::vector<std::shared_ptr<zenkit::VirtualObject>>& child);
    void loadWayNet();
    bool isValidVob(const Vob& node, const Vob* v) const;
    static Vob* parentOf(Vob& node, const Vob* v);
    static auto link(Vob& v) -> std::shared_ptr<zenkit::VirtualObject>;
    static bool hasName(const Vob& node, std::string_view name);

    std::string                   wname;
    zenkit::World                 world;
    Vob*                          wayGroup = nullptr;
    std::vector<Way>              wayEdges;

    std::unique_ptr<DynamicWorld> physics;
    std::unique_ptr<WorldView>    wview;
    Vob                           rootVob {0};
  };

class CmdNewVob : public Command::Action<WorldEdit> {
  public:
    CmdNewVob(WorldEdit::Vob* vob, WorldEdit::Vob* parent = nullptr);

  private:
    void redo(WorldEdit& subj) override;
    void undo(WorldEdit& subj) override;

    WorldEdit::Vob* findParent(WorldEdit::Vob& v, const WorldEdit::Vob* dst);

    WorldEdit::Vob*                 vob    = nullptr;
    WorldEdit::Vob*                 parent = nullptr;
    std::unique_ptr<WorldEdit::Vob> stash;
  };

class CmdDeleteVob : public Command::Action<WorldEdit> {
  public:
    CmdDeleteVob(WorldEdit::Vob* vob);

  private:
    void redo(WorldEdit& subj) override;
    void undo(WorldEdit& subj) override;

    WorldEdit::Vob* findParent(WorldEdit::Vob& v, const WorldEdit::Vob* dst);

    WorldEdit::Vob*                 vob    = nullptr;
    WorldEdit::Vob*                 parent = nullptr;
    size_t                          index  = 0;
    std::unique_ptr<WorldEdit::Vob> stash;
  };

class CmdSetWay : public Command::Action<WorldEdit> {
  public:
    CmdSetWay(const WorldEdit::Vob* a, const WorldEdit::Vob* b, bool connected);

  private:
    void redo(WorldEdit& subj) override;
    void undo(WorldEdit& subj) override;

    const WorldEdit::Vob* a = nullptr;
    const WorldEdit::Vob* b = nullptr;
    bool                  connected = false;
  };

class CmdMoveVob : public Command::Action<WorldEdit> {
  public:
    CmdMoveVob(WorldEdit::Vob* vob, Tempest::Vec3 pos);

  private:
    void redo(WorldEdit& subj) override;
    void undo(WorldEdit& subj) override;
    bool merge(const Action& prev) override;

    WorldEdit::Vob* vob = nullptr;
    Tempest::Vec3   pos, orig;
  };

class CmdRotateVob : public Command::Action<WorldEdit> {
  public:
    CmdRotateVob(WorldEdit::Vob* vob, zenkit::Mat3 ang);

  private:
    void redo(WorldEdit& subj) override;
    void undo(WorldEdit& subj) override;
    bool merge(const Action& prev) override;

    WorldEdit::Vob* vob = nullptr;
    zenkit::Mat3    ang, orig;
  };
