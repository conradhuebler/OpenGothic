#include "worldedit.h"

#include <Tempest/Log>
#include <future>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <zenkit/World.hh>
#include <zenkit/vobs/Misc.hh>
#include <zenkit/Archive.hh>
#include <zenkit/Stream.hh>
#include <zenkit/Vfs.hh>
#include <unordered_map>

#include "graphics/mesh/skeleton.h"
#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/worldview.h"
#include "graphics/backdrop.h"
#include "graphics/coastmap.h"
#include "physics/dynamicworld.h"
#include "physics/physicmeshshape.h"
#include "physics/physicmesh.h"
#include "project/projectmgr.h"
#include "utils/fileext.h"
#include "utils/workers.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

auto WorldEdit::Vob::release(size_t i) -> std::unique_ptr<WorldEdit::Vob> {
  auto v = std::move(child[i]);
  child.erase(child.begin()+i);
  return v;
  }

WorldEdit::Vob::Vob(std::shared_ptr<zenkit::VirtualObject> vob)  {
  orig = vob;
  }

auto WorldEdit::Vob::clone() const -> std::unique_ptr<Vob> {
  // ZenKit has no copy for the classes of objects; writing one and reading it back keeps every property
  std::vector<std::byte> buf;
  {
  auto out = zenkit::Write::to(&buf);
  auto ar  = zenkit::WriteArchive::to(out.get(), zenkit::ArchiveFormat::BINARY);
  ar->write_object("%", orig.get(), zenkit::GameVersion::GOTHIC_2);
  ar->write_header();
  }
  auto in  = zenkit::Read::from(&buf);
  auto ar  = zenkit::ReadArchive::from(in.get());
  auto obj = ar->read_object<zenkit::VirtualObject>(zenkit::GameVersion::GOTHIC_2);
  if(obj==nullptr)
    throw std::runtime_error("unable to copy object");
  obj->children.clear();

  auto ret = std::make_unique<Vob>(obj);
  ret->vkind   = vkind;
  ret->physics = physics;
  if(way!=nullptr)
    ret->way = std::make_shared<zenkit::WayPoint>(*way);
  for(auto& i:child)
    ret->child.emplace_back(i->clone());
  return ret;
  }

void WorldEdit::Vob::insert(size_t i, std::unique_ptr<Vob> v) {
  child.insert(child.begin()+i, std::move(v));
  }

Vec3 WorldEdit::Vob::position() const {
  return Vec3(orig->position.x, orig->position.y, orig->position.z);
  }

zenkit::Mat3 WorldEdit::Vob::rotation() const {
  return orig->rotation;
  }

void WorldEdit::Vob::clearView() {
  for(auto& i:child)
    i->clearView();
  phys    = PhysicMesh();
  mesh    = MeshObjects::Mesh();
  mdl     = MdlVisual();
  light   = LightGroup::Light();
  pfx     = PfxEmitter();
  pfxCtrl = PfxEmitter();
  }

