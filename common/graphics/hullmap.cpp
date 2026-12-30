#include "hullmap.h"

#include "graphics/mesh/shipkit.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

using Tempest::Vec2;
using Tempest::Vec3;

// Heights of the cross sections above the sea, cm. Matched in shader/water/hull.glsl
static constexpr float Section[]  = {-30.f, 0.f, 40.f, 90.f};
static constexpr int   Sections   = 4;
static constexpr float Cell       = HullMap::TileSize/float(HullMap::TileCells);
// Gaps in a hull up to twice this many cells are closed
static constexpr int   Close      = 2;
// A hull of the level mesh is not larger than this, m^2: a fenced harbour basin is no ship
static constexpr float MaxLevelHull = 1500.f;
// Nothing with less room in it holds water worth hiding, m^2; Core: cells to each side of that room
// Boats up to this long rock on the water, cm
static constexpr float SmallBoat  = 1800.f;
static constexpr float MinHull    = 0.3f;
static constexpr int   Core       = 3;
// Waves next to a hull, and how far the calm reaches, cm
static constexpr float CalmLeast  = 0.35f;
static constexpr float CalmNear   = 100.f;
static constexpr float CalmFar    = 700.f;

struct HullMap::Hulls {
  Cells cells;

  static uint64_t key(int x, int z) { return (uint64_t(uint32_t(x))<<32) | uint32_t(z); }

  // What the cross sections of one body enclose, and whether that is anything. maxArea: m^2
  bool add(const std::vector<Tri>& tri, float level, float maxArea) {
    bool held = false;
    if(tri.empty())
      return false;
    Vec2 lo(1e9f,1e9f), hi(-1e9f,-1e9f);
    for(auto& t:tri)
      for(auto* p:{&t.a,&t.b,&t.c}) {
        lo.x = std::min(lo.x,p->x); lo.y = std::min(lo.y,p->z);
        hi.x = std::max(hi.x,p->x); hi.y = std::max(hi.y,p->z);
        }
    const int margin = Close+2;
    const int x0 = int(std::floor(lo.x/Cell))-margin, z0 = int(std::floor(lo.y/Cell))-margin;
    const int w  = int(std::floor(hi.x/Cell))+margin+1-x0, h = int(std::floor(hi.y/Cell))+margin+1-z0;
    if(w<=0 || h<=0 || double(w)*double(h)>16e6)
      return false;

    std::vector<uint8_t> line(size_t(w)*size_t(h)), grown, out, stack8;
    std::vector<int>     stack;
    for(int s=0; s<Sections; ++s) {
      const float y = level+Section[s];
      std::fill(line.begin(), line.end(), uint8_t(0));
      bool any = false;
      for(auto& t:tri) {
        Vec3 cut[2];
        int  n = 0;
        const Vec3* p[3] = {&t.a,&t.b,&t.c};
        for(int i=0; i<3 && n<2; ++i) {
          const Vec3 &a = *p[i], &b = *p[(i+1)%3];
          if((a.y<y)==(b.y<y))
            continue;
          cut[n++] = a + (b-a)*((y-a.y)/(b.y-a.y));
          }
        if(n<2)
          continue;
        const float ax = cut[0].x/Cell-float(x0), az = cut[0].z/Cell-float(z0);
        const float bx = cut[1].x/Cell-float(x0), bz = cut[1].z/Cell-float(z0);
        const int   st = int(std::max(std::abs(bx-ax), std::abs(bz-az))*3.f)+1;
        for(int i=0; i<=st; ++i) {
          const float k  = float(i)/float(st);
          const int   cx = int(ax+(bx-ax)*k), cz = int(az+(bz-az)*k);
          if(cx>=0 && cz>=0 && cx<w && cz<h) {
            line[size_t(cz*w+cx)] = 1;
            any = true;
            }
          }
        }
      if(!any)
        continue;

      // closing: grow the outline, fill what can not be reached from the rim, shrink again
      grown = line;
      dilate(grown,w,h,Close);
      out.assign(grown.size(), 0);
      stack.clear();
      out[0] = 1;
      stack.push_back(0);
      while(!stack.empty()) {
        const int i = stack.back();
        stack.pop_back();
        const int x = i%w, z = i/w;
        auto go = [&](int nx, int nz) {
          if(nx<0 || nz<0 || nx>=w || nz>=h)
            return;
          const int j = nz*w+nx;
          if(out[size_t(j)]==0 && grown[size_t(j)]==0) {
            out[size_t(j)] = 1;
            stack.push_back(j);
            }
          };
        go(x-1,z); go(x+1,z); go(x,z-1); go(x,z+1);
        }
      dilate(out,w,h,Close);

      // parts of what is left: those which only are outline, as single planks and posts, hold no water
      std::vector<uint8_t> seen(out.size(), 0);
      std::vector<int>     part;
      for(int i0=0; i0<w*h; ++i0) {
        if(out[size_t(i0)]!=0 || seen[size_t(i0)]!=0)
          continue;
        part.assign(1,i0);
        seen[size_t(i0)] = 1;
        size_t wide = 0; // cells with the same all around: a wall or a plank alone has none
        for(size_t r=0; r<part.size(); ++r) {
          const int i = part[r], x = i%w, z = i/w;
          if(x>=Core && z>=Core && x+Core<w && z+Core<h &&
             out[size_t(i-Core)]==0 && out[size_t(i+Core)]==0 && out[size_t(i-Core*w)]==0 && out[size_t(i+Core*w)]==0)
            ++wide;
          auto go = [&](int nx, int nz) {
            if(nx<0 || nz<0 || nx>=w || nz>=h)
              return;
            const int j = nz*w+nx;
            if(out[size_t(j)]==0 && seen[size_t(j)]==0) {
              seen[size_t(j)] = 1;
              part.push_back(j);
              }
            };
          go(x-1,z); go(x+1,z); go(x,z-1); go(x,z+1);
          }
        const float cellArea = Cell*Cell/10000.f;
        if(float(wide)*cellArea<MinHull || float(part.size())*cellArea>maxArea)
          continue;
        for(int i:part)
          cells[key(x0+i%w, z0+i/w)] |= uint8_t(1u<<s);
        held = true;
        }
      }
    return held;
    }

