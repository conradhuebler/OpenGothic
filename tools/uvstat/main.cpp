// Which faces of a level have a texture mapping that smears (docs/mountain-rim.md).
//
//   UvStatTool <archive or folder of .vdf/.mod>... --world NAME.ZEN [--near x y z radius] [--aniso n]
#include "graphics/rimmesh.h"
#include "graphics/uvfix.h"

#include <zenkit/Texture.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

static std::string upper(std::string s) {
  for(auto& c:s)
    c = char(std::toupper(uint8_t(c)));
  return s;
  }

struct Map { float s1=0, s2=0, area=0; float c[3]={}; float n[3]={}; };

static Map measure(const zenkit::Mesh& m, size_t t, float w, float h) {
  Map r;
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
  r.area = ln*0.5f;
  for(int i=0; i<3; ++i)
    r.c[i] = (&p[0].x)[i]/3.f + (&p[1].x)[i]/3.f + (&p[2].x)[i]/3.f;
  if(la<1e-3f || ln<1e-3f)
    return r;
  r.n[0] = nx/ln;
  r.n[1] = ny/ln;
  r.n[2] = nz/ln;
  const float q1x=la, q2x=(ax*bx+ay*by+az*bz)/la, q2y=ln/la;
  const float du1=(uv[1].x-uv[0].x)*w, dv1=(uv[1].y-uv[0].y)*h;
  const float du2=(uv[2].x-uv[0].x)*w, dv2=(uv[2].y-uv[0].y)*h;
  const float j00=du1/q1x, j10=dv1/q1x;
  const float j01=(du2-j00*q2x)/q2y, j11=(dv2-j10*q2x)/q2y;
  const float a=j00*j00+j10*j10, b=j00*j01+j10*j11, c=j01*j01+j11*j11;
  const float tr=(a+c)*0.5f, d=std::sqrt(std::max(0.f,(a-c)*(a-c)*0.25f+b*b));
  r.s1 = std::sqrt(tr+d);
  r.s2 = std::sqrt(std::max(0.f,tr-d));
  return r;
  }

