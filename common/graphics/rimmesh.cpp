#include "rimmesh.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

// all lengths in cm
constexpr float WayDistance = 1500;  // no skirt this close, seen from above, to a waypoint
constexpr float ProbeOut    = 150;   // a level that goes on this far outside of an edge ...
constexpr float ProbeDepth  = 1000;  // ... and not deeper than this below it, is no rim there
constexpr float MinLength   = 4000;  // of connected open edges: windows, doors and small gaps stay
constexpr float MaxDrop     = 6000;  // of a skirt
constexpr float Run         = 0.7f;  // outward per drop
constexpr float CellSize    = 500;

struct V3 {
  float x = 0, y = 0, z = 0;
  V3() = default;
  V3(float x, float y, float z):x(x),y(y),z(z){}
  V3(const zenkit::Vec3& v):x(v.x),y(v.y),z(v.z){}
  V3 operator + (const V3& v) const { return {x+v.x, y+v.y, z+v.z}; }
  V3 operator - (const V3& v) const { return {x-v.x, y-v.y, z-v.z}; }
  V3 operator * (float f)     const { return {x*f, y*f, z*f}; }
  float length() const { return std::sqrt(x*x+y*y+z*z); }
  };

float dot(const V3& a, const V3& b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
V3    cross(const V3& a, const V3& b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
V3    normalize(const V3& a) {
  const float l = a.length();
  return l>1e-6f ? a*(1.f/l) : V3();
  }

uint64_t cellKey(int x, int z) {
  return (uint64_t(uint32_t(x))<<32) | uint32_t(z);
  }

bool isWater(const zenkit::Material& m) {
  return m.group==zenkit::MaterialGroup::WATER;
  }

bool isCandidate(const zenkit::Mesh& m, size_t tri) {
  if(!m.polygons.flags.empty()) {
    auto& f = m.polygons.flags[tri];
    // rooms and the portals into them
    if(f.is_portal!=0 || f.is_sector!=0)
      return false;
    }
  return RimMesh::isNaturalRock(m.materials[m.polygons.material_indices[tri]]);
  }

// Positions of the mesh that are the same within a centimetre get the same id
std::vector<uint32_t> weld(const zenkit::Mesh& m) {
  struct Key {
    int32_t x,y,z;
    bool operator == (const Key& k) const { return x==k.x && y==k.y && z==k.z; }
    };
  struct Hash {
    size_t operator()(const Key& k) const {
      return size_t(uint32_t(k.x)*73856093u ^ uint32_t(k.y)*19349663u ^ uint32_t(k.z)*83492791u);
      }
    };
  std::unordered_map<Key,uint32_t,Hash> map;
  map.reserve(m.vertices.size());
  std::vector<uint32_t> ret(m.vertices.size());
  for(size_t i=0; i<m.vertices.size(); ++i) {
    auto& v   = m.vertices[i];
    Key   key = {int32_t(std::lround(v.x)), int32_t(std::lround(v.y)), int32_t(std::lround(v.z))};
    ret[i] = map.emplace(key,uint32_t(i)).first->second;
    }
  return ret;
  }

// Answers what lies above and below a point, by the triangles of the level
class Columns final {
  public:
    explicit Columns(const zenkit::Mesh& mesh):mesh(mesh) {
      auto& ibo = mesh.polygons.vertex_indices;
      for(size_t t=0; t*3+2<ibo.size(); ++t) {
        const V3 a = mesh.vertices[ibo[t*3+0]], b = mesh.vertices[ibo[t*3+1]], c = mesh.vertices[ibo[t*3+2]];
        const int x0 = cell(std::min({a.x,b.x,c.x})), x1 = cell(std::max({a.x,b.x,c.x}));
        const int z0 = cell(std::min({a.z,b.z,c.z})), z1 = cell(std::max({a.z,b.z,c.z}));
        for(int x=x0; x<=x1; ++x)
          for(int z=z0; z<=z1; ++z)
            grid[cellKey(x,z)].push_back(uint32_t(t));
        }
      }

    // whether the level has a surface in the column of p between the heights y0 and y1
    bool hit(const V3& p, float y0, float y1) const {
      auto it = grid.find(cellKey(cell(p.x),cell(p.z)));
      if(it==grid.end())
        return false;
      auto& ibo = mesh.polygons.vertex_indices;
      for(auto t:it->second) {
        const V3 a = mesh.vertices[ibo[t*3+0]], b = mesh.vertices[ibo[t*3+1]], c = mesh.vertices[ibo[t*3+2]];
        const float d = (b.x-a.x)*(c.z-a.z) - (b.z-a.z)*(c.x-a.x);
        if(std::abs(d)<1.f)
          continue;
        const float u = ((p.x-a.x)*(c.z-a.z) - (p.z-a.z)*(c.x-a.x))/d;
        const float v = ((p.z-a.z)*(b.x-a.x) - (p.x-a.x)*(b.z-a.z))/d;
        if(u<-1e-4f || v<-1e-4f || u+v>1.0001f)
          continue;
        const float y = a.y + (b.y-a.y)*u + (c.y-a.y)*v;
        if(y0<=y && y<=y1)
          return true;
        }
      return false;
      }

  private:
    static int cell(float v) { return int(std::floor(v/CellSize)); }

    const zenkit::Mesh& mesh;
    std::unordered_map<uint64_t,std::vector<uint32_t>> grid;
  };

class Ways final {
  public:
    explicit Ways(const zenkit::WayNet* net) {
      if(net==nullptr)
        return;
      for(auto& p:net->points)
        if(p!=nullptr)
          grid[cellKey(cell(p->position.x),cell(p->position.z))].push_back(V3(p->position));
      }

    bool isNear(const V3& at) const {
      const int cx = cell(at.x), cz = cell(at.z);
      for(int x=cx-1; x<=cx+1; ++x)
        for(int z=cz-1; z<=cz+1; ++z) {
          auto it = grid.find(cellKey(x,z));
          if(it==grid.end())
            continue;
          for(auto& p:it->second) {
            const float dx = p.x-at.x, dz = p.z-at.z;
            if(dx*dx+dz*dz<WayDistance*WayDistance)
              return true;
            }
          }
      return false;
      }

    bool empty() const { return grid.empty(); }

  private:
    static int cell(float v) { return int(std::floor(v/WayDistance)); }

    std::unordered_map<uint64_t,std::vector<V3>> grid;
  };

// Collects triangles with materials of the level
struct Builder {
  explicit Builder(const zenkit::Mesh& level):level(level) {
    remap.assign(level.materials.size(),uint32_t(-1));
    }

  uint32_t material(uint32_t id) {
    if(remap[id]==uint32_t(-1)) {
      remap[id] = uint32_t(out.materials.size());
      out.materials.push_back(level.materials[id]);
      }
    return remap[id];
    }

  void vertex(const V3& pos, const zenkit::Vec2& uv, const V3& norm) {
    zenkit::VertexFeature f = {};
    f.texture = uv;
    f.light   = 0xFFFFFFFF;
    f.normal  = zenkit::Vec3(norm.x,norm.y,norm.z);
    out.polygons.vertex_indices .push_back(uint32_t(out.vertices.size()));
    out.polygons.feature_indices.push_back(uint32_t(out.features.size()));
    out.vertices.push_back(zenkit::Vec3(pos.x,pos.y,pos.z));
    out.features.push_back(f);
    }

  const zenkit::Mesh&   level;
  zenkit::Mesh          out;
  std::vector<uint32_t> remap;
  };

// shares the vertices of one position and feature, so that meshlets come out well filled
void share(zenkit::Mesh& m) {
  struct Key {
    float v[8];
    bool operator == (const Key& k) const { return std::equal(v,v+8,k.v); }
    };
  struct Hash {
    size_t operator()(const Key& k) const {
      size_t h = 0;
      for(float f:k.v)
        h = h*31 + std::hash<float>()(f);
      return h;
      }
    };
  std::unordered_map<Key,uint32_t,Hash> map;
  std::vector<zenkit::Vec3>          vert;
  std::vector<zenkit::VertexFeature> feat;
  for(size_t i=0; i<m.polygons.vertex_indices.size(); ++i) {
    auto& v = m.vertices[m.polygons.vertex_indices[i]];
    auto& f = m.features[m.polygons.feature_indices[i]];
    Key   k = {{v.x,v.y,v.z, f.texture.x,f.texture.y, f.normal.x,f.normal.y,f.normal.z}};
    auto  r = map.emplace(k,uint32_t(vert.size()));
    if(r.second) {
      vert.push_back(v);
      feat.push_back(f);
      }
    m.polygons.vertex_indices [i] = r.first->second;
    m.polygons.feature_indices[i] = r.first->second;
    }
  m.vertices = std::move(vert);
  m.features = std::move(feat);
  }

}

// Natural rock and ground, told by the name of the texture: the material group "stone" holds roofs and walls of
// buildings just as well. Levels that name their rock otherwise get nothing.
bool RimMesh::isNaturalRock(const zenkit::Material& m) {
  if(m.group==zenkit::MaterialGroup::WATER || m.group==zenkit::MaterialGroup::WOOD ||
     m.group==zenkit::MaterialGroup::METAL)
    return false;
  if(m.alpha_func!=zenkit::AlphaFunction::NONE && m.alpha_func!=zenkit::AlphaFunction::DEFAULT)
    return false;
  std::string name = m.texture;
  for(auto& c:name)
    c = char(std::toupper(uint8_t(c)));
  for(auto part:{"ROOF","DACH","WINDOW","DOOR","PFLASTER","MAUER","STONEWALL","SEABO","SEEBO","BARK","PLANT","WFALL"})
    if(name.find(part)!=std::string::npos)
      return false;
  for(auto part:{"NATURE","ROCK","FELS","MOUNTAIN","SURFACE","CAVEWALL","CLIFF","KLIPPE","GEBIRG","SKAL"})
    if(name.find(part)!=std::string::npos)
      return true;
  return false;
  }

zenkit::Mesh RimMesh::backFaces(const zenkit::Mesh& level, Stats* stats) {
  auto& ibo  = level.polygons.vertex_indices;
  auto& feat = level.polygons.feature_indices;
  auto& mid  = level.polygons.material_indices;
  const auto id = weld(level);

  // Faces that have both sides already, else the copy would fight with the other one
  struct Tri {
    uint32_t a,b,c;
    bool operator == (const Tri& t) const { return a==t.a && b==t.b && c==t.c; }
    };
  struct Hash {
    size_t operator()(const Tri& t) const { return size_t(t.a*73856093u ^ t.b*19349663u ^ t.c*83492791u); }
    };
  auto rotated = [](uint32_t a, uint32_t b, uint32_t c) {
    if(a<=b && a<=c)
      return Tri{a,b,c};
    if(b<=c)
      return Tri{b,c,a};
    return Tri{c,a,b};
    };
  std::unordered_set<Tri,Hash> faces;
  faces.reserve(mid.size());
  for(size_t t=0; t<mid.size(); ++t)
    faces.insert(rotated(id[ibo[t*3]],id[ibo[t*3+1]],id[ibo[t*3+2]]));

  Builder ret(level);
  for(size_t t=0; t<mid.size(); ++t) {
    if(!isCandidate(level,t))
      continue;
    if(faces.count(rotated(id[ibo[t*3]],id[ibo[t*3+2]],id[ibo[t*3+1]]))!=0)
      continue;
    const V3 a = level.vertices[ibo[t*3+0]], b = level.vertices[ibo[t*3+1]], c = level.vertices[ibo[t*3+2]];
    const V3 n[3] = {level.features[feat[t*3+0]].normal, level.features[feat[t*3+1]].normal, level.features[feat[t*3+2]].normal};
    // the back of flat ground is seen from below the ground only
    const V3 face = normalize(cross(b-a,c-a));
    if(std::abs(face.y)>0.9f && (n[0].y+n[1].y+n[2].y)>0.f)
      continue;

    ret.out.polygons.material_indices.push_back(ret.material(mid[t]));
    for(int i:{0,2,1}) {
      auto& f = level.features[feat[t*3+size_t(i)]];
      ret.vertex(level.vertices[ibo[t*3+size_t(i)]], f.texture, n[i]*-1.f);
      }
    }
  if(stats!=nullptr)
    stats->triangles = ret.out.polygons.material_indices.size();
  share(ret.out);
  return std::move(ret.out);
  }

zenkit::Mesh RimMesh::slopes(const zenkit::Mesh& level, const zenkit::WayNet* net, Stats* stats) {
  auto& ibo  = level.polygons.vertex_indices;
  auto& feat = level.polygons.feature_indices;
  auto& mid  = level.polygons.material_indices;

  const Ways ways(net);
  // a level without ways says nothing about where one can walk
  if(ways.empty())
    return zenkit::Mesh();

  const auto id = weld(level);

  // the surface of the sea, or else of the largest water: the height with most of the area of water
  std::unordered_map<int,double> water;
  float lowest = std::numeric_limits<float>::max();
  for(size_t t=0; t<mid.size(); ++t) {
    const V3 a = level.vertices[ibo[t*3+0]], b = level.vertices[ibo[t*3+1]], c = level.vertices[ibo[t*3+2]];
    lowest = std::min({lowest,a.y,b.y,c.y});
    if(isWater(level.materials[mid[t]]))
      water[int(std::lround((a.y+b.y+c.y)/150.f))] += double(cross(b-a,c-a).length());
    }
  float  sea  = -std::numeric_limits<float>::max();
  double area = 2.0*10000.0*10000.0; // a hectare, doubled: a pond is no sea
  for(auto& [h,s]:water)
    if(s>area) {
      area = s;
      sea  = float(h)*50.f;
      }
  const bool hasSea = sea>-std::numeric_limits<float>::max();

  // edges with one triangle only
  auto key = [&](uint32_t a, uint32_t b) {
    return (uint64_t(std::min(a,b))<<32) | std::max(a,b);
    };
  std::unordered_map<uint64_t,uint32_t> use;
  use.reserve(ibo.size());
  for(size_t t=0; t<mid.size(); ++t)
    for(int i=0; i<3; ++i)
      ++use[key(id[ibo[t*3+size_t(i)]], id[ibo[t*3+size_t((i+1)%3)]])];

  struct Edge {
    uint32_t v[2];      // welded
    uint32_t corner[2]; // of the triangle
    uint32_t tri;
    V3       out;
    };
  std::vector<Edge> edges;
  const Columns     column(level);
  size_t            open = 0;

  for(size_t t=0; t<mid.size(); ++t) {
    if(!isCandidate(level,t))
      continue;
    for(int i=0; i<3; ++i) {
      const uint32_t c0 = uint32_t(t*3+size_t(i)), c1 = uint32_t(t*3+size_t((i+1)%3)), c2 = uint32_t(t*3+size_t((i+2)%3));
      const uint32_t i0 = id[ibo[c0]], i1 = id[ibo[c1]];
      if(i0==i1 || use[key(i0,i1)]!=1)
        continue;
      ++open;

      const V3 a = level.vertices[i0], b = level.vertices[i1], c = level.vertices[id[ibo[c2]]];
      const V3 mpos = (a+b)*0.5f;
      if(hasSea && std::min(a.y,b.y)<sea+200.f)
        continue; // the coast and what lies under water
      if(ways.isNear(a) || ways.isNear(b))
        continue;

      // away from the triangle, within its plane
      const V3 dir  = normalize(b-a);
      const V3 in   = c-mpos;
      const V3 away = normalize((in - dir*dot(in,dir))*-1.f);
      // where the face turns up or down there, "outward" is behind the face
      V3 norm = {};
      for(auto f:{c0,c1,c2})
        norm = norm + V3(level.features[feat[f]].normal);
      norm = normalize(norm);
      V3 out = V3(away.x,0,away.z) - V3(norm.x,0,norm.z)*std::abs(away.y);
      if(out.length()<0.1f)
        continue;
      out = normalize(out);

      // under a roof or an overhang: a cave, a room, a window
      if(column.hit(mpos,mpos.y+20.f,mpos.y+100000.f))
        continue;
      // the level goes on beside the edge: a seam, or a step in the ground
      const V3 probe = mpos + out*ProbeOut;
      if(column.hit(probe,mpos.y-ProbeDepth,mpos.y+ProbeDepth))
        continue;

      Edge e;
      e.v[0]      = i0;
      e.v[1]      = i1;
      e.corner[0] = c0;
      e.corner[1] = c1;
      e.tri       = uint32_t(t);
      e.out       = out;
      edges.push_back(e);
      }
    }

  // only long rims: connected edges by the sum of their length
  std::unordered_map<uint32_t,uint32_t> parent;
  auto root = [&](uint32_t v) {
    auto it = parent.emplace(v,v).first;
    while(it->second!=v) {
      const uint32_t p  = it->second;
      const uint32_t pp = parent[p];
      it->second = pp;
      v  = pp;
      it = parent.find(v);
      }
    return v;
    };
  for(auto& e:edges) {
    const uint32_t a = root(e.v[0]);
    const uint32_t b = root(e.v[1]);
    parent[a] = b;
    }
  std::unordered_map<uint32_t,float> length;
  for(auto& e:edges)
    length[root(e.v[0])] += (V3(level.vertices[e.v[1]]) - V3(level.vertices[e.v[0]])).length();
  edges.erase(std::remove_if(edges.begin(),edges.end(),[&](const Edge& e){
    return length[root(e.v[0])]<MinLength;
    }),edges.end());

  // one outward direction per vertex, so that neighbouring quads meet
  std::unordered_map<uint32_t,V3> outward;
  for(auto& e:edges) {
    outward[e.v[0]] = outward[e.v[0]] + e.out;
    outward[e.v[1]] = outward[e.v[1]] + e.out;
    }

  const float base = hasSea ? sea-500.f : lowest;
  Builder ret(level);
  size_t  kept = 0;
  for(auto& e:edges) {
    V3           top[2], mid2[2], bot[2];
    zenkit::Vec2 uv[3][2];
    bool         blocked = false;

    // texture size as on the triangle the edge belongs to
    float scale = 0;
    for(int i=0; i<3; ++i) {
      const size_t c0 = size_t(e.tri)*3+size_t(i), c1 = size_t(e.tri)*3+size_t((i+1)%3);
      const auto&  t0 = level.features[feat[c0]].texture;
      const auto&  t1 = level.features[feat[c1]].texture;
      const float  l  = (V3(level.vertices[ibo[c1]]) - V3(level.vertices[ibo[c0]])).length();
      if(l>1.f)
        scale = std::max(scale, std::hypot(t1.x-t0.x,t1.y-t0.y)/l);
      }
    scale = std::clamp(scale, 1.f/2000.f, 1.f/150.f);

    // away from the edge in the texture: at a right angle to it, on the far side of the third corner
    zenkit::Vec2 down(0,1);
    {
      const auto  t0 = level.features[feat[e.corner[0]]].texture;
      const auto  t1 = level.features[feat[e.corner[1]]].texture;
      const float ex = t1.x-t0.x, ey = t1.y-t0.y, el = std::hypot(ex,ey);
      if(el>1e-5f) {
        down = zenkit::Vec2(-ey/el, ex/el);
        const size_t third = size_t(e.tri)*3 + (3 - (e.corner[0]-size_t(e.tri)*3) - (e.corner[1]-size_t(e.tri)*3));
        const auto   t2    = level.features[feat[third]].texture;
        if((t2.x-t0.x)*down.x + (t2.y-t0.y)*down.y > 0.f)
          down = zenkit::Vec2(-down.x,-down.y);
        }
    }

    for(int i=0; i<2; ++i) {
      const V3    p    = level.vertices[e.v[i]];
      const V3    out  = normalize(outward[e.v[i]]);
      const float drop = std::clamp(p.y-base, 0.f, MaxDrop);
      // steep below the edge, flatter further down
      top [i] = p;
      mid2[i] = p + out*(drop*Run*0.3f) - V3(0,drop*0.5f,0);
      bot [i] = p + out*(drop*Run)      - V3(0,drop,0);
      blocked |= ways.isNear(mid2[i]) || ways.isNear(bot[i]);

      // uv goes on from the edge downward
      const auto  t  = level.features[feat[e.corner[i]]].texture;
      const float l1 = (mid2[i]-top[i]).length()*scale;
      const float l2 = l1 + (bot[i]-mid2[i]).length()*scale;
      uv[0][i] = t;
      uv[1][i] = zenkit::Vec2(t.x + down.x*l1, t.y + down.y*l1);
      uv[2][i] = zenkit::Vec2(t.x + down.x*l2, t.y + down.y*l2);
      }
    if(blocked || (top[0].y<=base && top[1].y<=base))
      continue;
    ++kept;

    const uint32_t mat = ret.material(mid[e.tri]);
    const V3*      row[3] = {top, mid2, bot};
    for(int r=0; r<2; ++r) {
      const V3 quad[4] = {row[r][0], row[r][1], row[r+1][1], row[r+1][0]};
      const zenkit::Vec2 tex[4] = {uv[r][0], uv[r][1], uv[r+1][1], uv[r+1][0]};
      for(auto& tri:{std::initializer_list<int>{0,1,2}, std::initializer_list<int>{0,2,3}}) {
        const int* k = tri.begin();
        V3 n = normalize(cross(quad[k[1]]-quad[k[0]], quad[k[2]]-quad[k[0]]));
        if(n.length()<0.5f)
          continue;
        // the lit side looks outward and up; the level turns its faces that way round, the second one faces back
        const bool flip = dot(n, e.out + V3(0,0.5f,0))<0.f;
        if(flip)
          n = n*-1.f;
        for(int side=0; side<2; ++side) {
          // front faces of the level have the normal of cross(c-a,b-a)
          const bool reverse = (side==0) != flip;
          ret.out.polygons.material_indices.push_back(mat);
          for(int v=0; v<3; ++v) {
            const int q = k[reverse ? (3-v)%3 : v];
            ret.vertex(quad[q], tex[q], side==0 ? n : n*-1.f);
            }
          }
        }
      }
    }

  if(stats!=nullptr) {
    stats->openEdges = open;
    stats->keptEdges = kept;
    stats->triangles = ret.out.polygons.material_indices.size();
    }
  share(ret.out);
  return std::move(ret.out);
  }
