#include "crossingmap.h"

#include <algorithm>
#include <cmath>

static constexpr float Cell     = 400;  // cm, of the grid of triangles
static constexpr float Step     = 100;  // cm between two looks at the ground on a walk
static constexpr float StepUp   = 80;   // cm of height between them
static constexpr float Chest    = 100;
static constexpr float Headroom = 200;
static constexpr float Wade     = 80;
static constexpr float Flat     = 0.7f; // of the normal: about 45 degrees

static uint64_t key(int x, int z) {
  return (uint64_t(uint32_t(x))<<32) | uint32_t(z);
  }

void CrossingMap::build(const zenkit::World& world) {
  auto& mesh = world.world_mesh;
  tris.clear();
  grid.clear();
  ways.clear();
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    auto& mat = mesh.materials[mesh.polygons.material_indices[i]];
    if(mat.disable_collision)
      continue;
    Tri t;
    const auto* id = &mesh.polygons.vertex_indices[i*3];
    float* v[3] = {t.a,t.b,t.c};
    for(int k=0; k<3; ++k) {
      const auto& p = mesh.vertices[id[k]];
      v[k][0] = p.x; v[k][1] = p.y; v[k][2] = p.z;
      }
    t.water = mat.group==zenkit::MaterialGroup::WATER;
    const int x0 = int(std::floor(std::min({t.a[0],t.b[0],t.c[0]})/Cell)), x1 = int(std::floor(std::max({t.a[0],t.b[0],t.c[0]})/Cell));
    const int z0 = int(std::floor(std::min({t.a[2],t.b[2],t.c[2]})/Cell)), z1 = int(std::floor(std::max({t.a[2],t.b[2],t.c[2]})/Cell));
    if(int64_t(x1-x0+1)*int64_t(z1-z0+1)>10000)
      continue; // the planes of the sky and the like
    for(int x=x0; x<=x1; ++x)
      for(int z=z0; z<=z1; ++z)
        grid[key(x,z)].push_back(uint32_t(tris.size()));
    tris.push_back(t);
    }
  if(world.way_net!=nullptr)
    for(auto& p:world.way_net->points)
      if(p->free_point==false)
        ways.push_back({{p->position.x,p->position.y,p->position.z},p->name});
  }

auto CrossingMap::cell(float x, float z) const -> const std::vector<uint32_t>* {
  auto it = grid.find(key(int(std::floor(x/Cell)), int(std::floor(z/Cell))));
  return it==grid.end() ? nullptr : &it->second;
  }

auto CrossingMap::wayPositions() const -> std::vector<const float*> {
  std::vector<const float*> ret;
  for(auto& w:ways)
    ret.push_back(w.pos);
  return ret;
  }

float CrossingMap::wayDist(float x, float z) const {
  float best = 1e18f;
  for(auto& w:ways)
    best = std::min(best, (w.pos[0]-x)*(w.pos[0]-x)+(w.pos[2]-z)*(w.pos[2]-z));
  return std::sqrt(best);
  }

// segment o .. o+d against a triangle, from either side
bool CrossingMap::hit(const Tri& t, const float o[3], const float d[3]) const {
  float e1[3], e2[3], s[3];
  for(int i=0; i<3; ++i) {
    e1[i] = t.b[i]-t.a[i];
    e2[i] = t.c[i]-t.a[i];
    s [i] = o[i]  -t.a[i];
    }
  const float p[3] = {d[1]*e2[2]-d[2]*e2[1], d[2]*e2[0]-d[0]*e2[2], d[0]*e2[1]-d[1]*e2[0]};
  const float det  = e1[0]*p[0]+e1[1]*p[1]+e1[2]*p[2];
  if(std::fabs(det)<1e-6f)
    return false;
  const float u = (s[0]*p[0]+s[1]*p[1]+s[2]*p[2])/det;
  if(u<0 || u>1)
    return false;
  const float q[3] = {s[1]*e1[2]-s[2]*e1[1], s[2]*e1[0]-s[0]*e1[2], s[0]*e1[1]-s[1]*e1[0]};
  const float v = (d[0]*q[0]+d[1]*q[1]+d[2]*q[2])/det;
  if(v<0 || u+v>1)
    return false;
  const float k = (e2[0]*q[0]+e2[1]*q[1]+e2[2]*q[2])/det;
  return k>=0 && k<=1;
  }

