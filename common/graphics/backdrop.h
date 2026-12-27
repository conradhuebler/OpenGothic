#pragma once

#include <Tempest/VertexBuffer>
#include <Tempest/IndexBuffer>

#include <zenkit/Mesh.hh>

#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "backdropmesh.h"

// [PATCHES] distantLands: the neighbouring lands of a level, seen from afar. No collision, no rays, no objects.
// Which levels these are and where they lie, see docs/distant-lands.md
class Backdrop final {
  public:
    using Vertex = BackdropMesh::Vertex;

    // null for a level without neighbours
    static std::unique_ptr<Backdrop> make(std::string_view world, std::shared_ptr<const zenkit::Mesh> level);
    ~Backdrop();

    // Starts the work on the first call; true once there is something to draw. Main thread only
    bool  ready();

    float seaLevel() const { return sea; }
    auto& vertices() const { return vbo; }
    auto& indices()  const { return ibo; }

  private:
    using Neighbour = BackdropMesh::Neighbour;
    struct Result final {
      BackdropMesh::Data data;
      float              sea = 0;
      };

    Backdrop() = default;
    static Result build(const std::string& world, const std::vector<Neighbour>& list, const float (*island)[2],
                        std::shared_ptr<const zenkit::Mesh> level);

    std::string                           world;
    std::vector<Neighbour>                list;
    const float                         (*island)[2] = nullptr; // two spots a world of the game has land on
    bool                                  started = false;
    std::shared_ptr<const zenkit::Mesh>   level;
    std::future<Result>                   work;
    Tempest::VertexBuffer<Vertex>         vbo;
    Tempest::IndexBuffer<uint32_t>        ibo;
    float                                 sea = 0;
  };