void WorldEdit::Vob::initView(WorldEdit& owner) {
  for(auto& i:child)
    i->initView(owner);

  assert(orig!=nullptr);
  if(vkind!=Object)
    return;
  auto& vob = *orig;
  //TODO: hierarchical transform?
  auto pos = Tempest::Matrix4x4(vob.rotation.columns[0].x, vob.rotation.columns[1].x, vob.rotation.columns[2].x, vob.position.x,
                                vob.rotation.columns[0].y, vob.rotation.columns[1].y, vob.rotation.columns[2].y, vob.position.y,
                                vob.rotation.columns[0].z, vob.rotation.columns[1].z, vob.rotation.columns[2].z, vob.position.z,
                                0, 0, 0, 1);

  if(!vob.show_visual) {
    mesh = MeshObjects::Mesh();
    mdl  = MdlVisual();
    pfx  = PfxEmitter();
    }
  if(!vob.cd_dynamic) {
    phys = PhysicMesh();
    }

  if(vob.type==zenkit::VirtualObjectType::zCVobLight) {
    /*
    static bool once = false;
    if(once) {
      out.orig = nullptr;
      return;
      }
    once = true;
    */
    //NOTE: light is shown anyway, in vanilla
    if(true || vob.show_visual) {
      light = owner.wview->addLight(reinterpret_cast<const zenkit::VLight&>(vob), 0);
      }
    return;
    }

  auto makePfx = [&](std::string_view name) {
    auto emitter = owner.wview->addPfxView(Gothic::inst().loadParticleFx(name));
    emitter.setObjMatrix(pos);
    emitter.setLooped(true);
    emitter.setActive(true);
    return emitter;
    };

  if(auto* controller = dynamic_cast<const zenkit::VParticleEffectController*>(&vob)) {
    pfxCtrl = controller->initially_running ? makePfx(controller->pfx_name) : PfxEmitter();
    }

  auto visualMesh = [](const zenkit::VirtualObject& vob) -> std::tuple<std::string_view,bool,zenkit::VisualType> {
    if(vob.visual!=nullptr &&
       (vob.visual->type==zenkit::VisualType::PARTICLE_EFFECT || vob.visual->type==zenkit::VisualType::DECAL)) {
      return {vob.visual->name, vob.show_visual, vob.visual->type};
      }
    if(vob.type==zenkit::VirtualObjectType::zCVob && vob.visual!=nullptr) {
      return {vob.visual->name, vob.show_visual, vob.visual->type};
      }
    if((zenkit::VirtualObjectType::oCMOB<=vob.type && vob.type<=zenkit::VirtualObjectType::oCMobDoor) && vob.visual!=nullptr) {
      return {vob.visual->name, vob.show_visual, vob.visual->type};
      }
    if((zenkit::VirtualObjectType::zCTrigger<=vob.type && vob.type<=zenkit::VirtualObjectType::zCMover) && vob.visual!=nullptr) {
      return {vob.visual->name, vob.show_visual, vob.visual->type};
      }
    if(vob.type==zenkit::VirtualObjectType::oCItem) {
      auto& itm  = reinterpret_cast<const zenkit::VItem&>(vob);
      auto  pitm = ProjectMgr::inst().findCItem(itm.instance);
      auto  iitm = pitm.get<zenkit::IItem>();
      if(iitm!=nullptr)
        return {iitm->visual, true, zenkit::VisualType::MESH};
      return {"", true, zenkit::VisualType::UNKNOWN};
      }
    return {"", true, zenkit::VisualType::UNKNOWN};
    };

  const auto [visName, visShow, visType] = visualMesh(vob);
  if(visName.empty() || visType==zenkit::VisualType::UNKNOWN)
    return;

  //FIXME: copypaste from ObjVisual
  switch (visType) {
   case zenkit::VisualType::MESH:
   case zenkit::VisualType::MULTI_RESOLUTION_MESH: {
     auto view = Resources::loadMesh(visName);
     if(!view)
       return;
     // setType(M_Mesh);
     if(visShow) {
       mesh = owner.wview->addStaticView(view, true);
       mesh.setWind(vob.anim_mode,vob.anim_strength,view->bbox()[0].y);
       mesh.setObjMatrix(pos);
       }
     mdl = MdlVisual();
     if(physics) {
       phys = PhysicMesh(*view, *owner.physics, false);
       phys.setObjMatrix(pos);
       phys.setPayloadPtr(orig.get());
       }
     break;
     }
    case zenkit::VisualType::MODEL:
    case zenkit::VisualType::MORPH_MESH:{
      // *.MDS; *.ASC; *.MMS
      auto visualMdl = std::string(visName);
      if(FileExt::exchangeExt(visualMdl,"ASC","MDL") &&
         Resources::vdfsIndex().find(visualMdl)==nullptr) {
        visualMdl = visName;
        }

      auto view = Resources::loadMesh(visualMdl);
      if(!view)
        return;
      // setType(M_Mdl);
      // mdl.proto = view;
      mesh = MeshObjects::Mesh();
      mdl  = MdlVisual();
      mdl.setYTranslationEnable(false);
      mdl.setVisual(view->skeleton.get());

      if(visShow) {
        if(view->skeleton==nullptr || view->skeleton->animation()==nullptr)
          mdl.setVisualBody(*owner.wview, owner.wview->addStaticView(view,true)); else
          mdl.setVisualBody(*owner.wview, owner.wview->addView(view));
        mdl.setObjMatrix(pos);
        }

      if(physics) {
        phys = PhysicMesh(*view, *owner.physics, false);
        phys.setSkeleton(view->skeleton.get());
        //phys.setObjMatrix(pos);
        phys.setPose(mdl.pose());
        phys.setPayloadPtr(orig.get());
        }
      break;
      }
    case zenkit::VisualType::PARTICLE_EFFECT:
      if(visShow)
        pfx = makePfx(visName);
      break;
    case zenkit::VisualType::DECAL: {
      if(!visShow)
        break;
      if(vob.sprite_camera_facing_mode!=zenkit::SpriteAlignment::NONE) {
        mesh = MeshObjects::Mesh();
        pfx  = owner.wview->addPfxView(vob);
        pfx.setObjMatrix(pos);
        pfx.setActive(true);
        pfx.setLooped(true);
        } else if(auto decal = dynamic_cast<const zenkit::VisualDecal*>(vob.visual.get())) {
        pfx  = PfxEmitter();
        mesh = owner.wview->addDecalView(*decal);
        mesh.setObjMatrix(pos);
        }
      break;
      }
    case zenkit::VisualType::AI_CAMERA:
    case zenkit::VisualType::UNKNOWN:
      break;
    }
  }