bool CrossingMap::ground(float x, float z, float y, float tolerance, float& out) const {
  auto* list = cell(x,z);
  if(list==nullptr)
    return false;
  struct At { float y; bool flat, water; };
  std::vector<At> column;
  for(auto id:*list) {
    auto& t = tris[id];
    const float d = (t.b[2]-t.c[2])*(t.a[0]-t.c[0]) + (t.c[0]-t.b[0])*(t.a[2]-t.c[2]);
    if(std::fabs(d)<1e-3f)
      continue;
    const float u = ((t.b[2]-t.c[2])*(x-t.c[0]) + (t.c[0]-t.b[0])*(z-t.c[2]))/d;
    const float v = ((t.c[2]-t.a[2])*(x-t.c[0]) + (t.a[0]-t.c[0])*(z-t.c[2]))/d;
    if(u<-1e-4f || v<-1e-4f || u+v>1.0001f)
      continue;
    float e1[3], e2[3];
    for(int i=0; i<3; ++i) {
      e1[i] = t.b[i]-t.a[i];
      e2[i] = t.c[i]-t.a[i];
      }
    const float n[3] = {e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]};
    const float len  = std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
    column.push_back({u*t.a[1]+v*t.b[1]+(1.f-u-v)*t.c[1], len>0 && std::fabs(n[1])>Flat*len, t.water});
    }
  bool  found = false;
  float best  = tolerance;
  for(auto& g:column) {
    if(!g.flat || g.water || std::fabs(g.y-y)>best)
      continue;
    bool free = true;
    for(auto& o:column) {
      if(o.water)
        free &= !(o.y>g.y+Wade);
      else
        free &= !(o.y>g.y+20 && o.y<g.y+Headroom);
      }
    if(!free)
      continue;
    best  = std::fabs(g.y-y);
    out   = g.y;
    found = true;
    }
  return found;
  }

bool CrossingMap::openSky(float x, float z, float y) const {
  auto* list = cell(x,z);
  if(list==nullptr)
    return true;
  const float o[3] = {x,y+Headroom,z};
  const float d[3] = {0,1e6f,0};
  for(auto id:*list)
    if(!tris[id].water && hit(tris[id],o,d))
      return false;
  return true;
  }

bool CrossingMap::walk(const float from[3], const float to[3]) const {
  const float dx = to[0]-from[0], dz = to[2]-from[2];
  const int   n  = std::max(1,int(std::ceil(std::sqrt(dx*dx+dz*dz)/Step)));
  float prev[3] = {from[0],from[1],from[2]};
  for(int i=1; i<=n; ++i) {
    float at[3] = {from[0]+dx*float(i)/float(n), 0, from[2]+dz*float(i)/float(n)};
    if(!ground(at[0],at[2],prev[1],StepUp,at[1]))
      return false;
    const float o[3] = {prev[0],prev[1]+Chest,prev[2]};
    const float d[3] = {at[0]-prev[0],at[1]-prev[1],at[2]-prev[2]};
    for(float s:{0.f,0.5f,1.f}) {
      auto* list = cell(o[0]+d[0]*s, o[2]+d[2]*s);
      if(list==nullptr)
        continue;
      for(auto id:*list)
        if(!tris[id].water && hit(tris[id],o,d))
          return false;
      }
    std::copy(at,at+3,prev);
    }
  // the way point may float a bit over its ground, but not lie on another floor
  return std::fabs(prev[1]-to[1])<Headroom;
  }

bool CrossingMap::spot(float x, float y, float z, Spot& out) const {
  float at[3] = {x,0,z};
  if(!ground(x,z,y,Height,at[1]) || !openSky(x,z,at[1]))
    return false;
  std::vector<std::pair<float,const Way*>> near;
  for(auto& w:ways) {
    const float d = std::sqrt((w.pos[0]-x)*(w.pos[0]-x)+(w.pos[2]-z)*(w.pos[2]-z));
    if(d<=MaxWay)
      near.push_back({d,&w});
    }
  std::sort(near.begin(),near.end(),[](auto& a, auto& b){ return a.first<b.first; });
  if(near.size()>8)
    near.resize(8);
  for(auto& [d,w]:near) {
    if(!walk(at,w->pos))
      continue;
    std::copy(at,at+3,out.pos);
    out.wayDist = near.front().first;
    out.way     = w->name;
    return true;
    }
  return false;
  }
