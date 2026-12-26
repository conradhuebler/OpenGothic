#include "generatedmap.h"

#include <Tempest/Application>
#include <Tempest/Log>
#include <Tempest/Pixmap>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "graphics/worldmap.h"
#include "utils/atomicsave.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

// bump when WorldMap::render draws differently
static constexpr int Format = 1;

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    if(c>='a' && c<='z')
      c = char(c-'a'+'A');
  return ret;
  }

static std::string_view stem(std::string_view s) {
  const size_t slash = s.find_last_of("\\/");
  if(slash!=std::string_view::npos)
    s = s.substr(slash+1);
  return s.substr(0, s.rfind('.'));
  }

// Only the plain maps of a level or of its town are replaced. The others carry what a quest or a teacher has marked
// on them, which no level tells
static bool isPlainMap(const DocumentMenu::Show& doc, std::string_view level) {
  std::string_view img = doc.img;
  if(!doc.pages.empty() && (doc.pages[0].flg&DocumentMenu::F_Backgr))
    img = doc.pages[0].img;
  const auto name = upper(stem(img));
  const auto own  = "MAP_"+upper(stem(level));
  for(std::string_view i:{"MAP_WORLD","MAP_WORLD_ORC","MAP_NEWWORLD","MAP_NEWWORLD_CITY","MAP_OLDWORLD","MAP_ADDONWORLD"})
    if(name==i)
      return true;
  return name==own || name==own+"_CITY";
  }

namespace {
struct Entry {
  std::string                      key;
  std::shared_ptr<const Texture2d> texture;
  };
}

// the maps opened last, newest at the end
static std::vector<Entry> recent;

static Pixmap readCache(const std::filesystem::path& path, uint32_t width, uint32_t height) {
  std::error_code error;
  if(!std::filesystem::exists(path,error))
    return Pixmap();
  try {
    Pixmap pm(path.u16string());
    if(pm.w()==width && pm.h()==height && pm.format()==TextureFormat::RGBA8)
      return pm;
    }
  catch(const std::exception& e) {
    Log::e("unable to read map \"", path.string(), "\": ", e.what());
    }
  return Pixmap();
  }

static void writeCache(const std::filesystem::path& path, const Pixmap& pm) {
  try {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    AtomicSave::replace(path, [&](const std::filesystem::path& temporary) {
      pm.save(temporary.string().c_str(),"png");
      });
    }
  catch(const std::exception& e) {
    Log::e("unable to write map \"", path.string(), "\": ", e.what());
    }
  }

std::shared_ptr<const Texture2d> GeneratedMap::make(DocumentMenu::Show& doc, uint32_t longSide) {
  auto* world = Gothic::inst().world();
  if(Gothic::settingsGetI("PATCHES","generatedMap")==0 || world==nullptr || !doc.showPlayer)
    return nullptr;
  auto map = world->worldMap();
  if(map==nullptr || map->isEmpty() || map->isIndoor() || !isPlainMap(doc,world->name()))
    return nullptr;

  WorldMap::Area asked;
  const auto     r = doc.wbounds;
  if(r.w!=0 && r.h!=0)
    asked = {float(std::min(r.x, r.x+r.w)), float(std::min(r.y, r.y+r.h)),
             float(std::max(r.x, r.x+r.w)), float(std::max(r.y, r.y+r.h))};
  auto area = map->choose(asked);
  if(area.isEmpty())
    return nullptr;
  // the marker is placed with whole centimetres
  area = {std::floor(area.x0), std::floor(area.z0), std::ceil(area.x1), std::ceil(area.z1)};

  uint32_t width = 0, height = 0;
  WorldMap::imageSize(area, longSide, width, height);

  const auto* source = Resources::vdfsIndex().find(world->name());
  const std::string key = upper(world->name()) + "-" + std::to_string(source!=nullptr ? int64_t(source->time()) : 0) + "-" +
                          std::to_string(map->byteSize()) + "-" + std::to_string(int(area.x0)) + "_" + std::to_string(int(area.z0)) +
                          "_" + std::to_string(int(area.x1)) + "_" + std::to_string(int(area.z1)) + "-" +
                          std::to_string(longSide) + "-" + std::to_string(Format);
  // Rect from the north west corner, the height runs to the south
  const Rect bounds(int(area.x0), int(area.z1), int(area.x1)-int(area.x0), int(area.z0)-int(area.z1));

  for(size_t i=0; i<recent.size(); ++i) {
    if(recent[i].key!=key)
      continue;
    auto e = recent[i];
    recent.erase(recent.begin()+std::ptrdiff_t(i));
    recent.push_back(e);
    doc.wbounds = bounds;
    return e.texture;
    }

  const auto start = Application::tickCount();
  const auto path  = std::filesystem::path("cache") / ("map-"+key+".png");
  Pixmap     pm    = readCache(path,width,height);
  const bool drawn = pm.isEmpty();
  if(drawn) {
    const auto rgba = map->render(area,width,height);
    if(rgba.size()!=size_t(width)*size_t(height)*4)
      return nullptr;
    pm = Pixmap(width,height,TextureFormat::RGBA8);
    std::memcpy(pm.data(),rgba.data(),rgba.size());
    writeCache(path,pm);
    }
  auto texture = std::make_shared<const Texture2d>(Resources::loadTexturePm(pm));
  Log::i(drawn ? "map: drew " : "map: loaded ", path.string(), " in ", Application::tickCount()-start, " ms");

  if(recent.size()>=4)
    recent.erase(recent.begin());
  recent.push_back({key,texture});
  doc.wbounds = bounds;
  return texture;
  }
