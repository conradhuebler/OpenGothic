#include "backdropmesh.h"

#include <zenkit/World.hh>

#include <algorithm>
#include <memory>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace {

// Built is land of the level, but never shown from afar: from there only the shape of a land is to be seen, no camps,
// buildings, ornaments or what else its people and stories hold
enum class Kind : uint8_t { Land, Water, Foliage, Built, Hidden };

// The level mesh also holds things that are no land: portals of rooms, occluders and leaves painted on flat faces
Kind kindOf(const zenkit::Material& m) {
  if(m.group==zenkit::MaterialGroup::WATER)
    return Kind::Water;
  auto upper = [](std::string s) {
    for(auto& c:s)
      c = char(std::toupper(uint8_t(c)));
    return s;
    };
  const std::string name = upper(m.name), tex = upper(m.texture);
  // FULLALPHA: walls nobody sees, as around the sea of Khorinis
  if(tex.empty() || tex.find("FULLALPHA")!=std::string::npos || tex.find("INVISIBLE")!=std::string::npos || name.rfind("P:",0)==0 || name.rfind("PI:",0)==0 || name.find("GHOSTOCCLUDER")!=std::string::npos)
    return Kind::Hidden;
  for(auto key:{"LEAF","LEAVES","BUSH","PLANT","BRANCH","FERN","TREETOP","TREE_","_TREE","SPIDERWEB"})
    if(tex.find(key)!=std::string::npos && tex.find("BARK")==std::string::npos && tex.find("STUMP")==std::string::npos)
      return Kind::Foliage;
  for(auto key:{"WFALL","WATERFALL","LIGHTDECAL","SPIDERWEB"})
    if(tex.find(key)!=std::string::npos)
      return Kind::Hidden;
  // the camps, mines and orc places of the Valley of Mines, as Gothic 1 named their textures
  for(auto key:{"OCOD","OCID","NCOD","NCID","PCOD","PCID","OMID","OMWA","OMFL","OTFL","OTWA","OTID","ORK"})
    if(tex.rfind(key,0)==0)
      return Kind::Built;
  // rock and ground by name, whatever else the name says
  for(auto key:{"NATURE","CANYONWALL","MOUNTAIN","SURFACE"})
    if(tex.find(key)!=std::string::npos && tex.find("WALLTRANS")==std::string::npos)
      return Kind::Land;
  for(auto key:{"WALL","WOOD","ROOF","HOUSE","TEMPLE","MAYA","CITY","MONASTERY","HARBOUR","HAFEN","TENT","STRAW","BAMB",
                "STAIRS","FENCE","BEAM","BRETTER","LATTEN","RELIEF","ORNAMENT","STATUE","PILLAR","SHRINE","WINDOW","REMAINS",
                "HUT","GOLDMINE","DUNGEON","OLDCAMP","ORC","BROKENSTONE","DIELEN","MATTE","MISC"})
    if(tex.find(key)!=std::string::npos)
      return Kind::Built;
  return Kind::Land;
  }

bool isSnow(const zenkit::Material& m) {
  std::string tex = m.texture;
  for(auto& c:tex)
    c = char(std::toupper(uint8_t(c)));
  for(auto key:{"SNOW","SCHNEE","ICEDRAGON","_ICE_","GLACIER"})
    if(tex.find(key)!=std::string::npos)
      return true;
  return false;
  }

// The lairs of the dragons stand out by their ground: from afar it is rock like the rest
bool isLair(const zenkit::Material& m) {
  std::string tex = m.texture;
  for(auto& c:tex)
    c = char(std::toupper(uint8_t(c)));
  for(auto key:{"FIREDRAGON","STONEDRAGON","SWAMPDRAGON","VOLCANO","LAVA"})
    if(tex.find(key)!=std::string::npos)
      return true;
  return false;
  }

// Snow is seen only near the highest peak that bears it: below that line the far land is plain rock. Returns the line in
// the current level, and in `rock` a mountain of the level to take its look from
float snowLine(const zenkit::Mesh& mesh, const BackdropMesh::Place& place, float sea, size_t& rock) {
  rock = size_t(-1);
  for(size_t i=0; i<mesh.materials.size(); ++i)
    if(kindOf(mesh.materials[i])==Kind::Land && !isSnow(mesh.materials[i]) && !isLair(mesh.materials[i]) &&
       (mesh.materials[i].texture.find("MOUNTAIN")!=std::string::npos || mesh.materials[i].texture.find("Mountain")!=std::string::npos)) {
      rock = i;
      break;
      }
  float top = -1e9f;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    if(!isSnow(mesh.materials[mesh.polygons.material_indices[i]]))
      continue;
    for(int k=0; k<3; ++k)
      top = std::max(top, mesh.vertices[mesh.polygons.vertex_indices[i*3+size_t(k)]].y + place.offset[1]);
    }
  return top>-1e8f ? sea + 0.7f*(top-sea) : -1e9f;
  }

