#pragma once

#include <zenkit/Mesh.hh>
#include <zenkit/World.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The windows of a level, as panes: glass the level draws translucent (stained glass of Odyssee), and the windows
// painted on walls and window frames of the game, told by the names of their textures. Built once per level from the
// world mesh and the meshes of the window frames, drawn by WindowGlass.
class WindowData final {
  public:
    // skip: textures that are no windows, names without ending, separated by commas; a * at the end stands for any rest
    WindowData(const zenkit::Mesh& mesh, const zenkit::World& world, std::string_view skip = "");

    // what the texture shows, as shader/window/window.glsl reads it
    enum Style : uint8_t {
      Stained  = 0, // coloured glass, black where there is none
      Leaded   = 1, // small panes in lead
      Opening  = 2, // a black hole in a painted frame
      Lattice  = 3, // small latticed pane
      Inner    = 4, // a window that the level does not have, on the inner face of a wall, see WindowGlass::addInner
      };

    enum Side : int8_t {
      Unknown = -1,
      Outside = 0, // the side one looks at is in the open
      Inside  = 1, // ... in a room
      };

    struct Pane {
      Tempest::Vec3 center, u, v;       // u, v: half extents, v as the texture runs downwards
      Tempest::Vec3 normal;             // towards the side one looks at
      Tempest::Vec2 uv, uvU, uvV;       // texture at center + a*u + b*v is uv + a*uvU + b*uvV
      uint32_t      firstVertex = 0;
      uint32_t      vertexCount = 0;
      uint16_t      texture     = 0;
      Style         style       = Stained;
      Side          side        = Unknown;
      bool          glass       = false; // translucent in the level: real glass
      };

    uint64_t                   serial; // tells the panes of one level from those of the next
    // for a copy that belongs to one loaded world: what was kept for the panes of another must not be taken for it
    void                       renew();

    std::vector<Pane>          panes;
    std::vector<Tempest::Vec3> vertices; // triangles of the panes
    std::vector<std::string>   textures;
    // closed shutters painted on facades: no windows by themselves, see WindowGlass::addShutters
    std::vector<Pane>          shutters;

    // bounds of the objects placed near windows, triangle by triangle, so that nothing is put where one stands or hangs
    struct Box {
      Tempest::Vec3 lo, hi;
      };
    std::vector<Box>           objects;

    size_t byteSize() const {
      return (panes.capacity()+shutters.capacity())*sizeof(Pane) + vertices.capacity()*sizeof(Tempest::Vec3) + objects.capacity()*sizeof(Box);
      }

  private:
    struct Builder;
  };
