#include "backdrop.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <zenkit/Stream.hh>
#include <zenkit/Texture.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "gothic.h"
#include "resources.h"
#include "utils/workers.h"

using namespace Tempest;

static std::string stemOf(std::string_view name) {
  if(auto at = name.find_last_of("/\\"); at!=std::string_view::npos)
    name.remove_prefix(at+1);
  if(auto at = name.find('.'); at!=std::string_view::npos)
    name = name.substr(0,at);
  std::string ret(name);
  for(auto& c:ret)
    c = char(std::toupper(uint8_t(c)));
  return ret;
  }

std::unique_ptr<Backdrop> Backdrop::make(std::string_view world, std::shared_ptr<const zenkit::Mesh> level) {
  const std::string stem = stemOf(world);

  // Gothic.ini, else the ini of the mod, else what is built in
  std::string text(Gothic::settingsGetS("BACKDROP",stem));
  if(text.empty())
    text = std::string(Gothic::modSettingsGetS("OPENGOTHIC_BACKDROP",stem));
  std::vector<Neighbour> list;
  const float          (*island)[2] = nullptr;
  if(text.empty())
    list = BackdropMesh::ofGame(stem,island);
  // entries: file name, x, y, z and, if the world is turned, the angle
  for(size_t at=0; at<text.size(); ) {
    char      name[128] = {};
    Neighbour n;
    auto&     off  = n.place.offset;
    int       used = 0;
    if(std::sscanf(text.c_str()+at, "%127s %f %f %f%n", name, &off[0], &off[1], &off[2], &used)!=4)
      break;
    at += size_t(used);
    // the next word is an angle if it starts like a number, else the next file
    const size_t next = text.find_first_not_of(" \t",at);
    if(next!=std::string::npos && (std::isdigit(uint8_t(text[next])) || text[next]=='-' || text[next]=='+'))
      if(std::sscanf(text.c_str()+next, "%f%n", &n.place.yaw, &used)==1)
        at = next+size_t(used);
    n.zen = name;
    list.push_back(std::move(n));
    }
  std::erase_if(list, [](const Neighbour& n) { return Resources::vdfsIndex().find(n.zen)==nullptr; });
  if(list.empty() || level==nullptr)
    return nullptr;

  auto ret = std::unique_ptr<Backdrop>(new Backdrop());
  ret->world   = stem;
  ret->list    = std::move(list);
  ret->island  = island;
  ret->level   = std::move(level);
  return ret;
  }

Backdrop::~Backdrop() {
  }

bool Backdrop::ready() {
  if(!started) {
    started = true;
    work = std::async(std::launch::async, &Backdrop::build, world, list, island, std::move(level));
    }
  if(work.valid() && work.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
    try {
      auto result = work.get();
      sea = result.sea;
      if(!result.data.indices.empty()) {
        vbo = Resources::vbo(result.data.vertices.data(), result.data.vertices.size());
        ibo = Resources::ibo(result.data.indices .data(), result.data.indices .size());
        }
      }
    catch(const std::exception& e) {
      Log::e("distant lands: ", e.what());
      }
    }
  return !ibo.isEmpty();
  }

// colour of a material from the header of its texture
static uint32_t colorOf(const zenkit::Material& m) {
  std::string name = m.texture;
  if(auto at = name.rfind('.'); at!=std::string::npos)
    name.resize(at);
  name += "-C.TEX";
  if(auto* node = Resources::vdfsIndex().find(name)) {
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

Backdrop::Result Backdrop::build(const std::string& world, const std::vector<Neighbour>& list, const float (*island)[2],
                                 std::shared_ptr<const zenkit::Mesh> level) {
  Workers::setThreadName("Distant lands thread");
  const auto start = Application::tickCount();

  Result     ret;
  const auto own = BackdropMesh::footprint(*level);
  level = nullptr;
  ret.sea = own.seaLevel;

  // A mod may use a name of the game for a world of its own: the built in places are only for the worlds of the game,
  // which have land at these spots
  if(island!=nullptr && !(own.covers(island[0][0],island[0][1]) && own.covers(island[1][0],island[1][1]))) {
    Log::i("distant lands: ", world, " is not the world of the game, none drawn");
    return ret;
    }

  // the copy on disk, while the levels it was made of are the same
  uint64_t key = own.hash();
  auto     add = [&key](uint64_t v) { key = (key^v)*1099511628211ull; };
  for(auto& i:list) {
    auto* node = Resources::vdfsIndex().find(i.zen);
    auto  read = node->open_read();
    read->seek(0, zenkit::Whence::END);
    add(uint64_t(node->time()));
    add(uint64_t(read->tell()));
    for(auto c:i.zen)
      add(uint8_t(c));
    for(float v:i.place.offset)
      add(uint64_t(int64_t(v)));
    add(uint64_t(int64_t(i.place.yaw*100.f)));
    }
  constexpr int format = 6;
  char file[256] = {};
  std::snprintf(file, sizeof(file), "backdrop-%s-%d-%016llx.bin", world.c_str(), format, static_cast<unsigned long long>(key));
  const auto path = std::filesystem::path("cache") / file;

  const bool cached = BackdropMesh::load(ret.data,path);
  if(!cached) {
    BackdropMesh::Field field;
    for(auto& i:list) {
      try {
        zenkit::World w;
        auto          read = Resources::vdfsIndex().find(i.zen)->open_read();
        w.load(read.get(), zenkit::GameVersion::GOTHIC_2);
        BackdropMesh::add(field, w.world_mesh, i.place, own.seaLevel, colorOf);
        }
      catch(const std::exception& e) {
        Log::e("distant lands: unable to load ", i.zen, ": ", e.what());
        return ret;
        }
      }
    BackdropMesh::finish(ret.data, field, own);
    // copies made from older versions of these levels go
    std::error_code ec;
    const auto      prefix = "backdrop-" + world + "-";
    for(auto& i:std::filesystem::directory_iterator("cache",ec))
      if(i.path().filename().string().starts_with(prefix))
        std::filesystem::remove(i.path(),ec);
    BackdropMesh::save(ret.data,path);
    }
  Log::i("distant lands of ", world, ": ", ret.data.indices.size()/3, " triangles, ", cached ? "loaded" : "built",
         " in ", Application::tickCount()-start, " ms");
  return ret;
  }
