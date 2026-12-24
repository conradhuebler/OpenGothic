#include "objvisual.h"

#include <Tempest/Log>

#include "world/world.h"
#include "game/serialize.h"
#include "graphics/mesh/pose.h"
#include "graphics/mesh/skeleton.h"
#include "utils/fileext.h"

ObjVisual::ObjVisual() {
  }

ObjVisual::ObjVisual(ObjVisual&& other) {
  setType(other.type);
  other.type = M_None;

  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl = std::move(other.mdl);
      break;
    case M_Mesh:
      mesh = std::move(other.mesh);
      break;
    case M_Pfx:
      pfx = std::move(other.pfx);
      break;
    case M_Bundle:
      bundle = std::move(other.bundle);
      break;
    }
  staticDraw    = other.staticDraw;
  mdlStaticMesh = other.mdlStaticMesh;
  mdlShown      = other.mdlShown;
  animMode      = other.animMode;
  animStrength  = other.animStrength;
  hiddenPfx     = std::move(other.hiddenPfx);
  pfxShown      = other.pfxShown;
  doused        = other.doused;
  }

ObjVisual& ObjVisual::operator =(ObjVisual&& other) {
  if(this==&other)
    return *this;
  setType(other.type);
  other.type = M_None;

  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl = std::move(other.mdl);
      break;
    case M_Mesh:
      mesh = std::move(other.mesh);
      break;
    case M_Pfx:
      pfx = std::move(other.pfx);
      break;
    case M_Bundle:
      bundle = std::move(other.bundle);
      break;
    }
  staticDraw    = other.staticDraw;
  mdlStaticMesh = other.mdlStaticMesh;
  mdlShown      = other.mdlShown;
  animMode      = other.animMode;
  animStrength  = other.animStrength;
  hiddenPfx     = std::move(other.hiddenPfx);
  pfxShown      = other.pfxShown;
  doused        = other.doused;
  return *this;
  }

ObjVisual::~ObjVisual() {
  cleanup();
  }

void ObjVisual::save(Serialize& fout, const Interactive& mob) const {
  if(type==M_Mdl)
    return mdl.view.save(fout,mob);
  }

void ObjVisual::load(Serialize& fin, Interactive& mob) {
  if(type==M_Mdl)
    return mdl.view.load(fin,mob);
  }

void ObjVisual::cleanup() {
  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl.~Mdl();
      break;
    case M_Mesh:
      mesh.~Mesh();
      break;
    case M_Pfx:
      pfx.~PfxEmitter();
      break;
    case M_Bundle:
      bundle.~VobBundle();
      break;
    }
  type = M_None;
  }

void ObjVisual::setType(Type t) {
  if(t==type)
    return;
  cleanup();
  switch(t) {
    case M_None:
      break;
    case M_Mdl:
      new(&mdl) Mdl();
      break;
    case M_Mesh:
      new (&mesh) Mesh();
      break;
    case M_Pfx:
      new (&pfx) PfxEmitter();
      break;
    case M_Bundle:
      new(&bundle) VobBundle();
      break;
    }
  type = t;
  }

void ObjVisual::setVisual(const zenkit::IItem& hitem, World& world, bool staticDraw) {
  cleanup();

  if(FileExt::hasExt(hitem.visual,"ZEN")) {
    setType(M_Bundle);
    bundle = VobBundle(world,hitem.visual,(staticDraw ? Vob::Static : Vob::None));
    } else {
    setType(M_Mesh);
    mesh.view = world.addView(hitem);
    }
  }

// by the names of the meshes; trunks, stumps and roots stay where they are
static bool isTreeOrBush(std::string_view visual) {
  std::string name(visual);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  auto has = [&](const char* part) { return name.find(part)!=std::string::npos; };
  if(has("STUMPF") || has("STAMM") || has("STUMP") || has("ROOT") || has("WURZEL"))
    return false;
  return has("TREE") || has("BUSH") || has("BAUM") || has("BUSCH") || has("PINE") || has("FARN");
  }

