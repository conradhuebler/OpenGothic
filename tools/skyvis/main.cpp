// Computes the light of the sky for a level ahead of the game and checks the result (docs/sky-visibility.md).
//
//   SkyVisTool --data <folder with .vdf/.mod> [--data ...] --world NAME.ZEN [--g1]
//              [--quality fine|quick] [--voxel cm] [--rays n] [--bounces n] [--tolerance x] [--no-objects]
//              [--cache <folder of the saves>]      write <folder>/cache/<world>.skyvis-<hash>.bin
//              [--materials]                        what blocks the light and what does not
//              [--path x y z [--tsv file]]          from a place along the way net to the open, with the reference
//              [--points n]                         random places on the surfaces against the reference
//              [--stats]                            the places of the way net: how much light, how much of it thrown back
#include "graphics/skyvis.h"

#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <queue>
#include <string>
#include <thread>
#include <atomic>

using Tempest::Vec3;

static std::string upper(std::string s) {
  for(auto& c:s)
    c = char(std::toupper(uint8_t(c)));
  return s;
  }

static Vec3 add(const Vec3& a, const Vec3& b, float s = 1.f) {
  return Vec3(a.x+b.x*s, a.y+b.y*s, a.z+b.z*s);
  }

static float dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y) + (a.z-b.z)*(a.z-b.z));
  }

// CIE Standard General Sky, relative luminance of a sky element (ISO 15469:2004(E) / CIE S 011/E:2003; the standard
// itself was not at hand, formula and numbers are as other works give them, e.g. Tsang, Li, Li, Frontiers in
// Sustainable Cities 4, 2022, doi:10.3389/frsc.2022.792997, table 1):
// L ~ phi(Z) f(chi), with the gradation phi(Z) = 1 + a exp(b / cos Z) and the indicatrix
// f(chi) = 1 + c (exp(d chi) - exp(d pi/2)) + e cos^2 chi. Z: angle from the zenith, chi: angle to the sun.
struct CieSky {
  float a, b, c, d, e;
  Vec3  sun;
  float operator()(const Vec3& dir) const {
    const float cosZ = std::max(dir.y, 0.01f);
    const float chi  = std::acos(std::clamp(dir.x*sun.x + dir.y*sun.y + dir.z*sun.z, -1.f, 1.f));
    const float grad = 1.f + a*std::exp(b/cosZ);
    const float ind  = 1.f + c*(std::exp(d*chi) - std::exp(d*float(M_PI)*0.5f)) + e*std::cos(chi)*std::cos(chi);
    return grad*ind;
    }
  };

template <class F>
static void parallel(size_t count, const F& fn) {
  std::atomic<size_t>      next{0};
  std::vector<std::thread> pool;
  const int                threads = std::max(1, int(std::thread::hardware_concurrency())-2);
  auto                     work    = [&]() {
    for(size_t i=next++; i<count; i=next++)
      fn(i);
    };
  for(int i=1; i<threads; ++i)
    pool.emplace_back(work);
  work();
  for(auto& t:pool)
    t.join();
  }

struct Percentiles {
  std::vector<double> v;
  void   add(double x) { v.push_back(x); }
  double at(double p) {
    if(v.empty())
      return 0;
    std::sort(v.begin(), v.end());
    return v[std::min(v.size()-1, size_t(p*double(v.size())))];
    }
  double mean() const {
    double s = 0;
    for(auto x:v)
      s += x;
    return v.empty() ? 0 : s/double(v.size());
    }
  double rms() const {
    double s = 0;
    for(auto x:v)
      s += x*x;
    return v.empty() ? 0 : std::sqrt(s/double(v.size()));
    }
  };