// Calls fn(x,z,y) for every point of the field a triangle covers as seen from above
template<class F>
void forPoints(const float p[3][3], const F& fn) {
  const float cell = BackdropMesh::Cell;
  const float d    = (p[1][0]-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(p[1][2]-p[0][2]);
  if(std::fabs(d)<1.f)
    return; // a wall: its height is that of the land above and below it
  const int x0 = int(std::ceil (std::min({p[0][0],p[1][0],p[2][0]})/cell));
  const int x1 = int(std::floor(std::max({p[0][0],p[1][0],p[2][0]})/cell));
  const int z0 = int(std::ceil (std::min({p[0][2],p[1][2],p[2][2]})/cell));
  const int z1 = int(std::floor(std::max({p[0][2],p[1][2],p[2][2]})/cell));
  for(int z=z0; z<=z1; ++z)
    for(int x=x0; x<=x1; ++x) {
      const float px = float(x)*cell, pz = float(z)*cell;
      const float u  = ((px-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(pz-p[0][2]))/d;
      const float v  = ((p[1][0]-p[0][0])*(pz-p[0][2]) - (px-p[0][0])*(p[1][2]-p[0][2]))/d;
      if(u<-0.001f || v<-0.001f || u+v>1.001f)
        continue;
      fn(x, z, p[0][1] + u*(p[1][1]-p[0][1]) + v*(p[2][1]-p[0][1]));
      }
  }

void triangle(const zenkit::Mesh& mesh, size_t i, const BackdropMesh::Place& place, float p[3][3]) {
  for(int k=0; k<3; ++k) {
    const auto& v = mesh.vertices[mesh.polygons.vertex_indices[i*3+size_t(k)]];
    p[k][0] = v.x;
    p[k][1] = v.y;
    p[k][2] = v.z;
    place.apply(p[k]);
    }
  }

// The height of the largest flat water of a level
float seaLevelOf(const zenkit::Mesh& mesh) {
  std::unordered_map<int,double> area;
  const BackdropMesh::Place zero;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    if(mesh.materials[mesh.polygons.material_indices[i]].group!=zenkit::MaterialGroup::WATER)
      continue;
    float p[3][3];
    triangle(mesh,i,zero,p);
    if(std::max({p[0][1],p[1][1],p[2][1]}) - std::min({p[0][1],p[1][1],p[2][1]})>5.f)
      continue;
    const float a = std::fabs((p[1][0]-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(p[1][2]-p[0][2]));
    area[int(std::lround(p[0][1]/10.f))] += a;
    }
  float  ret  = -1e9f;
  double best = 0;
  for(auto& i:area)
    if(i.second>best) {
      best = i.second;
      ret  = float(i.first)*10.f;
      }
  return ret;
  }

}

void BackdropMesh::Place::apply(float p[3]) const {
  const float a = yaw*3.14159265f/180.f;
  const float c = std::cos(a), s = std::sin(a);
  const float x = p[0], z = p[2];
  p[0] = x*c - z*s + offset[0];
  p[1] = p[1]      + offset[1];
  p[2] = x*s + z*c + offset[2];
  }

bool BackdropMesh::Footprint::own(int x, int z) const {
  x -= x0;
  z -= z0;
  if(x<0 || z<0 || x>=w || z>=h)
    return false;
  return mask[size_t(x+z*w)]!=0;
  }

bool BackdropMesh::Footprint::covers(float x, float z) const {
  return own(int(std::lround(x/Cell)), int(std::lround(z/Cell)));
  }

// Where the worlds of the game lie, seen from Khorinis, see docs/distant-lands.md. The Valley of Mines: the two level
// changes of the ore trail on one spot, the two seas on one height, turned 15 degrees to the left as seen from the pass.
// Jharkendar: Odyssee built its worlds with the mesh of ADDONWORLD at this place, the game does not say where it is.
namespace {

struct Known final {
  const char*         stem;
  int                 family;       // the worlds of one game see each other
  BackdropMesh::Place place;
  float               island[2][2]; // spots with land, so a world of a mod under the same name is told apart
  BackdropMesh::Calm  calm;
  };

// the harbour town of Khorinis and its quays: full up to 30 m above the sea and within 220 m, gone at 50 m and 320 m
constexpr BackdropMesh::Calm Harbour = {-4000, -18000, 22000, 10000, 3000, 5000};

constexpr Known known[] = {
  {"NEWWORLD",      0, {{     0,    0,      0},  0}, {{ 30696,-46102}, { 82640, 29946}}, Harbour},
  {"OLDWORLD",      0, {{ 34882, 3330, -88499}, 15}, {{  6930, 42036}, {  5613, 25887}}},
  {"ADDONWORLD",    0, {{187500, 1500,  25000},  0}, {{  4703, -2188}, {  4703, -2188}}},
  {"MODNEWWORLD",   1, {{     0,    0,      0},  0}, {{ 30696,-46102}, { 82640, 29946}}, Harbour},
  {"MODOLDWORLD",   1, {{ 34882, 3330, -88499}, 15}, {{  6930, 42036}, {  5613, 25887}}},
  {"MODADDONWORLD", 1, {{     0,    0,      0},  0}, {{101686, 46667}, {132197, 26963}}},
  };

// where `other` lies, seen from `from`
BackdropMesh::Place seenFrom(const Known& from, const Known& other) {
  BackdropMesh::Place back;
  back.yaw = -from.place.yaw;
  float p[3];
  for(int i=0; i<3; ++i)
    p[i] = other.place.offset[i]-from.place.offset[i];
  back.apply(p);
  BackdropMesh::Place ret;
  for(int i=0; i<3; ++i)
    ret.offset[i] = p[i];
  ret.yaw = other.place.yaw-from.place.yaw;
  return ret;
  }
}

std::vector<BackdropMesh::Neighbour> BackdropMesh::ofGame(const std::string& stem, const float (*&island)[2], Calm& calm) {
  std::vector<Neighbour> ret;
  island = nullptr;
  calm   = Calm();
  for(auto& from:known) {
    if(stem!=from.stem)
      continue;
    island = from.island;
    calm   = from.calm;
    for(auto& other:known)
      if(other.family==from.family && &other!=&from)
        ret.push_back({std::string(other.stem)+".ZEN", seenFrom(from,other)});
    }
  return ret;
  }

float BackdropMesh::Calm::weight(float cx, float cy, float cz, float seaLevel) const {
  if(radius<=0.f)
    return 0.f;
  auto step = [](float a, float b, float v) {
    const float t = std::clamp((v-a)/(b-a), 0.f, 1.f);
    return t*t*(3.f-2.f*t);
    };
  const float dist = std::hypot(cx-x, cz-z);
  return (1.f-step(radius, radius+fade, dist))*(1.f-step(seaLevel+low, seaLevel+high, cy));
  }

uint32_t BackdropMesh::Data::texture(const std::string& name) {
  if(name.empty())
    return NoTexture;
  auto [it,added] = textureIds.emplace(name,uint32_t(textures.size()));
  if(added)
    textures.push_back(name);
  return it->second;
  }

BackdropMesh::Footprint BackdropMesh::footprint(const zenkit::Mesh& mesh) {
  Footprint ret;
  ret.seaLevel = seaLevelOf(mesh);

  const Place  zero;
  const size_t tris    = mesh.polygons.material_indices.size();
  if(tris==0)
    return ret;

  float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
  for(auto id:mesh.polygons.vertex_indices) {
    const auto& v = mesh.vertices[id];
    lo[0] = std::min(lo[0],v.x); hi[0] = std::max(hi[0],v.x);
    lo[1] = std::min(lo[1],v.z); hi[1] = std::max(hi[1],v.z);
    }
  constexpr int Edge = 8;
  ret.x0 = int(std::floor(lo[0]/Cell)) - Edge;
  ret.z0 = int(std::floor(lo[1]/Cell)) - Edge;
  ret.w  = int(std::ceil (hi[0]/Cell)) + Edge - ret.x0 + 1;
  ret.h  = int(std::ceil (hi[1]/Cell)) + Edge - ret.z0 + 1;

  const int w = ret.w, h = ret.h;
  std::vector<uint8_t> land(size_t(w)*size_t(h),0);
  ret.height.assign(land.size(),-1e9f);
  for(size_t i=0; i<tris; ++i) {
    const auto kind = kindOf(mesh.materials[mesh.polygons.material_indices[i]]);
    if((kind!=Kind::Land && kind!=Kind::Built) || mesh.polygons.flags[i].is_portal)
      continue;
    float p[3][3];
    triangle(mesh,i,zero,p);
    if(std::max({p[0][1],p[1][1],p[2][1]})<ret.seaLevel+30.f)
      continue;
    forPoints(p,[&](int x, int z, float y) {
      if(y<=ret.seaLevel+30.f)
        return;
      const size_t at = size_t((x-ret.x0) + (z-ret.z0)*w);
      land[at]       = 1;
      ret.height[at] = std::max(ret.height[at],y);
      });
    }

  // Close narrow gaps, then everything that no way from the border leads to lies inside the level
  auto grow = [w,h](std::vector<uint8_t>& m, uint8_t value) {
    auto src = m;
    for(int z=1; z+1<h; ++z)
      for(int x=1; x+1<w; ++x) {
        const size_t at = size_t(x+z*w);
        if(src[at]!=value && (src[at-1]==value || src[at+1]==value || src[at-size_t(w)]==value || src[at+size_t(w)]==value))
          m[at] = value;
        }
    };
  grow(land,1); grow(land,1);
  grow(land,0); grow(land,0);

  std::vector<uint8_t> outside(land.size(),0);
  std::vector<size_t>  stack = {0};
  outside[0] = 1;
  while(!stack.empty()) {
    const size_t at = stack.back();
    stack.pop_back();
    const int x = int(at%size_t(w)), z = int(at/size_t(w));
    const int nb[4][2] = {{x-1,z},{x+1,z},{x,z-1},{x,z+1}};
    for(auto& n:nb) {
      if(n[0]<0 || n[1]<0 || n[0]>=w || n[1]>=h)
        continue;
      const size_t j = size_t(n[0]+n[1]*w);
      if(land[j] || outside[j])
        continue;
      outside[j] = 1;
      stack.push_back(j);
      }
    }

  ret.mask.resize(land.size());
  for(size_t i=0; i<land.size(); ++i)
    ret.mask[i] = outside[i] ? 0 : 1;
  return ret;
  }

void BackdropMesh::add(Data& out, Field& f, const zenkit::Mesh& mesh, const Place& place, float seaLevel,
                       const ColorOf& colorOf) {
  const size_t tris = mesh.polygons.material_indices.size();
  if(tris==0)
    return;

  std::vector<uint32_t> colors(mesh.materials.size());
  std::vector<Kind>     kinds (mesh.materials.size());
  std::vector<uint32_t> texs  (mesh.materials.size(),NoTexture);
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    kinds [i] = kindOf(mesh.materials[i]);
    colors[i] = (kinds[i]==Kind::Land || kinds[i]==Kind::Foliage) ? colorOf(mesh.materials[i]) : 0;
    if(kinds[i]==Kind::Land && colors[i]!=0)
      texs[i] = out.texture(mesh.materials[i].texture);
    }

  float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
  for(auto id:mesh.polygons.vertex_indices) {
    const auto& v    = mesh.vertices[id];
    float       p[3] = {v.x, v.y, v.z};
    place.apply(p);
    lo[0] = std::min(lo[0],p[0]); hi[0] = std::max(hi[0],p[0]);
    lo[1] = std::min(lo[1],p[2]); hi[1] = std::max(hi[1],p[2]);
    }
  // grow the field to hold this level too
  int x0 = int(std::floor(lo[0]/Cell))-1, z0 = int(std::floor(lo[1]/Cell))-1;
  int x1 = int(std::ceil (hi[0]/Cell))+2, z1 = int(std::ceil (hi[1]/Cell))+2;
  if(!f.points.empty()) {
    x0 = std::min(x0,f.x0);
    z0 = std::min(z0,f.z0);
    x1 = std::max(x1,f.x0+f.w);
    z1 = std::max(z1,f.z0+f.h);
    }
  if(x0!=f.x0 || z0!=f.z0 || x1-x0!=f.w || z1-z0!=f.h) {
    std::vector<Point> next(size_t(x1-x0)*size_t(z1-z0));
    for(int z=0; z<f.h; ++z)
      for(int x=0; x<f.w; ++x)
        next[size_t((x+f.x0-x0) + (z+f.z0-z0)*(x1-x0))] = f.points[size_t(x+z*f.w)];
    f.points = std::move(next);
    f.x0 = x0; f.z0 = z0;
    f.w  = x1-x0; f.h = z1-z0;
    }

  const float sea = seaLevel>-1e8f ? seaLevel : -1e9f;
  size_t      rock = 0;
  const float line = snowLine(mesh,place,sea,rock);
  for(size_t i=0; i<tris; ++i) {
    const auto mat  = mesh.polygons.material_indices[i];
    const bool land = colors[mat]!=0 && !mesh.polygons.flags[i].is_portal;
    if(!land && kinds[mat]!=Kind::Water)
      continue;
    float p[3][3];
    triangle(mesh,i,place,p);
    forPoints(p,[&](int x, int z, float y) {
      auto& pt = f.points[size_t((x-f.x0) + (z-f.z0)*f.w)];
      if(kinds[mat]==Kind::Water) {
        pt.wet = pt.wet || std::fabs(y-sea)<200.f;
        }
      else if(kinds[mat]==Kind::Foliage) {
        if(y>pt.leafY) {
          pt.leafY = y;
          pt.leaf  = colors[mat];
          }
        }
      else if(y>pt.y) {
        const bool   bare = rock!=size_t(-1) && (isLair(mesh.materials[mat]) || (y<line && isSnow(mesh.materials[mat])));
        const size_t look = bare ? rock : size_t(mat);
        pt.y     = y;
        pt.color = colors[look];
        pt.tex   = texs[look];
        }
      });
    }
  }

