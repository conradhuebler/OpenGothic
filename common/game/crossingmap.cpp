#include "crossingmap.h"

#include <algorithm>
#include <cmath>
#include <deque>

#include "graphics/backdropmesh.h"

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
  wide.clear();
  shore.clear();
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
    t.water  = mat.group==zenkit::MaterialGroup::WATER;
    t.unseen = !t.water && BackdropMesh::kindOf(mat)==BackdropMesh::Kind::Hidden;
    const int x0 = int(std::floor(std::min({t.a[0],t.b[0],t.c[0]})/Cell)), x1 = int(std::floor(std::max({t.a[0],t.b[0],t.c[0]})/Cell));
    const int z0 = int(std::floor(std::min({t.a[2],t.b[2],t.c[2]})/Cell)), z1 = int(std::floor(std::max({t.a[2],t.b[2],t.c[2]})/Cell));
    if(int64_t(x1-x0+1)*int64_t(z1-z0+1)>10000) {
      // the planes of the sky and the like; but a sea may be one plane
      if(t.water) {
        wide.push_back(uint32_t(tris.size()));
        tris.push_back(t);
        }
      continue;
      }
    for(int x=x0; x<=x1; ++x)
      for(int z=z0; z<=z1; ++z)
        grid[key(x,z)].push_back(uint32_t(tris.size()));
    tris.push_back(t);
    }
  if(world.way_net!=nullptr)
    for(auto& p:world.way_net->points)
      if(p->free_point==false)
        ways.push_back({{p->position.x,p->position.y,p->position.z},p->name});
  flood();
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

void CrossingMap::column(float x, float z, std::vector<At>& column) const {
  column.clear();
  auto add = [&](const Tri& t) {
    const float d = (t.b[2]-t.c[2])*(t.a[0]-t.c[0]) + (t.c[0]-t.b[0])*(t.a[2]-t.c[2]);
    if(std::fabs(d)<1e-3f)
      return;
    const float u = ((t.b[2]-t.c[2])*(x-t.c[0]) + (t.c[0]-t.b[0])*(z-t.c[2]))/d;
    const float v = ((t.c[2]-t.a[2])*(x-t.c[0]) + (t.a[0]-t.c[0])*(z-t.c[2]))/d;
    if(u<-1e-4f || v<-1e-4f || u+v>1.0001f)
      return;
    float e1[3], e2[3];
    for(int i=0; i<3; ++i) {
      e1[i] = t.b[i]-t.a[i];
      e2[i] = t.c[i]-t.a[i];
      }
    const float n[3] = {e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]};
    const float len  = std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
    column.push_back({u*t.a[1]+v*t.b[1]+(1.f-u-v)*t.c[1], len>0 && std::fabs(n[1])>Flat*len, t.water, t.unseen});
    };
  if(auto* list = cell(x,z))
    for(auto id:*list)
      add(tris[id]);
  for(auto id:wide)
    add(tris[id]);
  }

