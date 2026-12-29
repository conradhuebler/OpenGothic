#include "landmap.h"

#include <algorithm>
#include <cmath>
#include <thread>

namespace {
// f(begin,end) over bands of rows, one thread per band
template<class F>
void parallel(int rows, const F& f) {
  const int n = std::max(1, std::min<int>(int(std::thread::hardware_concurrency()), std::min(12, rows/32)));
  if(n<=1) {
    f(0, rows);
    return;
    }
  std::vector<std::thread> th;
  for(int i=0; i<n; ++i)
    th.emplace_back([&f,i,n,rows]() { f(rows*i/n, rows*(i+1)/n); });
  for(auto& i:th)
    i.join();
  }

struct Rgb final {
  float r = 0, g = 0, b = 0;

  Rgb() = default;
  Rgb(float r, float g, float b) : r(r), g(g), b(b) {}
  explicit Rgb(uint32_t c) : r(float(c&0xFF)), g(float((c>>8)&0xFF)), b(float((c>>16)&0xFF)) {}
  Rgb  operator*(float k) const { return Rgb(r*k, g*k, b*k); }
  Rgb  mix(const Rgb& o, float k) const { return Rgb(r+(o.r-r)*k, g+(o.g-g)*k, b+(o.b-b)*k); }
  auto pack() const -> uint32_t {
    auto c = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f)); };
    return 0xFF000000u | c(r) | (c(g)<<8) | (c(b)<<16);
    }
  };

const Rgb Sea(34, 62, 110), Lake(58, 104, 170), Green(92, 158, 72), Orange(232, 142, 44), Violet(150, 106, 196),
          Red(235, 40, 40), Yellow(255, 230, 40), Grey(128, 132, 140), Magenta(225, 50, 200);

void bounds(const zenkit::Mesh& mesh, float lo[2], float hi[2]) {
  lo[0] = lo[1] = 1e30f;
  hi[0] = hi[1] = -1e30f;
  // of the triangles, not of all points: a file may hold points nothing uses
  for(auto i:mesh.polygons.vertex_indices) {
    const auto& v = mesh.vertices[i];
    lo[0] = std::min(lo[0], v.x);
    lo[1] = std::min(lo[1], v.z);
    hi[0] = std::max(hi[0], v.x);
    hi[1] = std::max(hi[1], v.z);
    }
  }

float cellFor(const float lo[2], const float hi[2], float least) {
  // at most four million points
  const double area = double(hi[0]-lo[0])*double(hi[1]-lo[1]);
  return std::max(least, float(std::sqrt(std::max(area, 1.0)/4.0e6)));
  }

void line(uint32_t* out, int w, int h, float x0, float y0, float x1, float y1, uint32_t color, bool thick) {
  if(std::max(x0,x1)<0 || std::max(y0,y1)<0 || std::min(x0,x1)>=float(w) || std::min(y0,y1)>=float(h))
    return;
  const int n = int(std::min(std::max(std::fabs(x1-x0), std::fabs(y1-y0)), 8192.f))+1;
  for(int i=0; i<=n; ++i) {
    const float t = float(i)/float(n);
    const int   x = int(x0+(x1-x0)*t), y = int(y0+(y1-y0)*t);
    for(int dy=0; dy<=(thick ? 1 : 0); ++dy)
      for(int dx=0; dx<=(thick ? 1 : 0); ++dx)
        if(x+dx>=0 && y+dy>=0 && x+dx<w && y+dy<h)
          out[size_t(x+dx)+size_t(y+dy)*size_t(w)] = color;
    }
  }
}

void LandMap::Grid::init(float minX, float minZ, float maxX, float maxZ, float c, bool withColor, bool withWater) {
  cell = c;
  x0   = std::floor(minX/cell)*cell;
  z0   = std::floor(minZ/cell)*cell;
  w    = std::max(0, int(std::ceil((maxX-x0)/cell))+1);
  h    = std::max(0, int(std::ceil((maxZ-z0)/cell))+1);
  if(maxX<minX || maxZ<minZ)
    w = h = 0;
  const size_t n = size_t(w)*size_t(h);
  y.assign(n, NoLand);
  if(withWater)
    water.assign(n, NoLand);
  if(withColor)
    color.assign(n, 0);
  }

