#include "generatedmap.h"

#include <Tempest/Application>
#include <Tempest/Log>
#include <Tempest/Pixmap>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>

#include "utils/atomicsave.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

// bump when WorldMap::render draws differently
static constexpr int Format = 2;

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

static std::string mapName(const DocumentMenu::Show& doc) {
  std::string_view img = doc.img;
  if(!doc.pages.empty() && (doc.pages[0].flg&DocumentMenu::F_Backgr))
    img = doc.pages[0].img;
  return upper(stem(img));
  }

static bool isTownMap(const DocumentMenu::Show& doc) {
  return mapName(doc).ends_with("_CITY");
  }

// Only the plain maps of a level or of its town are replaced. The others carry what a quest or a teacher has marked
// on them, which no level tells
static bool isPlainMap(const DocumentMenu::Show& doc, std::string_view level) {
  const auto name = mapName(doc);
  const auto own  = "MAP_"+upper(stem(level));
  for(std::string_view i:{"MAP_WORLD","MAP_WORLD_ORC","MAP_NEWWORLD","MAP_NEWWORLD_CITY","MAP_OLDWORLD","MAP_ADDONWORLD"})
    if(name==i)
      return true;
  return name==own || name==own+"_CITY";
  }

// edge of a piece in pixels, and how many are kept
static constexpr int    TileSize = 768;
static constexpr size_t MaxTiles = 32;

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

std::unique_ptr<GeneratedMap> GeneratedMap::make(DocumentMenu::Show& doc, uint32_t longSide) {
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
  // the map of a town shows what its item says, that of the level all of the level
  auto area = map->choose(asked, !isTownMap(doc));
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

  const auto start = Application::tickCount();
  const auto path  = std::filesystem::path("cache") / ("map-"+key+".png");
  Pixmap     pm    = readCache(path,width,height);
  const bool drawn = pm.isEmpty();
  if(drawn) {
    const auto rgba = map->render(area,WorldMap::wholeView(width,height));
    if(rgba.size()!=size_t(width)*size_t(height)*4)
      return nullptr;
    pm = Pixmap(width,height,TextureFormat::RGBA8);
    std::memcpy(pm.data(),rgba.data(),rgba.size());
    writeCache(path,pm);
    }
  std::unique_ptr<GeneratedMap> ret(new GeneratedMap(map,area,width,height));
  ret->whole = Resources::loadTexturePm(pm);
  Log::i(drawn ? "map: drew " : "map: loaded ", path.string(), " in ", Application::tickCount()-start, " ms");

  // Rect from the north west corner, the height runs to the south
  doc.wbounds = Rect(int(area.x0), int(area.z1), int(area.x1)-int(area.x0), int(area.z0)-int(area.z1));
  return ret;
  }

GeneratedMap::GeneratedMap(std::shared_ptr<const WorldMap> map, const WorldMap::Area& area, uint32_t width, uint32_t height)
  : source(std::move(map)), area(area), width(width), height(height) {
  // no closer than 5 cm of the level to a pixel
  const float pxPerCm = float(width)/area.w();
  maxLevel = pxPerCm*4.f<=0.2f ? 4 : 2;
  maxZoom  = float(maxLevel);
  }

GeneratedMap::~GeneratedMap() {
  {
  std::lock_guard<std::mutex> guard(sync);
  quit = true;
  }
  wake.notify_all();
  if(worker.joinable())
    worker.join();
  // the frames in flight may still draw them
  for(auto& [key,i]:tiles)
    Resources::recycle(std::move(i.texture));
  Resources::recycle(std::move(whole));
  }

WorldMap::View GeneratedMap::view(const Key& k) const {
  WorldMap::View v;
  v.width  = width *uint32_t(k.level);
  v.height = height*uint32_t(k.level);
  v.x      = k.x*TileSize;
  v.y      = k.y*TileSize;
  v.w      = uint32_t(std::min(TileSize, int(v.width) -v.x));
  v.h      = uint32_t(std::min(TileSize, int(v.height)-v.y));
  // strokes and symbols grow a little on the way in
  v.pen    = WorldMap::wholeView(width,height).pen * (k.level>2 ? 1.4f : 1.2f);
  return v;
  }

void GeneratedMap::work() {
  std::unique_lock<std::mutex> guard(sync);
  while(true) {
    wake.wait(guard, [this]{ return quit || !wanted.empty(); });
    if(quit)
      return;
    const Key key = wanted.back();
    wanted.pop_back();
    busy = key;
    guard.unlock();
    auto rgba = source->render(area,view(key));
    guard.lock();
    busy = Key();
    drawn.emplace_back(key,std::move(rgba));
    }
  }

