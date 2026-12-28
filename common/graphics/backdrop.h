#pragma once

#include <Tempest/DescriptorArray>
#include <Tempest/IndexBuffer>
#include <Tempest/Texture2d>
#include <Tempest/VertexBuffer>

#include <zenkit/Mesh.hh>

#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "backdropmesh.h"
#include "barriermesh.h"

// Land seen from afar, no collision and no rays: of the level itself where the draw distance cuts it off, so the open
// sea does not show in its place, and with [PATCHES] distantLands of its neighbouring levels
// Which levels these are and where they lie, see docs/distant-lands.md
class Backdrop final {
  public:
    using Vertex = BackdropMesh::Vertex;

    // for levels under the open sky
    // `walked`: x, z of the way points of the level, which neighbours laid into it are kept off
    static std::unique_ptr<Backdrop> make(std::string_view world, std::shared_ptr<const zenkit::Mesh> level, bool openSea,
                                          std::vector<float> walked = {});
    ~Backdrop();

    // Starts the work on the first call and again when `detail` changes (-1: no neighbours, 0 low, 1 high); true once
    // there is something to draw.
    // `barrier`: land of the neighbours near the ways stands there itself, see BarrierMesh
    // Main thread only
    bool  ready(int detail, bool barrier);
    // While the world is loading, from its thread: start early, then wait and upload, so all is there with the world
    void  start(int detail, bool barrier);
    void  load();
    // Once after each build: the near land to draw and its wall, both empty if there is none (any more)
    auto  takeNearLand() -> std::unique_ptr<BarrierMesh::Result> { return std::move(nearLand); }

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