void BackdropMesh::finish(Data& out, Field& f, const Footprint& own, float sink) {
  if(f.points.empty())
    return;
  const int   x0    = f.x0, z0 = f.z0, w = f.w, h = f.h;
  auto&       field = f.points;
  const float sea   = own.seaLevel>-1e8f ? own.seaLevel : -1e9f;

  // single points that fell between two triangles
  auto src = field;
  for(int z=1; z+1<h; ++z)
    for(int x=1; x+1<w; ++x) {
      const size_t at = size_t(x+z*w);
      if(src[at].y>-1e8f)
        continue;
      float sum = 0;
      int   num = 0;
      for(size_t n:{at-1, at+1, at-size_t(w), at+size_t(w)})
        if(src[n].y>-1e8f) {
          sum += src[n].y;
          ++num;
          field[at].color = src[n].color;
          field[at].tex   = src[n].tex;
          }
      if(num>=3)
        field[at].y = sum/float(num);
      }

  // Ground below the sea is sea floor only under a sea of its world. Elsewhere it is a basin among the mountains,
  // as parts of Jharkendar: it stays land, or the sea would show through
  if(sea>-1e8f)
    for(auto& pt:field)
      if(!pt.wet && pt.y>sea-6000.f && pt.y<sea+20.f)
        pt.y = sea+20.f;

  // Nothing where the current level has land of its own, but for one row of points under its edge, so no crack shows
  // between the two
  auto ownAt = [&](int x, int z) { return own.own(x+x0,z+z0); };
  std::vector<float> ownY(field.size(),-1e9f);
  for(int z=0; z<h; ++z)
    for(int x=0; x<w; ++x) {
      if(!ownAt(x,z))
        continue;
      const size_t i = size_t(x+z*w);
      ownY[i] = std::max(own.height[size_t((x+x0-own.x0) + (z+z0-own.z0)*own.w)], sea);
      const bool edge = !ownAt(x-1,z) || !ownAt(x+1,z) || !ownAt(x,z-1) || !ownAt(x,z+1);
      if(edge && field[i].y>sea && ownY[i]>sea+200.f)
        field[i].y = std::min(field[i].y, ownY[i]-200.f); else
        field[i].y = -1e9f;
      }

  // Where the field ends the mountains have no other side. Their flanks are made up, no steeper than Slope: down to
  // the sea where the neighbour's mesh ends, and up from the height of the own land where that cut it off, so a pass
  // closes instead of dropping to the sea behind the last rock of the level
  if(sea>-1e8f) {
    std::vector<float>  limit(field.size(),1e9f);
    std::vector<size_t> stack = {0};
    const float shore = sea-Slope*Cell;
    limit[0] = shore;
    while(!stack.empty()) {
      const size_t at = stack.back();
      stack.pop_back();
      const int x = int(at%size_t(w)), z = int(at/size_t(w));
      const int nb[4][2] = {{x-1,z},{x+1,z},{x,z-1},{x,z+1}};
      for(auto& n:nb) {
        if(n[0]<0 || n[1]<0 || n[0]>=w || n[1]>=h)
          continue;
        const size_t j = size_t(n[0]+n[1]*w);
        if(field[j].y>-1e8f || ownAt(n[0],n[1]) || limit[j]<=shore)
          continue;
        limit[j] = shore;
        stack.push_back(j);
        }
      }
    for(size_t i=0; i<field.size(); ++i)
      if(ownY[i]>-1e8f)
        limit[i] = ownY[i];
    const float side = Slope*Cell, corner = side*1.41421f;
    auto from = [&](int x, int z, int dx, int dz, float step) {
      if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
        return;
      float& l = limit[size_t(x+z*w)];
      l = std::min(l, limit[size_t(x+dx+(z+dz)*w)]+step);
      };
    // twice: the seeds have heights of their own
    for(int pass=0; pass<2; ++pass) {
      for(int z=0; z<h; ++z)
        for(int x=0; x<w; ++x) {
          from(x,z,-1,0,side); from(x,z,0,-1,side); from(x,z,-1,-1,corner); from(x,z,1,-1,corner);
          }
      for(int z=h-1; z>=0; --z)
        for(int x=w-1; x>=0; --x) {
          from(x,z,1,0,side); from(x,z,0,1,side); from(x,z,1,1,corner); from(x,z,-1,1,corner);
          }
      }
    std::vector<size_t> cut;
    for(size_t i=0; i<field.size(); ++i)
      if(ownY[i]<=-1e8f && field[i].y>limit[i]) {
        field[i].y = limit[i];
        cut.push_back(i);
        }
    // the steps of the field show on a made up flank: rounded off
    for(int pass=0; pass<8; ++pass) {
      const auto prev = field;
      for(auto at:cut) {
        const int x = int(at%size_t(w)), z = int(at/size_t(w));
        float sum = 0;
        int   num = 0;
        for(int dz=-1; dz<=1; ++dz)
          for(int dx=-1; dx<=1; ++dx) {
            if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
              continue;
            const float y = prev[size_t(x+dx+(z+dz)*w)].y;
            if(y>-1e8f) {
              sum += y;
              ++num;
              }
            }
        field[at].y = sum/float(num);
        }
      }
    // and their colours run into each other, the ground they were taken from is gone
    for(int pass=0; pass<6; ++pass) {
      const auto prev = field;
      for(auto at:cut) {
        const int x = int(at%size_t(w)), z = int(at/size_t(w));
        uint32_t  mixed = 0;
        for(int c=0; c<24; c+=8) {
          float sum = 0, num = 0;
          for(int dz=-1; dz<=1; ++dz)
            for(int dx=-1; dx<=1; ++dx) {
              if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
                continue;
              const auto& n = prev[size_t(x+dx+(z+dz)*w)];
              if(n.y>-1e8f) {
                sum += float((n.color>>c)&0xFF);
                num += 1.f;
                }
              }
          mixed |= uint32_t(sum/num)<<c;
          }
        field[at].color = mixed;
        }
      }
    }

  // one colour per point is patchy where textures change: each leans toward its neighbours
  {
    const auto prev = field;
    for(int z=1; z+1<h; ++z)
      for(int x=1; x+1<w; ++x) {
        const size_t at = size_t(x+z*w);
        if(prev[at].y<=-1e8f)
          continue;
        uint32_t mixed = 0;
        for(int c=0; c<24; c+=8) {
          float sum = 2.f*float((prev[at].color>>c)&0xFF), num = 2.f;
          for(size_t n:{at-1, at+1, at-size_t(w), at+size_t(w)})
            if(prev[n].y>-1e8f) {
              sum += float((prev[n].color>>c)&0xFF);
              num += 1.f;
              }
          mixed |= uint32_t(sum/num)<<c;
          }
        field[at].color = mixed;
        }
  }

  auto height = [&](int x, int z, float fallback) {
    if(x<0 || z<0 || x>=w || z>=h)
      return fallback;
    const float y = field[size_t(x+z*w)].y;
    return y>-1e8f ? y : fallback;
    };

  auto packNormal = [](float x, float y, float z) {
    const float l = std::sqrt(x*x+y*y+z*z);
    auto b = [l](float v) { return uint32_t(uint8_t(int8_t(std::lround(127.f*v/l)))); };
    return b(x) | (b(y)<<8) | (b(z)<<16);
    };

  std::vector<uint32_t> id(field.size(),uint32_t(-1));
  auto vertex = [&](int x, int z) {
    auto& ret = id[size_t(x+z*w)];
    if(ret!=uint32_t(-1))
      return ret;
    const auto& pt = field[size_t(x+z*w)];
    Vertex v;
    v.pos[0] = float(x+x0)*Cell;
    v.pos[1] = pt.y-sink;
    v.pos[2] = float(z+z0)*Cell;
    v.normal = packNormal(height(x-1,z,pt.y)-height(x+1,z,pt.y), 2.f*Cell, height(x,z-1,pt.y)-height(x,z+1,pt.y));
    v.color  = pt.color | 0xFF000000u;
    if(pt.tex!=NoTexture)
      v.tex = pt.tex | Triplanar;
    // a wood shows as darker, greener ground
    if(pt.leaf!=0 && pt.leafY>pt.y) {
      uint32_t mixed = 0xFF000000u;
      for(int c=0; c<24; c+=8) {
        const float ground = float((pt.color>>c)&0xFF), leaf = float((pt.leaf>>c)&0xFF);
        mixed |= uint32_t(ground*0.35f + leaf*0.65f*0.8f)<<c;
        }
      v.color = mixed;
      v.tex   = NoTexture;
      }
    ret = uint32_t(out.vertices.size());
    out.vertices.push_back(v);
    return ret;
    };

  const size_t firstIndex = out.indices.size();
  auto face = [&](uint32_t a, uint32_t b, uint32_t c) {
    out.indices.push_back(a);
    out.indices.push_back(b);
    out.indices.push_back(c);
    };
  for(int z=0; z+1<h; ++z)
    for(int x=0; x+1<w; ++x) {
      const int  cx[4] = {x,x+1,x+1,x}, cz[4] = {z,z,z+1,z+1};
      int        have[4] = {}, n = 0;
      float      top = -1e9f;
      for(int k=0; k<4; ++k)
        if(field[size_t(cx[k]+cz[k]*w)].y>-1e8f) {
          have[n++] = k;
          top = std::max(top,field[size_t(cx[k]+cz[k]*w)].y);
          }
      if(n<3 || top<=sea-200.f)
        continue;
      uint32_t v[4] = {};
      for(int k=0; k<n; ++k)
        v[k] = vertex(cx[have[k]],cz[have[k]]);
      face(v[0],v[1],v[2]);
      if(n==4)
        face(v[0],v[2],v[3]);
      }

  // skirts down to the sea where the field ends, so it does not hang in the air
  if(sea<=-1e8f)
    return;
  std::unordered_map<uint64_t,int> edges;
  auto key = [](uint32_t a, uint32_t b) { return (uint64_t(std::min(a,b))<<32) | std::max(a,b); };
  const size_t lastIndex = out.indices.size();
  for(size_t i=firstIndex; i<lastIndex; i+=3)
    for(int k=0; k<3; ++k)
      edges[key(out.indices[i+size_t(k)], out.indices[i+size_t((k+1)%3)])]++;
  std::unordered_map<uint32_t,uint32_t> foot;
  auto down = [&](uint32_t a) {
    auto it = foot.find(a);
    if(it!=foot.end())
      return it->second;
    Vertex v = out.vertices[a];
    v.pos[1] = sea-100.f;
    const uint32_t ret = uint32_t(out.vertices.size());
    out.vertices.push_back(v);
    foot.emplace(a,ret);
    return ret;
    };
  for(size_t i=firstIndex; i<lastIndex; i+=3)
    for(int k=0; k<3; ++k) {
      const uint32_t a = out.indices[i+size_t(k)], b = out.indices[i+size_t((k+1)%3)];
      if(edges[key(a,b)]!=1 || std::max(out.vertices[a].pos[1], out.vertices[b].pos[1])<sea+50.f)
        continue;
      const uint32_t da = down(a), db = down(b);
      face(a,b,db);
      face(a,db,da);
      }
  }

