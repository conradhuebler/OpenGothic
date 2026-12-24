#pragma once

#include <zenkit/Mesh.hh>

#include <Tempest/Vec>
#include <cstddef>
#include <vector>

// Where the waterfalls of a level end in still water. Built once per level from the world mesh; the water shader
// gets the nearest ones and draws the inflow there (shader/water/flow.glsl).
class FallMap final {
  public:
    static constexpr size_t MaxNear = 6; // waterFalls in shader/scene.glsl

    explicit FallMap(const zenkit::Mesh& mesh);

    size_t size()     const { return feet.size(); }
    size_t byteSize() const { return feet.capacity()*sizeof(feet[0]); }
    // xyz: the foot at the level of the pond, w: how far the inflow shows, 0 for unused entries
    void   nearest(const Tempest::Vec3& at, Tempest::Vec4 (&out)[MaxNear]) const;

  private:
    std::vector<Tempest::Vec4> feet;
  };