// Grass, wheat and bushes, which give way to characters walking through them. By the name of the mesh, and only low
// ones: trees, stones and the like stay as they are
static bool isSoftPlant(std::string_view visual, float height) {
  if(height>450.f) // a group of plants on a slope is as tall as the slope
    return false;
  std::string name(visual);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  auto has = [&](const char* part) { return name.find(part)!=std::string::npos; };
  for(const char* k:{"TREE","BAUM","STUMP","STAMM","ROOT","WURZEL","STONE","ROCK","STEIN","FELS","HANG"})
    if(has(k))
      return false;
  for(const char* k:{"GRASS","GRAS_","BUSH","BUSCH","WHEAT","WEIZEN","KORN","CORNFIELD","FARN","FERN","PLANT",
                     "PFLANZE","FLOWER","BLUME","WEED","SCHILF","REED","SHRUB","KRAUT"})
    if(has(k))
      return true;
  return false;
  }

void ObjVisual::setVisual(const zenkit::VirtualObject& vob, World& world, bool staticDraw) {
  cleanup();

  const bool       enableCollision = vob.cd_dynamic;    // collide with player
  this->staticDraw   = staticDraw;
  this->animMode     = vob.anim_mode;
  this->animStrength = vob.anim_strength;
  this->mdlShown     = vob.show_visual;
  std::string_view visName         = vob.visual->name;  // *.PFX; *.TGA; *.3DS; *.MDS; *.ASC; *.MMS

  if(visName.empty())
    return;

  // NOTE: .ZEN / M_Bundle is unused only by items - just assert it for now
  assert(!FileExt::hasExt(visName,"ZEN"));

  switch (vob.visual->type) {
    case zenkit::VisualType::MESH:
    case zenkit::VisualType::MULTI_RESOLUTION_MESH: {
      auto view = Resources::loadMesh(visName);
      if(!view)
        return;
      setType(M_Mesh);
      mesh.proto = view;
      if(vob.show_visual) {
        mesh.view = world.addStaticView(view,staticDraw);
        mesh.view.setWind(vob.anim_mode,vob.anim_strength,view->bbox()[0].y);
        // most trees of the worlds stand still; they may join in a gale (windAllTrees)
        if((vob.anim_mode==zenkit::AnimationType::NONE || vob.anim_strength<=0.f) && isTreeOrBush(visName))
          mesh.view.setWind(zenkit::AnimationType::WIND_ALT,-1.f,view->bbox()[0].y);
        softPlant = isSoftPlant(visName, view->bbox()[1].y-view->bbox()[0].y);
        if(softPlant)
          mesh.view.setBendable(view->bbox()[0].y);
        }

      // Swaying trees still collide, the level data turns collision off for grass and bushes
      // Hidden ones collide as well: the ships of Odyssee wait on hidden planks high above the ground
      if(enableCollision) {
        mesh.physic = PhysicMesh(*view,*world.physic(),false);
        }
      break;
      }
    case zenkit::VisualType::MODEL:
    case zenkit::VisualType::MORPH_MESH:{
      // *.MDS; *.ASC; *.MMS
      auto visual = std::string(visName);
      FileExt::exchangeExt(visual,"ASC","MDL");

      auto view = Resources::loadMesh(visual);
      if(!view)
        return;
      setType(M_Mdl);
      mdl.proto = view;
      mdl.view.setYTranslationEnable(false);
      mdl.view.setVisual(view->skeleton.get());
      mdlStaticMesh = (view->skeleton==nullptr || view->skeleton->animation()==nullptr) && enableCollision;

      if(vob.show_visual) {
        if((view->skeleton==nullptr || view->skeleton->animation()==nullptr) && enableCollision)
          mdl.view.setVisualBody(world,world.addStaticView(view,true)); else
          mdl.view.setVisualBody(world,world.addView(view));
        }

      if(enableCollision) {
        mdl.physic = PhysicMesh(*view,*world.physic(),true);
        mdl.physic.setSkeleton(view->skeleton.get());
        }
      break;
      }
    case zenkit::VisualType::DECAL: {
      // *.TGA
      if(vob.sprite_camera_facing_mode!=zenkit::SpriteAlignment::NONE) {
        setPfx(vob,world);
        }
      else if(auto decal = dynamic_cast<const zenkit::VisualDecal*>(vob.visual.get())) {
        setType(M_Mesh);
        mesh.decal = Resources::decalMesh(*decal);
        if(vob.show_visual)
          mesh.view = world.addDecalView(*decal);
        }
      break;
      }
    case zenkit::VisualType::PARTICLE_EFFECT: {
      // *.PFX
      setPfx(vob,world);
      break;
      }
    case zenkit::VisualType::AI_CAMERA:
    case zenkit::VisualType::UNKNOWN:
      break;
    }
  }

