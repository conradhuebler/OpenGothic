// Measures what a level costs to prepare, without a window or a graphics device (docs/seamless-world.md).
//
//   WorldStatTool <file.zen> | --data <folder with .vdf/.mod> --world NAME.ZEN
//                 [--tile metres]   also cut the level into square tiles and prepare each on its own
//                 [--rays n]        rays down onto the ground, for the time of one (default 200000)
//                 [--no-maps]       skip the maps of coast, roofs, waterfalls, meadows and the drawn map
//                 [--times n]       the level n times side by side, for what a larger one would cost
//                 [--objects]       world streaming: which objects would be streamed, and with --data what the
//                                   collision of one costs to put into the level and to take out again
#include "graphics/coastmap.h"
#include "graphics/fallmap.h"
#include "graphics/meadowmap.h"
#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/roofmap.h"
#include "graphics/worldmap.h"
#include "physics/dynamicworld.h"
#include "physics/physicmeshshape.h"
#include "world/worldstream.h"
#include "world/waterflow.h"

#include <zenkit/MultiResolutionMesh.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <unordered_map>

using Tempest::Vec3;

static double now() {
  using namespace std::chrono;
  return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
  }

static double residentMiB() {
  std::ifstream f("/proc/self/statm");
  size_t total = 0, rss = 0;
  f >> total >> rss;
  return double(rss)*4096.0/1048576.0;
  }

static std::string upper(std::string s) {
  for(auto& c:s)
    c = char(std::toupper(uint8_t(c)));
  return s;
  }

static size_t countVobs(const std::vector<std::shared_ptr<zenkit::VirtualObject>>& v) {
  size_t n = v.size();
  for(auto& i:v)
    n += countVobs(i->children);
  return n;
  }

struct Step {
  double t0 = now(), m0 = residentMiB();
  void   done(const char* what, const char* note = "") {
    std::printf("%-34s %9.0f ms %+9.0f MiB  %s\n", what, now()-t0, residentMiB()-m0, note);
    std::fflush(stdout);
    t0 = now();
    m0 = residentMiB();
    }
  };

static size_t visualBytes(const PackedMesh& p) {
  return p.vertices.size()*sizeof(p.vertices[0]) + p.indices.size()*4 + p.indices8.size() +
         p.meshletBounds.size()*sizeof(p.meshletBounds[0]);
  }

// the triangles of one tile as a mesh of their own
static zenkit::Mesh cut(const zenkit::Mesh& src, const std::vector<uint32_t>& tris) {
  zenkit::Mesh m;
  m.materials = src.materials;
  std::unordered_map<uint32_t, uint32_t> vmap;
  auto& p = m.polygons;
  p.material_indices.reserve(tris.size());
  p.vertex_indices.reserve(tris.size()*3);
  p.feature_indices.reserve(tris.size()*3);
  for(auto t:tris) {
    p.material_indices.push_back(src.polygons.material_indices[t]);
    for(uint32_t k = 0; k<3; ++k) {
      const uint32_t v  = src.polygons.vertex_indices[t*3+k];
      auto           it = vmap.find(v);
      if(it==vmap.end()) {
        it = vmap.emplace(v, uint32_t(m.vertices.size())).first;
        m.vertices.push_back(src.vertices[v]);
        }
      p.vertex_indices.push_back(it->second);
      p.feature_indices.push_back(uint32_t(m.features.size()));
      m.features.push_back(src.features[src.polygons.feature_indices[t*3+k]]);
      }
    }
  return m;
  }

