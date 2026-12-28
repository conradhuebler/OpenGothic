#pragma once

#include <zenkit/Mesh.hh>
#include <zenkit/world/WayNet.hh>

#include <cstddef>
#include <cstdint>

// Geometry the level lacks where its distant rock is one thin face: seen from behind or past its edge there is sky.
// Built once per level from the world mesh, appended to the mesh the level is drawn from. Drawn only, no collision.
namespace RimMesh {

  enum Flag : uint8_t {
    BackFaces = 0x1, // [PATCHES] rimBackFaces: the rock of the level once more, facing the other way
    Slopes    = 0x2, // [PATCHES] rimSlopes: skirts hung down and outward from open edges far from any way
    };

  struct Stats final {
    size_t openEdges = 0; // edges of rock with no second triangle
    size_t keptEdges = 0; // of those, the ones that got a skirt
    size_t triangles = 0;
    };

  // natural rock and ground, told by the material
  bool isNaturalRock(const zenkit::Material& m);

  // triangles to add to the level, with materials of the level; empty if there is nothing to add
  zenkit::Mesh backFaces(const zenkit::Mesh& level, Stats* stats = nullptr);
  zenkit::Mesh slopes(const zenkit::Mesh& level, const zenkit::WayNet* ways, Stats* stats = nullptr);
  }
