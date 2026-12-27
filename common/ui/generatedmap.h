#pragma once

#include <Tempest/Painter>
#include <Tempest/Pixmap>
#include <Tempest/Rect>
#include <Tempest/Texture2d>

#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "documentmenu.h"
#include "graphics/worldmap.h"

// [PATCHES] generatedMap: in place of the painted map of a map item, one drawn from the level the hero is in, see
// WorldMap, which can be zoomed into. The whole picture is made when the map is first opened and kept in the folder
// cache/ next to the saves; the parts seen when zoomed in are drawn anew by a thread of their own, piece by piece.
class GeneratedMap final {
  public:
    // nullptr if doc keeps its own picture; else the map, and doc.wbounds is set to the area it shows.
    // longSide: of the whole picture, in pixels
    static std::unique_ptr<GeneratedMap> make(DocumentMenu::Show& doc, uint32_t longSide);
    ~GeneratedMap();

    // of the whole picture, for its shape
    Tempest::Size size() const { return Tempest::Size(int(width), int(height)); }
    void          paint(Tempest::Painter& p, const Tempest::Rect& page);
    // where a place of the area, 0..1 from the north west corner, is on the screen; false if it is not in view
    bool          onScreen(float u, float v, const Tempest::Rect& page, Tempest::Point& at) const;
    // factor>1: closer; the first step in from the whole map goes to the hero at (u,v)
    void          zoom(float factor, float u, float v);
    // by parts of what is in view
    void          pan(float dx, float dy);
    void          showAll();
    // takes over the pieces drawn since the last call; true if there are any
    bool          poll();

  private:
    // of the picture `level` times as large, the piece in column x and row y
    struct Key final {
      int level = 0, x = 0, y = 0;
      auto operator<=>(const Key&) const = default;
      };

    struct Tile final {
      Tempest::Texture2d texture;
      uint64_t           used = 0;
      };

    GeneratedMap(std::shared_ptr<const WorldMap> map, const WorldMap::Area& area, uint32_t width, uint32_t height);
    WorldMap::View view(const Key& k) const;
    void           clampCenter();
    void           work();

    std::shared_ptr<const WorldMap> source;
    WorldMap::Area                  area;
    uint32_t                        width = 0, height = 0;
    Tempest::Texture2d              whole;

    float                           zoomed   = 1;
    float                           cu       = 0.5f, cv = 0.5f;
    int                             maxLevel = 4;
    float                           maxZoom  = 4;
    std::map<Key,Tile>              tiles;
    uint64_t                        frame = 0;

    // shared with the thread
    std::mutex                                      sync;
    std::condition_variable                         wake;
    std::vector<Key>                                wanted; // the next one last
    std::vector<std::pair<Key,std::vector<uint8_t>>> drawn;
    Key                                             busy;
    bool                                            quit = false;
    std::thread                                     worker;
  };
