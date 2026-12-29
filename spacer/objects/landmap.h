#pragma once

#include <zenkit/Mesh.hh>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "graphics/backdropmesh.h"
#include "graphics/barriermesh.h"
#include "graphics/farlands.h"

// The map of the editor (docs/welteditor.md, "Karte"): the level, the far lands as they are drawn, the near land of
// the barrier and the neighbouring levels where they really lie, each as heights on a grid seen from above, and a
// picture of any part of them. The neighbours keep their own grid and are laid into the picture by their place, so one
// can be pulled about without building anything anew. No engine types in here.
class LandMap final {
  public:
    static constexpr float NoLand = -1e9f;

    struct Grid final {
      float                 x0 = 0, z0 = 0, cell = 250.f;
      int                   w = 0, h = 0;
      float                 sea = NoLand;
      std::vector<float>    y;     // top of the land, NoLand where there is none
      std::vector<float>    water; // top of the water, may be empty
      std::vector<uint32_t> color; // 0xAABBGGRR of the land on top, may be empty
      float                 floorBelow = NoLand; // bare ground lower than this is the floor of the sea, not land
      float                 land[4] = {}; // x0, z0, x1, z1 of its land, after close(); empty if x0>x1

      bool   isEmpty() const { return w<=0 || h<=0; }
      void   init(float minX, float minZ, float maxX, float maxZ, float cell, bool withColor, bool withWater);
      void   add(const float p[3][3], uint32_t color, bool water);
      void   close();
      // index of the point a place falls on, or -1
      long   at(float x, float z) const;
      bool   has(long i) const { return i>=0 && y[size_t(i)]>NoLand; }
      // land on top: not under water and not the floor of the sea beyond the water of the level
      bool   isLand(long i) const;
      bool   isWater(long i) const;
      // 0..1.4, lit from the north west
      float  shade(long i) const;
      };

    using ColorOf = std::function<uint32_t(const zenkit::Material&)>;
    // A level seen from above. With `edit`: without the triangles removed by hand, or with `removedOnly` only those
    // `lowestWay`: height of the lowest way point. Bare ground below the sea is its floor, where the water of the
    // level does not reach over it; but not where one walks: a valley may lie below the sea (Jharkendar, 32 m)
    static Grid ofMesh(const zenkit::Mesh& mesh, const ColorOf& colorOf, const LandEdit* edit = nullptr, bool removedOnly = false,
                       float lowestWay = 1e30f);
    // Some triangles of a mesh, on the points of `like`: heights only
    static Grid ofTriangles(const zenkit::Mesh& mesh, const std::vector<uint32_t>& ids, const Grid& like);
    // The far lands as they were built, without the stand-in of the level itself and without trees
    static Grid ofFar(const BackdropMesh::Data& data, float sea);

    struct Neighbour final {
      std::string                 zen;
      BackdropMesh::Place         place;
      std::shared_ptr<const Grid> grid;      // in its own frame; null while it is read
      float                       centre[2] = {}; // of its land, in its own frame: what it is turned about
      bool                        hidden    = false; // view only: neither it nor what is drawn of it is shown or chosen

      void toOwn(float x, float z, float& lx, float& lz) const;
      void toLevel(float lx, float lz, float& x, float& z) const;
      };

    std::shared_ptr<const Grid> own, removed, chosen, far, near;
    std::vector<Neighbour>      around;
    std::vector<float>          wall;   // of the barrier: x, z, x, z of each piece
    std::vector<float>          ways;   // x, z, x, z of each way
    std::vector<float>          points; // x, z of each way point
    LandEdit                    edit;       // what is removed
    std::vector<uint64_t>       chosenFar;  // sorted
    bool                        showAround = true, showWays = true;
    // view only (the list of worlds and layers of the editor): what is hidden is neither shown nor found by what()
    bool                        showOwn = true, showNear = true, showFar = true, showWall = true, showSea = true,
                                showStripes = true;
    // view only: the lands in space, each lifted above the one before (the 3D view of the editor, map3d.cpp): the
    // level lowest, then the near land of the barrier, then each neighbour. Shows where two of them lie on the
    // same ground
    bool                        stacked = false;
    float                       spacing = 40000.f; // cm between two plates; 0: every land at its real height
    int                         active     = -1; // the neighbour that is being placed

    // `scale`: cm per pixel; x, z: the place in the middle of the picture. North is up
    struct View final {
      float x = 0, z = 0, scale = 1000.f;
      int   w = 0, h = 0;

      void  toLevel(float px, float py, float& lx, float& lz) const;
      void  toPixel(float lx, float lz, float& px, float& py) const;
      };
    // w*h pixels, 0xAABBGGRR, the first row is the north edge
    void render(const View& v, uint32_t* out) const;
    bool bounds(float& x0, float& z0, float& x1, float& z1) const;

    // What lies at a place
    struct Spot final {
      bool  own = false, water = false, far = false, near = false, farRemoved = false, ownRemoved = false;
      int   neighbour = -1; // the first one that has land there
      int   lands     = 0;  // how many lands lie there: the level's and those of the neighbours
      float y         = NoLand;
      };
    auto what(float x, float z) const -> Spot;
    // far or near land at this place is shown: its layer is, and not all neighbours that have land there are hidden.
    // `near`: it is land of the barrier
    bool isFarShown(float x, float z, bool near) const;
    bool isAnyHidden() const;

    // The plates of the 3D view: 0 the level, 1 the near land of the barrier, 2+k neighbour k
    int  plates() const { return int(around.size())+2; }
    // the grid of a plate, null if it is hidden or not there
    auto plateGrid(int plate) const -> const Grid*;
    // top of the land of a plate at a place of the level, where it really lies; NoLand if it has none there
    float plateHeight(int plate, float x, float z) const;
    bool plateHas(int plate, float x, float z) const { return plateHeight(plate, x, z)>NoLand; }
    // height of the sea of a plate, where it really lies
    float plateSea(int plate) const;
    // A plate as triangles in the frame of its grid, the colours of the map with its relief shaded. Alpha of a colour:
    // 255 where the level has land on the same ground too, 128 where another neighbour has, else 0. The level comes
    // with its water. At most about `most` points
    struct Vertex3 final {
      float    pos[3] = {};
      uint32_t color  = 0; // 0xAABBGGRR
      };
    void mesh(int plate, std::vector<Vertex3>& vbo, std::vector<uint32_t>& ibo, size_t most = 500000) const;
    // the place a pixel of the flat map shows
    void toGround(const View& v, float px, float py, float& x, float& z) const;
    // the view that shows all there is in a picture of w*h pixels
    bool fit(int w, int h, View& out) const;
    // ha of land of the level that a neighbour has land on too
    float shared() const;
  };
