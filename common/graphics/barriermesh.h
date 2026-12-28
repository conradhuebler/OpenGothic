#pragma once

#include <zenkit/Mesh.hh>
#include <zenkit/vobs/VirtualObject.hh>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "backdropmesh.h"

// Land of a neighbouring level that reaches near the ways of the current one ([PATCHES] distantLandsBarrier): its real
// triangles with their materials, to be drawn like the level itself, on a closed body, so no face is seen from
// behind; cut where it would come too near and closed there by a rock cliff into the sea. In the water before its
// foot stands a wall nobody sees, which is all the collision it has: one sees the land and cannot enter it.
// Farther out the stand-ins of BackdropMesh take over. No engine types in here, so it can be run on its own.
class BarrierMesh final {
  public:
    static constexpr float Cell       = 250.f;   // cm between two points of its fields
    static constexpr float OffWays    = 4000.f;  // cm the foot of the cliff stays off the ways of the level
    static constexpr float OffLand    = 3000.f;  // and off its land, which has shores and islands without ways
    // Only land this near to a way is kept off: farther out it is the back of the mountains around the level, which
    // have no faces there. A channel of open sea behind them would let one swim around the level and look into it
    static constexpr float FarWays    = 15000.f;
    static constexpr float FarFade    = 5000.f;  // over the last cm before FarWays the distance kept from land runs out
    // A cliff of the level (land that rises CliffHigh above the sea within CliffNear) is such a back already this far
    // from the ways: nobody stands on it. There the land of the neighbour is not kept off but joins it, RimIn into
    // it, so the two ranges are one and no water lies between
    static constexpr float CliffWays  = 9000.f;
    static constexpr float CliffFade  = 3000.f;
    static constexpr float CliffHigh  = 1500.f;
    static constexpr float CliffNear  = 750.f;
    static constexpr float RimIn      = 2500.f;
    // Water between two pieces of the level (a coast and its island) narrower than twice this stays open
    static constexpr float Strait     = 15000.f;
    static constexpr float Reach      = 30000.f; // cm behind the foot the land is real; beyond stands the stand-in
    static constexpr float Overlap    = 3000.f;  // of the two
    static constexpr float CliffSlope = 1.6f;
    static constexpr float CliffDepth = 1500.f;  // cm under the sea the cliff begins
    static constexpr float WallOff    = 600.f;   // cm the wall stands before the land

    // a tree of the neighbour that stands on that land
    struct Object final {
      std::string visual;
      float       pos[3] = {};
      float       rot[9] = {}; // its columns
      float       ground = 0;  // height of the land under it
      };

    struct Result final {
      zenkit::Mesh       land; // to draw; empty if no neighbour comes near
      std::vector<uint8_t> part; // of each triangle: 0 the neighbour itself, 1 the body under it, 2 the cliff
      std::vector<Object> objects;
      zenkit::Mesh       wall; // collision only
      std::vector<float> line; // the wall seen from above: x, z, x, z of each piece
      float              wallLow = 0, wallHigh = 0;
      size_t             real = 0, body = 0; // triangles of the neighbours themselves, and of what closes them
      float              area = 0;           // m2 of land above the sea
      };

    // `own`: the land of the level on points Cell apart, with its ways and open bays. `level`: its mesh; with it
    // the rock of the neighbours (cliff, body and their own rock faces) wears the rock of the level, so two ranges that
    // meet are of one stone
    explicit BarrierMesh(const BackdropMesh::Footprint& own, const zenkit::Mesh* level = nullptr);
    // the material most steep land of a mesh is made of, or null; with `near` only of what lies behind the foot of
    // the neighbours or up to 50 m before it
    static auto rockOf(const zenkit::Mesh& mesh, const BackdropMesh::Clearance* near = nullptr) -> const zenkit::Material*;

    // cm a place lies behind the foot of the cliffs; less than 0 where no neighbour is put
    auto clearance() const -> std::shared_ptr<const BackdropMesh::Clearance> { return clear; }

    // land of the level the neighbours are kept off by the whole of OffLand: near the ways, and no cliff far from them
    bool standsOff(float x, float z) const;

    using Vobs = std::vector<std::shared_ptr<zenkit::VirtualObject>>;
    void   add(const zenkit::Mesh& neighbour, const BackdropMesh::Place& place, const Vobs* objects = nullptr);
    Result finish();

  private:
    struct Corner;
    float cap(float x, float z, float e) const;
    void  emit(const Corner tri[3], uint32_t material, int depth, int test, const std::vector<float>& height);

    std::shared_ptr<BackdropMesh::Clearance> clear;
    float                sea = 0;
    std::vector<uint8_t> shore; // points with land above the sea
    std::vector<uint8_t> off;   // points of land of the level kept off in full
    float                top = -1e9f;
    Result               out;
    uint8_t              part = 0;
    const zenkit::Material* ownRock = nullptr;
    float                rockSpan = 1100.f; // cm of land one length of the rock's texture covers
  };