  static void dilate(std::vector<uint8_t>& v, int w, int h, int r) {
    std::vector<uint8_t> src;
    for(int pass=0; pass<r; ++pass) {
      src = v;
      for(int z=0; z<h; ++z)
        for(int x=0; x<w; ++x) {
          const size_t i = size_t(z*w+x);
          if(src[i]!=0)
            continue;
          if((x>0 && src[i-1]) || (x+1<w && src[i+1]) || (z>0 && src[i-size_t(w)]) || (z+1<h && src[i+size_t(w)]))
            v[i] = 1;
          }
      }
    }
  };

// Hulls are made of wood; what rocks, walls and quays enclose keeps its water and its waves
static bool isWood(const zenkit::Material& m) {
  return m.group==zenkit::MaterialGroup::WOOD || m.group==zenkit::MaterialGroup::UNDEFINED;
  }

HullMap::HullMap(const zenkit::World& world, const Opener& open, float level) : level(level) {
  addObjects(world.world_vobs, open);
  Hulls hulls;
  addLevel(hulls, world.world_mesh);
  land = std::move(hulls.cells);

  Cells all = land;
  for(auto& b:bodies)
    for(auto& c:b.cells)
      all[c.first] |= c.second;
  // movers are not in it: the world puts them in where they are
  pack(all);
  }

HullMap::HullMap(const HullMap& src, const std::vector<const Cells*>& objects) : boats(src.boats), level(src.level) {
  Cells all = src.land;
  for(auto* b:objects)
    for(auto& c:*b)
      all[c.first] |= c.second;
  pack(all);
  }

size_t HullMap::byteSize() const {
  // a node of a hash map takes some 32 bytes
  size_t ret = words.capacity()*sizeof(words[0]) + boats.capacity()*sizeof(Boat) + land.size()*32;
  for(auto& b:bodies)
    ret += sizeof(Body) + b.visual.capacity() + b.cells.size()*32;
  return ret;
  }

