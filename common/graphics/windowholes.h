#pragma once

#include <zenkit/Mesh.hh>

#include <Tempest/Vec>
#include <cstdint>
#include <vector>

#include "windowdata.h"

// [PATCHES] realWindowsMode 1: windows as openings. The wall is cut out of the mesh the level is drawn from, through
// both faces, with the four sides of the opening; the collision of the level stays whole. What lies behind is then drawn
// as everything is, and WindowGlass lays only lead, frame and a faint mirror image over the opening.
struct WindowHole {
  Tempest::Vec3 center;          // of the glass, on the side of the street
  Tempest::Vec3 normal;          // out of doors, horizontal
  Tempest::Vec3 side;            // along the wall
  float         halfW = 0, halfH = 0;
  // the opening on the inner face, where the frame of the level there is not quite in line: its middle along the wall
  // and up from center, and its size. The sides of the opening run slantwise between the two
  float         shiftX = 0, shiftY = 0;
  float         innerW = 0, innerH = 0;
  float         outer = 0;       // cm from center into the wall to its outer face
  float         inner = 0;       // ... and to its inner face
  uint32_t      source = 0;      // a pane of WindowData the window was found by
  uint32_t      material = 0;    // of the inner face, for the sides of the opening
  uint32_t      light    = 0;
  };

class WindowHoles final {
  public:
    std::vector<WindowHole> holes;

    // Whether the wall at the hole is two whole, parallel faces with nothing else in between, as the triangles of the level
    // have it; fills in the depth of the faces. 'wall' is the distance to the inner face as the rays found it
    static bool fits(const zenkit::Mesh& mesh, WindowHole& hole, float wall);
    // a copy of the mesh with the openings
    zenkit::Mesh cut(const zenkit::Mesh& mesh) const;
    // the glass of a hung window frame at this place has to go, see ObjVisual::hideWindowGlass
    bool isHoledFrame(const Tempest::Vec3& pos) const;
  };
