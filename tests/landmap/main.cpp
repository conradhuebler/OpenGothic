// The map of the editor (spacer/objects/landmap.*, docs/welteditor.md) without a window and without the engine: a
// level and the neighbours its far lands file names, seen from above.
//   LandMapTests <LEVEL.ZEN> <out.ppm> <game's Data> [<archive or folder of a mod>...]   (what comes later goes first)
// Checks the grids and what the map says of places, moves a neighbour and removes land, and writes the picture.
// cmake --build build --target LandMapTests
#include "landmap.h"

#include <zenkit/Texture.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

static int failed = 0;
#define CHECK(cond) do { if(!(cond)) { std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failed; } } while(false)

static zenkit::Vfs vfs;

static uint32_t colorOf(const zenkit::Material& m) {
  std::string name = m.texture;
  if(auto at = name.rfind('.'); at!=std::string::npos)
    name.resize(at);
  name += "-C.TEX";
  if(auto* node = vfs.find(name)) {
    try {
      zenkit::Texture tex;
      auto            read = node->open_read();
      tex.load(read.get());
      const uint32_t c = tex.average_color(); // ARGB
      if((c&0xFFFFFF)!=0)
        return 0xFF000000u | ((c>>16)&0xFF) | (c&0xFF00) | ((c&0xFF)<<16);
      }
    catch(const std::exception&) {
      }
    }
  return 0xFF000000u | m.color.r | (uint32_t(m.color.g)<<8) | (uint32_t(m.color.b)<<16);
  }

static float lowestWay(const zenkit::World& world) {
  float ret = 1e30f;
  if(world.way_net!=nullptr)
    for(auto& p:world.way_net->points)
      ret = std::min(ret, p->position.y);
  return ret;
  }

static bool load(const std::string& zen, zenkit::World& world) {
  auto* node = vfs.find(zen);
  if(node==nullptr)
    return false;
  auto read = node->open_read();
  world.load(read.get(), zenkit::GameVersion::GOTHIC_2);
  return true;
  }

static size_t landPoints(const LandMap::Grid& g) {
  size_t n = 0;
  for(long i=0; i<long(g.w)*long(g.h); ++i)
    if(g.isLand(i))
      ++n;
  return n;
  }

static void write(const char* file, const LandMap& map, const LandMap::View& v) {
  std::vector<uint32_t> px(size_t(v.w)*size_t(v.h));
  map.render(v, px.data());
  std::ofstream out(file, std::ios::binary);
  out << "P6\n" << v.w << " " << v.h << "\n255\n";
  for(auto c:px) {
    const char rgb[3] = {char(c&0xFF), char((c>>8)&0xFF), char((c>>16)&0xFF)};
    out.write(rgb, 3);
    }
  }

