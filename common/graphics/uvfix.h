#pragma once

#include <zenkit/Mesh.hh>

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

// Faces whose texture is smeared into streaks: the mapping of the level is degenerate (the texture does not change
// across the face) or stretched many times more one way than the other. These get the same texture laid along the
// axis their normal is nearest to, at the size the face or its material has elsewhere. Geometry is not touched.
namespace UvFix {

  // width and height of a texture, by its name in a material
  using TexSize = std::function<std::pair<float,float>(const std::string& texture)>;

  struct Stats final {
    size_t triangles = 0;
    double area      = 0; // cm^2
    };

  Stats apply(zenkit::Mesh& mesh, const TexSize& size);
  }
