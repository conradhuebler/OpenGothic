#include "roofmap.h"

#include <algorithm>
#include <cmath>
#include <limits>

using namespace Tempest;

RoofMap::RoofMap(const zenkit::Mesh& mesh) {
  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;

  // Water is no roof: what lies under it is not reached by this map anyway
  auto counts = [&](size_t i) { return mesh.materials[mat[i]].group!=zenkit::MaterialGroup::WATER; };

  Vec3 min = { std::numeric_limits<float>::max(),  std::numeric_limits<float>::max(),  std::numeric_limits<float>::max()};
  Vec3 max = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
  for(size_t i=0; i<mat.size(); ++i) {
    if(!counts(i))
      continue;
    for(size_t r=0; r<3; ++r) {
      const auto& v = mesh.vertices[idx[i*3+r]];
      min = Vec3(std::min(min.x,v.x), std::min(min.y,v.y), std::min(min.z,v.z));
      max = Vec3(std::max(max.x,v.x), std::max(max.y,v.y), std::max(max.z,v.z));
      }
    }
  if(min.x>=max.x || min.z>=max.z)
    return;

  // A meter per cell, coarser for levels larger than four kilometers
  const float size = std::max(max.x-min.x, max.z-min.z);
  cellSize = std::max(100.f, size/4000.f);
  origin   = Vec2(min.x, min.z) - Vec2(cellSize, cellSize);
  w        = int(std::ceil((max.x-min.x)/cellSize))+2;
  h        = int(std::ceil((max.z-min.z)/cellSize))+2;
  minY     = min.y - 100.f;
  rangeY   = std::max(max.y-minY, 1.f);

  std::vector<float> top(size_t(w)*size_t(h), minY);
  const float inv = 1.f/cellSize;
  for(size_t i=0; i<mat.size(); ++i) {
    if(!counts(i))
      continue;
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    // in cells, with the centers of the cells on whole numbers
    const float ax = (a.x-origin.x)*inv-0.5f, az = (a.z-origin.y)*inv-0.5f;
    const float bx = (b.x-origin.x)*inv-0.5f, bz = (b.z-origin.y)*inv-0.5f;
    const float cx = (c.x-origin.x)*inv-0.5f, cz = (c.z-origin.y)*inv-0.5f;
    const float area = (bx-ax)*(cz-az) - (bz-az)*(cx-ax);
    if(std::abs(area)<1e-6f)
      continue;
    const int   x0 = std::max(0,   int(std::ceil (std::min({ax,bx,cx}))));
    const int   x1 = std::min(w-1, int(std::floor(std::max({ax,bx,cx}))));
    const int   z0 = std::max(0,   int(std::ceil (std::min({az,bz,cz}))));
    const int   z1 = std::min(h-1, int(std::floor(std::max({az,bz,cz}))));
    const float d  = 1.f/area;
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x) {
        const float px = float(x)-ax, pz = float(z)-az;
        const float v  = (px*(cz-az) - pz*(cx-ax))*d;
        const float u  = (pz*(bx-ax) - px*(bz-az))*d;
        if(v<-1e-4f || u<-1e-4f || u+v>1.0001f)
          continue;
        auto& t = top[size_t(z*w+x)];
        t = std::max(t, a.y + (b.y-a.y)*v + (c.y-a.y)*u);
        }
    }

  height.resize(top.size());
  for(size_t i=0; i<top.size(); ++i)
    height[i] = uint16_t(std::lround(std::clamp((top[i]-minY)/rangeY, 0.f, 1.f)*65535.f));
  }