bool GeneratedMap::poll() {
  std::vector<std::pair<Key,std::vector<uint8_t>>> got;
  {
  std::lock_guard<std::mutex> guard(sync);
  got.swap(drawn);
  }
  for(auto& [key,rgba]:got) {
    const auto v = view(key);
    if(rgba.size()!=size_t(v.w)*size_t(v.h)*4)
      continue;
    Pixmap pm(v.w,v.h,TextureFormat::RGBA8);
    std::memcpy(pm.data(),rgba.data(),rgba.size());
    auto& t = tiles[key];
    t.texture = Resources::loadTexturePm(pm);
    t.used    = frame;
    }
  while(tiles.size()>MaxTiles) {
    auto old = std::min_element(tiles.begin(), tiles.end(), [](auto& a, auto& b){ return a.second.used<b.second.used; });
    Resources::recycle(std::move(old->second.texture));
    tiles.erase(old);
    }
  return !got.empty();
  }

void GeneratedMap::clampCenter() {
  const float half = 0.5f/zoomed;
  cu = std::clamp(cu, half, 1.f-half);
  cv = std::clamp(cv, half, 1.f-half);
  }

void GeneratedMap::zoom(float factor, float u, float v) {
  const float next = std::clamp(zoomed*factor, 1.f, maxZoom);
  if(zoomed<=1.f && next>1.f && u>=0.f && u<=1.f && v>=0.f && v<=1.f) {
    cu = u;
    cv = v;
    }
  zoomed = next;
  clampCenter();
  }

void GeneratedMap::pan(float dx, float dy) {
  cu += dx/zoomed;
  cv += dy/zoomed;
  clampCenter();
  }

void GeneratedMap::showAll() {
  zoomed = 1;
  cu = cv = 0.5f;
  }

bool GeneratedMap::onScreen(float u, float v, const Rect& page, Point& at) const {
  const float x = (u-cu)*zoomed+0.5f, y = (v-cv)*zoomed+0.5f;
  if(x<0.f || x>1.f || y<0.f || y>1.f)
    return false;
  at = Point(page.x+int(x*float(page.w)), page.y+int(y*float(page.h)));
  return true;
  }

void GeneratedMap::paint(Painter& p, const Rect& page) {
  ++frame;
  // pixels of the picture per pixel of the screen, the closest step is one to one
  maxZoom = std::max(2.f, float(maxLevel)*float(width)/float(std::max(page.w,1)));
  zoom(1.f,-1.f,-1.f);

  const float u0 = cu-0.5f/zoomed, v0 = cv-0.5f/zoomed, span = 1.f/zoomed;
  p.setScissor(page);
  p.setBrush(whole);
  p.drawRect(page.x,page.y,page.w,page.h,
             u0*float(width), v0*float(height), (u0+span)*float(width), (v0+span)*float(height));

  // pixels of the screen for one of the whole picture
  const float detail = float(page.w)*zoomed/float(width);
  std::vector<Key> missing;
  if(detail>1.15f) {
    const int   level = (detail>2.3f && maxLevel>2) ? maxLevel : 2;
    const float lw = float(width)*float(level), lh = float(height)*float(level);
    const int   x0 = std::max(0, int(u0*lw)/TileSize), x1 = std::min(int(std::ceil((u0+span)*lw)), int(lw)-1)/TileSize;
    const int   y0 = std::max(0, int(v0*lh)/TileSize), y1 = std::min(int(std::ceil((v0+span)*lh)), int(lh)-1)/TileSize;
    for(int y=y0; y<=y1; ++y)
      for(int x=x0; x<=x1; ++x) {
        const Key  key{level,x,y};
        const auto it = tiles.find(key);
        if(it==tiles.end()) {
          missing.push_back(key);
          continue;
          }
        it->second.used = frame;
        const auto v = view(key);
        // edges from the same formula for neighbours, so that no gap opens between them
        auto sx = [&](int px) { return float(page.x)+std::round((float(px)/lw-u0)*zoomed*float(page.w)); };
        auto sy = [&](int py) { return float(page.y)+std::round((float(py)/lh-v0)*zoomed*float(page.h)); };
        const float ax = sx(v.x), ay = sy(v.y), bx = sx(v.x+int(v.w)), by = sy(v.y+int(v.h));
        p.setBrush(it->second.texture);
        p.drawRect(ax,ay,bx-ax,by-ay, 0.f,0.f,float(v.w),float(v.h));
        }
    // the middle of the view first
    auto far = [&](const Key& k) {
      const float dx = (float(k.x)+0.5f)*float(TileSize)/lw-cu, dy = (float(k.y)+0.5f)*float(TileSize)/lh-cv;
      return dx*dx+dy*dy;
      };
    std::sort(missing.begin(), missing.end(), [&](const Key& a, const Key& b){ return far(a)>far(b); });
    }
  p.setScissor(Rect(0,0,0x7fff,0x7fff));

  {
  std::lock_guard<std::mutex> guard(sync);
  std::erase_if(missing, [this](const Key& k) {
    return k==busy || std::any_of(drawn.begin(), drawn.end(), [&](auto& i){ return i.first==k; });
    });
  wanted = std::move(missing);
  if(wanted.empty())
    return;
  }
  if(!worker.joinable())
    worker = std::thread([this]{ work(); });
  wake.notify_one();
  }
