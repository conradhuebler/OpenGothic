#include "waterflow.h"

#include <algorithm>
#include <cmath>

using namespace Tempest;

WaterFlow::WaterFlow(const zenkit::Mesh& mesh) {
  auto& ibo  = mesh.polygons.vertex_indices;
  auto& feat = mesh.polygons.feature_indices;
  auto& mid  = mesh.polygons.material_indices;

  for(size_t i=0; i<mid.size(); ++i) {
    if(mid[i]>=mesh.materials.size() || i*3+2>=ibo.size() || i*3+2>=feat.size())
      continue;
    auto& m = mesh.materials[mid[i]];
    if(m.group!=zenkit::MaterialGroup::WATER || m.texture_anim_map_mode==zenkit::AnimationMapping::NONE)
      continue;
    // whole milliseconds a repeat of the texture, as the renderer counts (Material::texAniMapDirPeriod)
    const int px = m.texture_anim_map_dir.x!=0.f ? int(1.f/m.texture_anim_map_dir.x) : 0;
    const int py = m.texture_anim_map_dir.y!=0.f ? int(1.f/m.texture_anim_map_dir.y) : 0;
    if(px==0 && py==0)
      continue;

    Tri  t;
    Vec2 uv[3];
    for(size_t k=0; k<3; ++k) {
      auto& v = mesh.vertices[ibo[i*3+k]];
      auto& f = mesh.features[feat[i*3+k]];
      t.p[k]  = Vec3(v.x,v.y,v.z);
      uv[k]   = Vec2(f.texture.x,f.texture.y);
      }
    const Vec3  e1 = t.p[1]-t.p[0], e2 = t.p[2]-t.p[0];
    const Vec3  n  = Vec3::crossProduct(e1,e2);
    const float nl = n.length();
    // a waterfall is no place to swim
    if(nl<=0.f || std::abs(n.y)<0.5f*nl)
      continue;
    const Vec2  d1 = uv[1]-uv[0], d2 = uv[2]-uv[0];
    const float det = d1.x*d2.y - d2.x*d1.y;
    if(std::abs(det)<1e-14f)
      continue;
    // pos = tangent*u + bitangent*v; the animation moves the picture by -1/period per millisecond
    const Vec3 tangent   = (e1*d2.y - e2*d1.y)/det;
    const Vec3 bitangent = (e2*d1.x - e1*d2.x)/det;
    Vec3 flow;
    if(px!=0)
      flow += tangent*(-1000.f/float(px));
    if(py!=0)
      flow += bitangent*(-1000.f/float(py));
    flow.y = 0;
    const float speed = flow.length();
    if(!(speed>1.f) || speed>MaxSpeed)
      continue;
    t.flow = flow;

    const float x0 = std::min({t.p[0].x,t.p[1].x,t.p[2].x}), x1 = std::max({t.p[0].x,t.p[1].x,t.p[2].x});
    const float z0 = std::min({t.p[0].z,t.p[1].z,t.p[2].z}), z1 = std::max({t.p[0].z,t.p[1].z,t.p[2].z});
    for(int z=int(std::floor(z0/Cell)); z<=int(std::floor(z1/Cell)); ++z)
      for(int x=int(std::floor(x0/Cell)); x<=int(std::floor(x1/Cell)); ++x)
        cells[key(x,z)].push_back(uint32_t(tris.size()));
    tris.push_back(t);
    }
  }

Vec3 WaterFlow::at(const Vec3& pos) const {
  if(tris.empty() || !std::isfinite(pos.x) || !std::isfinite(pos.z))
    return Vec3();
  auto it = cells.find(key(int(std::floor(pos.x/Cell)),int(std::floor(pos.z/Cell))));
  if(it==cells.end())
    return Vec3();
  Vec3  ret;
  float best = Above+Below;
  for(auto id:it->second) {
    auto& t = tris[id];
    // seen from above: inside the triangle, and how high its surface is there
    const float ax = t.p[1].x-t.p[0].x, az = t.p[1].z-t.p[0].z;
    const float bx = t.p[2].x-t.p[0].x, bz = t.p[2].z-t.p[0].z;
    const float det = ax*bz - bx*az;
    if(det==0.f)
      continue;
    const float px = pos.x-t.p[0].x, pz = pos.z-t.p[0].z;
    const float u  = (px*bz - bx*pz)/det;
    const float v  = (ax*pz - px*az)/det;
    if(u<0.f || v<0.f || u+v>1.f)
      continue;
    const float y = t.p[0].y + (t.p[1].y-t.p[0].y)*u + (t.p[2].y-t.p[0].y)*v;
    if(pos.y>y+Above || pos.y<y-Below)
      continue;
    const float d = std::abs(pos.y-y);
    if(d<best) {
      best = d;
      ret  = t.flow;
      }
    }
  return ret;
  }
