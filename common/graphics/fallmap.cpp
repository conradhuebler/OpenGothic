#include "fallmap.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

using namespace Tempest;

static constexpr float CellSize = 200;

static bool isMoving(const zenkit::Material& m) {
  return m.texture_anim_map_mode!=zenkit::AnimationMapping::NONE &&
         (m.texture_anim_map_dir.x!=0.f || m.texture_anim_map_dir.y!=0.f);
  }

// Most waterfalls of the game are no water to the engine, only their moving texture tells them
static bool isFallMaterial(const zenkit::Material& m) {
  if(!isMoving(m))
    return false;
  if(m.group==zenkit::MaterialGroup::WATER)
    return true;
  std::string name = m.texture + " " + m.name;
  for(auto& c:name)
    c = char(std::toupper(c));
  return name.find("WFALL")!=std::string::npos || name.find("WATERFALL")!=std::string::npos;
  }

static uint64_t cellKey(int x, int z) {
  return (uint64_t(uint32_t(x))<<32) | uint32_t(z);
  }

static int cellOf(float v) {
  return int(std::floor(v/CellSize));
  }

static uint32_t findRoot(std::vector<uint32_t>& parent, uint32_t i) {
  while(parent[i]!=i) {
    parent[i] = parent[parent[i]];
    i         = parent[i];
    }
  return i;
  }