// World streaming: what of the level would come and go, and what the collision of it costs while the game runs.
// The drawn part of an object needs the graphics device and is not measured here.
static void objects(const zenkit::World& world, zenkit::Vfs& vfs, std::shared_ptr<const DynamicWorld::Landscape> land, bool meshes) {
  std::vector<const zenkit::VirtualObject*> stream;
  std::map<std::string, size_t>             kinds, stayKinds;
  size_t                                    stay = 0, nested = 0, named = 0, solid = 0, other = 0, collide = 0;
  std::vector<std::shared_ptr<zenkit::VirtualObject>> all;
  for(auto& v:world.world_vobs) {
    all.push_back(v);
    // the objects of a level of the games hang below one container, which gives them away
    if(v->type==zenkit::VirtualObjectType::zCVobLevelCompo)
      all.insert(all.end(), v->children.begin(), v->children.end());
    }
  for(auto& v:all) {
    if(WorldStream::isStreamable(*v)) {
      stream.push_back(v.get());
      ++kinds[upper(v->visual->name)];
      collide += v->cd_dynamic ? 1 : 0;
      continue;
      }
    ++stay;
    if(v->type!=zenkit::VirtualObjectType::zCVob)
      ++other;
    else if(!v->children.empty())
      ++nested;
    else if(!v->vob_name.empty())
      ++named;
    else if(v->visual!=nullptr && v->cd_dynamic) {
      ++solid;
      ++stayKinds[upper(v->visual->name)];
      }
    }
  std::printf("objects at the top of the level: %zu could be streamed (%zu kinds, %zu with collision), %zu stay\n", stream.size(),
              kinds.size(), collide, stay);
  std::printf("  stay: %zu of another type, %zu with children, %zu with a name, %zu solid and no plant, %zu else\n", other, nested,
              named, solid, stay-other-nested-named-solid);
  std::vector<std::pair<size_t, std::string>> top;
  for(auto& k:stayKinds)
    top.emplace_back(k.second, k.first);
  std::sort(top.rbegin(), top.rend());
  for(size_t i = 0; i<top.size() && i<8; ++i)
    std::printf("    solid, stays: %6zu %s\n", top[i].first, top[i].second.c_str());
  Vec3 lo(1e9f, 0, 1e9f), hi(-1e9f, 0, -1e9f);
  for(auto& v:world.world_mesh.vertices) {
    lo = Vec3(std::min(lo.x, v.x), 0, std::min(lo.z, v.z));
    hi = Vec3(std::max(hi.x, v.x), 0, std::max(hi.z, v.z));
    }
  const bool large = std::max(hi.x-lo.x, hi.z-lo.z)>=WorldStream::AutoExtent || WorldStream::countStreamable(world)>=WorldStream::AutoObjects;
  std::printf("  by its size the level is %s\n", large ? "streamed" : "held whole (the path of every level so far)");
  if(!meshes || stream.empty())
    return;

  // the collision of each kind, as the engine prepares it once while the level loads
  std::map<std::string, std::unique_ptr<PhysicMeshShape>> shapes;
  Step                                                    step;
  for(auto& k:kinds) {
    std::string name = k.first;
    if(name.size()>4)
      name.replace(name.size()-3, 3, "MRM");
    auto* node = vfs.find(name);
    if(node==nullptr)
      continue;
    try {
      zenkit::MultiResolutionMesh zmsh;
      auto                        rd = node->open_read();
      zmsh.load(rd.get());
      if(zmsh.sub_meshes.empty())
        continue;
      PackedMesh packed(zmsh, PackedMesh::PK_Visual);
      shapes[k.first].reset(PhysicMeshShape::load(PackedMesh(packed)));
      }
    catch(const std::exception&) {
      }
    }
  char note[96];
  std::snprintf(note, sizeof(note), "%zu kinds, once while the level loads", kinds.size());
  step.done("meshes of the streamed objects", note);

  DynamicWorld                    w(nullptr, land);
  std::vector<DynamicWorld::Item> items;
  std::vector<const zenkit::VirtualObject*> solid2;
  for(auto* v:stream)
    if(v->cd_dynamic && shapes[upper(v->visual->name)]!=nullptr)
      solid2.push_back(v);
  items.reserve(solid2.size());
  const double m0 = residentMiB();
  double       t0 = now();
  for(auto* v:solid2) {
    Tempest::Matrix4x4 m(v->rotation.columns[0].x, v->rotation.columns[1].x, v->rotation.columns[2].x, v->position.x,
                         v->rotation.columns[0].y, v->rotation.columns[1].y, v->rotation.columns[2].y, v->position.y,
                         v->rotation.columns[0].z, v->rotation.columns[1].z, v->rotation.columns[2].z, v->position.z,
                         0, 0, 0, 1);
    auto it = w.addStaticObj(shapes[upper(v->visual->name)].get(), m);
    it.setObjMatrix(m);
    items.emplace_back(std::move(it));
    }
  const double tAdd = now()-t0, mAdd = residentMiB()-m0;
  // rays with every object in the level, as while the game runs
  std::mt19937 rnd(5);
  size_t       hit = 0;
  t0 = now();
  for(size_t i = 0; i<200000 && !solid2.empty(); ++i) {
    auto* v = solid2[rnd()%solid2.size()];
    auto  r = w.landRay(Vec3(v->position.x+float(rnd()%600)-300.f, v->position.y+2000.f, v->position.z+float(rnd()%600)-300.f), 5000);
    hit    += r.hasCol ? 1 : 0;
    }
  const double tRay = now()-t0;
  t0 = now();
  // the farthest go first in the game; here in the order of the level, backwards
  while(!items.empty())
    items.pop_back();
  const double tDel = now()-t0;
  const double n    = double(std::max<size_t>(1, solid2.size()));
  std::printf("collision of %zu streamed objects: into the level %.2f us each, out again %.2f us each, %.0f bytes each; "
              "ray near them %.2f us (%zu hit the ground)\n", solid2.size(), tAdd*1000.0/n, tDel*1000.0/n, mAdd*1048576.0/n,
              tRay*1000.0/200000.0, hit);
  }

