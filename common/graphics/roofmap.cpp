#include "roofmap.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <string>
#include <unordered_map>

using namespace Tempest;

static const float LavaCell = 350; // cm between two places of rising air
static const float SnowCell = 2000; // cm

static uint64_t snowKey(int x, int z) {
  return (uint64_t(uint32_t(x))<<32) | uint32_t(z);
  }

RoofMap::RoofMap(const zenkit::Mesh& mesh) {
  buildLava(mesh);
  buildSnow(mesh);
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
  std::vector<float> wet(size_t(w)*size_t(h), minY);
  const float inv = 1.f/cellSize;
  for(size_t i=0; i<mat.size(); ++i) {
    auto&       dst = counts(i) ? top : wet;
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
        auto& t = dst[size_t(z*w+x)];
        t = std::max(t, a.y + (b.y-a.y)*v + (c.y-a.y)*u);
        }
    }

  auto code = [&](float y) { return uint16_t(std::lround(std::clamp((y-minY)/rangeY, 0.f, 1.f)*65535.f)); };
  height.resize(top.size());
  water.resize(wet.size());
  for(size_t i=0; i<top.size(); ++i) {
    height[i] = code(top[i]);
    water[i]  = code(wet[i]);
    }

  buildLevels(mesh, max.x-min.x, max.z-min.z);
  }

// Mean over the cells up to r away, rows then columns
static void blur(std::vector<float>& v, int w, int h, int r) {
  std::vector<float> line, sum;
  auto pass = [&](int n, int lines, int step, int next) {
    for(int l=0; l<lines; ++l) {
      line.resize(size_t(n));
      sum.assign(size_t(n)+1, 0.f);
      for(int i=0; i<n; ++i) {
        line[size_t(i)]    = v[size_t(l*next + i*step)];
        sum [size_t(i)+1]  = sum[size_t(i)] + line[size_t(i)];
        }
      for(int i=0; i<n; ++i) {
        const int a = std::max(i-r, 0), b = std::min(i+r+1, n);
        v[size_t(l*next + i*step)] = (sum[size_t(b)]-sum[size_t(a)])/float(b-a);
        }
      }
    };
  pass(w, h, 1, w);
  pass(h, w, w, 1);
  }

void RoofMap::buildLevels(const zenkit::Mesh& mesh, float sizeX, float sizeZ) {
  // at most 512 cells a side, not finer than 4 meters
  levelCell = std::max(400.f, std::max(sizeX,sizeZ)/500.f);
  levelW    = int(std::ceil(sizeX/levelCell))+3;
  levelH    = int(std::ceil(sizeZ/levelCell))+3;

  constexpr float None = -std::numeric_limits<float>::max();
  std::vector<float> top(size_t(levelW)*size_t(levelH), None);
  // the highest point of the triangles in each cell; large ones are sampled
  auto put = [&](const Vec3& p) {
    const int x = std::clamp(int((p.x-origin.x)/levelCell), 0, levelW-1);
    const int z = std::clamp(int((p.z-origin.y)/levelCell), 0, levelH-1);
    auto&     t = top[size_t(z*levelW+x)];
    t = std::max(t, p.y);
    };
  auto& idx = mesh.polygons.vertex_indices;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    const auto& va = mesh.vertices[idx[i*3+0]];
    const auto& vb = mesh.vertices[idx[i*3+1]];
    const auto& vc = mesh.vertices[idx[i*3+2]];
    const Vec3  a  = {va.x,va.y,va.z}, b = {vb.x,vb.y,vb.z}, c = {vc.x,vc.y,vc.z};
    const float side = std::max({(b-a).length(), (c-a).length(), (c-b).length()});
    const int   n    = std::clamp(int(side/(levelCell*0.5f))+1, 1, 64);
    for(int u=0; u<=n; ++u)
      for(int v=0; u+v<=n; ++v)
        put(a + (b-a)*(float(u)/float(n)) + (c-a)*(float(v)/float(n)));
    }

  // cells without land take the height of their neighbours, ring by ring
  for(bool hole=true, grown=true; hole && grown;) {
    hole  = false;
    grown = false;
    auto next = top;
    for(int z=0; z<levelH; ++z)
      for(int x=0; x<levelW; ++x) {
        if(top[size_t(z*levelW+x)]!=None)
          continue;
        float sum = 0;
        int   n   = 0;
        auto  add = [&](int ax, int az) {
          if(ax<0 || az<0 || ax>=levelW || az>=levelH || top[size_t(az*levelW+ax)]==None)
            return;
          sum += top[size_t(az*levelW+ax)];
          ++n;
          };
        add(x-1,z); add(x+1,z); add(x,z-1); add(x,z+1);
        if(n>0) {
          next[size_t(z*levelW+x)] = sum/float(n);
          grown = true;
          } else {
          hole = true;
          }
        }
    top = std::move(next);
    }

  auto radius = [&](float cm) { return std::max(1, int(cm/levelCell)); };
  auto ground = top;
  blur(ground, levelW, levelH, radius(600.f));
  auto around = top;
  for(int i=0; i<2; ++i)
    blur(around, levelW, levelH, radius(3000.f));
  auto wide = top;
  for(int i=0; i<2; ++i)
    blur(wide, levelW, levelH, radius(12000.f));

  level.resize(top.size()*4);
  auto code = [&](float v) { return uint16_t(std::lround(std::clamp((v-minY)/rangeY, 0.f, 1.f)*65535.f)); };
  for(size_t i=0; i<top.size(); ++i) {
    level[i*4+0] = code(std::clamp(around[i], ground[i], ground[i]+1000.f));
    level[i*4+1] = code(ground[i]);
    level[i*4+2] = code(wide[i]);
    level[i*4+3] = 65535;
    }
  }