void WorldEdit::Vob::setPosition(const Tempest::Vec3& v) {
  auto& vob = *orig;
  vob.position = zenkit::Vec3(v.x, v.y, v.z);

  auto pos = Tempest::Matrix4x4(vob.rotation.columns[0].x, vob.rotation.columns[1].x, vob.rotation.columns[2].x, vob.position.x,
                                vob.rotation.columns[0].y, vob.rotation.columns[1].y, vob.rotation.columns[2].y, vob.position.y,
                                vob.rotation.columns[0].z, vob.rotation.columns[1].z, vob.rotation.columns[2].z, vob.position.z,
                                0, 0, 0, 1);
  phys.setObjMatrix(pos);
  mdl .setObjMatrix(pos);
  mesh.setObjMatrix(pos);
  pfx.setObjMatrix(pos);
  pfxCtrl.setObjMatrix(pos);
  light.setPosition(v);
  }

void WorldEdit::Vob::setRotation(const zenkit::Mat3& rot) {
  auto& vob = *orig;
  vob.rotation = rot;

  auto pos = Tempest::Matrix4x4(vob.rotation.columns[0].x, vob.rotation.columns[1].x, vob.rotation.columns[2].x, vob.position.x,
                                vob.rotation.columns[0].y, vob.rotation.columns[1].y, vob.rotation.columns[2].y, vob.position.y,
                                vob.rotation.columns[0].z, vob.rotation.columns[1].z, vob.rotation.columns[2].z, vob.position.z,
                                0, 0, 0, 1);
  phys.setObjMatrix(pos);
  mdl .setObjMatrix(pos);
  mesh.setObjMatrix(pos);
  pfx.setObjMatrix(pos);
  pfxCtrl.setObjMatrix(pos);
  }

void WorldEdit::Vob::setVisual(WorldEdit& owner, std::string_view vis) {
  orig->visual_name  = vis; //legacy
  orig->show_visual  = true;
  if(FileExt::hasExt(vis, "PFX")) {
    orig->visual = std::make_shared<zenkit::VisualParticleEffect>();
    orig->visual->type = zenkit::VisualType::PARTICLE_EFFECT;
    } else if(FileExt::hasExt(vis,"MDL") || FileExt::hasExt(vis,"ASC")) {
    orig->visual = std::make_shared<zenkit::VisualModel>();
    orig->visual->type = zenkit::VisualType::MODEL;
    } else {
    orig->visual = std::make_shared<zenkit::VisualMesh>();
    orig->visual->type = zenkit::VisualType::MESH;
    }
  orig->visual->name = vis;
  clearView();
  initView(owner);
  }

