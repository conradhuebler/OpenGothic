#pragma once

#include "world/objects/pfxemitter.h"
#include "world/objects/vobbundle.h"
#include "physics/physicmesh.h"
#include "graphics/mdlvisual.h"

class Npc;
class World;

class ObjVisual {
  public:
    ObjVisual();
    ObjVisual(ObjVisual&& other);
    ObjVisual& operator = (ObjVisual&& other);
    ~ObjVisual();

    void save(Serialize& fout, const Interactive& mob) const;
    void load(Serialize& fin,  Interactive &mob);

    void setVisual(const zenkit::IItem& visual, World& world, bool staticDraw);
    void setVisual(const zenkit::VirtualObject& visual, World& world, bool staticDraw);
    void dropTexture(const Tempest::Texture2d* tex) { if(type==M_Mesh) mesh.view.drop(tex); }
    void setShadowless(bool s) { if(type==M_Bundle) bundle.setShadowless(s); }
    void setObjMatrix(const Tempest::Matrix4x4& obj);
    /// A script of a mod shows or hides the visual and switches the collision of the vob (zCVob.showVisual, cdDyn).
    /// collide: 1 on, 0 off, -1 unchanged
    void setShown(bool show, int collide, World& world, const Tempest::Matrix4x4& obj);

    bool isParticles() const { return type==M_Pfx; }
    bool isDecalParticles() const;
    /// a fire that nobody is near: no flames, independent of what a script shows or hides
    void setDoused(bool doused, World& world, const Tempest::Matrix4x4& obj);

    void setSlotItem(MeshObjects::Mesh&& itm, std::string_view slot);

    void setInteractive(Interactive* it);

    const Animation::Sequence* startAnimAndGet(std::string_view name, uint64_t tickCount, bool force = false);
    bool hasAnim(std::string_view name) const;
    /// a morph mesh (.MMS) of the level: the animation runs once and its last frame stays
    void holdMorph(std::string_view anim) { if(type==M_Mdl) mdl.view.holdBodyMMAnim(anim); }

    bool updateAnimation(Npc* npc, Interactive* mobsi, World& world, uint64_t dt, bool force);
    void setPoseInterval(uint64_t ms);
    void processLayers(World& world);
    void syncPhysics();

    const ProtoMesh* protoMesh() const;
    const Tempest::Matrix4x4& bone(size_t i) const;

  private:
    enum Type : uint8_t {
      M_None = 0,
      M_Mdl,
      M_Mesh,
      M_Pfx,
      M_Bundle,
      };

    struct Mdl {
      PhysicMesh       physic;
      MdlVisual        view;
      const ProtoMesh* proto = nullptr;
      };

    struct Mesh {
      PhysicMesh        physic;
      MeshObjects::Mesh view;
      const ProtoMesh*  proto = nullptr;
      const ProtoMesh*  decal = nullptr;
      };

    union {
      Mdl        mdl;
      Mesh       mesh;
      PfxEmitter pfx;
      VobBundle  bundle;
      };
    Type type = M_None;

    // what the visual needs to come back after a script has hidden it
    bool                staticDraw   = false;
    bool                mdlStaticMesh = false;
    bool                mdlShown     = true;
    zenkit::AnimationType animMode   = zenkit::AnimationType::NONE;
    float               animStrength = 0;
    bool                softPlant    = false;
    std::shared_ptr<zenkit::VirtualObject> hiddenPfx; // to make the particles or the decal again
    bool                pfxShown = true;
    bool                doused   = false;

    void cleanup();
    void setType(Type t);
    void setPfx(const zenkit::VirtualObject& vob, World& world);
    void showPfx(World& world, const Tempest::Matrix4x4& obj);
  };