float RoofMap::heightAt(float x, float z) const {
  if(height.empty())
    return minY;
  const int cx = int(std::floor((x-origin.x)/cellSize));
  const int cz = int(std::floor((z-origin.y)/cellSize));
  if(cx<0 || cz<0 || cx>=w || cz>=h)
    return minY;
  return minY + float(height[size_t(cz*w+cx)])/65535.f*rangeY;
  }

float RoofMap::sampleHeight(float x, float z) const {
  if(height.empty())
    return minY;
  const float u  = (x-origin.x)/cellSize - 0.5f, v = (z-origin.y)/cellSize - 0.5f;
  const int   i  = int(std::floor(u)),           j = int(std::floor(v));
  const float a  = u-float(i),                   b = v-float(j);
  auto code = [&](int cx, int cz) {
    return float(height[size_t(std::clamp(cz,0,h-1)*w + std::clamp(cx,0,w-1))]);
    };
  const float top = (code(i,j)  *(1.f-a) + code(i+1,j)  *a)*(1.f-b) +
                    (code(i,j+1)*(1.f-a) + code(i+1,j+1)*a)*b;
  return minY + top/65535.f*rangeY;
  }

float RoofMap::sampleWater(float x, float z) const {
  if(water.empty())
    return minY;
  const int i = int(std::floor((x-origin.x)/cellSize - 0.5f));
  const int j = int(std::floor((z-origin.y)/cellSize - 0.5f));
  uint16_t  top = 0;
  for(int dz=0; dz<2; ++dz)
    for(int dx=0; dx<2; ++dx)
      top = std::max(top, water[size_t(std::clamp(j+dz,0,h-1)*w + std::clamp(i+dx,0,w-1))]);
  return minY + float(top)/65535.f*rangeY;
  }

void RoofMap::buildLava(const zenkit::Mesh& mesh) {
  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;

  std::vector<bool> hot(mesh.materials.size(), false);
  bool              any = false;
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    std::string name = mesh.materials[i].texture;
    for(auto& c:name)
      c = char(std::toupper(static_cast<unsigned char>(c)));
    // LAVA_FEST of a mod is lava gone solid
    hot[i] = name.find("LAVA")!=std::string::npos && name.find("FEST")==std::string::npos;
    any    = any || hot[i];
    }
  if(!any)
    return;

  struct Cell {
    Vec3  sum;
    float n = 0;
    };
  std::unordered_map<uint64_t,Cell> cells;
  auto put = [&](const Vec3& p) {
    const auto x = uint32_t(int32_t(std::floor(p.x/LavaCell)));
    const auto z = uint32_t(int32_t(std::floor(p.z/LavaCell)));
    // lava on several floors stays apart
    const auto y = uint32_t(int32_t(std::floor(p.y/(2.f*LavaCell)))) & 0xFFFFu;
    auto& c = cells[(uint64_t(x)<<40) ^ (uint64_t(z&0xFFFFFFu)<<16) ^ y];
    c.sum += p;
    c.n   += 1.f;
    };
  for(size_t i=0; i<mat.size(); ++i) {
    if(!hot[mat[i]])
      continue;
    const auto& va = mesh.vertices[idx[i*3+0]];
    const auto& vb = mesh.vertices[idx[i*3+1]];
    const auto& vc = mesh.vertices[idx[i*3+2]];
    const Vec3  a(va.x,va.y,va.z), b(vb.x,vb.y,vb.z), c(vc.x,vc.y,vc.z);
    // large triangles are sampled
    const float edge = std::max({(b-a).length(), (c-a).length(), (c-b).length()});
    const int   n    = std::clamp(int(std::ceil(edge/(LavaCell*0.5f))), 1, 64);
    for(int u=0; u<n; ++u)
      for(int v=0; u+v<n; ++v) {
        const float fu = (float(u)+0.33f)/float(n), fv = (float(v)+0.33f)/float(n);
        put(a + (b-a)*fu + (c-a)*fv);
        }
    }
  lava.reserve(cells.size());
  for(auto& i:cells)
    lava.push_back(i.second.sum/i.second.n);
  }

void RoofMap::buildSnow(const zenkit::Mesh& mesh) {
  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;
  for(size_t i=0; i<mat.size(); ++i) {
    if(mesh.materials[mat[i]].group!=zenkit::MaterialGroup::SNOW)
      continue;
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    const int x0 = int(std::floor(std::min({a.x,b.x,c.x})/SnowCell)), x1 = int(std::floor(std::max({a.x,b.x,c.x})/SnowCell));
    const int z0 = int(std::floor(std::min({a.z,b.z,c.z})/SnowCell)), z1 = int(std::floor(std::max({a.z,b.z,c.z})/SnowCell));
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x)
        snow.insert(snowKey(x,z));
    }
  }

bool RoofMap::snowNear(const Vec3& pos, float reach) const {
  if(snow.empty())
    return false;
  const int x0 = int(std::floor((pos.x-reach)/SnowCell)), x1 = int(std::floor((pos.x+reach)/SnowCell));
  const int z0 = int(std::floor((pos.z-reach)/SnowCell)), z1 = int(std::floor((pos.z+reach)/SnowCell));
  for(int z=z0; z<=z1; ++z)
    for(int x=x0; x<=x1; ++x)
      if(snow.count(snowKey(x,z))>0)
        return true;
  return false;
  }