void WorldEdit::Vob::setCollision(WorldEdit& owner, bool cd) {
  physics = cd;
  clearView();
  initView(owner);
  }


static zenkit::Mat3 wayRotation(const zenkit::Vec3& direction) {
  auto z = Vec3(direction.x, 0, direction.z);
  if(z.quadLength()<0.0001f)
    return zenkit::Mat3::identity();
  z = Vec3::normalize(z);
  const auto y = Vec3(0, 1, 0);
  const auto x = Vec3::crossProduct(y, z);
  return zenkit::Mat3({x.x, x.y, x.z}, {y.x, y.y, y.z}, {z.x, z.y, z.z});
  }

WorldEdit::WorldEdit(std::string_view wname) : wname(wname) {
  const auto* entry = Resources::vdfsIndex().find(wname);

  if(entry == nullptr) {
    Log::e("unable to open Zen-file: \"",wname,"\"");
    throw std::runtime_error("bad world file");
    }

  auto buf = entry->open_read();
  world.load(buf.get(), zenkit::GameVersion::GOTHIC_2);

  // What the files of the far lands say of this level, the player's own first: removed pieces and neighbours
  std::string stem(wname);
  if(auto at = stem.find('.'); at!=std::string::npos)
    stem.resize(at);
  const auto found = FarLands::find(stem, &world.world_mesh);
  if(found.edit!=nullptr)
    edit = found.edit->edit;
  if(!edit.own.empty() && (edit.polygons!=world.world_mesh.polygons.material_indices.size() ||
                           edit.vertices!=world.world_mesh.vertices.size())) {
    Log::e("land edit: the removed triangles were marked in another mesh of ", wname, ", they are dropped");
    edit.own.clear();
    }
  edit.polygons = uint32_t(world.world_mesh.polygons.material_indices.size());
  edit.vertices = uint32_t(world.world_mesh.vertices.size());
  around = found.neighbours();
  if(found.place!=nullptr) {
    bay    = found.place->bay;
    hasBay = found.place->hasBay;
    lands  = found.place->lands;
    std::memcpy(island, found.place->island, sizeof(island));
    ground = found.place->ground;
    }
  ownPlaces = found.user!=nullptr && found.user->hasPlacement();
  // spots of its own, so the entry written for this level is not taken for another of the same name
  for(auto& g:FarLands::identify(world.world_mesh))
    if(std::find(ground.begin(), ground.end(), g)==ground.end() && ground.size()<6)
      ground.push_back(g);

  const auto shown = shownMesh();
  auto&      worldMesh = *shown;

  auto wdynamicFut = std::async(std::launch::async, [&]() {
    Workers::setThreadName("Loading: BVH thread");
    return std::unique_ptr<DynamicWorld>(new DynamicWorld(nullptr, worldMesh));
    });
  auto wviewFut = std::async(std::launch::async, [&]() {
    Workers::setThreadName("Loading: PackedMesh thread");
    PackedMesh vmesh(worldMesh,PackedMesh::PK_VisualLnd);
    // with the coast the open sea is drawn around the level, as in the game
    auto coast = std::make_shared<const CoastMap>(worldMesh);
    auto view  = std::unique_ptr<WorldView>(new WorldView(vmesh, wname, coast));
    if(world.world_bsp_tree.mode!=zenkit::BspTreeType::INDOOR) {
      // the far lands, as World does it
      std::vector<float> walked;
      if(world.way_net!=nullptr) {
        for(auto& p:world.way_net->points) {
          walked.push_back(p->position.x);
          walked.push_back(p->position.z);
          }
        for(auto& e:world.way_net->edges) {
          const auto a = e.first->position, b = e.second->position;
          const int  n = int(std::hypot(b.x-a.x, b.z-a.z)/500.f);
          for(int i=1; i<=n; ++i) {
            walked.push_back(a.x + (b.x-a.x)*float(i)/float(n+1));
            walked.push_back(a.z + (b.z-a.z)*float(i)/float(n+1));
            }
          }
        }
      view->setBackdrop(Backdrop::make(wname, shown, coast->reachesEdge(), std::move(walked),
                                       std::make_shared<const LandEdit>(edit), true, &found));
      }
    return view;
    });

  load(rootVob, world.world_vobs);
  world.world_vobs.clear();
  loadWayNet();
  physics = wdynamicFut.get();
  wview   = wviewFut.get();

  for(auto& i:rootVob.child)
    i->initView(*this);
  }