int main(int argc, char** argv) {
  std::vector<std::string> data;
  std::string              worldName, cache, tsv;
  SkyVis::Quality          q = SkyVis::fine();
  bool   noBake = false, g1 = false, objects = true, materials = false, stats = false, havePath = false;
  Vec3   pathFrom;
  std::vector<Vec3> probes;
  std::vector<std::pair<Vec3, Vec3>> debugAt;
  int    points = 0;
  for(int i=1; i<argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> std::string { return i+1<argc ? argv[++i] : ""; };
    if(a=="--data")
      data.push_back(next());
    else if(a=="--world")
      worldName = next();
    else if(a=="--g1")
      g1 = true;
    else if(a=="--quality") {
      const float tol = q.tolerance;
      (void)tol;
      q = next()=="quick" ? SkyVis::quick() : SkyVis::fine();
      }
    else if(a=="--voxel")
      q.voxel = std::stof(next());
    else if(a=="--rays")
      q.rays = std::stoi(next());
    else if(a=="--bounces")
      q.bounces = std::stoi(next());
    else if(a=="--albedo")
      q.albedo = std::stof(next());
    else if(a=="--tolerance")
      q.tolerance = std::stof(next());
    else if(a=="--threads")
      q.threads = std::stoi(next());
    else if(a=="--no-objects")
      objects = false;
    else if(a=="--cache")
      cache = next();
    else if(a=="--no-bake")
      noBake = true;
    else if(a=="--materials")
      materials = true;
    else if(a=="--stats")
      stats = true;
    else if(a=="--points")
      points = std::stoi(next());
    else if(a=="--tsv")
      tsv = next();
    else if(a=="--probe") {
      Vec3 v;
      v.x = std::stof(next());
      v.y = std::stof(next());
      v.z = std::stof(next());
      probes.push_back(v);
      }
    else if(a=="--debug") {
      Vec3 v, n;
      v.x = std::stof(next()); v.y = std::stof(next()); v.z = std::stof(next());
      n.x = std::stof(next()); n.y = std::stof(next()); n.z = std::stof(next());
      debugAt.push_back({v, n});
      }
    else if(a=="--path") {
      pathFrom.x = std::stof(next());
      pathFrom.y = std::stof(next());
      pathFrom.z = std::stof(next());
      havePath   = true;
      }
    else {
      std::fprintf(stderr, "unknown argument %s\n", a.c_str());
      return 2;
      }
    }
  if(data.empty() || worldName.empty()) {
    std::fprintf(stderr, "usage: SkyVisTool --data <folder> --world NAME.ZEN [options], see the head of tools/skyvis/main.cpp\n");
    return 2;
    }

  zenkit::Vfs vfs;
  {
    std::vector<std::filesystem::path> archives;
    for(auto& d:data) {
      std::error_code ec;
      for(auto& f:std::filesystem::recursive_directory_iterator(d, std::filesystem::directory_options::skip_permission_denied, ec)) {
        const auto ext = upper(f.path().extension().string());
        if(f.is_regular_file(ec) && (ext==".VDF" || ext==".MOD"))
          archives.push_back(f.path());
        }
      }
    std::sort(archives.begin(), archives.end());
    for(auto& a:archives) {
      try {
        vfs.mount_disk(a, zenkit::VfsOverwriteBehavior::NEWER);
        }
      catch(const std::exception& e) {
        std::fprintf(stderr, "skipped %s: %s\n", a.string().c_str(), e.what());
        }
      }
  }
  if(worldName=="?") {
    // the levels in the archives
    std::vector<const zenkit::VfsNode*> stack = {&vfs.root()};
    while(!stack.empty()) {
      auto* n = stack.back();
      stack.pop_back();
      for(auto& c:n->children()) {
        if(c.type()==zenkit::VfsNodeType::DIRECTORY)
          stack.push_back(&c);
        else if(c.name().size()>4 && upper(c.name().substr(c.name().size()-4))==".ZEN") {
          auto rd = c.open_read();
          rd->seek(0, zenkit::Whence::END);
          std::printf("%s\t%zu\n", c.name().c_str(), size_t(rd->tell()));
          }
        }
      }
    return 0;
    }
  auto* node = vfs.find(upper(worldName));
  if(node==nullptr) {
    std::fprintf(stderr, "no %s in the archives\n", worldName.c_str());
    return 1;
    }
  zenkit::World world;
  {
    auto rd = node->open_read();
    world.load(rd.get(), g1 ? zenkit::GameVersion::GOTHIC_1 : zenkit::GameVersion::GOTHIC_2);
  }
  SkyVis::Opener open = [&](std::string_view name) -> std::unique_ptr<zenkit::Read> {
    auto* n = vfs.find(name);
    return n!=nullptr ? n->open_read() : nullptr;
    };

  auto       clock = std::chrono::steady_clock::now();
  auto       lap   = [&]() {
    const auto   now = std::chrono::steady_clock::now();
    const double s   = std::chrono::duration<double>(now-clock).count();
    clock = now;
    return s;
    };
  const auto geometry = SkyVis::collect(world, open, objects);
  std::printf("world %s: %zu triangles of the level, %zu of objects, collected in %.2f s\n", worldName.c_str(),
              geometry.levelTriangles, geometry.idx.size()/3-geometry.levelTriangles, lap());
  const uint64_t hash = geometry.hash();
  std::printf("geometry hash %016llx (%.3f s), albedo of the land %.3f\n", static_cast<unsigned long long>(hash), lap(), double(geometry.landAlbedo));

  {
    // which way the triangles face: most of the flat area of a level is ground, seen from above
    double up[2] = {}, down[2] = {};
    for(size_t t=0; t<geometry.idx.size()/3; ++t) {
      const Vec3 a = geometry.vert[geometry.idx[t*3]], b = geometry.vert[geometry.idx[t*3+1]], c = geometry.vert[geometry.idx[t*3+2]];
      const Vec3 n = Vec3::crossProduct(b-a, c-a);
      const float l = n.length();
      if(l<=0 || std::abs(n.y)<0.9f*l)
        continue;
      (n.y>0 ? up : down)[t<geometry.levelTriangles ? 0 : 1] += double(l)*0.5e-4;
      }
    std::printf("flat area facing up/down: level %.0f / %.0f m2, objects %.0f / %.0f m2\n", up[0], down[0], up[1], down[1]);
  }
  if(materials) {
    // area by what the material does to the light
    std::map<std::string, double> area;
    auto& m = world.world_mesh;
    for(size_t i=0; i<m.polygons.material_indices.size(); ++i) {
      const auto& mat = m.materials[m.polygons.material_indices[i]];
      const auto& a = m.vertices[m.polygons.vertex_indices[i*3]], &b = m.vertices[m.polygons.vertex_indices[i*3+1]],
                 &c = m.vertices[m.polygons.vertex_indices[i*3+2]];
      const Vec3 e1(b.x-a.x, b.y-a.y, b.z-a.z), e2(c.x-a.x, c.y-a.y, c.z-a.z);
      const Vec3 n = Vec3::crossProduct(e1, e2);
      std::string key = mat.group==zenkit::MaterialGroup::WATER ? "water" : ("alpha_func " + std::to_string(int(mat.alpha_func)));
      if(mat.texture.empty())
        key += " no texture";
      area[key] += 0.5*double(n.length())*1e-4;
      }
    for(auto& i:area)
      std::printf("  %-28s %12.0f m2\n", i.first.c_str(), i.second);

    // Share of the light the surfaces throw back: the mean colour kept in the head of each texture, as linear
    // light, weighted by the area the texture covers
    static const char* group[] = {"undefined", "metal", "stone", "wood", "earth", "water", "snow"};
    double sumA[8] = {}, sumW[8] = {};
    std::map<std::string, float> known;
    for(size_t i=0; i<m.polygons.material_indices.size(); ++i) {
      const auto& mat = m.materials[m.polygons.material_indices[i]];
      if(mat.texture.empty() || mat.group==zenkit::MaterialGroup::WATER)
        continue;
      auto it = known.find(mat.texture);
      if(it==known.end()) {
        float       alb  = -1;
        std::string name = upper(mat.texture);
        name = name.substr(0, name.rfind('.')) + "-C.TEX";
        if(auto rd = open(name)) {
          uint32_t h[9];
          for(auto& w:h)
            w = rd->read_uint();
          if(h[0]==0x5845545A) {
            float sum = 0;
            for(int k=0; k<3; ++k) {
              // as the renderer turns a texel into an albedo (textureAlbedo, shader/lighting/tonemapping.glsl)
              const float c = float((h[8]>>(8*k))&0xFF)/255.f;
              const float x = std::clamp(std::pow(c, 2.2f)*0.78f+0.001f, 0.f, 1.f);
              sum += (-0.59f*x + 0.03f - std::sqrt(-1.0127f*x*x + 1.3702f*x + 0.0009f))/(2.f*(2.43f*x - 2.51f))*5.f;
              }
            alb = sum/3.f;
            }
          }
        it = known.emplace(mat.texture, alb).first;
        }
      if(it->second<0)
        continue;
      const auto& a = m.vertices[m.polygons.vertex_indices[i*3]], &b = m.vertices[m.polygons.vertex_indices[i*3+1]],
                 &c = m.vertices[m.polygons.vertex_indices[i*3+2]];
      const double w = 0.5*double(Vec3::crossProduct(Vec3(b.x-a.x, b.y-a.y, b.z-a.z), Vec3(c.x-a.x, c.y-a.y, c.z-a.z)).length())*1e-4;
      const int    g = std::min(int(mat.group), 6);
      sumA[g] += w*double(it->second);
      sumW[g] += w;
      sumA[7] += w*double(it->second);
      sumW[7] += w;
      }
    for(int g=0; g<7; ++g)
      if(sumW[g]>0)
        std::printf("  albedo %-10s %.3f over %10.0f m2\n", group[g], sumA[g]/sumW[g], sumW[g]);
    std::printf("  albedo %-10s %.3f over %10.0f m2\n", "all", sumA[7]/std::max(sumW[7], 1.0), sumW[7]);
    }

  SkyVis::Tracer tracer(geometry);
  std::printf("ray tree built in %.2f s\n", lap());

  if(noBake)
    return 0;
  SkyVis vis;
  const auto file = (cache.empty() ? std::filesystem::path(".") : std::filesystem::path(cache)) / SkyVis::cacheFile(worldName, hash);
  if(!cache.empty() && vis.load(file, hash) && vis.qualityTag==q.tag()) {
    std::printf("read %s\n", file.string().c_str());
    }
  else {
    SkyVis::Stats st;
    vis = SkyVis::bake(geometry, tracer, q, &st);
    std::printf("baked in %.1f s: voxel %.0f cm, %d rays, %d bounces; grid %dx%dx%d cells of %.0f cm, %zu probes computed, "
                "bricks %zu of %zu kept, %.1f MiB\n",
                st.seconds, q.voxel, q.rays, q.bounces, vis.dims[0], vis.dims[1], vis.dims[2], vis.cell, st.probes,
                st.bricksKept, st.bricksTried, double(vis.byteSize())/1048576.0);
    if(!cache.empty()) {
      const bool ok = vis.save(file);
      std::printf("%s %s\n", ok ? "wrote" : "could not write", file.string().c_str());
      }
    }
  lap();

  if(std::getenv("SKYVIS_NOSEES")!=nullptr)
    for(auto& i:vis.sees)
      i = ~uint64_t(0);
  const float albedo = vis.albedo;
  const int   refRays = 16384, refBounces = 6;
  auto floorUnder = [&](const Vec3& p, Vec3& floor) {
    SkyVis::Tracer::Hit h;
    if(!tracer.trace(add(p, Vec3(0, 1, 0), 120.f), Vec3(0, -1, 0), 600.f, h) || h.back)
      return false;
    floor = add(p, Vec3(0, 1, 0), 120.f-h.t);
    return true;
    };
  // k: the factor the shader puts on the light from all around, for a surface facing n
  auto gridK = [&](const Vec3& p, const Vec3& n) {
    float v[6];
    vis.sample(p, n, v);
    return double(SkyVis::irradiance(v, n)/SkyVis::openIrradiance(n, vis.albedo));
    };

  for(auto& p:probes) {
    SkyVis::Quality rq = q;
    rq.rays = 4096;
    float tot[6], dir[6], g[6], back = 0;
    tracer.gather(p, 1, rq, tot, dir, back);
    vis.sample(p, Vec3(0, 0, 0), g);
    std::printf("probe %.0f %.0f %.0f: far sides %.3f\n  traced", double(p.x), double(p.y), double(p.z), double(back));
    for(int k=0; k<6; ++k)
      std::printf(" %.4f", double(tot[k]));
    std::printf("\n  grid  ");
    for(int k=0; k<6; ++k)
      std::printf(" %.4f", double(g[k]));
    std::printf("\n  first hit along +x -x +y -y +z -z:");
    static const Vec3 ax[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for(auto& d:ax) {
      SkyVis::Tracer::Hit h;
      if(tracer.trace(p, d, 1e6f, h))
        std::printf(" %.0f%s", double(h.t), h.back ? "(far side)" : "");
      else
        std::printf(" none");
      }
    std::printf("\n");
    }
  for(auto& d:debugAt) {
    // the probes around a place, as SkyVis::sample finds them
    const Vec3 at = add(d.first, d.second, 30.f);
    int   c[3];
    float g[3] = {(at.x-vis.origin.x)/vis.cell, (at.y-vis.origin.y)/vis.cell, (at.z-vis.origin.z)/vis.cell};
    for(int k=0; k<3; ++k)
      c[k] = std::clamp(int(std::floor(g[k])), 0, vis.dims[k]-1);
    const uint32_t id = vis.index[size_t(c[0]) + size_t(vis.dims[0])*(size_t(c[1]) + size_t(vis.dims[1])*size_t(c[2]))];
    float v[6];
    vis.sample(d.first, d.second, v);
    const auto ref = tracer.irradiance(d.first, d.second, 16384, 6, albedo, 5);
    std::printf("debug %.0f %.0f %.0f: brick %u, grid E %.4f, traced E %.4f\n", double(d.first.x), double(d.first.y), double(d.first.z), id,
                double(SkyVis::irradiance(v, d.second)), ref.total);
    if(id==0)
      continue;
    const float voxel = vis.cell/float(SkyVis::BrickCells);
    int         b[3];
    for(int k=0; k<3; ++k)
      b[k] = std::clamp(int(std::floor((g[k]-float(c[k]))*float(SkyVis::BrickCells))), 0, SkyVis::BrickCells-1);
    const int B = SkyVis::BrickProbes;
    for(int i=0; i<8; ++i) {
      const int x = b[0]+(i&1), y = b[1]+((i>>1)&1), z = b[2]+((i>>2)&1);
      const auto& pr = vis.bricks[size_t(id-1)*size_t(B)*B*B + size_t(x) + size_t(B)*(size_t(y) + size_t(B)*size_t(z))];
      const Vec3  pp = vis.origin + Vec3(float(c[0]), float(c[1]), float(c[2]))*vis.cell + Vec3(float(x), float(y), float(z))*voxel;
      float pv[6];
      for(int k=0; k<6; ++k)
        pv[k] = SkyVis::decode(pr.v[k]);
      std::printf("  probe at %+5.0f %+5.0f %+5.0f valid %d E(n) %.4f free", double(pp.x-d.first.x), double(pp.y-d.first.y), double(pp.z-d.first.z),
                  pr.valid, double(SkyVis::irradiance(pv, d.second)));
      std::printf("\n");
      }
    }
  if(stats && world.way_net!=nullptr) {
    // The places people stand and walk: how much sky light is there, and how much of it has been thrown back
    struct Row {
      double direct = 0, b[4] = {};
      bool   ok = false;
      };
    auto&            pts = world.way_net->points;
    std::vector<Row> row(pts.size());
    parallel(pts.size(), [&](size_t i) {
      Vec3 floor;
      const Vec3 p(pts[i]->position.x, pts[i]->position.y, pts[i]->position.z);
      if(!floorUnder(p, floor))
        return;
      const Vec3 up(0, 1, 0);
      Row&       r = row[i];
      r.ok = true;
      for(int b=0; b<4; ++b) {
        const int  bounces = b==3 ? 8 : b;
        const auto ref     = tracer.irradiance(floor, up, 4096, bounces, albedo, uint32_t(i)*7u+uint32_t(b));
        r.b[b]   = ref.total;
        r.direct = ref.direct;
        }
      });
    // classes by the share of the sky a level surface sees
    const double edge[] = {0, 0.001, 0.01, 0.05, 0.2, 0.5, 0.9, 1.01};
    std::printf("\nway net of %s: %zu places; floor facing up, albedo %.2f\n", worldName.c_str(), pts.size(), double(albedo));
    std::printf("%-16s %7s %12s %12s %12s %12s %10s %10s\n", "sky seen", "places", "E 0 bounces", "E 1 bounce", "E 2 bounces", "E 8 bounces",
                "1b/8b", "2b/8b");
    for(int c=0; c<7; ++c) {
      double s[4] = {};
      int    n    = 0;
      for(auto& r:row) {
        if(!r.ok || r.direct<edge[c] || r.direct>=edge[c+1])
          continue;
        ++n;
        for(int b=0; b<4; ++b)
          s[b] += r.b[b];
        }
      if(n==0)
        continue;
      char name[64];
      std::snprintf(name, sizeof(name), "%.3f..%.3f", edge[c], edge[c+1]);
      std::printf("%-16s %7d %12.5f %12.5f %12.5f %12.5f %10.3f %10.3f\n", name, n, s[0]/n, s[1]/n, s[2]/n, s[3]/n, s[1]/std::max(s[3], 1e-12),
                  s[2]/std::max(s[3], 1e-12));
      }
    // how dark the enclosed places are: the percentiles of E for places that see no sky at all
    Percentiles dark, all;
    int         closed = 0, total = 0;
    for(auto& r:row) {
      if(!r.ok)
        continue;
      ++total;
      all.add(r.b[3]);
      if(r.direct<0.001) {
        dark.add(r.b[3]);
        ++closed;
        }
      }
    std::printf("places without any sky: %d of %d; their E (8 bounces): median %.2e, 90%% %.2e, 99%% %.2e, max %.2e\n", closed, total,
                dark.at(0.5), dark.at(0.9), dark.at(0.99), dark.at(0.9999));
    std::printf("all places: E median %.3f, 10%% %.4f, 1%% %.2e\n", all.at(0.5), all.at(0.1), all.at(0.01));

    // How fast the light goes with the way into a cave or a house: the way along the net from the nearest place
    // that sees half of the sky or more
    std::map<const zenkit::WayPoint*, int> id;
    for(size_t i=0; i<pts.size(); ++i)
      id[pts[i].get()] = int(i);
    std::vector<std::vector<int>> adj(pts.size());
    for(auto& e:world.way_net->edges) {
      adj[size_t(id[e.first.get()])].push_back(id[e.second.get()]);
      adj[size_t(id[e.second.get()])].push_back(id[e.first.get()]);
      }
    std::vector<float> way(pts.size(), 1e30f);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
    for(size_t i=0; i<pts.size(); ++i)
      if(row[i].ok && row[i].direct>=0.5) {
        way[i] = 0;
        heap.push({0.f, int(i)});
        }
    while(!heap.empty()) {
      const auto [d, i] = heap.top();
      heap.pop();
      if(d>way[size_t(i)])
        continue;
      for(int j:adj[size_t(i)]) {
        const float nd = d + dist(Vec3(pts[size_t(i)]->position.x, pts[size_t(i)]->position.y, pts[size_t(i)]->position.z),
                                  Vec3(pts[size_t(j)]->position.x, pts[size_t(j)]->position.y, pts[size_t(j)]->position.z));
        if(nd<way[size_t(j)]) {
          way[size_t(j)] = nd;
          heap.push({nd, j});
          }
        }
      }
    const double step[] = {0, 300, 600, 1000, 1500, 2000, 3000, 5000, 1e9};
    std::printf("way from the open  places  E median     E 25%%      E 75%%   (places that see less than half of the sky)\n");
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    int    sn = 0;
    for(int c=0; c<8; ++c) {
      Percentiles e;
      for(size_t i=0; i<pts.size(); ++i) {
        if(!row[i].ok || row[i].direct>=0.5 || way[i]>1e29f || way[i]<step[c] || way[i]>=step[c+1])
          continue;
        e.add(row[i].b[3]);
        }
      if(e.v.empty())
        continue;
      std::printf("%5.0f..%5.0f m    %7zu  %.2e  %.2e  %.2e\n", step[c]*0.01, std::min(step[c+1]*0.01, 999.0), e.v.size(), e.at(0.5), e.at(0.25), e.at(0.75));
      }
    for(size_t i=0; i<pts.size(); ++i) {
      if(!row[i].ok || row[i].direct>=0.5 || way[i]>2000.f || row[i].b[3]<=1e-6)
        continue;
      const double x = double(way[i])*0.01, y = std::log(row[i].b[3]);
      sx += x; sy += y; sxx += x*x; sxy += x*y;
      ++sn;
      }
    if(sn>10) {
      const double slope = (sn*sxy - sx*sy)/(sn*sxx - sx*sx);
      std::printf("fit over the first 20 m: E falls to a half every %.1f m of way (%d places)\n", -std::log(2.0)/slope, sn);
      }
    }

  if(points>0) {
    // Places on the surfaces a player sees: what a ray from eye height over a place of the way net hits first
    std::vector<Vec3> eyes;
    if(world.way_net!=nullptr)
      for(auto& w:world.way_net->points) {
        Vec3 floor;
        if(floorUnder(Vec3(w->position.x, w->position.y, w->position.z), floor))
          eyes.push_back(add(floor, Vec3(0, 1, 0), 170.f));
        }
    if(eyes.empty()) {
      std::fprintf(stderr, "no way net to look from\n");
      return 1;
      }
    struct Row {
      double ref = 0, refDirect = 0, grid = 0, cie[2] = {};
      Vec3   p, n;
      float  seenFrom = 0, backNear = 0, airK = 0;
      bool   ok = false;
      };
    std::vector<Row> row;
    row.resize(size_t(points));
    // clear sky (CIE type 12, "standard clear sky, low luminance turbidity": a -1, b -0.32, c 10, d -3, e 0.45) with
    // the sun at 60 and at 20 degrees over the horizon. Only ratios are used, so the norm to the zenith is left out
    const CieSky sky[2] = {{-1.f, -0.32f, 10.f, -3.f, 0.45f, Vec3(0, std::sin(1.047f), std::cos(1.047f))},
                           {-1.f, -0.32f, 10.f, -3.f, 0.45f, Vec3(0, std::sin(0.349f), std::cos(0.349f))}};
    std::function<float(const Vec3&)> skyFn[2] = {sky[0], sky[1]};
    // irradiance of level land under these skies, in units of pi
    float skyGround[2] = {};
    for(int s=0; s<2; ++s) {
      uint32_t st = 77;
      double   acc = 0;
      const int n = 400000;
      for(int i=0; i<n; ++i) {
        // cosine weighted about up
        st = st*747796405u + 2891336453u;
        const float u1 = float(st>>8)/16777216.f;
        st = st*747796405u + 2891336453u;
        const float u2 = float(st>>8)/16777216.f;
        const float r = std::sqrt(u1), a = 2.f*float(M_PI)*u2;
        acc += double(sky[s](Vec3(r*std::cos(a), std::sqrt(1.f-u1), r*std::sin(a))));
        }
      skyGround[s] = float(acc/n);
      }
    SkyVis::Geometry none;
    none.vert = {Vec3(0, -1e7f, 0), Vec3(1, -1e7f, 0), Vec3(0, -1e7f, 1)};
    none.idx  = {0, 1, 2};
    SkyVis::Tracer open0(none);
    parallel(size_t(points), [&](size_t i) {
      uint32_t st = uint32_t(i)*2654435761u+1u;
      auto     r01 = [&]() {
        st = st*747796405u + 2891336453u;
        return double((st>>8))/16777216.0;
        };
      const Vec3   eye = eyes[std::min(eyes.size()-1, size_t(r01()*double(eyes.size())))];
      const double y = 1.0-2.0*r01(), ang = 2.0*M_PI*r01(), rr = std::sqrt(std::max(0.0, 1.0-y*y));
      const Vec3   dir(float(rr*std::cos(ang)), float(y), float(rr*std::sin(ang)));
      SkyVis::Tracer::Hit hit;
      if(!tracer.trace(eye, dir, 1e6f, hit) || hit.back)
        return;
      const Vec3 p = add(eye, dir, hit.t);
      const Vec3 n = hit.normal;
      Row& r = row[i];
      r.p = p;
      r.n = n;
      r.seenFrom = hit.t;
      {
        // half a metre in front of the surface: is that in the rock, and is it as dark there?
        SkyVis::Quality rq = q;
        rq.rays = 2048;
        float tot[6], dir[6];
        tracer.gather(add(p, n, 50.f), uint32_t(i), rq, tot, dir, r.backNear);
        r.airK = SkyVis::irradiance(tot, n)/SkyVis::openIrradiance(n, albedo);
      }
      const auto ref = tracer.irradiance(p, n, refRays, refBounces, albedo, uint32_t(i));
      const double open = double(SkyVis::openIrradiance(n, albedo));
      r.ref       = ref.total/open;
      r.refDirect = ref.direct/open;
      r.grid      = gridK(p, n);
      for(int s=0; s<2; ++s) {
        const auto in  = tracer.irradiance(p, n, refRays, refBounces, albedo, uint32_t(i), &skyFn[s], skyGround[s]);
        const auto out = open0.irradiance(Vec3(0, 0, 0), n, refRays, 0, albedo, uint32_t(i)+17u, &skyFn[s], skyGround[s]);
        r.cie[s] = in.total/std::max(out.total, 1e-9);
        }
      r.ok = true;
      });
    std::printf("\n%d places on surfaces seen from the way net of %s, reference %d paths, %d bounces\n", points, worldName.c_str(), refRays, refBounces);
    std::printf("k = light of the sky at the place / the same on open level land, for the normal of the surface\n");
    const double edge[] = {0, 0.01, 0.05, 0.2, 0.5, 0.9, 10};
    std::printf("%-14s %7s %10s %10s %12s %12s %12s %14s %14s\n", "k reference", "places", "mean ref", "mean grid", "mean |err|", "95% |err|",
                "rms err", "rms sky60-even", "rms sky20-even");
    Percentiles allErr;
    for(int c=0; c<6; ++c) {
      Percentiles err, s60, s20;
      double      mr = 0, mg = 0;
      int         n  = 0;
      for(auto& r:row) {
        if(!r.ok || r.ref<edge[c] || r.ref>=edge[c+1])
          continue;
        ++n;
        mr += r.ref;
        mg += r.grid;
        err.add(std::abs(r.grid-r.ref));
        allErr.add(std::abs(r.grid-r.ref));
        s60.add(r.cie[0]-r.ref);
        s20.add(r.cie[1]-r.ref);
        }
      if(n==0)
        continue;
      char name[64];
      std::snprintf(name, sizeof(name), "%.2f..%.2f", edge[c], edge[c+1]);
      std::printf("%-14s %7d %10.4f %10.4f %12.4f %12.4f %12.4f %14.4f %14.4f\n", name, n, mr/n, mg/n, err.mean(), err.at(0.95), err.rms(),
                  s60.rms(), s20.rms());
      }
    std::printf("all: mean |err| %.4f, rms %.4f, 95%% %.4f, 99%% %.4f\n", allErr.mean(), allErr.rms(), allErr.at(0.95), allErr.at(0.99));
    if(!tsv.empty() && !havePath) {
      std::ofstream f(tsv);
      f << "ref\trefDirect\tgrid\tcie60\tcie20\tx\ty\tz\tnx\tny\tnz\tdist\tback\tairK\n";
      for(auto& r:row)
        if(r.ok)
          f << r.ref << '\t' << r.refDirect << '\t' << r.grid << '\t' << r.cie[0] << '\t' << r.cie[1] << '\t' << r.p.x << '\t' << r.p.y << '\t' << r.p.z << '\t' << r.n.x << '\t' << r.n.y << '\t' << r.n.z << '\t' << r.seenFrom << '\t' << r.backNear << '\t' << r.airK << '\n';
      }
    }

  if(havePath && world.way_net!=nullptr) {
    auto&  pts = world.way_net->points;
    std::map<const zenkit::WayPoint*, int> id;
    for(size_t i=0; i<pts.size(); ++i)
      id[pts[i].get()] = int(i);
    std::vector<std::vector<int>> adj(pts.size());
    for(auto& e:world.way_net->edges) {
      const int a = id[e.first.get()], b = id[e.second.get()];
      adj[size_t(a)].push_back(b);
      adj[size_t(b)].push_back(a);
      }
    auto P = [&](int i) { return Vec3(pts[size_t(i)]->position.x, pts[size_t(i)]->position.y, pts[size_t(i)]->position.z); };
    int  start = -1;
    for(size_t i=0; i<pts.size(); ++i)
      if(!adj[i].empty() && (start<0 || dist(P(int(i)), pathFrom)<dist(P(start), pathFrom)))
        start = int(i);
    if(start<0) {
      std::fprintf(stderr, "no way net\n");
      return 1;
      }
    // how much sky a place sees
    std::vector<float> seen(pts.size(), -1.f);
    auto               skyAt = [&](int i) {
      if(seen[size_t(i)]<0) {
        Vec3 floor = P(i);
        floorUnder(P(i), floor);
        seen[size_t(i)] = float(tracer.irradiance(floor, Vec3(0, 1, 0), 1024, 0, albedo, uint32_t(i)).direct);
        }
      return seen[size_t(i)];
      };
    std::vector<float> best(pts.size(), 1e30f);
    std::vector<int>   from(pts.size(), -1);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
    best[size_t(start)] = 0;
    heap.push({0.f, start});
    int goal = -1;
    while(!heap.empty()) {
      const auto [d, i] = heap.top();
      heap.pop();
      if(d>best[size_t(i)])
        continue;
      if(skyAt(i)>0.85f) {
        goal = i;
        break;
        }
      for(int j:adj[size_t(i)]) {
        const float nd = d + dist(P(i), P(j));
        if(nd<best[size_t(j)]) {
          best[size_t(j)] = nd;
          from[size_t(j)] = i;
          heap.push({nd, j});
          }
        }
      }
    if(goal<0) {
      std::fprintf(stderr, "no way to the open from there\n");
      return 1;
      }
    // some way further into the open, along the same direction of travel
    std::vector<int> way;
    for(int i=goal; i>=0; i=from[size_t(i)])
      way.push_back(i);
    std::printf("\nway from %s (%.0f %.0f %.0f) to the open at %s, %zu places, %.0f m\n", pts[size_t(start)]->name.c_str(), double(P(start).x),
                double(P(start).y), double(P(start).z), pts[size_t(goal)]->name.c_str(), way.size(), double(best[size_t(goal)])*0.01);
    // way[0] is in the open; walk inwards
    std::vector<Vec3> at;
    for(size_t i=0; i+1<way.size(); ++i) {
      const Vec3  a = P(way[i]), b = P(way[i+1]);
      const float l = dist(a, b);
      for(float s=0; s<l; s+=100.f)
        at.push_back(a + (b-a)*(s/l));
      }
    at.push_back(P(way.back()));
    struct Row {
      Vec3   floor;
      double refFloor = 0, refFloorDirect = 0, gridFloor = 0, refAir[6] = {}, dirAir[6] = {}, gridAir[6] = {};
      bool   ok = false;
      };
    std::vector<Row> row(at.size());
    parallel(at.size(), [&](size_t i) {
      Row& r = row[i];
      if(!floorUnder(at[i], r.floor))
        return;
      r.ok = true;
      const Vec3 up(0, 1, 0);
      const auto ref = tracer.irradiance(r.floor, up, 65536, refBounces, albedo, uint32_t(i));
      r.refFloor       = ref.total;
      r.refFloorDirect = ref.direct;
      r.gridFloor      = gridK(r.floor, up);
      // a place in the air, a metre and a half up: what a figure standing there gets
      const Vec3      air = add(r.floor, up, 150.f);
      SkyVis::Quality rq  = q;
      rq.rays    = 65536;
      rq.bounces = refBounces;
      float tot[6], dir[6], back = 0;
      tracer.gather(air, uint32_t(i)+99u, rq, tot, dir, back);
      float g[6];
      vis.sample(air, Vec3(0, 0, 0), g);
      for(int k=0; k<6; ++k) {
        r.refAir[k]  = double(tot[k]);
        r.dirAir[k]  = double(dir[k]);
        r.gridAir[k] = double(g[k]);
        }
      });
    // the mouth: the last place, coming from the open, where the floor sees a quarter of the sky
    size_t mouth = 0;
    for(size_t i=0; i<row.size(); ++i)
      if(row[i].ok && row[i].refFloorDirect>=0.25)
        mouth = i;
    std::FILE* f = tsv.empty() ? nullptr : std::fopen(tsv.c_str(), "w");
    const char* head = "s_m\tx\ty\tz\tfloor_ref\tfloor_ref_direct\tfloor_grid\tair_ref_mean\tair_ref_direct_mean\tair_grid_mean\tair_ref_towards\tair_grid_towards\n";
    std::printf("s: metres inwards from the mouth. floor: level surface on the ground. air: mean of the six directions 1.5 m up\n%s", head);
    if(f!=nullptr)
      std::fputs(head, f);
    for(size_t i=0; i<row.size(); ++i) {
      const Row& r = row[i];
      if(!r.ok)
        continue;
      double mr = 0, md = 0, mg = 0, tr = 0, tg = 0;
      for(int k=0; k<6; ++k) {
        mr += r.refAir[k]/6.0;
        md += r.dirAir[k]/6.0;
        mg += r.gridAir[k]/6.0;
        tr  = std::max(tr, r.refAir[k]);
        }
      for(int k=0; k<6; ++k)
        if(r.refAir[k]==tr)
          tg = r.gridAir[k];
      char line[512];
      std::snprintf(line, sizeof(line), "%.0f\t%.0f\t%.0f\t%.0f\t%.5f\t%.5f\t%.5f\t%.5f\t%.5f\t%.5f\t%.5f\t%.5f\n", (double(i)-double(mouth)),
                    double(r.floor.x), double(r.floor.y), double(r.floor.z), r.refFloor, r.refFloorDirect, r.gridFloor, mr, md, mg, tr, tg);
      if(i+12>=mouth)
        std::fputs(line, stdout);
      if(f!=nullptr)
        std::fputs(line, f);
      }
    if(f!=nullptr)
      std::fclose(f);
    }
  return 0;
  }