namespace {

uint32_t packedNormal(float x, float y, float z) {
  const float l = std::sqrt(x*x+y*y+z*z);
  if(l<=0.f)
    return 0x007F00u;
  auto b = [l](float v) { return uint32_t(uint8_t(int8_t(std::lround(127.f*v/l)))); };
  return b(x) | (b(y)<<8) | (b(z)<<16);
  }

// a direction turns with the place, but does not move
void turn(const BackdropMesh::Place& place, float d[3]) {
  BackdropMesh::Place p;
  p.yaw = place.yaw;
  p.apply(d);
  }

}

void BackdropMesh::addReal(Data& out, const zenkit::Mesh& mesh, const Place& place, const Footprint& own,
                           const ColorOf& colorOf) {
  const size_t tris = mesh.polygons.material_indices.size();
  std::vector<uint32_t> colors(mesh.materials.size(),0), texs(mesh.materials.size(),NoTexture);
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    const auto kind = kindOf(mesh.materials[i]);
    if(kind!=Kind::Land && kind!=Kind::Foliage)
      continue;
    colors[i] = colorOf(mesh.materials[i]);
    texs  [i] = out.texture(mesh.materials[i].texture);
    }
  const float sea = own.seaLevel>-1e8f ? own.seaLevel : -1e9f;

  size_t      rock = 0;
  const float line = snowLine(mesh,place,sea,rock);

  struct Key {
    uint64_t a; uint32_t b;
    bool operator==(const Key&) const = default;
    };
  struct Hash {
    size_t operator()(const Key& k) const { return size_t(k.a*1099511628211ull ^ k.b); }
    };
  std::unordered_map<Key,uint32_t,Hash> made;
  for(size_t i=0; i<tris; ++i) {
    const auto mat = mesh.polygons.material_indices[i];
    if(colors[mat]==0 || mesh.polygons.flags[i].is_portal)
      continue;
    float p[3][3];
    triangle(mesh,i,place,p);
    if(std::max({p[0][1],p[1][1],p[2][1]})<sea)
      continue;
    if(own.covers(p[0][0],p[0][2]) && own.covers(p[1][0],p[1][2]) && own.covers(p[2][0],p[2][2]) &&
       own.covers((p[0][0]+p[1][0]+p[2][0])/3.f, (p[0][2]+p[1][2]+p[2][2])/3.f))
      continue;
    const bool   bare = rock!=size_t(-1) && (isLair(mesh.materials[mat]) ||
                                            ((p[0][1]+p[1][1]+p[2][1])/3.f<line && isSnow(mesh.materials[mat])));
    const size_t look = bare ? rock : size_t(mat);
    for(int k=0; k<3; ++k) {
      const uint32_t vi = mesh.polygons.vertex_indices [i*3+size_t(k)];
      const uint32_t fi = mesh.polygons.feature_indices[i*3+size_t(k)];
      auto [it,added] = made.emplace(Key{(uint64_t(vi)<<32)|fi, uint32_t(look)}, uint32_t(out.vertices.size()));
      if(added) {
        const auto& f    = mesh.features[fi];
        float       n[3] = {f.normal.x, f.normal.y, f.normal.z};
        turn(place,n);
        Vertex v;
        v.pos[0] = p[k][0]; v.pos[1] = p[k][1]; v.pos[2] = p[k][2];
        v.normal = packedNormal(n[0],n[1],n[2]);
        v.color  = colors[look];
        v.uv[0]  = f.texture.x;
        v.uv[1]  = f.texture.y;
        v.tex    = bare ? (texs[look]|Triplanar) : texs[look];
        out.vertices.push_back(v);
        }
      out.indices.push_back(it->second);
      }
    }
  }