FallMap::FallMap(const zenkit::Mesh& mesh) {
  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;

  std::vector<size_t> falls, pools;
  for(size_t i=0; i<mat.size(); ++i) {
    const auto& m  = mesh.materials[mat[i]];
    const bool  fm = isFallMaterial(m);
    const bool  wm = m.group==zenkit::MaterialGroup::WATER && !isMoving(m);
    if(!fm && !wm)
      continue;
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    const Vec3  n = Vec3::crossProduct(Vec3(b.x-a.x,b.y-a.y,b.z-a.z), Vec3(c.x-a.x,c.y-a.y,c.z-a.z));
    if(fm && std::abs(n.y)<0.75f*n.length())
      falls.push_back(i);
    if(wm && std::max({a.y,b.y,c.y})-std::min({a.y,b.y,c.y})<10.f)
      pools.push_back(i);
    }
  if(falls.empty() || pools.empty())
    return;

  // Height of each fall: the top of all polygons that hang together
  std::vector<uint32_t> parent(falls.size());
  std::iota(parent.begin(), parent.end(), 0u);
  std::map<std::tuple<int,int,int>,uint32_t> corner;
  for(uint32_t t=0; t<falls.size(); ++t)
    for(int k=0; k<3; ++k) {
      const auto& p   = mesh.vertices[idx[falls[t]*3+size_t(k)]];
      const auto  key = std::make_tuple(int(std::lround(p.x/5.f)), int(std::lround(p.y/5.f)), int(std::lround(p.z/5.f)));
      const auto  it  = corner.emplace(key,t).first;
      parent[findRoot(parent,t)] = findRoot(parent,it->second);
      }
  std::vector<float> top(falls.size(), -std::numeric_limits<float>::max());
  std::unordered_set<uint64_t> wanted;
  int minX = std::numeric_limits<int>::max(), minZ = minX;
  int maxX = std::numeric_limits<int>::min(), maxZ = maxX;
  for(uint32_t t=0; t<falls.size(); ++t) {
    const uint32_t root = findRoot(parent,t);
    for(int k=0; k<3; ++k) {
      const auto& p = mesh.vertices[idx[falls[t]*3+size_t(k)]];
      top[root] = std::max(top[root], p.y);
      for(int z=cellOf(p.z)-2; z<=cellOf(p.z)+2; ++z)
        for(int x=cellOf(p.x)-2; x<=cellOf(p.x)+2; ++x) {
          wanted.insert(cellKey(x,z));
          minX = std::min(minX,x); maxX = std::max(maxX,x);
          minZ = std::min(minZ,z); maxZ = std::max(maxZ,z);
          }
      }
    }

  // Levels of still water in the cells around the falls
  std::unordered_map<uint64_t,std::vector<float>> water;
  for(size_t i:pools) {
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    const float d = (b.z-c.z)*(a.x-c.x) + (c.x-b.x)*(a.z-c.z);
    if(std::abs(d)<1.f)
      continue;
    const int x0 = std::max(minX, cellOf(std::min({a.x,b.x,c.x}))), x1 = std::min(maxX, cellOf(std::max({a.x,b.x,c.x})));
    const int z0 = std::max(minZ, cellOf(std::min({a.z,b.z,c.z}))), z1 = std::min(maxZ, cellOf(std::max({a.z,b.z,c.z})));
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x) {
        if(wanted.find(cellKey(x,z))==wanted.end())
          continue;
        const float px = (float(x)+0.5f)*CellSize, pz = (float(z)+0.5f)*CellSize;
        const float u  = ((b.z-c.z)*(px-c.x) + (c.x-b.x)*(pz-c.z))/d;
        const float v  = ((c.z-a.z)*(px-c.x) + (a.x-c.x)*(pz-c.z))/d;
        if(u<-0.01f || v<-0.01f || u+v>1.01f)
          continue;
        auto& l = water[cellKey(x,z)];
        if(std::none_of(l.begin(),l.end(),[&](float y){ return std::abs(y-a.y)<10.f; }))
          l.push_back(a.y);
        }
    }

  // Points where a fall meets the water
  struct Point { float x,y,z,height; };
  std::vector<Point> points;
  std::vector<float> levels;
  for(uint32_t t=0; t<falls.size(); ++t) {
    zenkit::Vec3 p[3];
    for(int k=0; k<3; ++k)
      p[k] = mesh.vertices[idx[falls[t]*3+size_t(k)]];
    const float lo = std::min({p[0].y,p[1].y,p[2].y}), hi = std::max({p[0].y,p[1].y,p[2].y});
    const int   cx = cellOf((p[0].x+p[1].x+p[2].x)/3.f), cz = cellOf((p[0].z+p[1].z+p[2].z)/3.f);

    levels.clear();
    for(int z=cz-2; z<=cz+2; ++z)
      for(int x=cx-2; x<=cx+2; ++x) {
        auto it = water.find(cellKey(x,z));
        if(it==water.end())
          continue;
        for(float y:it->second)
          if(hi>y && lo<y+150.f && std::none_of(levels.begin(),levels.end(),[&](float l){ return std::abs(l-y)<10.f; }))
            levels.push_back(y);
        }

    for(float level:levels) {
      if(top[findRoot(parent,t)]-level<150.f)
        continue;
      Vec2  at;
      float count = 0;
      for(int k=0; k<3; ++k) {
        const auto& a = p[k];
        const auto& b = p[(k+1)%3];
        if(lo<level && (a.y<level)!=(b.y<level)) {
          const float s = (level-a.y)/(b.y-a.y);
          at += Vec2(a.x+(b.x-a.x)*s, a.z+(b.z-a.z)*s);
          count += 1;
          }
        if(lo>=level && a.y<lo+50.f) {
          at += Vec2(a.x,a.z);
          count += 1;
          }
        }
      if(count>0)
        points.push_back({at.x/count, level, at.y/count, top[findRoot(parent,t)]-level});
      }
    }

  // A wide fall is one foot, or a few
  struct Cluster { Vec2 sum, min, max; float y, height, n; };
  std::vector<Cluster> clusters;
  for(auto& p:points) {
    const Vec2 at(p.x,p.z);
    auto it = std::find_if(clusters.begin(), clusters.end(), [&](const Cluster& c) {
      return std::abs(c.y-p.y)<50.f && (c.sum/c.n-at).length()<700.f;
      });
    if(it==clusters.end()) {
      clusters.push_back({at,at,at,p.y,p.height,1});
      continue;
      }
    it->sum   += at;
    it->min    = Vec2(std::min(it->min.x,at.x), std::min(it->min.y,at.y));
    it->max    = Vec2(std::max(it->max.x,at.x), std::max(it->max.y,at.y));
    it->height = std::max(it->height, p.height);
    it->n     += 1;
    }
  for(auto& c:clusters) {
    const Vec2  at    = c.sum/c.n;
    const float width = (c.max-c.min).length();
    feet.emplace_back(at.x, c.y, at.y, std::clamp(300.f + width + 0.5f*c.height, 500.f, 1600.f));
    }
  }

void FallMap::nearest(const Vec3& at, Vec4 (&out)[MaxNear]) const {
  float dist[MaxNear];
  for(size_t i=0; i<MaxNear; ++i) {
    out [i] = Vec4();
    dist[i] = 15000.f; // farther ones are not worth a loop in every water pixel
    }
  for(auto& f:feet) {
    Vec4  v = f;
    float d = (Vec2(f.x,f.z)-Vec2(at.x,at.z)).length();
    for(size_t i=0; i<MaxNear; ++i) {
      if(d<dist[i]) {
        std::swap(v,out[i]);
        std::swap(d,dist[i]);
        }
      }
    }
  }