int main(int argc, const char** argv) {
  // a grid of one triangle: its points, and none beside it
  {
  LandMap::Grid g;
  g.init(0, 0, 1000, 1000, 100, true, true);
  const float tri[3][3] = {{0,50,0}, {1000,50,0}, {0,50,1000}};
  g.add(tri, 0xFF112233u, false);
  CHECK(g.has(g.at(100,100)) && !g.has(g.at(900,900)) && g.at(-1,0)<0 && g.at(5000,0)<0);
  CHECK(g.color[size_t(g.at(100,100))]==0xFF112233u);
  const float lake[3][3] = {{0,80,0}, {400,80,0}, {0,80,400}};
  g.add(lake, 0, true);
  CHECK(g.isWater(g.at(50,50)) && !g.isLand(g.at(50,50)) && g.isLand(g.at(600,100)));
  const float wall[3][3] = {{900,0,900}, {900,500,900}, {900,0,950}};
  g.add(wall, 0, false);
  CHECK(!g.has(g.at(900,925)));
  // a neighbour turned and moved: there and back
  LandMap::Neighbour n;
  n.place.offset[0] = 3000;
  n.place.offset[2] = -700;
  n.place.yaw       = 30;
  float x = 0, z = 0, lx = 0, lz = 0;
  n.toLevel(120, 450, x, z);
  n.toOwn(x, z, lx, lz);
  CHECK(std::fabs(lx-120)<0.01f && std::fabs(lz-450)<0.01f);
  LandMap::View v;
  v.x = 500; v.z = 500; v.scale = 10; v.w = 200; v.h = 100;
  float px = 0, py = 0;
  v.toPixel(500, 500, px, py);
  CHECK(px==100 && py==50);
  v.toLevel(0, 0, x, z);
  CHECK(x==-500 && z==1000); // the first row is north
  std::printf("grid: points, water, upright faces, places\n");
  }
  if(argc<4) {
    std::printf(failed==0 ? "ok\n" : "%d FAILED\n", failed);
    return failed==0 ? 0 : 1;
    }

  for(int i=3; i<argc; ++i) {
    std::filesystem::path p(argv[i]);
    std::error_code       ec;
    if(std::filesystem::is_directory(p, ec)) {
      for(auto& f:std::filesystem::recursive_directory_iterator(p, ec)) {
        auto ext = f.path().extension().string();
        for(auto& c:ext)
          c = char(std::tolower(static_cast<unsigned char>(c)));
        if(ext==".vdf" || ext==".mod")
          vfs.mount_disk(f.path(), i==3 ? zenkit::VfsOverwriteBehavior::NEWER : zenkit::VfsOverwriteBehavior::ALL);
        }
      } else {
      vfs.mount_disk(p, i==3 ? zenkit::VfsOverwriteBehavior::NEWER : zenkit::VfsOverwriteBehavior::ALL);
      }
    }
  zenkit::World world;
  if(!load(argv[1], world)) {
    std::printf("FAILED: %s not found\n", argv[1]);
    return 1;
    }
  auto&       mesh = world.world_mesh;
  std::string stem = std::filesystem::path(argv[1]).stem().string();
  const auto  found = FarLands::find(stem, &mesh);

  LandMap map;
  map.own = std::make_shared<LandMap::Grid>(LandMap::ofMesh(mesh, colorOf, nullptr, false, lowestWay(world)));
  auto& own = *map.own;
  std::printf("%s: %dx%d points of %.0f cm, sea at %.0f, %zu with land%s%s\n", argv[1], own.w, own.h, double(own.cell), double(own.sea),
              landPoints(own), found.family!=nullptr ? ", far lands of " : "", found.family!=nullptr ? found.family->name.c_str() : "");
  CHECK(!own.isEmpty() && landPoints(own)>1000);
  if(found.place!=nullptr)
    for(auto& g:found.place->ground) {
      const auto s = map.what(g[0], g[2]);
      CHECK(s.own || s.water);
      }
  if(world.way_net!=nullptr) {
    // most ways run over land
    size_t on = 0;
    for(auto& p:world.way_net->points) {
      map.points.push_back(p->position.x);
      map.points.push_back(p->position.z);
      if(map.what(p->position.x, p->position.z).own)
        ++on;
      }
    for(auto& e:world.way_net->edges)
      map.ways.insert(map.ways.end(), {e.first->position.x, e.first->position.z, e.second->position.x, e.second->position.z});
    std::printf("  %zu of %zu way points on land of the level\n", on, world.way_net->points.size());
    if(std::getenv("LANDMAP_WHY")!=nullptr) {
      size_t none = 0, wet = 0, deep = 0, floor = 0;
      for(auto& p:world.way_net->points) {
        const long i = own.at(p->position.x, p->position.z);
        if(own.isLand(i))
          continue;
        if(!own.has(i))
          ++none;
        else if(own.water[size_t(i)]>own.y[size_t(i)]) {
          ++wet;
          if(own.water[size_t(i)]>p->position.y+100.f)
            ++deep;
          }
        else
          ++floor;
        }
      std::printf("  not on land: %zu without ground, %zu under water (%zu of them more than 1 m under it), %zu on the floor of the sea\n",
                  none, wet, deep, floor);
      }
    CHECK(world.way_net->points.empty() || on*10>=world.way_net->points.size()*8);
    }

  for(auto& n:found.neighbours()) {
    zenkit::World other;
    LandMap::Neighbour to;
    to.zen   = n.zen;
    to.place = n.place;
    if(load(n.zen, other))
      to.grid = std::make_shared<LandMap::Grid>(LandMap::ofMesh(other.world_mesh, colorOf, nullptr, false, lowestWay(other)));
    std::printf("  neighbour %s at %.0f %.0f %.0f, %.0f degrees: %s\n", n.zen.c_str(), double(n.place.offset[0]), double(n.place.offset[1]),
                double(n.place.offset[2]), double(n.place.yaw), to.grid!=nullptr ? "read" : "NOT FOUND");
    map.around.push_back(to);
    }
  const float shared = map.shared();
  std::printf("  land of two lands: %.1f ha\n", double(shared));
  if(!map.around.empty() && map.around[0].grid!=nullptr) {
    // far out at sea a neighbour shares nothing; where it stood the map says so
    auto        moved = map;
    float       x = 0, z = 0;
    const auto& g = *moved.around[0].grid;
    long        spot = -1;
    for(long i=0; i<long(g.w)*long(g.h) && spot<0; i+=97)
      if(g.isLand(i))
        spot = i;
    CHECK(spot>=0);
    moved.around[0].toLevel(g.x0+(float(spot%g.w)+0.5f)*g.cell, g.z0+(float(spot/g.w)+0.5f)*g.cell, x, z);
    CHECK(moved.what(x,z).neighbour==0);
    moved.around[0].place.offset[0] += 5.0e6f;
    CHECK(moved.what(x,z).neighbour!=0);
    CHECK(moved.what(x+5.0e6f,z).neighbour==0 && moved.what(x+5.0e6f,z).lands==1);
    CHECK(moved.shared()<=shared);
    if(map.around.size()==1)
      CHECK(moved.shared()==0.f);
    }

  // land removed by hand: gone from the level's grid, in the grid of the removed
  {
  LandEdit              edit;
  std::vector<uint32_t> ids;
  const size_t          tris = mesh.polygons.material_indices.size();
  for(size_t i=0; i<tris; ++i) {
    const auto& v = mesh.vertices[mesh.polygons.vertex_indices[i*3]];
    if(v.x>own.x0+float(own.w)*own.cell*0.5f)
      ids.push_back(uint32_t(i));
    }
  edit.setOwn(ids, true);
  const auto left = LandMap::ofMesh(mesh, colorOf, &edit, false, lowestWay(world)), gone = LandMap::ofMesh(mesh, colorOf, &edit, true);
  const auto mask = LandMap::ofTriangles(mesh, ids, own);
  size_t     both = 0, masked = 0, removed = 0;
  for(long i=0; i<long(own.w)*long(own.h); ++i) {
    if(left.has(i) && gone.has(i))
      ++both;
    if(mask.has(i))
      ++masked;
    if(gone.has(i))
      ++removed;
    }
  std::printf("  east half removed: %zu of %zu triangles, %zu points with land left of %zu\n", ids.size(), tris, landPoints(left), landPoints(own));
  std::printf("  %zu points removed, %zu in the mask of the chosen, %zu of them with land left too\n", removed, masked, both);
  // the mask also has what a map does not show (hidden materials)
  CHECK(landPoints(left)<landPoints(own) && removed>0 && masked>=removed);
  CHECK(both*4<removed); // where the halves meet or lie above each other
  auto cut = map;
  cut.own     = std::make_shared<LandMap::Grid>(left);
  cut.removed = std::make_shared<LandMap::Grid>(gone);
  cut.edit    = edit;
  float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
  CHECK(cut.bounds(x0, z0, x1, z1));
  }

  float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
  CHECK(map.bounds(x0, z0, x1, z1));
  LandMap::View v;
  v.x     = (x0+x1)*0.5f;
  v.z     = (z0+z1)*0.5f;
  v.scale = std::max(x1-x0, z1-z0)/1600.f;
  v.w     = int((x1-x0)/v.scale)+1;
  v.h     = int((z1-z0)/v.scale)+1;
  write(argv[2], map, v);
  std::printf("  %s: %dx%d, %.1f m per pixel\n", argv[2], v.w, v.h, double(v.scale/100.f));
  std::printf(failed==0 ? "ok\n" : "%d FAILED\n", failed);
  return failed==0 ? 0 : 1;
  }