void BackdropMesh::addObject(Data& out, const zenkit::MultiResolutionMesh& mesh, const float pos[3], const float rot[9],
                             const Place& place, const ColorOf& colorOf) {
  auto rotate = [rot](float x, float y, float z, float r[3]) {
    for(int k=0; k<3; ++k)
      r[k] = rot[k]*x + rot[3+k]*y + rot[6+k]*z;
    };
  for(auto& sub:mesh.sub_meshes) {
    const auto kind = kindOf(sub.mat);
    if(kind!=Kind::Land && kind!=Kind::Foliage)
      continue;
    const uint32_t color = colorOf(sub.mat), tex = out.texture(sub.mat.texture);
    const uint32_t first = uint32_t(out.vertices.size());
    for(auto& w:sub.wedges) {
      const auto& s = mesh.positions[w.index];
      float p[3], n[3];
      rotate(s.x,s.y,s.z,p);
      rotate(w.normal.x,w.normal.y,w.normal.z,n);
      for(int k=0; k<3; ++k)
        p[k] += pos[k];
      place.apply(p);
      turn(place,n);
      Vertex v;
      v.pos[0] = p[0]; v.pos[1] = p[1]; v.pos[2] = p[2];
      v.normal = packedNormal(n[0],n[1],n[2]);
      v.color  = color;
      v.uv[0]  = w.texture.x;
      v.uv[1]  = w.texture.y;
      v.tex    = tex;
      out.vertices.push_back(v);
      }
    for(auto& t:sub.triangles)
      for(int k=0; k<3; ++k)
        out.indices.push_back(first+t.wedges[k]);
    }
  }

