#include "uvfix.h"
#include "rimmesh.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

// natural rock and ground has nothing that is stretched on purpose; anything else only if it is as good as degenerate
constexpr float RockLimit  = 8;
constexpr float OtherLimit = 64;
constexpr float MinArea    = 2500; // cm^2: a smaller face shows no streaks
constexpr float GoodLimit  = 3;    // faces the usual size of a texture is taken from

struct Face {
  float du = 0, dv = 0; // texels per cm: most and least
  float area = 0;
  float n[3] = {};
  };

Face measure(const zenkit::Mesh& m, size_t t, float w, float h) {
  zenkit::Vec3 p[3];
  zenkit::Vec2 uv[3];
  for(int i=0; i<3; ++i) {
    p[i]  = m.vertices[m.polygons.vertex_indices[t*3+size_t(i)]];
    uv[i] = m.features[m.polygons.feature_indices[t*3+size_t(i)]].texture;
    }
  const float ax=p[1].x-p[0].x, ay=p[1].y-p[0].y, az=p[1].z-p[0].z;
  const float bx=p[2].x-p[0].x, by=p[2].y-p[0].y, bz=p[2].z-p[0].z;
  const float nx=ay*bz-az*by, ny=az*bx-ax*bz, nz=ax*by-ay*bx;
  const float la=std::sqrt(ax*ax+ay*ay+az*az), ln=std::sqrt(nx*nx+ny*ny+nz*nz);

  Face r;
  if(la<1e-3f || ln<1e-3f)
    return r;
  r.area = ln*0.5f;
  r.n[0] = nx/ln;
  r.n[1] = ny/ln;
  r.n[2] = nz/ln;
  // uv by the two axes of the plane of the face
  const float q1x=la, q2x=(ax*bx+ay*by+az*bz)/la, q2y=ln/la;
  const float du1=(uv[1].x-uv[0].x)*w, dv1=(uv[1].y-uv[0].y)*h;
  const float du2=(uv[2].x-uv[0].x)*w, dv2=(uv[2].y-uv[0].y)*h;
  const float j00=du1/q1x, j10=dv1/q1x;
  const float j01=(du2-j00*q2x)/q2y, j11=(dv2-j10*q2x)/q2y;
  const float a=j00*j00+j10*j10, b=j00*j01+j10*j11, c=j01*j01+j11*j11;
  const float tr=(a+c)*0.5f, d=std::sqrt(std::max(0.f,(a-c)*(a-c)*0.25f+b*b));
  r.du = std::sqrt(tr+d);
  r.dv = std::sqrt(std::max(0.f,tr-d));
  return r;
  }

bool isSurface(const zenkit::Material& m) {
  if(m.group==zenkit::MaterialGroup::WATER)
    return false;
  // cut outs, glass and the like; waterfalls and other moving textures
  if(m.alpha_func!=zenkit::AlphaFunction::NONE && m.alpha_func!=zenkit::AlphaFunction::DEFAULT)
    return false;
  if(m.texture_anim_map_mode!=zenkit::AnimationMapping::NONE || m.texture_anim_fps>0)
    return false;
  // invisible by its name, though the material does not say so
  if(m.texture.find("FULLALPHA")!=std::string::npos)
    return false;
  return !m.texture.empty();
  }

}

UvFix::Stats UvFix::apply(zenkit::Mesh& mesh, const TexSize& size) {
  auto&        mid  = mesh.polygons.material_indices;
  auto&        feat = mesh.polygons.feature_indices;
  const size_t mats = mesh.materials.size();

  std::vector<std::pair<float,float>> dim(mats,{256.f,256.f});
  std::vector<bool>                   surface(mats), rock(mats);
  for(size_t i=0; i<mats; ++i) {
    surface[i] = isSurface(mesh.materials[i]);
    if(!surface[i])
      continue;
    rock[i] = RimMesh::isNaturalRock(mesh.materials[i]);
    dim[i]  = size(mesh.materials[i].texture);
    }

  std::vector<std::vector<float>> usual(mats);
  std::vector<std::pair<uint32_t,Face>> bad;
  for(size_t t=0; t<mid.size(); ++t) {
    const size_t mat = mid[t];
    if(!surface[mat])
      continue;
    const Face  f     = measure(mesh,t,dim[mat].first,dim[mat].second);
    const float limit = rock[mat] ? RockLimit : OtherLimit;
    if(f.area<=0.f)
      continue;
    if(f.du>f.dv*limit || f.du<=0.f) {
      if(f.area>=MinArea)
        bad.emplace_back(uint32_t(t),f);
      }
    else if(f.du<f.dv*GoodLimit) {
      usual[mat].push_back(std::sqrt(f.du*f.dv));
      }
    }

  Stats ret;
  std::vector<float> median(mats,0.f);
  for(auto& [t,f]:bad) {
    const size_t mat = mid[t];
    float& med = median[mat];
    if(med<=0.f) {
      auto& u = usual[mat];
      if(!u.empty()) {
        std::nth_element(u.begin(), u.begin()+std::ptrdiff_t(u.size()/2), u.end());
        med = u[u.size()/2];
        }
      if(med<=0.f)
        med = 0.5f; // a texture of 256 texels over five metres
      }
    // the finer direction of the face is what the level meant, within reason
    const float density = std::clamp(f.du, med*0.5f, med*2.f);

    const float ax = std::abs(f.n[0]), ay = std::abs(f.n[1]), az = std::abs(f.n[2]);
    zenkit::Vec2 uv[3];
    for(int i=0; i<3; ++i) {
      auto& p = mesh.vertices[mesh.polygons.vertex_indices[t*3+size_t(i)]];
      float u = p.x, v = -p.y;
      if(ay>=ax && ay>=az)
        v = p.z;
      else if(ax>=az)
        u = p.z;
      uv[i] = zenkit::Vec2(u*density/dim[mat].first, v*density/dim[mat].second);
      }
    // whole repeats change nothing and keep the numbers small
    const float u0 = std::floor(uv[0].x), v0 = std::floor(uv[0].y);
    for(int i=0; i<3; ++i) {
      auto ft = mesh.features[feat[t*3+size_t(i)]];
      ft.texture = zenkit::Vec2(uv[i].x-u0, uv[i].y-v0);
      feat[t*3+size_t(i)] = uint32_t(mesh.features.size());
      mesh.features.push_back(ft);
      }
    ++ret.triangles;
    ret.area += f.area;
    }
  return ret;
  }