void ObjVisual::setPfx(const zenkit::VirtualObject& vob, World& world) {
  setType(M_Pfx);
  // A script may show a vob later, a fire may be lit again. The level data may be gone by then
  hiddenPfx = std::make_shared<zenkit::VirtualObject>();
  hiddenPfx->visual = vob.visual;
  hiddenPfx->bias   = vob.bias;
  hiddenPfx->sprite_camera_facing_mode = vob.sprite_camera_facing_mode;
  pfxShown = vob.show_visual;
  doused   = false;
  if(!vob.show_visual)
    return;
  pfx = world.addPfxView(vob);
  pfx.setActive(true);
  pfx.setLooped(true);
  }

void ObjVisual::showPfx(World& world, const Tempest::Matrix4x4& obj) {
  if(!pfx.isEmpty() || hiddenPfx==nullptr || (doused && isDecalParticles()))
    return;
  pfx = world.addPfxView(*hiddenPfx);
  pfx.setObjMatrix(obj);
  pfx.setActive(!doused);
  pfx.setLooped(true);
  }

bool ObjVisual::isDecalParticles() const {
  return type==M_Pfx && hiddenPfx!=nullptr && hiddenPfx->visual->type==zenkit::VisualType::DECAL;
  }

void ObjVisual::setDoused(bool d, World& world, const Tempest::Matrix4x4& obj) {
  if(type!=M_Pfx || doused==d)
    return;
  doused = d;
  if(!pfxShown)
    return;
  if(!isDecalParticles())
    pfx.setActive(!d);
  else if(d)
    pfx = PfxEmitter(); // a decal stays as long as its emitter
  else
    showPfx(world,obj);
  }

void ObjVisual::setObjMatrix(const Tempest::Matrix4x4& obj) {
  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl.view.setObjMatrix(obj,true);
      mdl.physic.setObjMatrix(obj);
      break;
    case M_Mesh:
      mesh.view.setObjMatrix(obj);
      mesh.physic.setObjMatrix(obj);
      break;
    case M_Pfx:
      pfx.setObjMatrix(obj);
      break;
    case M_Bundle:
      bundle.setObjMatrix(obj);
      break;
    }
  }

