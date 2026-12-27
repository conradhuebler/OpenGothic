// Which neighbours a world gets as distant lands and where, without the game: for checking that L'Hiver Edition is
// told from the game and from other mods. Original data is read from the player's own installation, nothing is kept.
//   lhiverfar <WORLD.ZEN> <archive or folder of archives>...
// Build (ZenKit as built by the engine):
//   g++ -std=c++20 -O2 -DZKNO_REM=1 -D_ZKEXPORT=1 -D_ZK_WITH_MMAP=1 -I lib/ZenKit/include -I common/graphics \
//     tests/lhiverfar/main.cpp common/graphics/backdropmesh.cpp build/lib/ZenKit/libzenkit.a \
//     build/lib/ZenKit/vendor/libsquish/libsquish.a -o build/lhiverfar -pthread
#include "backdropmesh.h"

#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <cstdio>
#include <filesystem>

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
  auto load = [&](const std::string& name) -> std::unique_ptr<zenkit::Mesh> {
    auto* node = vfs.find(name);
    if(node==nullptr)
      return nullptr;
    auto rd = node->open_read();
    zenkit::World w;
    w.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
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
  const auto own = BackdropMesh::footprint(*level, BackdropMesh::Cell, nullptr);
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
  return 0;
  }
