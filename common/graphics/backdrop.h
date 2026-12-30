#pragma once

#include <Tempest/DescriptorArray>
#include <Tempest/IndexBuffer>
#include <Tempest/Texture2d>
#include <Tempest/VertexBuffer>

#include <zenkit/Mesh.hh>

#include <functional>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "backdropmesh.h"
#include "barriermesh.h"
#include "farlands.h"

// Land seen from afar, no collision and no rays: of the level itself where the draw distance cuts it off, so the open
// sea does not show in its place, and with [PATCHES] distantLands of its neighbouring levels
// Which levels these are and where they lie, see docs/distant-lands.md
class Backdrop final {
  public:
    using Vertex = BackdropMesh::Vertex;

    // for levels under the open sky
    // `walked`: x, z of the way points of the level, which neighbours laid into it are kept off
    // `edit`: pieces removed by hand; cells of the far lands in it are not drawn. `editable`: for the editor, which
    // changes them while it shows the lands; the built lands are kept in memory then. `found`: the entry of the level
    // in the files of the far lands, looked up while its mesh was whole: ground that tells it apart may be removed
    static std::unique_ptr<Backdrop> make(std::string_view world, std::shared_ptr<const zenkit::Mesh> level, bool openSea,
                                          std::vector<float> walked = {}, std::shared_ptr<const LandEdit> edit = nullptr,
                                          bool editable = false, const FarLands::Match* found = nullptr);
    ~Backdrop();

    // Starts the work on the first call and again when `detail` changes (-1: no neighbours, 0 low, 1 high); true once
    // there is something to draw.
    // `barrier`: land of the neighbours near the ways stands there itself, see BarrierMesh
    // Main thread only
    bool  ready(int detail, bool barrier);
    // While the world is loading, from its thread: start early, then wait and upload, so all is there with the world
    void  start(int detail, bool barrier);
    // What is built stays in memory for the next game in this level; only worth it while the level itself is kept
    void  setKeepBuilt(bool keep) { keepBuilt = keep; }
    // the level kept in memory is another one now
    static void forgetBuilt();
    void  load();
    // Once after each build: the near land to draw and its wall, both empty if there is none (any more)
    auto  takeNearLand() -> std::unique_ptr<BarrierMesh::Result> { return std::move(nearLand); }

    // The editor (main thread, `editable` only):
    // other pieces removed: drawn at once; the near land comes anew through takeNearLand()
    void  setEdit(std::shared_ptr<const LandEdit> edit);
    // the level's own land has changed, or what lies around it: all is built again beside the drawing
    void  setLevel(std::shared_ptr<const zenkit::Mesh> level);
    void  setNeighbours(std::vector<BackdropMesh::Neighbour> list, BackdropMesh::Bay bay);
    auto  bayOf() const -> const BackdropMesh::Bay& { return bay; }
    bool  isBuilding() const { return work.valid() || pending!=nullptr; }
    // changed, and the next drawing starts the work
    bool  isStale() const { return dirty; }
    // A triangle of far or near land, by the cell its centre lies in
    struct FarTriangle final {
      float    pos[3][3] = {};
      uint64_t cell      = 0;
      };
    // the first one a ray from `src` along `dir` (unit length) meets within `maxT`; removed ones only with `removedToo`
    bool  pick(const float src[3], const float dir[3], bool removedToo, float& maxT, FarTriangle& out) const;
    // all of them, for `fn` to choose from
    void  eachFar(const std::function<void(const FarTriangle&)>& fn) const;
    // For the map of the editor: what was built, with the removed pieces in it, or null; `builds` counts up with
    // each build, so the map knows when to draw anew
    auto  builtFar()  const -> const BackdropMesh::Data*  { return kept.get(); }
    auto  builtNear() const -> const BarrierMesh::Result* { return keptNear.get(); }
    auto  builds()    const -> uint32_t { return buildCount; }
    // colour of a material, 0xAABBGGRR, from the header of its texture
    static uint32_t colorOf(const zenkit::Material& m);

    // [PATCHES] walkAcross
    auto&  neighbours() const { return list; }
    auto*  islandSpots() const { return island; }
    float  seaLevel()   const { return own.seaLevel; }
    // false for a desert or inland level: nothing there is cut at a sea or misted over it
    bool   hasSea()     const { return openSea; }
    // of the haze over this level, 0..1
    float  dust()       const { return fixedDust>=0.f ? fixedDust : ownDust; }
    // the first indices are the level itself
    size_t ownIndices() const { return ownCount; }
    auto& vertices() const { return vbo; }
    auto& indices()  const { return ibo; }
    // the textures of the neighbours in one array, or null where the device can't index one
    const Tempest::DescriptorArray* textures() const { return textured ? &texArray : nullptr; }

  private:
    using Neighbour = BackdropMesh::Neighbour;
    struct Result final {
      BackdropMesh::Data      data;
      BackdropMesh::Footprint own;
      BarrierMesh::Result     near;
      float                   dust = 0;
      };

    struct Cache;
    static Cache& cache();
    std::string   cacheKey() const;

    Backdrop() = default;
    static Result build(const std::string& world, const std::vector<Neighbour>& list, const float (*island)[2],
                        std::shared_ptr<const zenkit::Mesh> level, int detail, bool barrier, bool openSea,
                        BackdropMesh::Bay bay, std::vector<float> walked);
    void          upload();

    std::string                                 world;
    std::vector<Neighbour>                      list;
    const float                               (*island)[2] = nullptr; // two spots a world of the game has land on
    BackdropMesh::Bay                           bay;
    std::vector<float>                          walked;
    std::shared_ptr<const zenkit::Mesh>         level;
    // after the first build: does not hold the prepared level in memory once nothing else does ([ENGINE] worldCacheMiB)
    std::weak_ptr<const zenkit::Mesh>           levelLater;
    int                                         detail   = -2;
    bool                                        barrier  = false;
    bool                                        dirty    = false;
    bool                                        editable = false;
    bool                                        keepBuilt = false;
    uint32_t                                    buildCount = 0;
    std::shared_ptr<const LandEdit>             edit;
    std::unique_ptr<BackdropMesh::Data>         kept;     // editable: what was built, with the removed pieces
    std::unique_ptr<BarrierMesh::Result>        keptNear;
    std::unique_ptr<BarrierMesh::Result>        nearLand;
    bool                                        openSea  = false;
    float                                       ownDust   = 0;
    float                                       fixedDust = -1; // from an ini or the name of the level
    size_t                                      ownCount = 0;
    std::future<Result>                         work;
    std::unique_ptr<Result>                     pending; // built, its textures not all loaded yet
    std::vector<const Tempest::Texture2d*>      loaded;
    BackdropMesh::Footprint                     own;
    bool                                        textured = false;
    Tempest::VertexBuffer<Vertex>               vbo;
    Tempest::IndexBuffer<uint32_t>              ibo;
    Tempest::DescriptorArray                    texArray;
  };