HullMap::Shape HullMap::shapeOf(const zenkit::MultiResolutionMesh& m) {
  Shape ret;
  ret.lo = Vec3( 1e9f, 1e9f, 1e9f);
  ret.hi = Vec3(-1e9f,-1e9f,-1e9f);
  for(auto& s:m.sub_meshes) {
    if(s.mat.group==zenkit::MaterialGroup::WATER)
      continue;
    for(auto& t:s.triangles) {
      Vec3 p[3];
      for(int i=0; i<3; ++i) {
        const auto& a = m.positions[s.wedges[t.wedges[i]].index];
        p[i]   = Vec3(a.x,a.y,a.z);
        ret.lo = Vec3(std::min(ret.lo.x,a.x), std::min(ret.lo.y,a.y), std::min(ret.lo.z,a.z));
        ret.hi = Vec3(std::max(ret.hi.x,a.x), std::max(ret.hi.y,a.y), std::max(ret.hi.z,a.z));
        }
      ret.tri .push_back(Tri{p[0],p[1],p[2]});
      ret.wood.push_back(isWood(s.mat) ? 1 : 0);
      }
    }
  return ret;
  }

HullMap::Shape HullMap::loadShape(std::string_view visual, const Opener& open) {
  std::string name(visual);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  if(name.size()<4)
    return Shape();
  // the parts of a ship of the engine's own are no files
  if(ShipKit::isPart(name))
    return shapeOf(ShipKit::build(name));
  if(!name.ends_with(".3DS") && !name.ends_with(".MRM"))
    return Shape();
  auto rd = open(name.substr(0,name.size()-3)+"MRM");
  if(rd==nullptr)
    return Shape();
  try {
    zenkit::MultiResolutionMesh m;
    m.load(rd.get());
    return shapeOf(m);
    }
  catch(const std::exception&) {
    return Shape();
    }
  }

void HullMap::Shape::add(const Shape& s, const Tempest::Matrix4x4& m) {
  if(tri.empty()) {
    lo = Vec3( 1e9f, 1e9f, 1e9f);
    hi = Vec3(-1e9f,-1e9f,-1e9f);
    }
  for(size_t i=0; i<s.tri.size(); ++i) {
    Tri t = s.tri[i];
    for(auto* p:{&t.a,&t.b,&t.c}) {
      m.project(*p);
      lo = Vec3(std::min(lo.x,p->x), std::min(lo.y,p->y), std::min(lo.z,p->z));
      hi = Vec3(std::max(hi.x,p->x), std::max(hi.y,p->y), std::max(hi.z,p->z));
      }
    tri .push_back(t);
    wood.push_back(s.wood[i]);
    }
  }

// The triangles of a body at the sea, and whether it is mostly wood there
static bool atSea(const HullMap::Shape& shape, const Tempest::Matrix4x4& transform, float level,
                  std::vector<HullMap::Tri>& body) {
  float wood = 0, all = 0;
  body.clear();
  for(size_t i=0; i<shape.tri.size(); ++i) {
    HullMap::Tri t = shape.tri[i];
    transform.project(t.a);
    transform.project(t.b);
    transform.project(t.c);
    const float lo = std::min({t.a.y,t.b.y,t.c.y}), hi = std::max({t.a.y,t.b.y,t.c.y});
    if(lo>level+Section[Sections-1] || hi<level+Section[0])
      continue;
    const float area = Vec3::crossProduct(t.b-t.a, t.c-t.a).length();
    all  += area;
    wood += shape.wood[i]!=0 ? area : 0.f;
    body.push_back(t);
    }
  return wood>0.6f*all;
  }

