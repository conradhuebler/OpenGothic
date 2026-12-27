#include "inventoryrenderer.h"

#include <Tempest/Application>

#include <algorithm>
#include <cmath>

#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "graphics/mdlvisual.h"
#include "graphics/mesh/pose.h"
#include "graphics/mesh/protomesh.h"

#include "shaders.h"

using namespace Tempest;

InventoryRenderer::InventoryRenderer()
  :visual(scene,std::pair<Vec3,Vec3>()),itmGroup(visual) {
  Tempest::Matrix4x4 p, mv, shMv[Resources::ShadowLayers];
  p.identity();
  mv.identity();
  mv.scale(0.8f,1.f,1.f);
  scene.setViewProject(mv,p,0,1,shMv);
  }

Vec3 InventoryRenderer::itemRotation(const zenkit::IItem& itData) {
  ItmFlags flg = ItmFlags(itData.main_flag);

  float rotx = float(itData.inv_rot_x);
  float roty = float(itData.inv_rot_y);
  float rotz = float(itData.inv_rot_z);

  if(flg&(ITM_CAT_NF | ITM_CAT_FF | ITM_CAT_MUN)) {
    static const float invX = -45;
    static const float invY = 0;
    static const float invZ = 90;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  else if(flg&ITM_CAT_ARMOR) {
    static const float invX = 0;
    static const float invY = -90;
    static const float invZ = 180;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  else if(flg&ITM_CAT_RUNE) {
    static const float invX = 90;
    static const float invY = 0;
    static const float invZ = 90;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  else if((flg&ITM_CAT_MAGIC) || (ItmFlags(itData.flags)&ITM_RING)) {
    static const float invX = 200;
    static const float invY = 0;
    static const float invZ = 90;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  else if(flg&ITM_CAT_POTION) {
    static const float invX = 180;
    static const float invY = 0;
    static const float invZ = 0;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  else if(flg&ITM_CAT_FOOD) {
    static const float invX = 180;
    static const float invY = 0;
    static const float invZ = 45;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  else if(flg&ITM_CAT_DOCS) {
    static const float invX = 180;
    static const float invY = 90;
    static const float invZ = -90;
    return Vec3(invX, invY, invZ);
    }
  else if(flg&ITM_CAT_NONE) {
    static float invXa = 135;
    static float invYa = 90;
    static float invZa = 45;
    //invXa++;
    return Vec3(invXa-rotx, invYa-roty, invZa-rotz);
    } else {
    static const float invX = 180;
    static const float invY = -90;
    static const float invZ = -90;
    return Vec3(invX+rotx, invY+roty, invZ+rotz);
    }
  }

void InventoryRenderer::draw(Tempest::Encoder<CommandBuffer>& cmd) {
  Tempest::Matrix4x4 mv = Tempest::Matrix4x4::mkIdentity();
  mv.translate(0, 0, 0.5f);
  mv.scale(0.8f,1.f,1.f);

  // the items of the grid are between 0.25 and 0.75
  static const uint64_t turn = 9000; // milliseconds
  Tempest::Matrix4x4 front = Tempest::Matrix4x4::mkIdentity();
  front.translate(0, 0, 0.12f);
  front.scale(1.f, 1.f, 0.1f);

  for(auto& i:items) {
    auto& pso  = i.preview ? Shaders::inst().inventoryPreview : Shaders::inst().inventory;
    auto  view = mv;
    view.scale(1, 1, 0.25f);
    if(i.preview) {
      view = front;
      view.rotateOY(360.f*float((Application::tickCount()-i.since)%turn)/float(turn));
      }
    cmd.setViewport(i.x,i.y,i.w,i.h);
    for(size_t r=0;r<i.mesh.nodesCount();++r) {
      auto  n = i.mesh.node(r);
      auto& m = n.material();

      if(auto s = n.mesh()) {
        auto sl = n.meshSlice();
        auto p  = view;
        p.mul(n.position());
        p.mul(i.viewMat);

        cmd.setBinding(0, *m.tex);
        cmd.setPushData(p);
        cmd.setPipeline(pso);
        cmd.draw(s->vbo, s->ibo, sl.first, sl.second);
        }
      }
    }

  if(doll.parts.empty())
    return;
  cmd.setViewport(doll.x,doll.y,doll.w,doll.h);
  for(auto& i:doll.parts) {
    cmd.setBinding(0, *i.tex);
    cmd.setPushData(i.mvp);
    if(i.skin!=nullptr) {
      cmd.setBinding(1, doll.bones);
      cmd.setPipeline(Shaders::inst().inventorySkinned);
      cmd.draw(*i.skin, *i.ibo, i.first, i.count);
      } else {
      cmd.setPipeline(Shaders::inst().inventory);
      cmd.draw(*i.vbo, *i.ibo, i.first, i.count);
      }
    }
  }

void InventoryRenderer::drawDoll(int x, int y, int w, int h, ::Npc& npc, float angle) {
  auto& visual = npc.mdlVisual();
  auto& pose   = visual.pose();
  if(w<=0 || h<=0 || pose.boneCount()==0)
    return;
  visual.syncAttaches();

  // height from the bones, with room for the head and helmet above and the soles below
  float top = -1e6f, bottom = 1e6f;
  Vec3  mid = {};
  for(size_t i=0; i<pose.boneCount(); ++i) {
    Vec3 at = {};
    pose.bone(i).project(at);
    top    = std::max(top,at.y);
    bottom = std::min(bottom,at.y);
    }
  top    += 30.f;
  bottom -= 8.f;
  if(top-bottom<50.f)
    return;
  float sy = 1.9f/(top-bottom);
  float sx = sy*float(h)/float(w);
  if(130.f*sx>1.9f) {
    const float k = 1.9f/(130.f*sx);
    sx *= k;
    sy *= k;
    }
  if(pose.boneCount()>0)
    pose.bone(0).project(mid);

  auto view = Matrix4x4::mkIdentity();
  view.translate(0,0,0.5f);
  view.scale(sx,-sy,0.0015f);
  view.rotateOY(angle);
  view.translate(-mid.x,-(top+bottom)*0.5f,-mid.z);

  auto world = visual.transform();
  world.inverse();

  doll.x = x;
  doll.y = y;
  doll.w = w;
  doll.h = h;
  doll.bones = Resources::ssbo(pose.transform(), pose.boneCount()*sizeof(Matrix4x4));

  std::vector<const MeshObjects::Mesh*> parts;
  visual.dollParts(parts);
  for(size_t id=0; id<parts.size(); ++id) {
    auto& mesh  = *parts[id];
    auto* proto = mesh.protoMesh();
    // heads and weapons may be plain meshes without a ProtoMesh
    const size_t fixed = proto!=nullptr ? proto->submeshId.size() : mesh.nodesCount();
    for(size_t i=0; i<mesh.nodesCount() && i<fixed; ++i) {
      auto n = mesh.node(i);
      if(auto s = n.mesh()) {
        const auto slice = n.meshSlice();
        DollPart p;
        p.tex   = n.material().tex;
        p.vbo   = &s->vbo;
        p.ibo   = &s->ibo;
        p.first = slice.first;
        p.count = slice.second;
        p.mvp   = view;
        p.mvp.mul(world);
        p.mvp.mul(n.position());
        if(p.tex!=nullptr)
          doll.parts.push_back(p);
        }
      }
    // the skinned pieces of the body follow the fixed ones
    size_t at = fixed;
    if(proto==nullptr)
      continue;
    for(auto& skin:proto->skined) {
      for(auto& sub:skin.sub) {
        if(at>=mesh.nodesCount())
          break;
        DollPart p;
        p.tex   = mesh.node(at).material().tex;
        p.skin  = &skin.vbo;
        p.ibo   = &skin.ibo;
        p.first = sub.iboOffset;
        p.count = sub.iboSize;
        p.mvp   = view;
        if(id==0 && p.tex!=nullptr && skin.bonesCount<=pose.boneCount())
          doll.parts.push_back(p);
        ++at;
        }
      }
    }
  }

void InventoryRenderer::reset(bool full) {
  items.clear();
  doll.parts.clear();
  if(!doll.bones.isEmpty())
    Resources::recycle(std::move(doll.bones));
  }

void InventoryRenderer::drawItem(int x, int y, int w, int h, const ::Item& item) {
  auto& itData = item.handle();
  if(auto mesh = Resources::loadMesh(itData.visual)) {
    auto     bbox = mesh->bbox();
    float    sz   = (bbox[1]-bbox[0]).length();
    auto     mv   = (bbox[1]+bbox[0])*0.5f;

    mv = Vec3(mv.x,mv.y,mv.z);

    sz = 2.f/sz;
    if(sz>0.1f)
      sz=0.1f;

    Tempest::Matrix4x4 mat;
    mat.identity();

    auto rot = itemRotation(itData);
    mat.rotateOX(rot.x);
    mat.rotateOZ(rot.z);
    mat.rotateOY(rot.y);

    for(int i=0; i<3; ++i){
      auto trX = mat.at(i,0);
      auto trY = mat.at(i,2);
      mat.set(i,0,trY);
      mat.set(i,2,trX);
      }
    mat.scale(sz);
    mat.translate(-mv);

    Itm itm;
    itm.mesh = MeshObjects::Mesh(itmGroup,*mesh,itData.material,0,itData.material,false);
    itm.mesh.setObjMatrix(Matrix4x4::mkIdentity());
    itm.viewMat = mat;
    itm.x    = x;
    itm.y    = y;
    itm.w    = w;
    itm.h    = h;
    items.push_back(std::move(itm));
    }
  }

void InventoryRenderer::drawPreview(int x, int y, int size, const ::Item& item, uint64_t since) {
  const size_t count = items.size();
  drawItem(x,y,size,size,item);
  if(items.size()==count)
    return;

  auto&       itm  = items.back();
  const auto* bbox = Resources::loadMesh(item.handle().visual)->bbox();
  // the cylinder the item stays in while it turns
  float reach = 0.f;
  for(int i=0; i<8; ++i) {
    Vec3 at((i&1) ? bbox[1].x : bbox[0].x, (i&2) ? bbox[1].y : bbox[0].y, (i&4) ? bbox[1].z : bbox[0].z);
    itm.viewMat.project(at);
    reach = std::max({reach, std::hypot(at.x,at.z), std::abs(at.y)});
    }
  if(reach>0.f) {
    auto mat = Matrix4x4::mkIdentity();
    mat.scale(1.f/reach);
    mat.mul(itm.viewMat);
    itm.viewMat = mat;
    }
  itm.preview = true;
  itm.since   = since;
  }