int main(int argc, char** argv) {
  std::vector<std::filesystem::path> data;
  std::string worldName;
  float near[4] = {}, aniso = 8;
  bool  doNear = false;
  for(int i=1; i<argc; ++i) {
    const std::string a = argv[i];
    if(a=="--world" && i+1<argc)
      worldName = argv[++i];
    else if(a=="--aniso" && i+1<argc)
      aniso = float(std::atof(argv[++i]));
    else if(a=="--near" && i+4<argc) {
      for(float& f:near)
        f = float(std::atof(argv[++i]));
      doNear = true;
      }
    else if(std::filesystem::is_directory(a)) {
      for(auto& f:std::filesystem::recursive_directory_iterator(a)) {
        const auto ext = upper(f.path().extension().string());
        if(ext==".VDF" || ext==".MOD")
          data.push_back(f.path());
        }
      }
    else
      data.push_back(a);
    }
  zenkit::Vfs vfs;
  for(auto& a:data)
    vfs.mount_disk(a, zenkit::VfsOverwriteBehavior::NEWER);
  auto* node = vfs.find(worldName);
  if(node==nullptr) {
    std::fprintf(stderr,"no world\n");
    return 1;
    }
  zenkit::World world;
  auto rd = node->open_read();
  world.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
  auto& level = world.world_mesh;

  std::map<std::string,std::pair<float,float>> texSize;
  auto size = [&](const zenkit::Material& mat) {
    auto it = texSize.find(mat.texture);
    if(it!=texSize.end())
      return it->second;
    std::pair<float,float> s = {256,256};
    std::string n = upper(mat.texture);
    if(auto d=n.rfind('.'); d!=std::string::npos)
      n.resize(d);
    if(auto* f=vfs.find(n+"-C.TEX")) {
      zenkit::Texture tex;
      auto r = f->open_read();
      tex.load(r.get());
      s = {float(tex.width()), float(tex.height())};
      }
    texSize[mat.texture] = s;
    return s;
    };

  auto report = [&](const char* title, const zenkit::Mesh& m) {
    const float limits[] = {4,8,16,32,1e9f};
    size_t count[5] = {};
    double area[5] = {}, total = 0;
    std::map<std::string,std::pair<size_t,double>> byTex;
    std::map<std::string,std::array<float,3>> example;
    for(size_t t=0; t<m.polygons.material_indices.size(); ++t) {
      auto& mat = m.materials[m.polygons.material_indices[t]];
      if(mat.group==zenkit::MaterialGroup::WATER)
        continue;
      const auto [w,h] = size(mat);
      const Map r = measure(m,t,w,h);
      total += r.area;
      const float an = r.s1<=0 ? 2e9f : (r.s2>0 ? r.s1/r.s2 : 2e9f);
      for(int i=0; i<5; ++i)
        if(an>limits[i]) {
          count[i]++;
          area[i] += r.area;
          }
      if(an>aniso) {
        auto& e = byTex[mat.texture];
        if(e.first==0 || r.area>0)
          example[mat.texture] = {r.c[0],r.c[1],r.c[2]};
        e.first++;
        e.second += r.area;
        }
      if(doNear) {
        const float dx=r.c[0]-near[0], dy=r.c[1]-near[1], dz=r.c[2]-near[2];
        if(dx*dx+dy*dy+dz*dz<near[3]*near[3] && an>aniso && r.area>5000)
          std::printf("  %s tri %zu at %.0f %.0f %.0f area %.1f m2 s1 %.4f s2 %.5f normal %.2f %.2f %.2f %s\n",title,t,r.c[0],r.c[1],r.c[2],
                      r.area/1e4f,r.s1,r.s2,r.n[0],r.n[1],r.n[2],mat.texture.c_str());
        }
      }
    std::printf("%s: %zu triangles, %.0f m2\n",title,m.polygons.material_indices.size(),total/1e4);
    for(int i=0; i<5; ++i)
      std::printf("  anisotropy > %-6g %7zu triangles %9.0f m2\n",double(limits[i]),count[i],area[i]/1e4);
    std::vector<std::pair<double,std::string>> top;
    for(auto& [k,v]:byTex)
      top.emplace_back(v.second,k);
    std::sort(top.rbegin(),top.rend());
    for(size_t i=0; i<top.size() && i<40 && !doNear; ++i) {
      auto& e = example[top[i].second];
      std::printf("    %6zu %8.0f m2 %-40s e.g. %.0f %.0f %.0f\n",byTex[top[i].second].first,top[i].first/1e4,top[i].second.c_str(),e[0],e[1],e[2]);
      }
    };
  const auto* ways = world.way_net.get();
  auto sizeByName = [&](const std::string& name) {
    zenkit::Material m;
    m.texture = name;
    return size(m);
    };
  report("world",level);
  auto fix = [&](const char* title, zenkit::Mesh& m) {
    const std::vector<uint32_t> before = m.polygons.feature_indices;
    const auto st = UvFix::apply(m,sizeByName);
    std::map<std::string,std::array<float,9>> byTex; // faces, m2, largest: centre, area, normal
    for(size_t t=0; t<m.polygons.material_indices.size(); ++t) {
      if(before[t*3]==m.polygons.feature_indices[t*3])
        continue;
      const Map r = measure(m,t,1,1);
      auto& e = byTex[m.materials[m.polygons.material_indices[t]].texture];
      if(r.area>e[5]) {
        e[2]=r.c[0]; e[3]=r.c[1]; e[4]=r.c[2]; e[5]=r.area;
        e[6]=r.n[0]; e[7]=r.n[1]; e[8]=r.n[2];
        }
      e[0]+=1;
      e[1]+=r.area/1e4f;
      }
    for(auto& [k,e]:byTex)
      std::printf("    %5.0f faces %8.0f m2 %-44s largest at %.0f %.0f %.0f normal %.2f %.2f %.2f\n",e[0],e[1],k.c_str(),e[2],e[3],e[4],e[6],e[7],e[8]);
    std::printf("%s: fixed %zu triangles, %.0f m2\n",title,st.triangles,st.area/1e4);
    };
  auto skirts = RimMesh::slopes(level,ways);
  report("slopes",skirts);
  fix("world",level);
  report("world fixed",level);
  skirts = RimMesh::slopes(level,ways);
  fix("slopes",skirts);
  report("slopes fixed",skirts);
  return 0;
  }