bool CrossingMap::ground(float x, float z, float y, float tolerance, float& out) const {
  std::vector<At> column;
  this->column(x,z,column);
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

bool CrossingMap::wet(float x, float z, float y, float tolerance, float& out) const {
  std::vector<At> column;
  this->column(x,z,column);
  bool  found = false;
  float best  = tolerance;
  for(auto& g:column)
    if(g.water && std::fabs(g.y-y)<=best) {
      best  = std::fabs(g.y-y);
      out   = g.y;
      found = true;
      }
  if(!found)
    return false;
  for(auto& o:column)
    if(!o.water && o.y>out+20)
      return false; // land, or a roof
  return true;
  }

bool CrossingMap::water(float x, float z, float y, float tolerance, float& out) const {
  std::vector<At> column;
  this->column(x,z,column);
  bool  found = false;
  float best  = tolerance;
  for(auto& g:column)
    if(g.water && std::fabs(g.y-y)<=best) {
      best  = std::fabs(g.y-y);
      out   = g.y;
      found = true;
      }
  if(!found)
    return false;
  for(auto& o:column)
    if(!o.water && o.y>out-Deep)
      return false; // one stands there, or it is land, or under a roof
  return true;
  }

bool CrossingMap::sea(float x, float z, float y, float tolerance, float& out) const {
  std::vector<At> column;
  this->column(x,z,column);
  bool  found = false;
  float best  = tolerance;
  for(auto& g:column)
    if(g.water && std::fabs(g.y-y)<=best) {
      best  = std::fabs(g.y-y);
      out   = g.y;
      found = true;
      }
  if(!found)
    return false;
  for(auto& o:column)
    if(!o.water && !o.unseen && o.y>out-Deep)
      return false;
  return true;
  }

bool CrossingMap::atRim(float x, float y, float z) const {
  Spot spot;
  for(float r:{Rim*0.5f,Rim})
    for(int side=0; side<8; ++side) {
      const float qx = x+std::cos(float(side)*3.14159265f/4.f)*r, qz = z+std::sin(float(side)*3.14159265f/4.f)*r;
      float       qy = 0;
      if(sea(qx,qz,y,50,qy) && !swimSpot(qx,qy,qz,spot))
        return true;
      }
  return false;
  }

bool CrossingMap::nearSwim(float x, float y, float z, float reach, const std::function<bool(const float[3])>& fits, Spot& out) const {
  float best  = reach*reach;
  bool  found = false;
  for(auto& [k,at]:shore) {
    const float p[3] = {float(int32_t(uint32_t(k>>32)))*Cell, at.y, float(int32_t(uint32_t(k)))*Cell};
    const float d    = (p[0]-x)*(p[0]-x)+(p[2]-z)*(p[2]-z);
    float       py   = 0;
    if(d>=best || std::fabs(at.y-y)>SeaLevel || !water(p[0],p[2],at.y,50,py) || !fits(p))
      continue;
    best = d;
    std::copy(p,p+3,out.pos);
    out.wayDist = wayDist(p[0],p[2]);
    out.way     = ways[at.way].name;
    found       = true;
    }
  return found;
  }

// a wall between two places, at the height of both
bool CrossingMap::blocked(const float o[3], const float to[3]) const {
  const float d[3] = {to[0]-o[0],to[1]-o[1],to[2]-o[2]};
  for(float s:{0.f,0.5f,1.f}) {
    auto* list = cell(o[0]+d[0]*s, o[2]+d[2]*s);
    if(list==nullptr)
      continue;
    for(auto id:*list)
      if(!tris[id].water && hit(tris[id],o,d))
        return true;
    }
  return false;
  }

bool CrossingMap::swim(const float from[3], const float to[3]) const {
  const float dx = to[0]-from[0], dz = to[2]-from[2];
  const int   n  = std::max(1,int(std::ceil(std::sqrt(dx*dx+dz*dz)/Step)));
  float prev[3] = {from[0],from[1],from[2]};
  for(int i=1; i<=n; ++i) {
    float at[3] = {from[0]+dx*float(i)/float(n), 0, from[2]+dz*float(i)/float(n)};
    if(!water(at[0],at[2],prev[1],50,at[1]))
      return false;
    const float a[3] = {prev[0],prev[1]+30,prev[2]}, b[3] = {at[0],at[1]+30,at[2]};
    if(blocked(a,b))
      return false;
    std::copy(at,at+3,prev);
    }
  return true;
  }

// Where one gets out of the water by a way: ground at the surface from which a way point can be walked to. From there
// through all water that joins it, as far as SwimWay
void CrossingMap::flood() {
  std::deque<std::pair<int,int>>          open;
  std::unordered_map<uint64_t,uint32_t>   steps;
  std::vector<At>                         col;
  const int reach = int(MaxWay/Cell);
  for(size_t w=0; w<ways.size(); ++w) {
    const int wx = int(std::lround(ways[w].pos[0]/Cell)), wz = int(std::lround(ways[w].pos[2]/Cell));
    for(int x=wx-reach; x<=wx+reach; ++x)
      for(int z=wz-reach; z<=wz+reach; ++z) {
        if(shore.count(key(x,z)))
          continue;
        const float px = float(x)*Cell, pz = float(z)*Cell;
        // looked at from every way point near it, until one can be walked to: ground at the surface of the water,
        // waded on or dry
        column(px,pz,col);
        float at[3] = {px,0,pz}, surface = 0;
        bool  beach = false;
        for(auto& c:col)
          if(c.water && !beach && ground(px,pz,c.y,100,at[1])) {
            surface = c.y;
            beach   = true;
            }
        if(!beach || !walk(at,ways[w].pos))
          continue;
        steps[key(x,z)] = 0;
        shore[key(x,z)] = {uint32_t(w),surface};
        open.push_back({x,z});
        }
    }
  const uint32_t most = uint32_t(SwimWay/Cell);
  while(!open.empty()) {
    auto [x,z] = open.front();
    open.pop_front();
    const float    y  = shore[key(x,z)].y;
    const uint32_t n  = steps[key(x,z)];
    const uint32_t by = shore[key(x,z)].way;
    if(n>=most)
      continue;
    const int d[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for(auto& o:d) {
      const uint64_t k = key(x+o[0],z+o[1]);
      if(shore.count(k))
        continue;
      float ny = 0;
      if(!wet(float(x+o[0])*Cell, float(z+o[1])*Cell, y, 50, ny))
        continue;
      const float a[3] = {float(x)*Cell,y+30,float(z)*Cell}, b[3] = {float(x+o[0])*Cell,ny+30,float(z+o[1])*Cell};
      if(blocked(a,b))
        continue;
      steps[k] = n+1;
      shore[k] = {by,ny};
      open.push_back({x+o[0],z+o[1]});
      }
    }
  }

auto CrossingMap::swimPlaces() const -> std::vector<std::array<float,3>> {
  std::vector<std::array<float,3>> ret;
  for(auto& [k,at]:shore) {
    const float x = float(int32_t(uint32_t(k>>32)))*Cell, z = float(int32_t(uint32_t(k)))*Cell;
    float y = 0;
    if(water(x,z,at.y,50,y))
      ret.push_back({x,y,z});
    }
  return ret;
  }

bool CrossingMap::swimSpot(float x, float y, float z, Spot& out) const {
  float at[3] = {x,0,z};
  if(!water(x,z,y,SeaLevel,at[1]))
    return false;
  // the points of the grid around it: one of them joins the shore, and nothing stands between
  const int x0 = int(std::floor(x/Cell)), z0 = int(std::floor(z/Cell));
  for(int i=0; i<4; ++i) {
    auto it = shore.find(key(x0+(i&1), z0+(i>>1)));
    if(it==shore.end())
      continue;
    float to[3] = {float(x0+(i&1))*Cell, 0, float(z0+(i>>1))*Cell};
    if(!wet(to[0],to[2],at[1],50,to[1]))
      continue;
    const float a[3] = {at[0],at[1]+30,at[2]}, b[3] = {to[0],to[1]+30,to[2]};
    if(blocked(a,b))
      continue;
    std::copy(at,at+3,out.pos);
    out.wayDist = wayDist(x,z);
    out.way     = ways[it->second.way].name;
    return true;
    }
  return false;
  }