// Large objects of a level: trees, towers, big rocks. Small ones are not seen from where these are looked at
static void addObjects(BackdropMesh::Data& out, const zenkit::World& w, const BackdropMesh::Place& place,
                       const BackdropMesh::Footprint& own, const BackdropMesh::OpenFile& open,
                       const BackdropMesh::ColorOf& color, size_t& budget) {
  struct Object {
    const zenkit::VirtualObject*       vob;
    const zenkit::MultiResolutionMesh* mesh;
    float                              size;
    };
  std::unordered_map<std::string,std::unique_ptr<zenkit::MultiResolutionMesh>> meshes;
  std::vector<Object>                        objects;
  std::vector<const zenkit::VirtualObject*>  stack;
  for(auto& v:w.world_vobs)
    stack.push_back(v.get());
  while(!stack.empty()) {
    auto* vob = stack.back();
    stack.pop_back();
    for(auto& c:vob->children)
      stack.push_back(c.get());
    if(vob->visual==nullptr || vob->type==zenkit::VirtualObjectType::oCItem ||
       (vob->visual->type!=zenkit::VisualType::MESH && vob->visual->type!=zenkit::VisualType::MULTI_RESOLUTION_MESH))
      continue;
    std::string name = vob->visual->name;
    for(auto& c:name)
      c = char(std::toupper(uint8_t(c)));
    // trees and rocks are the shape of a land; tents, towers, camps and fires are not
    bool nature = false;
    for(auto key:{"TREE","PINE","_FIR","TANNE","BAUM","OAK","BIRCH","PALM","ROCK","FELS"})
      nature = nature || name.find(key)!=std::string::npos;
    for(auto key:{"HOUSE","HUT","TOWER","PLANK","LADDER","BRIDGE","TEMPLE","STATUE","PORTAL","CAVE","DOOR"})
      nature = nature && name.find(key)==std::string::npos;
    if(!nature)
      continue;
    if(auto at = name.rfind('.'); at!=std::string::npos)
      name.resize(at);
    name += ".MRM";
    auto [it,added] = meshes.try_emplace(name);
    if(added) {
      if(auto read = open(name)) {
        try {
          auto mesh = std::make_unique<zenkit::MultiResolutionMesh>();
          mesh->load(read.get());
          it->second = std::move(mesh);
          }
        catch(const std::exception&) {
          }
        }
      }
    if(it->second==nullptr)
      continue;
    const auto& box  = it->second->bbox;
    const float size = std::max({box.max.x-box.min.x, box.max.y-box.min.y, box.max.z-box.min.z});
    if(size<600.f)
      continue;
    float p[3] = {vob->position.x, vob->position.y, vob->position.z};
    place.apply(p);
    if(p[1]<own.seaLevel-200.f || own.covers(p[0],p[2]))
      continue;
    objects.push_back({vob, it->second.get(), size});
    }
  // the largest first, as far as the budget goes
  std::sort(objects.begin(), objects.end(), [](const Object& a, const Object& b) { return a.size>b.size; });
  for(auto& o:objects) {
    size_t tris = 0;
    for(auto& s:o.mesh->sub_meshes)
      tris += s.triangles.size();
    if(tris>budget)
      continue;
    budget -= tris;
    const float pos[3] = {o.vob->position.x, o.vob->position.y, o.vob->position.z};
    float       rot[9];
    for(int c=0; c<3; ++c) {
      rot[c*3+0] = o.vob->rotation.columns[c].x;
      rot[c*3+1] = o.vob->rotation.columns[c].y;
      rot[c*3+2] = o.vob->rotation.columns[c].z;
      }
    BackdropMesh::addObject(out, *o.mesh, pos, rot, place, color);
    }
  }