HullMap::Cells HullMap::cellsOf(const Shape& shape, const Tempest::Matrix4x4& transform, float level) {
  if(shape.isEmpty())
    return Cells();
  // most things are far above the sea or below it: seen at the corners of the box
  float lo = 1e9f, hi = -1e9f;
  Vec3  mn( 1e9f, 1e9f, 1e9f), mx(-1e9f,-1e9f,-1e9f);
  for(int i=0; i<8; ++i) {
    Vec3 p((i&1)!=0 ? shape.hi.x : shape.lo.x, (i&2)!=0 ? shape.hi.y : shape.lo.y, (i&4)!=0 ? shape.hi.z : shape.lo.z);
    transform.project(p);
    lo = std::min(lo,p.y);
    hi = std::max(hi,p.y);
    mn = Vec3(std::min(mn.x,p.x), 0, std::min(mn.z,p.z));
    mx = Vec3(std::max(mx.x,p.x), 0, std::max(mx.z,p.z));
    }
  const float extent = std::max(mx.x-mn.x, mx.z-mn.z);
  if(lo>level+Section[Sections-1] || hi<level+Section[0] || extent<100.f || extent>20000.f)
    return Cells();
  std::vector<Tri> body;
  Hulls            hulls;
  if(!atSea(shape, transform, level, body) || !hulls.add(body, level, 1e9f))
    return Cells();
  return std::move(hulls.cells);
  }

void HullMap::addObjects(const std::vector<std::shared_ptr<zenkit::VirtualObject>>& vobs, const Opener& open) {
  std::map<std::string,Shape> shapes;

  std::vector<const zenkit::VirtualObject*> pending;
  for(auto& v:vobs)
    pending.push_back(v.get());
  std::vector<Tri> body;
  while(!pending.empty()) {
    const auto* v = pending.back();
    pending.pop_back();
    if(v==nullptr)
      continue;
    for(auto& c:v->children)
      pending.push_back(c.get());
    // things, creatures and the names the level is composed of are left out; the boats of Khorinis harbour are movers
    if(v->type!=zenkit::VirtualObjectType::zCVob && v->type!=zenkit::VirtualObjectType::oCMOB &&
       v->type!=zenkit::VirtualObjectType::oCMobInter && v->type!=zenkit::VirtualObjectType::zCMover)
      continue;
    if(v->visual==nullptr || !(v->cd_dynamic || v->cd_static) ||
       (v->visual->type!=zenkit::VisualType::MESH && v->visual->type!=zenkit::VisualType::MULTI_RESOLUTION_MESH))
      continue;
    const auto& box = v->bbox;
    if(box.min.y>level+Section[Sections-1] || box.max.y<level+Section[0])
      continue;
    const float extent = std::max(box.max.x-box.min.x, box.max.z-box.min.z);
    if(extent<100.f || extent>20000.f)
      continue;

    std::string name = v->visual->name;
    for(auto& c:name)
      c = char(std::toupper(static_cast<unsigned char>(c)));
    auto it = shapes.find(name);
    if(it==shapes.end())
      it = shapes.emplace(name, loadShape(name,open)).first;

    const auto& r = v->rotation.columns;
    const Tempest::Matrix4x4 m(r[0].x, r[1].x, r[2].x, v->position.x,
                               r[0].y, r[1].y, r[2].y, v->position.y,
                               r[0].z, r[1].z, r[2].z, v->position.z,
                               0,      0,      0,      1);
    Hulls hulls;
    if(!atSea(it->second, m, level, body) || !hulls.add(body, level, 1e9f))
      continue;
    // small enough to rock on the water, and not lying high and dry
    if(extent<SmallBoat && box.min.y<level-10.f) {
      // its long side: the spread of the corners at the water
      Vec2  mid;
      float n = 0, xx = 0, zz = 0, xz = 0;
      for(auto& t:body)
        for(auto* c:{&t.a,&t.b,&t.c}) {
          mid += Vec2(c->x,c->z);
          n   += 1.f;
          }
      mid = mid*(1.f/n);
      for(auto& t:body)
        for(auto* c:{&t.a,&t.b,&t.c}) {
          const float x = c->x-mid.x, z = c->z-mid.y;
          xx += x*x;
          zz += z*z;
          xz += x*z;
          }
      const float a = 0.5f*std::atan2(2.f*xz, xx-zz);
      boats.push_back(Boat{Vec3(v->position.x,v->position.y,v->position.z), Vec2(std::cos(a),std::sin(a))});
      }
    // a mover is followed where it goes, see HullTracker
    if(v->type!=zenkit::VirtualObjectType::zCMover)
      bodies.push_back(Body{Vec3(v->position.x,v->position.y,v->position.z), name, std::move(hulls.cells)});
    }
  }