void WorldEdit::loadWayNet() {
  auto group = std::make_shared<zenkit::VirtualObject>();
  group->type     = zenkit::VirtualObjectType::zCVobLevelCompo;
  group->vob_name = "WAYNET";
  rootVob.child.emplace_back(std::make_unique<Vob>(group));
  wayGroup        = rootVob.child.back().get();
  wayGroup->vkind = Vob::WayGroup;
  if(world.way_net==nullptr)
    return;

  std::unordered_map<const zenkit::WayPoint*,const Vob*> index;
  for(auto& p:world.way_net->points) {
    auto v = std::make_shared<zenkit::VirtualObject>();
    v->type        = zenkit::VirtualObjectType::zCVob;
    v->vob_name    = p->name;
    v->position    = p->position;
    v->rotation    = wayRotation(p->direction);
    v->show_visual = false;
    wayGroup->child.emplace_back(std::make_unique<Vob>(v));
    auto& vob = *wayGroup->child.back();
    vob.vkind = Vob::WayPoint;
    vob.way   = p;
    index[p.get()] = &vob;
    }
  for(auto& [l,r]:world.way_net->edges) {
    auto a = index.find(l.get());
    auto b = index.find(r.get());
    if(a!=index.end() && b!=index.end())
      wayEdges.emplace_back(a->second, b->second);
    }
  }

auto WorldEdit::link(Vob& v) -> std::shared_ptr<zenkit::VirtualObject> {
  v.orig->children.clear();
  for(auto& i:v.child)
    v.orig->children.push_back(link(*i));
  return v.orig;
  }

void WorldEdit::save(const std::filesystem::path& zen) {
  world.world_vobs.clear();
  for(auto& i:rootVob.child)
    if(i->vkind==Vob::Object)
      world.world_vobs.push_back(link(*i));

  auto net = std::make_shared<zenkit::WayNet>();
  std::unordered_map<const Vob*,std::shared_ptr<zenkit::WayPoint>> index;
  for(auto& i:wayGroup->child) {
    auto p = i->way!=nullptr ? std::make_shared<zenkit::WayPoint>(*i->way) : std::make_shared<zenkit::WayPoint>();
    if(i->way==nullptr) {
      p->water_depth = 0;
      p->under_water = false;
      p->direction   = zenkit::Vec3(0, 0, 1);
      }
    p->name     = i->orig->vob_name;
    p->position = i->orig->position;
    // a point that was not turned keeps its direction to the last digit
    if(i->orig->rotation!=wayRotation(p->direction)) {
      auto& z = i->orig->rotation.columns[2];
      p->direction = zenkit::Vec3(z.x, z.y, z.z);
      }
    p->free_point = true;
    index[i.get()] = p;
    net->points.push_back(p);
    }
  for(auto& [a,b]:wayEdges) {
    auto l = index.find(a);
    auto r = index.find(b);
    if(l==index.end() || r==index.end())
      continue; // one end is deleted, and comes back with undo
    // ZenKit writes the list of single points from this flag; points of a way are written with the way
    l->second->free_point = false;
    r->second->free_point = false;
    net->edges.emplace_back(l->second, r->second);
    }
  world.way_net = net;

  // never half a file where a good one was
  auto tmp = zen;
  tmp += ".tmp";
  {
  auto out = zenkit::Write::to(tmp);
  auto ar  = zenkit::WriteArchive::to(out.get(), zenkit::ArchiveFormat::BINARY);
  ar->write_object("%", &world, zenkit::GameVersion::GOTHIC_2);
  ar->write_header();
  }
  std::filesystem::rename(tmp, zen);
  world.world_vobs.clear();
  }