void LandMap::Grid::add(const float p[3][3], uint32_t cl, bool wtr) {
  if(isEmpty())
    return;
  const float area = (p[1][0]-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(p[1][2]-p[0][2]);
  if(std::fabs(area)<1.f)
    return; // upright: nothing of it is seen from above
  auto& to = wtr && !water.empty() ? water : y;
  auto put = [&](int ix, int iz, float height) {
    if(ix<0 || iz<0 || ix>=w || iz>=h)
      return;
    const size_t i = size_t(ix)+size_t(iz)*size_t(w);
    if(height<=to[i])
      return;
    to[i] = height;
    if(&to==&y && !color.empty())
      color[i] = cl;
    };
  const float minX = std::min({p[0][0],p[1][0],p[2][0]}), maxX = std::max({p[0][0],p[1][0],p[2][0]});
  const float minZ = std::min({p[0][2],p[1][2],p[2][2]}), maxZ = std::max({p[0][2],p[1][2],p[2][2]});
  // the points lie in the middle of their cells
  const int   ix0 = int(std::ceil((minX-x0)/cell-0.5f)), ix1 = int(std::floor((maxX-x0)/cell-0.5f));
  const int   iz0 = int(std::ceil((minZ-z0)/cell-0.5f)), iz1 = int(std::floor((maxZ-z0)/cell-0.5f));
  bool        any = false;
  const float inv = 1.f/area;
  for(int iz=std::max(iz0,0); iz<=std::min(iz1,h-1); ++iz)
    for(int ix=std::max(ix0,0); ix<=std::min(ix1,w-1); ++ix) {
      const float x = x0+(float(ix)+0.5f)*cell, z = z0+(float(iz)+0.5f)*cell;
      const float u = ((x-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(z-p[0][2]))*inv;
      const float v = ((p[1][0]-p[0][0])*(z-p[0][2]) - (x-p[0][0])*(p[1][2]-p[0][2]))*inv;
      if(u<-0.001f || v<-0.001f || u+v>1.001f)
        continue;
      put(ix, iz, p[0][1] + (p[1][1]-p[0][1])*u + (p[2][1]-p[0][1])*v);
      any = true;
      }
  if(!any) {
    // smaller than a cell: where its middle lies, or a narrow ridge would leave holes
    const float cx = (p[0][0]+p[1][0]+p[2][0])/3.f, cz = (p[0][2]+p[1][2]+p[2][2])/3.f;
    put(int(std::floor((cx-x0)/cell)), int(std::floor((cz-z0)/cell)), (p[0][1]+p[1][1]+p[2][1])/3.f);
    }
  }

void LandMap::Grid::close() {
  int lo[2] = {w, h}, hi[2] = {-1, -1};
  for(int iz=0; iz<h; ++iz)
    for(int ix=0; ix<w; ++ix)
      if(isLand(long(ix)+long(iz)*long(w))) {
        lo[0] = std::min(lo[0], ix);
        lo[1] = std::min(lo[1], iz);
        hi[0] = std::max(hi[0], ix);
        hi[1] = std::max(hi[1], iz);
        }
  land[0] = x0+float(lo[0])*cell;
  land[1] = z0+float(lo[1])*cell;
  land[2] = x0+float(hi[0]+1)*cell;
  land[3] = z0+float(hi[1]+1)*cell;
  }

long LandMap::Grid::at(float x, float z) const {
  const float fx = (x-x0)/cell, fz = (z-z0)/cell;
  if(!(fx>=0.f && fz>=0.f && fx<float(w) && fz<float(h)))
    return -1;
  return long(int(fx)) + long(int(fz))*long(w);
  }

bool LandMap::Grid::isLand(long i) const {
  if(i<0)
    return false;
  const float land = y[size_t(i)];
  if(land<=NoLand)
    return false;
  if(!water.empty() && water[size_t(i)]>land)
    return false;
  return land>=floorBelow;
  }

bool LandMap::Grid::isWater(long i) const {
  if(i<0 || water.empty())
    return false;
  return (water[size_t(i)]>NoLand && water[size_t(i)]>y[size_t(i)]) || (y[size_t(i)]>NoLand && y[size_t(i)]<floorBelow);
  }

float LandMap::Grid::shade(long i) const {
  const int   ix = int(i%w), iz = int(i/w);
  const float c  = y[size_t(i)];
  auto at = [&](int x, int z) {
    if(x<0 || z<0 || x>=w || z>=h)
      return c;
    const float v = y[size_t(x)+size_t(z)*size_t(w)];
    return v>NoLand ? v : c;
    };
  const float gx = (at(ix+1,iz)-at(ix-1,iz))/(2.f*cell), gz = (at(ix,iz+1)-at(ix,iz-1))/(2.f*cell);
  // the normal of the ground against light from the north west, 50 degrees up
  const float len = std::sqrt(gx*gx+gz*gz+1.f);
  const float dot = (0.45f*gx - 0.45f*gz + 0.77f)/len;
  return std::clamp(0.35f+0.95f*dot, 0.3f, 1.4f);
  }

LandMap::Grid LandMap::ofMesh(const zenkit::Mesh& mesh, const ColorOf& colorOf, const LandEdit* edit, bool removedOnly,
                              float lowestWay) {
  Grid  ret;
  float lo[2], hi[2];
  ::bounds(mesh, lo, hi);
  if(lo[0]>hi[0])
    return ret;
  ret.init(lo[0], lo[1], hi[0], hi[1], cellFor(lo,hi,100.f), !removedOnly, !removedOnly);
  ret.sea = BackdropMesh::footprint(mesh).seaLevel;
  if(ret.sea>NoLand && !removedOnly)
    ret.floorBelow = std::min(ret.sea+BackdropMesh::SeaMargin, lowestWay-1000.f);

  std::vector<uint32_t>           colors(mesh.materials.size(), 0);
  std::vector<BackdropMesh::Kind> kinds(mesh.materials.size());
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    kinds[i] = BackdropMesh::kindOf(mesh.materials[i]);
    if(!removedOnly && kinds[i]!=BackdropMesh::Kind::Hidden && kinds[i]!=BackdropMesh::Kind::Water)
      colors[i] = colorOf(mesh.materials[i]);
    }
  const size_t tris = mesh.polygons.material_indices.size();
  for(size_t i=0; i<tris; ++i) {
    if(edit!=nullptr && edit->isOwnRemoved(uint32_t(i))!=removedOnly)
      continue;
    if(edit==nullptr && removedOnly)
      continue;
    const auto material = mesh.polygons.material_indices[i];
    const auto kind     = kinds[material];
    if(kind==BackdropMesh::Kind::Hidden)
      continue;
    float p[3][3];
    for(size_t k=0; k<3; ++k) {
      const auto& v = mesh.vertices[mesh.polygons.vertex_indices[i*3+k]];
      p[k][0] = v.x;
      p[k][1] = v.y;
      p[k][2] = v.z;
      }
    ret.add(p, colors[material], kind==BackdropMesh::Kind::Water && !removedOnly);
    }
  ret.close();
  return ret;
  }

LandMap::Grid LandMap::ofTriangles(const zenkit::Mesh& mesh, const std::vector<uint32_t>& ids, const Grid& like) {
  Grid ret;
  ret.x0   = like.x0;
  ret.z0   = like.z0;
  ret.cell = like.cell;
  ret.w    = like.w;
  ret.h    = like.h;
  ret.y.assign(size_t(ret.w)*size_t(ret.h), NoLand);
  for(auto i:ids) {
    if(size_t(i)*3+2>=mesh.polygons.vertex_indices.size())
      continue;
    float p[3][3];
    for(size_t k=0; k<3; ++k) {
      const auto& v = mesh.vertices[mesh.polygons.vertex_indices[size_t(i)*3+k]];
      p[k][0] = v.x;
      p[k][1] = v.y;
      p[k][2] = v.z;
      }
    ret.add(p, 0, false);
    }
  return ret;
  }

LandMap::Grid LandMap::ofFar(const BackdropMesh::Data& data, float sea) {
  Grid         ret;
  const size_t first = std::min(data.ownIndices, data.indices.size());
  const size_t last  = data.treeStart>first ? std::min(data.treeStart, data.indices.size()) : data.indices.size();
  float        lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
  for(size_t i=first; i<last; ++i) {
    auto& v = data.vertices[data.indices[i]];
    lo[0] = std::min(lo[0], v.pos[0]);
    lo[1] = std::min(lo[1], v.pos[2]);
    hi[0] = std::max(hi[0], v.pos[0]);
    hi[1] = std::max(hi[1], v.pos[2]);
    }
  if(lo[0]>hi[0])
    return ret;
  ret.init(lo[0], lo[1], hi[0], hi[1], cellFor(lo,hi,LandEdit::Cell), true, false);
  ret.sea = sea;
  // what stands out of the sea of the level
  if(sea>NoLand)
    ret.floorBelow = sea+BackdropMesh::SeaMargin*0.5f;
  for(size_t i=first; i+2<last; i+=3) {
    float p[3][3];
    for(size_t k=0; k<3; ++k)
      for(size_t c=0; c<3; ++c)
        p[k][c] = data.vertices[data.indices[i+k]].pos[c];
    ret.add(p, data.vertices[data.indices[i]].color, false);
    }
  ret.close();
  return ret;
  }

void LandMap::Neighbour::toOwn(float x, float z, float& lx, float& lz) const {
  const float a  = place.yaw*3.14159265f/180.f;
  const float c  = std::cos(a), s = std::sin(a);
  const float dx = x-place.offset[0], dz = z-place.offset[2];
  lx = dx*c + dz*s;
  lz = -dx*s + dz*c;
  }

void LandMap::Neighbour::toLevel(float lx, float lz, float& x, float& z) const {
  float p[3] = {lx, 0, lz};
  place.apply(p);
  x = p[0];
  z = p[2];
  }

void LandMap::View::toLevel(float px, float py, float& lx, float& lz) const {
  lx = x + (px-float(w)*0.5f)*scale;
  lz = z - (py-float(h)*0.5f)*scale;
  }

void LandMap::View::toPixel(float lx, float lz, float& px, float& py) const {
  px = (lx-x)/scale + float(w)*0.5f;
  py = (z-lz)/scale + float(h)*0.5f;
  }

bool LandMap::bounds(float& x0, float& z0, float& x1, float& z1) const {
  x0 = z0 = 1e30f;
  x1 = z1 = -1e30f;
  auto add = [&](float x, float z) {
    x0 = std::min(x0, x);
    z0 = std::min(z0, z);
    x1 = std::max(x1, x);
    z1 = std::max(z1, z);
    };
  // of the land: the sea of a level may reach far beyond it
  for(auto* g:{own.get(), far.get(), near.get()})
    if(g!=nullptr && g->land[0]<g->land[2]) {
      add(g->land[0], g->land[1]);
      add(g->land[2], g->land[3]);
      }
  for(auto& n:around)
    if(n.grid!=nullptr && n.grid->land[0]<n.grid->land[2]) {
      auto& g = *n.grid;
      for(int i=0; i<4; ++i) {
        float x = 0, z = 0;
        n.toLevel(g.land[(i&1)!=0 ? 2 : 0], g.land[(i&2)!=0 ? 3 : 1], x, z);
        add(x, z);
        }
      }
  return x0<x1 && z0<z1;
  }

bool LandMap::isAnyHidden() const {
  for(auto& n:around)
    if(n.hidden)
      return true;
  return false;
  }

bool LandMap::isFarShown(float x, float z, bool isNear) const {
  if(isNear ? !showNear : !showFar)
    return false;
  bool any = false;
  for(auto& n:around) {
    if(n.grid==nullptr)
      continue;
    float lx = 0, lz = 0;
    n.toOwn(x, z, lx, lz);
    if(!n.grid->isLand(n.grid->at(lx,lz)))
      continue;
    if(!n.hidden)
      return true;
    any = true;
    }
  return !any;
  }

// the plates are seen from the south, 37 degrees above the ground
static const float StackFlat = 0.6f, StackUp = 0.8f;

bool LandMap::plateHas(int plate, float x, float z) const {
  if(plate==0)
    return own!=nullptr && showOwn && own->isLand(own->at(x,z));
  if(plate==1)
    return near!=nullptr && near->isLand(near->at(x,z)) && isFarShown(x, z, true);
  const size_t k = size_t(plate-2);
  if(k>=around.size() || around[k].grid==nullptr || around[k].hidden)
    return false;
  float lx = 0, lz = 0;
  around[k].toOwn(x, z, lx, lz);
  return around[k].grid->isLand(around[k].grid->at(lx,lz));
  }

void LandMap::toPixelStacked(const View& v, int plate, float x, float z, float& px, float& py) const {
  px = (x-v.x)/v.scale + float(v.w)*0.5f;
  py = float(v.h)*0.5f - ((z-v.z)*StackFlat + float(plate)*spacing*StackUp)/v.scale;
  }

int LandMap::pickStacked(const View& v, float px, float py, float& x, float& z) const {
  x = v.x + (px-float(v.w)*0.5f)*v.scale;
  for(int plate=plates()-1; plate>=0; --plate) {
    z = v.z + ((float(v.h)*0.5f-py)*v.scale - float(plate)*spacing*StackUp)/StackFlat;
    if(plateHas(plate, x, z))
      return plate;
    }
  return -1;
  }

void LandMap::toGround(const View& v, float px, float py, float& x, float& z) const {
  x = v.x + (px-float(v.w)*0.5f)*v.scale;
  z = v.z + (float(v.h)*0.5f-py)*v.scale/(stacked ? StackFlat : 1.f);
  }

bool LandMap::fit(int w, int h, View& out) const {
  float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
  if(!bounds(x0, z0, x1, z1) || w<=0 || h<=0)
    return false;
  // on the screen, in cm: the lowest plate and the highest one
  const float flat = stacked ? StackFlat : 1.f;
  const float top  = stacked ? float(plates()-1)*spacing*StackUp : 0.f;
  const float y0   = z0*flat, y1 = z1*flat+top;
  out.w     = w;
  out.h     = h;
  out.x     = (x0+x1)*0.5f;
  out.z     = (y0+y1)*0.5f/flat;
  out.scale = std::max((x1-x0)/float(w), (y1-y0)/float(std::max(1, h-60)))*1.04f;
  return true;
  }

auto LandMap::what(float x, float z) const -> Spot {
  Spot ret;
  if(own!=nullptr && showOwn) {
    const long i = own->at(x,z);
    ret.own   = own->isLand(i);
    ret.water = !ret.own && own->isWater(i);
    if(ret.own)
      ret.y = own->y[size_t(i)];
    }
  if(removed!=nullptr && showOwn)
    ret.ownRemoved = removed->has(removed->at(x,z));
  if(near!=nullptr) {
    const long i = near->at(x,z);
    ret.near = near->isLand(i) && isFarShown(x, z, true);
    if(ret.near && !ret.own)
      ret.y = near->y[size_t(i)];
    }
  if(far!=nullptr) {
    const long i = far->at(x,z);
    ret.far = far->isLand(i) && isFarShown(x, z, false);
    if(ret.far && !ret.own && !ret.near)
      ret.y = far->y[size_t(i)];
    }
  ret.farRemoved = (ret.far || ret.near) && edit.isFarRemoved(x,z);
  ret.lands      = ret.own ? 1 : 0;
  for(size_t k=0; k<around.size(); ++k) {
    auto& n = around[k];
    if(n.grid==nullptr || n.hidden)
      continue;
    float lx = 0, lz = 0;
    n.toOwn(x, z, lx, lz);
    const long i = n.grid->at(lx,lz);
    if(!n.grid->isLand(i))
      continue;
    ++ret.lands;
    if(ret.neighbour<0 || int(k)==active)
      ret.neighbour = int(k);
    if(ret.y<=NoLand)
      ret.y = n.grid->y[size_t(i)]+n.place.offset[1];
    }
  return ret;
  }

float LandMap::shared() const {
  if(own==nullptr)
    return 0;
  size_t count = 0;
  auto&  g     = *own;
  // every second point each way is enough for a number
  for(int iz=0; iz<g.h; iz+=2)
    for(int ix=0; ix<g.w; ix+=2) {
      if(!g.isLand(long(ix)+long(iz)*long(g.w)))
        continue;
      const float x = g.x0+(float(ix)+0.5f)*g.cell, z = g.z0+(float(iz)+0.5f)*g.cell;
      for(auto& n:around) {
        if(n.grid==nullptr)
          continue;
        float lx = 0, lz = 0;
        n.toOwn(x, z, lx, lz);
        if(n.grid->isLand(n.grid->at(lx,lz))) {
          ++count;
          break;
          }
        }
      }
  return float(double(count)*4.0*double(g.cell)*double(g.cell)/1.0e8);
  }

void LandMap::render(const View& v, uint32_t* out) const {
  if(v.w<=0 || v.h<=0)
    return;
  struct Turn final {
    float c = 1, s = 0;
    };
  std::vector<Turn> turn(around.size());
  for(size_t k=0; k<around.size(); ++k) {
    const float a = around[k].place.yaw*3.14159265f/180.f;
    turn[k] = {std::cos(a), std::sin(a)};
    }
  const float ownSea    = own!=nullptr ? own->sea : NoLand;
  const bool  anyHidden = isAnyHidden();
  const Rgb   noSea(30, 30, 34);

  if(stacked) {
    const int count = plates();
    parallel(v.h, [&](int rowBegin, int rowEnd) {
      for(int py=rowBegin; py<rowEnd; ++py)
        for(int px=0; px<v.w; ++px) {
          float     x = 0, z = 0;
          const int plate = pickStacked(v, float(px)+0.5f, float(py)+0.5f, x, z);
          Rgb       c     = noSea;
          if(plate<0) {
            // the sea of the level as the ground everything stands over
            const float z0 = v.z + (float(v.h)*0.5f-(float(py)+0.5f))*v.scale/StackFlat;
            if(showSea && showOwn && own!=nullptr && own->isWater(own->at(x,z0)))
              c = Sea;
            // the shadow of the plates straight below them
            for(int k=1; k<count; ++k)
              if(plateHas(k, x, z0)) {
                c = c*0.6f;
                break;
                }
            out[size_t(px)+size_t(py)*size_t(v.w)] = c.pack();
            continue;
            }
          if(plate==0) {
            const long i = own->at(x,z);
            c = Rgb(own->color[size_t(i)]).mix(Green, 0.62f)*own->shade(i);
            }
          else if(plate==1) {
            const long i = near->at(x,z);
            c = Rgb(near->color[size_t(i)]).mix(Orange, 0.6f)*near->shade(i);
            }
          else {
            auto& n = around[size_t(plate-2)];
            float lx = 0, lz = 0;
            n.toOwn(x, z, lx, lz);
            const long i = n.grid->at(lx,lz);
            c = Rgb(n.grid->color.empty() ? 0xFF808080u : n.grid->color[size_t(i)]).mix(plate-2==active ? Yellow : Grey, 0.45f)*n.grid->shade(i);
            }
          // marked on each plate: another one has land on the same ground. The barrier is land of a neighbour and
          // counts against the level only
          int others = 0;
          for(int k=0; k<count; ++k)
            if(k!=plate && !(k==1 && plate>=2) && !(plate==1 && k>=2) && plateHas(k, x, z))
              ++others;
          if(others>0 && showStripes && (((px+py)>>2)&1)!=0)
            c = c.mix(plate==0 || plateHas(0, x, z) ? Red : Magenta, 0.75f);
          // the plates above let a little of the level below show through, so it is not lost under them
          if(plate>0 && showOwn && own!=nullptr) {
            const float z0 = v.z + (float(v.h)*0.5f-(float(py)+0.5f))*v.scale/StackFlat;
            const long  i  = own->at(x,z0);
            if(own->isLand(i))
              c = c.mix(Rgb(own->color[size_t(i)]).mix(Green, 0.62f)*own->shade(i), 0.3f);
            }
          out[size_t(px)+size_t(py)*size_t(v.w)] = c.pack();
          }
      });
    // plumb lines from the corners of each land down to the ground of the level
    for(int plate=1; plate<count; ++plate) {
      const Grid* g = plate==1 ? near.get() : around[size_t(plate-2)].grid.get();
      if(g==nullptr || g->land[0]>=g->land[2] || (plate==1 ? !showNear : around[size_t(plate-2)].hidden))
        continue;
      for(int i=0; i<4; ++i) {
        float x = g->land[(i&1)!=0 ? 2 : 0], z = g->land[(i&2)!=0 ? 3 : 1];
        if(plate>=2)
          around[size_t(plate-2)].toLevel(x, z, x, z);
        float ax = 0, ay = 0, bx = 0, by = 0;
        toPixelStacked(v, plate, x, z, ax, ay);
        toPixelStacked(v, 0, x, z, bx, by);
        line(out, v.w, v.h, ax, ay, bx, by, 0xFFC8C8C8u, false);
        }
      }
    return;
    }

  parallel(v.h, [&](int rowBegin, int rowEnd) {
    for(int py=rowBegin; py<rowEnd; ++py) {
      const float z = v.z - (float(py)+0.5f-float(v.h)*0.5f)*v.scale;
      for(int px=0; px<v.w; ++px) {
        const float x = v.x + (float(px)+0.5f-float(v.w)*0.5f)*v.scale;
        Rgb         c = showSea ? Sea : noSea;
        bool        ownLand = false, drawn = false;
        const int   stripe  = ((px+py)>>2)&1;

        long io = -1;
        if(own!=nullptr && showOwn) {
          io      = own->at(x,z);
          ownLand = own->isLand(io);
          }
        if(ownLand) {
          auto&       g = *own;
          const float t = std::clamp((g.y[size_t(io)]-g.sea)/15000.f, 0.f, 1.f);
          c     = Rgb(g.color[size_t(io)]).mix(Green, 0.62f)*(g.shade(io)*(0.8f+0.45f*t));
          drawn = true;
          }
        // what is drawn of a hidden neighbour goes with it: far and near land where only hidden neighbours have land
        bool hiddenHere = false;
        if(anyHidden && !drawn) {
          bool shown = false;
          for(size_t k=0; k<around.size() && !shown; ++k) {
            auto& n = around[k];
            if(n.grid==nullptr)
              continue;
            const float dx = x-n.place.offset[0], dz = z-n.place.offset[2];
            if(!n.grid->isLand(n.grid->at(dx*turn[k].c + dz*turn[k].s, -dx*turn[k].s + dz*turn[k].c)))
              continue;
            if(n.hidden)
              hiddenHere = true; else
              shown = true;
            }
          hiddenHere = hiddenHere && !shown;
          }
        bool farThere = false;
        if(!drawn && near!=nullptr && showNear && !hiddenHere) {
          const long i = near->at(x,z);
          if(near->isLand(i)) {
            auto&       g = *near;
            const float t = std::clamp((g.y[size_t(i)]-ownSea)/15000.f, 0.f, 1.f);
            c        = Rgb(g.color[size_t(i)]).mix(Orange, 0.6f)*(g.shade(i)*(0.85f+0.45f*t));
            drawn    = true;
            farThere = true;
            }
          }
        if(!drawn && far!=nullptr && showFar && !hiddenHere) {
          const long i = far->at(x,z);
          if(far->isLand(i)) {
            auto&       g = *far;
            const float t = std::clamp((g.y[size_t(i)]-ownSea)/15000.f, 0.f, 1.f);
            c        = Rgb(g.color[size_t(i)]).mix(Violet, 0.6f)*(g.shade(i)*(0.85f+0.45f*t));
            drawn    = true;
            farThere = true;
            }
          }
        // the neighbours where they really lie: under what is drawn of them, and under the level
        int lands = ownLand ? 1 : 0;
        if(showAround) {
          for(size_t k=0; k<around.size(); ++k) {
            auto& n = around[k];
            if(n.grid==nullptr || n.hidden)
              continue;
            const float dx = x-n.place.offset[0], dz = z-n.place.offset[2];
            const long  i  = n.grid->at(dx*turn[k].c + dz*turn[k].s, -dx*turn[k].s + dz*turn[k].c);
            if(!n.grid->isLand(i))
              continue;
            ++lands;
            if(!drawn) {
              // the light turns with the land; good enough for a ghost
              c     = (showSea ? Sea : noSea).mix(Grey*n.grid->shade(i), int(k)==active ? 0.85f : 0.6f);
              drawn = true;
              }
            else if(int(k)==active && !ownLand && stripe!=0) {
              c = c.mix(Rgb(255,255,255), 0.12f);
              }
            }
          if(lands>1 && stripe!=0 && showStripes)
            c = c.mix(ownLand ? Red : Magenta, 0.75f);
          }
        if(!drawn && showSea && own!=nullptr && showOwn && own->isWater(io))
          c = Lake;

        if(removed!=nullptr && showOwn && removed->has(removed->at(x,z)) && ((px^py)&2)!=0) {
          if(!drawn) {
            const long i = removed->at(x,z);
            c = Grey*removed->shade(i);
            }
          c = c.mix(Red, 0.6f);
          }
        if(farThere && !edit.far.empty() && edit.isFarRemoved(x,z))
          c = (c*0.45f).mix(Red, ((px^py)&2)!=0 ? 0.6f : 0.25f);
        if(chosen!=nullptr && showOwn && chosen->has(chosen->at(x,z)))
          c = c.mix(Yellow, 0.6f);
        if(!chosenFar.empty() && std::binary_search(chosenFar.begin(), chosenFar.end(), LandEdit::keyAt(x,z)))
          c = c.mix(Yellow, farThere ? 0.6f : 0.25f);
        out[size_t(px)+size_t(py)*size_t(v.w)] = c.pack();
        }
      }
    });

  auto draw = [&](const std::vector<float>& lines, uint32_t color, bool thick) {
    for(size_t i=0; i+3<lines.size(); i+=4) {
      float ax = 0, ay = 0, bx = 0, by = 0;
      v.toPixel(lines[i], lines[i+1], ax, ay);
      v.toPixel(lines[i+2], lines[i+3], bx, by);
      line(out, v.w, v.h, ax, ay, bx, by, color, thick);
      }
    };
  // the wall nobody sees in the game
  if(showWall)
    draw(wall, 0xFF1010F0u, v.scale<400.f);
  if(showWays) {
    draw(ways, 0xFFFFE6B4u, v.scale<150.f);
    if(v.scale<120.f) {
      for(size_t i=0; i+1<points.size(); i+=2) {
        float px = 0, py = 0;
        v.toPixel(points[i], points[i+1], px, py);
        for(int dy=-2; dy<=2; ++dy)
          for(int dx=-2; dx<=2; ++dx) {
            const int x = int(px)+dx, y = int(py)+dy;
            if(x>=0 && y>=0 && x<v.w && y<v.h)
              out[size_t(x)+size_t(y)*size_t(v.w)] = (std::abs(dx)==2 || std::abs(dy)==2) ? 0xFF000000u : 0xFFFFB24Du;
            }
        }
      }
    }
  }