void ObjVisual::setShown(bool show, int collide, World& world, const Tempest::Matrix4x4& obj) {
  switch(type) {
    case M_Mesh: {
      if(mesh.decal!=nullptr) {
        if(!show) {
          mesh.view = MeshObjects::Mesh();
          } else
        if(mesh.view.isEmpty()) {
          mesh.view = world.addStaticView(mesh.decal,true);
          mesh.view.setObjMatrix(obj);
          }
        break;
        }
      if(mesh.proto==nullptr)
        break;
      if(!show) {
        mesh.view = MeshObjects::Mesh();
        } else
      if(mesh.view.isEmpty()) {
        mesh.view = world.addStaticView(mesh.proto,staticDraw);
        mesh.view.setWind(animMode,animStrength,mesh.proto->bbox()[0].y);
        if(softPlant)
          mesh.view.setBendable(mesh.proto->bbox()[0].y);
        mesh.view.setObjMatrix(obj);
        }
      if(collide==0) {
        mesh.physic = PhysicMesh();
        } else
      if(collide>0 && mesh.physic.isEmpty()) {
        mesh.physic = PhysicMesh(*mesh.proto,*world.physic(),false);
        mesh.physic.setObjMatrix(obj);
        }
      break;
      }
    case M_Mdl: {
      if(mdl.proto==nullptr)
        break;
      if(!show && mdlShown) {
        mdl.view.setVisualBody(world,MeshObjects::Mesh());
        mdlShown = false;
        } else
      if(show && !mdlShown) {
        if(mdlStaticMesh)
          mdl.view.setVisualBody(world,world.addStaticView(mdl.proto,true)); else
          mdl.view.setVisualBody(world,world.addView(mdl.proto));
        mdl.view.setObjMatrix(obj,true);
        mdlShown = true;
        }
      if(collide==0) {
        mdl.physic = PhysicMesh();
        } else
      if(collide>0 && mdl.physic.isEmpty()) {
        mdl.physic = PhysicMesh(*mdl.proto,*world.physic(),true);
        mdl.physic.setSkeleton(mdl.proto->skeleton.get());
        mdl.physic.setObjMatrix(obj);
        }
      break;
      }
    case M_Pfx: {
      pfxShown = show;
      if(!show)
        pfx = PfxEmitter(); else
        showPfx(world,obj);
      break;
      }
    case M_None:
    case M_Bundle:
      break;
    }
  }

void ObjVisual::setSlotItem(MeshObjects::Mesh&& itm, std::string_view slot) {
  if(type==M_Mdl)
    mdl.view.setSlotItem(std::move(itm), slot);
  }

void ObjVisual::setInteractive(Interactive* it) {
  switch(type) {
    case M_None:
    case M_Pfx:
      break;
    case M_Mdl:
      mdl.physic.setInteractive(it);
      break;
    case M_Mesh:
      mesh.physic.setInteractive(it);
      break;
    case M_Bundle:
      //bundle.setObjMatrix(obj);
      break;
    }
  }

const Animation::Sequence* ObjVisual::startAnimAndGet(std::string_view name, uint64_t tickCount, bool force) {
  if(type==M_Mdl) {
    return mdl.view.startAnimAndGet(name,tickCount,force);
    }
  return nullptr;
  }

bool ObjVisual::hasAnim(std::string_view name) const {
  if(type==M_Mdl)
    return mdl.view.hasAnim(name);
  return false;
  }

bool ObjVisual::updateAnimation(Npc* npc, Interactive* mobsi, World& world, uint64_t dt, bool force) {
  if(type==M_Mdl) {
    bool ret = mdl.view.updateAnimation(npc,mobsi,world,dt,force);
    if(ret)
      mdl.view.syncAttaches();
    return ret;
    }
  return false;
  }

void ObjVisual::setPoseInterval(uint64_t ms) {
  if(type==M_Mdl)
    mdl.view.setPoseInterval(ms);
  }

void ObjVisual::processLayers(World& world) {
  if(type==M_Mdl) {
    mdl.view.processLayers(world);
    }
  }

void ObjVisual::syncPhysics() {
  if(type==M_Mdl)
    mdl.physic.setPose(mdl.view.pose());
  if(type==M_Mesh)
    ;//mesh.physic.setObjMatrix(mesh.view.);
  }

const ProtoMesh* ObjVisual::protoMesh() const {
  if(type==M_Mdl)
    return mdl.proto;
  if(type==M_Mesh)
    return mesh.proto;
  return nullptr;
  }

const Tempest::Matrix4x4& ObjVisual::bone(size_t i) const {
  if(type==M_Mdl)
    return mdl.view.pose().bone(i);
  static const Tempest::Matrix4x4 m;
  return m;
  }