std::vector<std::string> BackdropMesh::compose(Data& out, const zenkit::Mesh& level, const std::vector<Neighbour>& list, const Footprint& own,
                                               int detail, const OpenFile& open, const ColorOf& colorOf) {
  std::vector<std::string> errors;
  Field                    field;
  size_t                   objects = 1500000; // triangles of objects, over all neighbours
  // the level itself beyond its draw distance: the outer shape of its land, so no cave mouth or hidden place shows
  {
    Field     mine;
    Footprint none;
    none.seaLevel = own.seaLevel;
    add(out, mine, level, Place(), own.seaLevel, colorOf);
    finish(out, mine, none, 100.f);
    for(auto& v:out.vertices)
      v.tex |= OwnLand;
    out.ownIndices = out.indices.size();
    }
  if(detail<0)
    return errors;
  for(auto& i:list) {
    try {
      zenkit::World w;
      auto          read = open(i.zen);
      if(read==nullptr)
        continue;
      w.load(read.get(), zenkit::GameVersion::GOTHIC_2);
      add(out, field, w.world_mesh, i.place, own.seaLevel, colorOf);
      if(detail>0) {
        addReal(out, w.world_mesh, i.place, own, colorOf);
        addObjects(out, w, i.place, own, open, colorOf, objects);
        }
      }
    catch(const std::exception& e) {
      errors.push_back("unable to load "+i.zen+": "+e.what());
      }
    }
  // under the real meshes the field only fills their gaps
  finish(out, field, own, detail>0 ? 300.f : 0.f);
  return errors;
  }