bool WorldEdit::hasWay(const Vob* a, const Vob* b) const {
  for(auto& i:wayEdges)
    if((i.first==a && i.second==b) || (i.first==b && i.second==a))
      return true;
  return false;
  }

void WorldEdit::setWay(const Vob* a, const Vob* b, bool connected) {
  std::erase_if(wayEdges, [&](const Way& i) {
    return (i.first==a && i.second==b) || (i.first==b && i.second==a);
    });
  if(connected && a!=b)
    wayEdges.emplace_back(a, b);
  }

bool WorldEdit::hasName(const Vob& node, std::string_view name) {
  if(node.orig!=nullptr && node.orig->vob_name==name)
    return true;
  for(auto& i:node.child)
    if(hasName(*i, name))
      return true;
  return false;
  }

auto WorldEdit::uniqueName(std::string_view base) const -> std::string {
  // WP_X_2 after WP_X_1: count on instead of adding a second number
  size_t split = base.size();
  while(split>0 && std::isdigit(static_cast<unsigned char>(base[split-1])))
    --split;
  int n = 1;
  if(split<base.size() && split>0 && base[split-1]=='_') {
    n    = std::atoi(std::string(base.substr(split)).c_str())+1;
    base = base.substr(0, split-1);
    }
  for(;; ++n) {
    auto name = std::string(base) + "_" + std::to_string(n);
    if(!hasName(rootVob, name))
      return name;
    }
  }

WorldEdit::Vob* WorldEdit::parentOf(const Vob* v) {
  return parentOf(rootVob, v);
  }

WorldEdit::Vob* WorldEdit::parentOf(Vob& node, const Vob* v) {
  for(auto& i:node.child) {
    if(i.get()==v)
      return &node;
    if(auto p = parentOf(*i, v))
      return p;
    }
  return nullptr;
  }

WorldEdit::~WorldEdit() {
  // views into wview go before it
  nearTrees.clear();
  nearLand = MeshObjects::Mesh();
  if(nearProto!=nullptr) {
    Resources::device().waitIdle();
    nearProto.reset();
    }
  }

// The mesh that is shown and built from: the level's without what was removed, and without what only its file needs
auto WorldEdit::shownMesh() const -> std::shared_ptr<zenkit::Mesh> {
  auto  ret = std::make_shared<zenkit::Mesh>();
  auto& src = world.world_mesh;
  ret->name      = src.name;
  ret->bbox      = src.bbox;
  ret->obb       = src.obb;
  ret->materials = src.materials;
  ret->alpha_test = src.alpha_test;
  ret->vertices  = src.vertices;
  ret->features  = src.features;
  ret->polygons  = src.polygons;
  // light maps are not drawn; without them every triangle says so
  for(auto& i:ret->polygons.lightmap_indices)
    i = -1;
  std::string error;
  edit.apply(*ret, &error);
  if(!error.empty())
    Log::e("land edit: ", error);
  return ret;
  }

Backdrop* WorldEdit::backdrop() {
  return wview!=nullptr ? wview->backdrop() : nullptr;
  }

void WorldEdit::setLand(const LandEdit& e) {
  const bool own = e.own!=edit.own;
  const bool far = e.far!=edit.far;
  edit        = e;
  landChanged = true;
  ++serial;
  auto shared = std::make_shared<const LandEdit>(edit);
  if(own) {
    // drawn anew; what the level collides with in the editor stays as it was loaded
    const auto shown = shownMesh();
    PackedMesh vmesh(*shown,PackedMesh::PK_VisualLnd);
    wview->setLandscape(vmesh);
    if(auto* b = backdrop())
      b->setLevel(shown);
    }
  if(auto* b = backdrop(); b!=nullptr && (far || own))
    b->setEdit(shared);
  }

