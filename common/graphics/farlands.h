#pragma once

#include <zenkit/Mesh.hh>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "backdropmesh.h"
#include "barriermesh.h"

// Pieces of land taken out of a level by hand (docs/welteditor.md): triangles of its own mesh, which are then neither
// drawn nor walked on, and cells of the far lands around it, which are then not drawn. Nothing of the level's file is
// changed; the engine leaves the pieces out when it loads. No engine types in here, so it can be run on its own.
class LandEdit final {
  public:
    static constexpr float Cell = 250.f; // cm, of the cells far land is removed by

    // own land: numbers of triangles of zenkit::Mesh::polygons, sorted; and the mesh they count in
    std::vector<uint32_t> own;
    uint32_t              polygons = 0, vertices = 0;
    // far land: cells, sorted. A triangle of it goes with the cell its centre lies in, at any height
    std::vector<uint64_t> far;

    static uint64_t key(int32_t x, int32_t z) { return (uint64_t(uint32_t(x))<<32) | uint32_t(z); }
    static int32_t  keyX(uint64_t k) { return int32_t(uint32_t(k>>32)); }
    static int32_t  keyZ(uint64_t k) { return int32_t(uint32_t(k)); }
    static uint64_t keyAt(float x, float z);

    bool     empty() const { return own.empty() && far.empty(); }
    bool     isOwnRemoved(uint32_t triangle) const;
    bool     isFarRemoved(uint64_t cell) const;
    bool     isFarRemoved(float x, float z) const { return isFarRemoved(keyAt(x,z)); }
    // adds or takes back; ids need not be sorted
    void     setOwn(const std::vector<uint32_t>& ids, bool removed);
    void     setFar(const std::vector<uint64_t>& cells, bool removed);
    uint64_t hash() const;

    // Takes the removed triangles out of the mesh. 0 and a message if the numbers were counted in another mesh
    size_t   apply(zenkit::Mesh& mesh, std::string* error = nullptr) const;
    // The indices of the far lands without the removed cells; those of the level's own stand-in (the first ones) stay
    size_t   applyFar(const BackdropMesh::Data& data, std::vector<uint32_t>& indices) const;
    // The same for near land of a neighbour and its trees; its wall stays
    size_t   applyNear(BarrierMesh::Result& near) const;
  };

// Which levels lie around a level and where (docs/distant-lands.md, "Dateien der fernen Lande"): read from files, one
// per game or mod, that hold coordinates only. Shipped ones are built in (scripts/farlands) and may be replaced by a
// folder `farlands` beside the program or the one OPENGOTHIC_FARLANDS names; files the player made with the editor
// come from the mounted overlays and go first.
class FarLands final {
  public:
    struct Level final {
      std::string                      world;        // file stem, upper case
      bool                             placed = false;
      BackdropMesh::Place              place;        // in the frame all levels of the family share
      int                              lands  = 0;
      float                            island[2][2] = {}; // spots with land above the sea, so another level of that name is told apart
      std::vector<std::array<float,3>> ground;       // spots with ground at this height: all of them, or it is another level
      std::vector<std::array<float,3>> peaks;        // highest points; a level of another name that has most of them is built on this one
      BackdropMesh::Bay                bay;
      bool                             hasBay = false;
      std::vector<BackdropMesh::Neighbour> neighbours; // as seen from this level; if empty, the placed levels of the family
      bool                             hasNeighbours = false; // "neighbours none" gives a level without any
      LandEdit                         edit;

      bool hasPlacement() const { return placed || hasNeighbours; }
      };

    struct Family final {
      std::string        name;
      bool               keeps = false; // ground a neighbour holds stays its own (BackdropMesh::Neighbour::keeps)
      bool               user  = false; // made with the editor
      std::string        source;        // file name, for messages
      std::vector<Level> levels;

      // false and a message with the line for text that is no such file
      static bool parse(std::string_view text, Family& out, std::string* error = nullptr);
      std::string text() const;
      };

    struct Match final {
      const Family* family = nullptr; // of `place`
      const Level*  place  = nullptr; // where the neighbours come from, or null
      const Level*  edit   = nullptr; // where removed pieces come from, or null: the player's before a shipped one
      const Level*  user   = nullptr; // the player's level for it, if there is one

      auto neighbours() const -> std::vector<BackdropMesh::Neighbour>;
      };

    // The entry of a level: by its name and, with `level`, by its ground. Without `level` only entries without such spots
    static Match find(std::string_view stem, const zenkit::Mesh* level);
    // see BackdropMesh::builtOn
    static std::string builtOn(const zenkit::Mesh& level);

    // files of the player, replacing those set before. Main thread, before a level loads
    static void setUser(std::vector<Family> families);
    // all families in the order they are asked: the player's, the folder's, the built in ones
    static auto all() -> std::vector<std::shared_ptr<const Family>>;
    // only what ships with the engine, for tests
    static auto shipped() -> std::vector<std::shared_ptr<const Family>>;

    static constexpr const char* Extension = "FARLANDS";

    // Spots that tell this level from another of the same name: ground at three places of it
    static auto identify(const zenkit::Mesh& level) -> std::vector<std::array<float,3>>;
  };