// Hulls that are part of the level mesh: its wood at the water, the pieces of it that lie together as one body each
void HullMap::addLevel(Hulls& hulls, const zenkit::Mesh& mesh) const {
  const auto& idx = mesh.polygons.vertex_indices;
  const auto& mat = mesh.polygons.material_indices;
  std::vector<Tri>                                  tri;
  std::unordered_map<uint64_t,std::vector<uint32_t>> grid;
  constexpr float Near = 400;
  for(size_t i=0; i<mat.size(); ++i) {
    if(mesh.materials[mat[i]].group!=zenkit::MaterialGroup::WOOD)
      continue;
    Vec3 p[3];
    for(int k=0; k<3; ++k) {
      const auto& a = mesh.vertices[idx[i*3+size_t(k)]];
      p[k] = Vec3(a.x,a.y,a.z);
      }
    const float lo = std::min({p[0].y,p[1].y,p[2].y}), hi = std::max({p[0].y,p[1].y,p[2].y});
    if(lo>level+Section[Sections-1] || hi<level+Section[0])
      continue;
    const int x0 = int(std::floor(std::min({p[0].x,p[1].x,p[2].x})/Near)), x1 = int(std::floor(std::max({p[0].x,p[1].x,p[2].x})/Near));
    const int z0 = int(std::floor(std::min({p[0].z,p[1].z,p[2].z})/Near)), z1 = int(std::floor(std::max({p[0].z,p[1].z,p[2].z})/Near));
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x)
        grid[Hulls::key(x,z)].push_back(uint32_t(tri.size()));
    tri.push_back(Tri{p[0],p[1],p[2]});
    }

  std::vector<uint8_t> taken(tri.size(), 0);
  std::vector<Tri>     body;
  while(!grid.empty()) {
    body.clear();
    std::vector<uint64_t> next = {grid.begin()->first};
    while(!next.empty()) {
      const uint64_t k  = next.back();
      next.pop_back();
      auto it = grid.find(k);
      if(it==grid.end())
        continue;
      for(auto t:it->second)
        if(taken[t]==0) {
          taken[t] = 1;
          body.push_back(tri[t]);
          }
      grid.erase(it);
      const int x = int(uint32_t(k>>32)), z = int(uint32_t(k));
      next.push_back(Hulls::key(x-1,z));
      next.push_back(Hulls::key(x+1,z));
      next.push_back(Hulls::key(x,z-1));
      next.push_back(Hulls::key(x,z+1));
      }
    hulls.add(body, level, MaxLevelHull);
    }
  }