void WorldEdit::setNeighbours(std::vector<BackdropMesh::Neighbour> list) {
  around      = std::move(list);
  ownPlaces   = true;
  landChanged = true;
  ++serial;
  if(auto* b = backdrop())
    b->setNeighbours(around, bay);
  }

void WorldEdit::tickLand() {
  auto* b = backdrop();
  if(b==nullptr)
    return;
  if(auto near = b->takeNearLand(); near!=nullptr && nearShown)
    applyNear(*near);
  }

void WorldEdit::setNearShown(bool shown) {
  if(shown==nearShown)
    return;
  nearShown = shown;
  if(!shown) {
    nearTrees.clear();
    nearLand = MeshObjects::Mesh();
    }
  else if(auto* b = backdrop()) {
    // it comes anew through takeNearLand(), without the removed pieces
    b->setEdit(std::make_shared<const LandEdit>(edit));
    }
  }

// as World::applyNearLand, without the wall: the editor flies
void WorldEdit::applyNear(BarrierMesh::Result& near) {
  nearTrees.clear();
  nearLand = MeshObjects::Mesh();
  // The renderer keeps what it once drew of a mesh by its address and never lets go of it (DrawBuckets): a mesh that
  // was shown stays alive as long as the level, or the next one at its address is drawn from buffers that are gone
  if(nearProto!=nullptr)
    nearOld.push_back(std::move(nearProto));
  if(!near.land.polygons.material_indices.empty()) {
    nearProto.reset(new ProtoMesh(PackedMesh(near.land,PackedMesh::PK_Visual), nullptr, "BARRIER"));
    nearLand = wview->addStaticView(nearProto.get(),true);
    nearLand.setObjMatrix(Tempest::Matrix4x4::mkIdentity());
    }
  for(auto& o:near.objects) {
    const auto* proto = Resources::loadMesh(o.visual);
    if(proto==nullptr || std::fabs(o.pos[1]+proto->bbox()[0].y-o.ground)>400.f)
      continue;
    auto tree = wview->addStaticView(proto,true);
    tree.setObjMatrix(Tempest::Matrix4x4(o.rot[0], o.rot[3], o.rot[6], o.pos[0],
                                         o.rot[1], o.rot[4], o.rot[7], o.pos[1],
                                         o.rot[2], o.rot[5], o.rot[8], o.pos[2],
                                         0,        0,        0,        1));
    nearTrees.push_back(std::move(tree));
    }
  }

auto WorldEdit::farLandsFile() const -> std::string {
  std::string stem(wname);
  if(auto at = stem.find('.'); at!=std::string::npos)
    stem.resize(at);
  for(auto& c:stem)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return stem + "." + FarLands::Extension;
  }

auto WorldEdit::farLandsText() const -> std::string {
  if(edit.empty() && !ownPlaces)
    return "";
  FarLands::Family f;
  std::string      stem = farLandsFile();
  stem.resize(stem.find('.'));
  f.name = stem + " (Welteditor)";
  f.levels.emplace_back();
  auto& l  = f.levels.back();
  l.world  = stem;
  l.ground = ground;
  l.edit   = edit;
  if(ownPlaces) {
    l.neighbours    = around;
    l.hasNeighbours = true;
    l.bay           = bay;
    l.hasBay        = hasBay;
    l.lands         = lands;
    std::memcpy(l.island, island, sizeof(island));
    }
  return f.text();
  }

void WorldEdit::load(Vob& out, std::vector<std::shared_ptr<zenkit::VirtualObject>>& child) {
  out.child.reserve(child.size());
  for(size_t i=0; i<child.size(); ++i) {
    out.child.emplace_back(std::make_unique<Vob>(nullptr));
    load(*out.child[i], child[i]->children);
    out.child[i]->orig = child[i];
    out.child[i]->orig->children.clear();
    }
  }

