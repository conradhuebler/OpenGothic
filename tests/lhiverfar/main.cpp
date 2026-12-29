// Which neighbours a world gets as distant lands and where, without the game: for checking that L'Hiver Edition is
// told from the game and from other mods. Original data is read from the player's own installation, nothing is kept.
//   lhiverfar <WORLD.ZEN> <archive or folder of archives>...
// With LHIVERFAR_MAP=<file.ppm> a top view of what was built is written, 5 m a pixel, north up: the land of the level
// itself grey, the stand-ins of the neighbours brown (brighter with height), nothing where they are hidden.
// Build (ZenKit as built by the engine):
//   g++ -std=c++20 -O2 -DZKNO_REM=1 -D_ZKEXPORT=1 -D_ZK_WITH_MMAP=1 -I lib/ZenKit/include -I common/graphics \
//     tests/lhiverfar/main.cpp common/graphics/backdropmesh.cpp common/graphics/barriermesh.cpp common/graphics/farlands.cpp -I build/farlands build/lib/ZenKit/libzenkit.a \
//     build/lib/ZenKit/vendor/libsquish/libsquish.a -o build/lhiverfar -pthread
#include "backdropmesh.h"

#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

int main(int argc, char** argv) {
  if(argc<3) {
    std::fprintf(stderr,"usage: lhiverfar <WORLD.ZEN> <archive or folder>...\n");
    return 2;
    }
  zenkit::Vfs vfs;
  for(int i=2; i<argc; ++i) {
    std::filesystem::path p(argv[i]);
    if(std::filesystem::is_directory(p)) {
      for(auto& e:std::filesystem::directory_iterator(p)) {
        auto ext = e.path().extension().string();
        for(auto& c:ext)
          c = char(std::tolower(uint8_t(c)));
        if(ext==".vdf" || ext==".mod")
          vfs.mount_disk(e.path(), zenkit::VfsOverwriteBehavior::NEWER);
        }
      } else {
      vfs.mount_disk(p, zenkit::VfsOverwriteBehavior::NEWER);
      }
    }
  std::vector<float> walked;
  auto load = [&](const std::string& name) -> std::unique_ptr<zenkit::Mesh> {
    auto* node = vfs.find(name);
    if(node==nullptr)
      return nullptr;
    auto rd = node->open_read();
    zenkit::World w;
    w.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
    walked.clear();
    if(w.way_net!=nullptr)
      for(auto& p:w.way_net->points) {
        walked.push_back(p->position.x);
        walked.push_back(p->position.z);
        }
    return std::make_unique<zenkit::Mesh>(std::move(w.world_mesh));
    };
  std::string stem = argv[1];
  stem = stem.substr(0,stem.find('.'));
  for(auto& c:stem)
    c = char(std::toupper(uint8_t(c)));
  auto level = load(argv[1]);
  if(level==nullptr) {
    std::fprintf(stderr,"not found: %s\n",argv[1]);
    return 1;
    }
  const float (*island)[2] = nullptr;
  BackdropMesh::Bay bay;
  const char*       edition = nullptr;
  auto list = BackdropMesh::ofGame(stem,island,bay,level.get(),&edition);
  std::string base;
  if(list.empty()) {
    base = BackdropMesh::builtOn(*level);
    if(!base.empty())
      list = BackdropMesh::ofGame(base,island,bay,level.get(),&edition);
    }
  auto own = BackdropMesh::footprint(*level, BackdropMesh::Cell, nullptr);
  own.bay    = bay;
  own.walked = walked;
  const bool onIsland = island==nullptr || (own.covers(island[0][0],island[0][1]) && own.covers(island[1][0],island[1][1]));
  std::printf("%s: %s%s%s, land at the two spots: %s, sea level %.0f\n", stem.c_str(), edition!=nullptr ? edition : "the game's places",
              base.empty() ? "" : ", built on ", base.c_str(), onIsland ? "yes" : "NO (no neighbours)", own.seaLevel);
  for(auto& n:list)
    std::printf("  %-16s %8.0f %6.0f %8.0f  %4.0f deg%s\n", n.zen.c_str(), n.place.offset[0], n.place.offset[1], n.place.offset[2],
                n.place.yaw, vfs.find(n.zen)!=nullptr ? "" : "  (file missing)");
  if(!onIsland)
    return 0;
  BackdropMesh::Data data;
  const BackdropMesh::OpenFile open = [&](const std::string& name) -> std::unique_ptr<zenkit::Read> {
    auto* node = vfs.find(name);
    return node!=nullptr ? node->open_read() : nullptr;
    };
  const BackdropMesh::ColorOf color = [](const zenkit::Material&) { return 0xFF808080u; };
  for(auto& e:BackdropMesh::compose(data,*level,list,own,1,open,color))
    std::printf("  error: %s\n", e.c_str());
  std::printf("  %zu triangles (own %zu), open edges in the air %zu\n", data.indices.size()/3, data.ownIndices/3,
              BackdropMesh::hanging(data,0,data.treeStart,own.seaLevel));
  // how near the stand-ins of the neighbours come to a way point of the level, where they stand above the sea
  {
    float near = 1e9f;
    for(size_t i=data.ownIndices; i<data.treeStart; ++i) {
      const auto& v = data.vertices[data.indices[i]];
      if(v.pos[1]<own.seaLevel+BackdropMesh::SeaMargin)
        continue;
      for(size_t k=0; k+1<walked.size(); k+=2)
        near = std::min(near, std::hypot(v.pos[0]-walked[k], v.pos[2]-walked[k+1]));
      }
    std::printf("  %zu way points, the nearest stand-in above the sea %.0f m from one (kept off %.0f m)\n", walked.size()/2,
                near/100.f, bay.keepOff/100.f);
    }
  if(const char* file = std::getenv("LHIVERFAR_MAP")) {
    float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
    for(auto& v:data.vertices) {
      lo[0] = std::min(lo[0],v.pos[0]); hi[0] = std::max(hi[0],v.pos[0]);
      lo[1] = std::min(lo[1],v.pos[2]); hi[1] = std::max(hi[1],v.pos[2]);
      }
    const float cell = 500.f;
    const int   w = int((hi[0]-lo[0])/cell)+1, h = int((hi[1]-lo[1])/cell)+1;
    std::vector<uint8_t> img(size_t(w)*size_t(h)*3, 0);
    for(size_t i=0; i<data.treeStart; ++i) {
      const auto& v = data.vertices[data.indices[i]];
      if(v.pos[1]<own.seaLevel+BackdropMesh::SeaMargin)
        continue;
      const int   x = int((v.pos[0]-lo[0])/cell), z = h-1-int((v.pos[2]-lo[1])/cell);
      const float t = std::min(1.f,(v.pos[1]-own.seaLevel)/15000.f);
      auto*       px = &img[(size_t(x)+size_t(z)*size_t(w))*3];
      if(i<data.ownIndices) {
        px[0] = px[1] = px[2] = uint8_t(70.f+120.f*t);
        } else {
        px[0] = uint8_t(120.f+135.f*t); px[1] = uint8_t(80.f+120.f*t); px[2] = uint8_t(30.f+60.f*t);
        }
      }
    std::ofstream out(file, std::ios::binary);
    out << "P6\n" << w << " " << h << "\n255\n";
    out.write(reinterpret_cast<const char*>(img.data()), std::streamsize(img.size()));
    std::printf("  map %s: %d x %d, west edge x %.0f, north edge z %.0f\n", file, w, h, lo[0], hi[1]);
    }
  return 0;
  }