int main(int argc, char** argv) {
  std::string              file, worldName;
  std::vector<std::string> data;
  float                    tile   = 0;
  size_t                   rays   = 200000;
  bool                     doMaps = true;
  int                      times  = 1;
  bool                     doObjects = false;
  for(int i = 1; i<argc; ++i) {
    const std::string a = argv[i];
    if(a=="--objects") {
      doObjects = true;
      continue;
      }
    if(a=="--data" && i+1<argc)
      data.push_back(argv[++i]);
    else if(a=="--world" && i+1<argc)
      worldName = argv[++i];
    else if(a=="--tile" && i+1<argc)
      tile = float(std::atof(argv[++i]))*100.f;
    else if(a=="--rays" && i+1<argc)
      rays = size_t(std::atoll(argv[++i]));
    else if(a=="--no-maps")
      doMaps = false;
    else if(a=="--times" && i+1<argc)
      times = std::max(1, std::atoi(argv[++i]));
    else
      file = a;
    }
  if(file.empty() && worldName.empty()) {
    std::fprintf(stderr, "usage: WorldStatTool <file.zen> | --data <folder> --world NAME.ZEN [--tile metres] [--rays n]\n");
    return 2;
    }

  Step          step;
  zenkit::Vfs   vfs;
  zenkit::World world;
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
      catch(const std::exception&) {
        }
      }
  }
  if(!file.empty()) {
    step = Step();
    auto rd = zenkit::Read::from(std::filesystem::path(file));
    world.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
    } else {
    auto* node = vfs.find(upper(worldName));
    if(node==nullptr) {
      std::fprintf(stderr, "no %s in the archives\n", worldName.c_str());
      return 1;
      }
    step = Step();
    auto rd = node->open_read();
    world.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
    }
  step.done("read the level");

  auto bounds = [&world](Vec3& lo, Vec3& hi) {
    lo = Vec3(1e9f, 1e9f, 1e9f);
    hi = Vec3(-1e9f, -1e9f, -1e9f);
    for(auto& v:world.world_mesh.vertices) {
      lo = Vec3(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
      hi = Vec3(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
      }
    };
  Vec3 lo, hi;
  bounds(lo, hi);
  if(times>1) {
    // copies along x; the objects and the way net stay those of one
    auto&        m     = world.world_mesh;
    const size_t nv    = m.vertices.size(), nf = m.features.size(), ni = m.polygons.vertex_indices.size();
    const size_t np    = m.polygons.material_indices.size();
    const float  width = hi.x-lo.x;
    for(int k = 1; k<times; ++k) {
      for(size_t i = 0; i<nv; ++i) {
        auto v = m.vertices[i];
        v.x    += width*float(k);
        m.vertices.push_back(v);
        }
      for(size_t i = 0; i<nf; ++i)
        m.features.push_back(m.features[i]);
      for(size_t i = 0; i<ni; ++i) {
        m.polygons.vertex_indices.push_back(m.polygons.vertex_indices[i]+uint32_t(nv*size_t(k)));
        m.polygons.feature_indices.push_back(m.polygons.feature_indices[i]+uint32_t(nf*size_t(k)));
        }
      for(size_t i = 0; i<np; ++i)
        m.polygons.material_indices.push_back(m.polygons.material_indices[i]);
      }
    bounds(lo, hi);
    }
  const auto&  mesh = world.world_mesh;
  const size_t tris = mesh.polygons.material_indices.size();
  std::printf("  triangles %zu, vertices %zu, features %zu, materials %zu\n", tris, mesh.vertices.size(), mesh.features.size(),
              mesh.materials.size());
  std::printf("  extent %.0f x %.0f m, %.0f m high; objects %zu, way points %zu, edges %zu\n", (hi.x-lo.x)/100, (hi.z-lo.z)/100,
              (hi.y-lo.y)/100, countVobs(world.world_vobs), world.way_net ? world.way_net->points.size() : 0,
              world.way_net ? world.way_net->edges.size() : 0);

  step = Step();
  {
    // PK_Visual packs like PK_VisualLnd, without the ray tree of software ray tracing (which asks the device)
    PackedMesh v(mesh, PackedMesh::PK_Visual);
    char       note[160];
    std::snprintf(note, sizeof(note), "%zu meshlets, %zu parts, %.0f MiB for the graphics card", v.meshletBounds.size(),
                  v.subMeshes.size(), double(visualBytes(v))/1048576.0);
    step.done("drawn level (meshlets)", note);
  }
  step = Step();
  auto land = DynamicWorld::buildLandscape(mesh);
  {
    char note[96];
    std::snprintf(note, sizeof(note), "%.0f MiB by its own count", double(DynamicWorld::landscapeBytes(*land))/1048576.0);
    step.done("collision of the level", note);
  }
  if(doMaps) {
    { CoastMap m(mesh);          step.done("map of the coast"); }
    { RoofMap m(mesh);           step.done("map of the roofs"); }
    { FallMap m(mesh);           step.done("map of the waterfalls"); }
    { MeadowMap m(mesh);         step.done("map of the meadows"); }
    { WorldMap m(world);         step.done("drawn map"); }
    }

  // where rays are shot down: over random triangles that face up
  std::mt19937      rnd(1);
  std::vector<Vec3> from;
  while(from.size()<rays && tris>0) {
    const size_t t = rnd()%tris;
    Vec3         c;
    for(int k = 0; k<3; ++k) {
      auto& v = mesh.vertices[mesh.polygons.vertex_indices[t*3+size_t(k)]];
      c       += Vec3(v.x, v.y, v.z)/3.f;
      }
    from.push_back(c+Vec3(0, 150, 0));
    }
  std::vector<float> ref(from.size());
  {
    DynamicWorld w(nullptr, land);
    step = Step();
    size_t hit = 0;
    for(size_t i = 0; i<from.size(); ++i) {
      auto r = w.landRay(from[i], 5000);
      ref[i] = r.hasCol ? r.v.y : -1e9f;
      hit    += r.hasCol ? 1 : 0;
      }
    const double ms = now()-step.t0;
    std::printf("%-34s %9.2f us each, %zu of %zu hit\n", "ray onto the ground", ms*1000.0/double(std::max<size_t>(1, from.size())), hit,
                from.size());
  }

  {
    // flowing water: how much of it, how fast, and whether it runs down its own surface
    WaterFlow flow(mesh);
    double    area = 0, down = 0, up = 0, speed = 0;
    for(auto& t:flow.triangles()) {
      const Vec3   e1 = t.p[1]-t.p[0], e2 = t.p[2]-t.p[0];
      const Vec3   n  = Vec3::crossProduct(e1, e2);
      const double a  = 0.5*double(n.length())/10000.0;
      // the surface falls along (n.x, n.z) if n points up
      const float  s  = (n.y>0 ? 1.f : -1.f)*(n.x*t.flow.x+n.z*t.flow.z);
      const float  fall = std::sqrt(n.x*n.x+n.z*n.z)/std::abs(n.y);
      area  += a;
      speed += a*double(t.flow.length());
      if(fall>0.0005f)
        (s>0 ? down : up) += a;
      }
    if(area>0)
      std::printf("flowing water: %zu triangles, %.0f m2, %.0f cm/s on average; runs down its surface on %.0f %%, up on %.0f %%, "
                  "level on %.0f %%\n", flow.size(), area, speed/area, 100*down/area, 100*up/area, 100*(area-down-up)/area);
    else
      std::printf("flowing water: none\n");
  }

  if(doObjects)
    objects(world, vfs, land, !data.empty());

  if(tile<=0)
    return 0;

  // the same level as square tiles: every triangle goes to the tile of its middle
  std::map<std::pair<int, int>, std::vector<uint32_t>> tiles;
  for(size_t t = 0; t<tris; ++t) {
    float cx = 0, cz = 0;
    for(int k = 0; k<3; ++k) {
      auto& v = mesh.vertices[mesh.polygons.vertex_indices[t*3+size_t(k)]];
      cx      += v.x/3.f;
      cz      += v.z/3.f;
      }
    tiles[{int(std::floor(cx/tile)), int(std::floor(cz/tile))}].push_back(uint32_t(t));
    }
  std::vector<double> tVis, tCol;
  size_t              bVis = 0, bCol = 0, maxTris = 0;
  for(auto& [key, list]:tiles) {
    const auto part = cut(mesh, list);
    double     t0   = now();
    PackedMesh v(part, PackedMesh::PK_Visual);
    tVis.push_back(now()-t0);
    bVis += visualBytes(v);
    t0   = now();
    auto c = DynamicWorld::buildLandscape(part);
    tCol.push_back(now()-t0);
    bCol    += DynamicWorld::landscapeBytes(*c);
    maxTris = std::max(maxTris, list.size());
    }
  auto sum = [](const std::vector<double>& v) {
    double s = 0;
    for(auto x:v)
      s += x;
    return s;
    };
  auto top = [](std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v.back();
    };
  auto mid = [](std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size()/2];
    };
  std::printf("tiles of %.0f m: %zu, at most %zu triangles in one\n", tile/100, tiles.size(), maxTris);
  std::printf("  drawn:     all %.0f ms, one %.1f ms (middle) to %.1f ms (largest), %.0f MiB\n", sum(tVis), mid(tVis), top(tVis),
              double(bVis)/1048576.0);
  std::printf("  collision: all %.0f ms, one %.1f ms (middle) to %.1f ms (largest), %.0f MiB\n", sum(tCol), mid(tCol), top(tCol),
              double(bCol)/1048576.0);
  return 0;
  }