void HullMap::pack(const Cells& cells) {
  if(cells.empty())
    return;
  constexpr int N = TileCells;
  auto floorDiv = [](int a, int b) { return a>=0 ? a/b : -((-a+b-1)/b); };
  int x0 = 1<<30, z0 = 1<<30, x1 = -(1<<30), z1 = -(1<<30);
  for(auto& c:cells) {
    const int x = floorDiv(int(uint32_t(c.first>>32)),N), z = floorDiv(int(uint32_t(c.first)),N);
    x0 = std::min(x0,x); x1 = std::max(x1,x);
    z0 = std::min(z0,z); z1 = std::max(z1,z);
    }
  const int margin = int(CalmFar/TileSize)+2;
  x0 -= margin; z0 -= margin; x1 += margin; z1 += margin;
  w      = x1-x0+1;
  h      = z1-z0+1;
  if(double(w)*double(h)>4e6) {
    w = h = 0;
    return;
    }
  origin = Vec2(float(x0)*TileSize, float(z0)*TileSize);

  words.assign(size_t(HullHead) + size_t(w)*size_t(h), 0);
  std::vector<uint32_t> data;
  std::vector<uint32_t> slot(size_t(w)*size_t(h), 0);
  std::vector<float>    dist(size_t(w)*size_t(h), 1e9f);
  for(auto& c:cells) {
    const int cx = int(uint32_t(c.first>>32)), cz = int(uint32_t(c.first));
    const int tx = floorDiv(cx,N)-x0, tz = floorDiv(cz,N)-z0;
    auto& s = slot[size_t(tz*w+tx)];
    if(s==0) {
      s = uint32_t(++tiles);
      data.resize(size_t(tiles)*size_t(TileWords), 0);
      }
    int code = 1;
    while((c.second & (1u<<(code-1)))==0)
      ++code;
    const int lx = cx-(tx+x0)*N, lz = cz-(tz+z0)*N;
    const int i  = lz*N+lx;
    data[size_t(s-1)*size_t(TileWords) + size_t(i/8)] |= uint32_t(code) << ((i%8)*4);

    // the calm around it, from every meter of the hull
    if(lx%8!=0 || lz%8!=0)
      continue;
    const Vec2 at = {(float(cx)+0.5f)*Cell, (float(cz)+0.5f)*Cell};
    const int  r  = margin;
    for(int z=std::max(tz-r,0); z<=std::min(tz+r,this->h-1); ++z)
      for(int x=std::max(tx-r,0); x<=std::min(tx+r,this->w-1); ++x) {
        const Vec2 mid = origin + Vec2((float(x)+0.5f)*TileSize, (float(z)+0.5f)*TileSize);
        auto&      d   = dist[size_t(z*w+x)];
        d = std::min(d, (mid-at).length());
        }
    }
  for(size_t i=0; i<slot.size(); ++i) {
    const float t = std::clamp((dist[i]-CalmNear)/(CalmFar-CalmNear), 0.f, 1.f);
    const float c = CalmLeast + (1.f-CalmLeast)*t*t*(3.f-2.f*t);
    words[size_t(HullHead)+i] = slot[i] | (uint32_t(std::lround((1.f-c)*255.f))<<24);
    }
  words.insert(words.end(), data.begin(), data.end());

  std::memcpy(&words[0], &origin.x, 4);
  std::memcpy(&words[1], &origin.y, 4);
  words[2] = uint32_t(w);
  words[3] = uint32_t(h);
  std::memcpy(&words[4], &level, 4);
  }

float HullMap::calm(float x, float z) const {
  if(isEmpty())
    return 1.f;
  const float u = (x-origin.x)/TileSize - 0.5f, v = (z-origin.y)/TileSize - 0.5f;
  const int   i = int(std::floor(u)), j = int(std::floor(v));
  auto at = [&](int cx, int cz) {
    if(cx<0 || cz<0 || cx>=w || cz>=h)
      return 1.f;
    return 1.f - float(words[size_t(HullHead + cz*w+cx)]>>24)/255.f;
    };
  const float a = u-float(i), b = v-float(j);
  return (at(i,j)*(1.f-a) + at(i+1,j)*a)*(1.f-b) + (at(i,j+1)*(1.f-a) + at(i+1,j+1)*a)*b;
  }

bool HullMap::inside(const Vec3& pos) const {
  if(isEmpty())
    return false;
  const float u = (pos.x-origin.x)/TileSize, v = (pos.z-origin.y)/TileSize;
  if(u<0 || v<0 || u>=float(w) || v>=float(h))
    return false;
  const uint32_t tile = words[size_t(HullHead + int(v)*w+int(u))] & 0xFFFFFFu;
  if(tile==0)
    return false;
  const int lx = std::min(int((u-std::floor(u))*TileCells), TileCells-1);
  const int lz = std::min(int((v-std::floor(v))*TileCells), TileCells-1);
  const int i  = lz*TileCells+lx;
  const int code = int((words[size_t(HullHead + w*h) + size_t(tile-1)*size_t(TileWords) + size_t(i/8)] >> ((i%8)*4)) & 0xFu);
  return code>0 && (code==1 || pos.y>=level+Section[code-1]-25.f);
  }