bool WorldEdit::isValidVob(const Vob* v) const {
  return isValidVob(rootVob, v);
  }

bool WorldEdit::isValidVob(const Vob& node, const Vob* v) const {
  if(&node==v)
    return true;
  for(size_t i=0; i<node.child.size(); ++i) {
    if(isValidVob(*node.child[i], v))
      return true;
    }
  return false;
  }


CmdNewVob::CmdNewVob(WorldEdit::Vob* vob, WorldEdit::Vob* parent):vob(vob), parent(parent), stash(vob) {
  }

void CmdNewVob::redo(WorldEdit& subj) {
  subj.touchVobs();
  stash->initView(subj);
  if(parent==nullptr)
    parent = &subj.root();
  parent->insert(parent->size(), std::move(stash));
  }

CmdSetWay::CmdSetWay(const WorldEdit::Vob* a, const WorldEdit::Vob* b, bool connected) : a(a), b(b), connected(connected) {
  }

void CmdSetWay::redo(WorldEdit& subj) {
  subj.touchVobs();
  subj.setWay(a, b, connected);
  }

void CmdSetWay::undo(WorldEdit& subj) {
  subj.touchVobs();
  subj.setWay(a, b, !connected);
  }

void CmdNewVob::undo(WorldEdit& subj) {
  subj.touchVobs();
  stash = parent->release(parent->size()-1);
  stash->clearView();
  }


CmdDeleteVob::CmdDeleteVob(WorldEdit::Vob* vob):vob(vob) {
  }

void CmdDeleteVob::redo(WorldEdit& subj) {
  subj.touchVobs();
  parent = findParent(subj.root(), vob);
  assert(parent!=nullptr);
  for(size_t i=0; i<parent->size(); ++i) {
    if(&(*parent)[i]==vob) {
      index = i;
      stash = parent->release(i);
      stash->clearView();
      return;
      }
    }
  }

void CmdDeleteVob::undo(WorldEdit& subj) {
  subj.touchVobs();
  stash->initView(subj);
  parent->insert(index, std::move(stash));
  }

WorldEdit::Vob* CmdDeleteVob::findParent(WorldEdit::Vob& v, const WorldEdit::Vob* dst) {
  for(size_t i=0; i<v.size(); ++i) {
    if(&v[i]==dst)
      return &v;
    if(auto n = findParent(v[i], dst))
      return n;
    }
  return nullptr;
  }

CmdMoveVob::CmdMoveVob(WorldEdit::Vob* vob, Vec3 pos) : vob(vob), pos(pos) {
  auto p = vob->get()->position;
  orig = {p.x, p.y, p.z};
  }

void CmdMoveVob::redo(WorldEdit& subj) {
  subj.touchVobs();
  vob->setPosition(pos);
  }

void CmdMoveVob::undo(WorldEdit& subj) {
  subj.touchVobs();
  vob->setPosition(orig);
  }

bool CmdMoveVob::merge(const Action& prev) {
  if(auto p = dynamic_cast<const CmdMoveVob*>(&prev)) {
    if(p->vob==vob) {
      pos = p->pos;
      return true;
      }
    }
  return false;
  }

CmdRotateVob::CmdRotateVob(WorldEdit::Vob* vob, zenkit::Mat3 ang) : vob(vob), ang(ang) {
  orig = vob->get()->rotation;
  }

void CmdRotateVob::redo(WorldEdit& subj) {
  subj.touchVobs();
  vob->setRotation(ang);
  }

void CmdRotateVob::undo(WorldEdit& subj) {
  subj.touchVobs();
  vob->setRotation(orig);
  }

bool CmdRotateVob::merge(const Action& prev) {
  if(auto p = dynamic_cast<const CmdRotateVob*>(&prev)) {
    if(p->vob==vob) {
      ang = p->ang;
      return true;
      }
    }
  return false;
  }
