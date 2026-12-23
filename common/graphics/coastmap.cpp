#include "coastmap.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

using namespace Tempest;

// Only water this large is a sea, in m^2. The seas of Khorinis and Jharkendar have around a million, lakes a few thousand
static constexpr double MinSeaArea = 100000;
static constexpr float  NoGround   = -std::numeric_limits<float>::max();
static constexpr float  NoCeiling  = std::numeric_limits<float>::max();

struct CoastMap::Grid final {
  enum Kind : uint8_t {
    Void, // beyond the edge of the level
    Sea,
    Land,
    };
  std::vector<float>   ground;  // highest ground below the water
  std::vector<float>   ceiling; // closest surface above the water
  std::vector<uint8_t> buried;  // that surface is ground, not the underside of a bridge or a cave
  std::vector<uint8_t> kind;
  };

static bool isSeaMaterial(const zenkit::Material& m) {
  // Water without waves never moves in the renderer
  return m.group==zenkit::MaterialGroup::WATER && m.wave_mode!=zenkit::WaveMode::NONE && m.wave_max_amplitude>0.f;
  }

static float doubleArea(const zenkit::Vec3& a, const zenkit::Vec3& b, const zenkit::Vec3& c) {
  return (b.x-a.x)*(c.z-a.z) - (b.z-a.z)*(c.x-a.x);
  }

// Calls f(cell, y) for each cell center the triangle covers, seen from above
template<class F>
static void eachCell(const CoastMap& map, const zenkit::Vec3& a, const zenkit::Vec3& b, const zenkit::Vec3& c, F f) {
  const float area = doubleArea(a,b,c);
  if(std::abs(area)<1.f)
    return;
  const float inv = 1.f/map.cellSize;
  const float ax = (a.x-map.origin.x)*inv-0.5f, az = (a.z-map.origin.y)*inv-0.5f;
  const float bx = (b.x-map.origin.x)*inv-0.5f, bz = (b.z-map.origin.y)*inv-0.5f;
  const float cx = (c.x-map.origin.x)*inv-0.5f, cz = (c.z-map.origin.y)*inv-0.5f;
  const int   x0 = std::max(0,       int(std::ceil (std::min({ax,bx,cx}))));
  const int   x1 = std::min(map.w-1, int(std::floor(std::max({ax,bx,cx}))));
  const int   z0 = std::max(0,       int(std::ceil (std::min({az,bz,cz}))));
  const int   z1 = std::min(map.h-1, int(std::floor(std::max({az,bz,cz}))));
  const float d  = 1.f/((bx-ax)*(cz-az) - (bz-az)*(cx-ax));
  for(int z=z0; z<=z1; ++z)
    for(int x=x0; x<=x1; ++x) {
      const float px = float(x)-ax, pz = float(z)-az;
      const float v  = (px*(cz-az) - pz*(cx-ax))*d;
      const float u  = (pz*(bx-ax) - px*(bz-az))*d;
      if(v<-1e-4f || u<-1e-4f || u+v>1.0001f)
        continue;
      f(size_t(z*map.w+x), a.y + (b.y-a.y)*v + (c.y-a.y)*u);
      }
  }

// Long waves in shallow water move at sqrt(g*h). Deeper than a few meters these are no longer long
static float waveSpeed(float depth) {
  return std::sqrt(981.f*std::clamp(depth, 20.f, 500.f));
  }

CoastMap::CoastMap(const zenkit::Mesh& mesh) {
  if(!findSea(mesh))
    return;
  Grid g;
  rasterize(mesh, g);
  dropSmallIslands(g);
  std::vector<float> time;
  travelTime(g, time);
  pack(g, time);
  }

bool CoastMap::findSea(const zenkit::Mesh& mesh) {
  struct Level {
    double area = 0;
    double y    = 0;
    Vec2   min  = { std::numeric_limits<float>::max(),  std::numeric_limits<float>::max()};
    Vec2   max  = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
    };
  std::map<int,Level> levels;

  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;
  for(size_t i=0; i<mat.size(); ++i) {
    if(!isSeaMaterial(mesh.materials[mat[i]]))
      continue;
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    if(std::max({a.y,b.y,c.y})-std::min({a.y,b.y,c.y})>10.f)
      continue;
    const double area = 0.5e-4*std::abs(doubleArea(a,b,c));
    auto& l = levels[int(std::lround(a.y/50.f))];
    l.area += area;
    l.y    += area*double(a.y);
    for(auto* p:{&a,&b,&c}) {
      l.min = Vec2(std::min(l.min.x,p->x), std::min(l.min.y,p->z));
      l.max = Vec2(std::max(l.max.x,p->x), std::max(l.max.y,p->z));
      }
    }

  const Level* sea = nullptr;
  for(auto& [id,l]:levels)
    if(l.area>=MinSeaArea && (sea==nullptr || l.area>sea->area))
      sea = &l;
  if(sea==nullptr)
    return false;

  level = float(sea->y/sea->area);
  const Vec2 size = sea->max-sea->min;
  cellSize = std::max(200.f, std::max(size.x,size.y)/1000.f);
  // A border around the water, so the land behind it is known
  origin   = sea->min - Vec2(cellSize*4.f, cellSize*4.f);
  w        = int(std::ceil(size.x/cellSize))+8;
  h        = int(std::ceil(size.y/cellSize))+8;
  return true;
  }

void CoastMap::rasterize(const zenkit::Mesh& mesh, Grid& g) const {
  const size_t count = size_t(w)*size_t(h);
  g.ground .assign(count, NoGround);
  g.ceiling.assign(count, NoCeiling);
  g.buried .assign(count, 0);
  g.kind   .assign(count, Grid::Void);

  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;
  for(size_t i=0; i<mat.size(); ++i) {
    const auto& m = mesh.materials[mat[i]];
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    if(m.group==zenkit::MaterialGroup::WATER) {
      if(isSeaMaterial(m) && std::abs(a.y-level)<50.f)
        eachCell(*this,a,b,c,[&](size_t id, float) { g.kind[id] = Grid::Sea; });
      continue;
      }
    if(m.disable_collision)
      continue;
    const bool faceUp = doubleArea(a,b,c)>0.f;
    eachCell(*this,a,b,c,[&](size_t id, float y) {
      if(y<=level) {
        if(faceUp)
          g.ground[id] = std::max(g.ground[id], y);
        }
      else if(y<g.ceiling[id]) {
        g.ceiling[id] = y;
        g.buried [id] = faceUp ? 1 : 0;
        }
      });
    }

  for(size_t i=0; i<count; ++i)
    if(g.buried[i]!=0)
      g.kind[i] = Grid::Land;
  }

// Waves pass rocks and posts, they do not run toward them from all sides
void CoastMap::dropSmallIslands(Grid& g) const {
  const size_t         minCells = size_t(150.f*1e4f/(cellSize*cellSize));
  std::vector<uint8_t> seen(g.kind.size(), 0);
  std::vector<int>     island;
  for(int start=0; start<w*h; ++start) {
    if(g.kind[size_t(start)]!=Grid::Land || seen[size_t(start)]!=0)
      continue;
    island.assign(1,start);
    seen[size_t(start)] = 1;
    bool atEdge = false;
    for(size_t i=0; i<island.size(); ++i) {
      const int x = island[i]%w, z = island[i]/w;
      if(x==0 || z==0 || x==w-1 || z==h-1) {
        atEdge = true;
        continue;
        }
      for(int next:{island[i]-1, island[i]+1, island[i]-w, island[i]+w}) {
        if(g.kind[size_t(next)]!=Grid::Land || seen[size_t(next)]!=0)
          continue;
        seen[size_t(next)] = 1;
        island.push_back(next);
        }
      }
    if(atEdge || island.size()>=minCells)
      continue;
    for(int i:island) {
      g.kind[size_t(i)] = Grid::Sea;
      if(g.ground[size_t(i)]==NoGround)
        g.ground[size_t(i)] = level-100.f;
      }
    }
  }

// Time a wave needs from each point to the shore: |grad T| = 1/speed with T=0 on the waterline, solved by fast sweeping.
// Zhao, "A fast sweeping method for Eikonal equations", Math. Comp. 74 (2005), 603-627, doi:10.1090/S0025-5718-04-01678-3
void CoastMap::travelTime(const Grid& g, std::vector<float>& time) const {
  static constexpr float Far = 1000.f;
  const size_t count = size_t(w)*size_t(h);

  // Slowness in seconds per cell. Land counts too, with the time running below zero there
  std::vector<float> slow(count);
  for(size_t i=0; i<count; ++i)
    slow[i] = cellSize/waveSpeed(g.kind[i]==Grid::Land ? 0.f : level-g.ground[i]);

  time.assign(count,Far);
  std::vector<uint8_t> fixed(count,0);
  for(int z=1; z+1<h; ++z)
    for(int x=1; x+1<w; ++x) {
      const size_t i    = size_t(z*w+x);
      const bool   land = g.kind[i]==Grid::Land;
      for(size_t n:{i-1, i+1, i-size_t(w), i+size_t(w)}) {
        if((g.kind[n]==Grid::Land)==land)
          continue;
        // Share of the way from the cell to its neighbor at which the ground crosses the water level
        auto height = [&](size_t id) {
          return g.kind[id]==Grid::Land ? std::max(g.ceiling[id]-level,1.f) : std::max(level-g.ground[id],1.f);
          };
        const float a = std::min(height(i),1000.f), b = std::min(height(n),1000.f);
        time [i] = std::min(time[i], slow[i]*a/(a+b));
        fixed[i] = 1;
        }
      }

  for(int pass=0; pass<8; ++pass) {
    const bool fx = (pass&1)!=0, fz = (pass&2)!=0;
    for(int iz=1; iz+1<h; ++iz)
      for(int ix=1; ix+1<w; ++ix) {
        const size_t i = size_t((fz ? h-1-iz : iz)*w + (fx ? w-1-ix : ix));
        if(fixed[i]!=0)
          continue;
        const float a = std::min(time[i-1],         time[i+1]);
        const float b = std::min(time[i-size_t(w)], time[i+size_t(w)]);
        const float s = slow[i];
        const float d = std::abs(a-b);
        const float t = d>=s ? std::min(a,b)+s : 0.5f*(a+b+std::sqrt(2.f*s*s-d*d));
        time[i] = std::min(time[i],t);
        }
    }

  for(size_t i=0; i<count; ++i) {
    time[i] = std::min(time[i],50.f);
    if(g.kind[i]==Grid::Land)
      time[i] = -std::min(time[i],7.f);
    }
  // The outermost cells are never solved
  for(int x=0; x<w; ++x) {
    time[size_t(x)]         = time[size_t(w+x)];
    time[size_t((h-1)*w+x)] = time[size_t((h-2)*w+x)];
    }
  for(int z=0; z<h; ++z) {
    time[size_t(z*w)]     = time[size_t(z*w+1)];
    time[size_t(z*w+w-1)] = time[size_t(z*w+w-2)];
    }
  }

// Box blur, the edge repeats beyond the grid
void CoastMap::blur(std::vector<float>& v, int radius) const {
  std::vector<float> line(size_t(std::max(w,h)));
  auto pass = [&](size_t first, size_t step, int size) {
    for(int i=0; i<size; ++i)
      line[size_t(i)] = v[first+size_t(i)*step];
    auto at = [&](int i) { return double(line[size_t(std::clamp(i,0,size-1))]); };
    double sum = 0;
    for(int i=-radius; i<=radius; ++i)
      sum += at(i);
    for(int i=0; i<size; ++i) {
      v[first+size_t(i)*step] = float(sum/double(2*radius+1));
      sum += at(i+radius+1)-at(i-radius);
      }
    };
  for(int z=0; z<h; ++z)
    pass(size_t(z*w),1,w);
  for(int x=0; x<w; ++x)
    pass(size_t(x),size_t(w),h);
  }

void CoastMap::pack(const Grid& g, const std::vector<float>& rawTime) {
  const size_t count = size_t(w)*size_t(h);
  auto time = rawTime;
  blur(time,1);
  blur(time,1);

  std::vector<float> dirX(count,0.f), dirZ(count,0.f), depth(count), open(count);
  for(int z=1; z+1<h; ++z)
    for(int x=1; x+1<w; ++x) {
      const size_t i  = size_t(z*w+x);
      const float  gx = time[i+1]-time[i-1], gz = time[i+size_t(w)]-time[i-size_t(w)];
      const float  l  = std::sqrt(gx*gx+gz*gz);
      if(l<1e-5f)
        continue;
      dirX[i] = -gx/l;
      dirZ[i] = -gz/l;
      }
  blur(dirX,2);
  blur(dirX,2);
  blur(dirZ,2);
  blur(dirZ,2);

  for(size_t i=0; i<count; ++i) {
    depth[i] = g.kind[i]==Grid::Land ? level-g.ceiling[i] : level-g.ground[i];
    depth[i] = std::clamp(depth[i], -100.f, 2000.f);
    open [i] = g.kind[i]==Grid::Land ? 0.f : 1.f;
    }
  blur(depth,1);
  blur(open,int(8000.f/cellSize));

  auto quant = [](float v, float max) { return std::lround(std::clamp(v,0.f,max)); };
  texels.resize(count);
  for(size_t i=0; i<count; ++i) {
    // Half of a straight coast is open
    const float o = std::clamp((open[i]-0.15f)/0.3f, 0.f, 1.f);
    auto& t = texels[i];
    t.travelTime = uint16_t(quant((time[i]-MinTime)*1000.f, 65535.f));
    t.depth      = uint16_t(quant((depth[i]-MinDepth)*10.f, 65535.f));
    t.dirX       = int8_t(std::lround(dirX[i]*127.f));
    t.dirZ       = int8_t(std::lround(dirZ[i]*127.f));
    t.open       = uint8_t(quant(o*o*(3.f-2.f*o)*255.f, 255.f));
    t.sea        = 255;
    }
  }

CoastMap::Sample CoastMap::sample(float x, float z) const {
  Sample ret;
  const float px = (x-origin.x)/cellSize-0.5f, pz = (z-origin.y)/cellSize-0.5f;
  if(isEmpty() || !(px>=0.f && pz>=0.f && px<float(w-1) && pz<float(h-1)))
    return ret;
  const int   ix = int(px), iz = int(pz);
  const float fx = px-float(ix), fz = pz-float(iz);
  for(int i=0; i<4; ++i) {
    const auto& t = texels[size_t((iz+(i>>1))*w + ix+(i&1))];
    const float k = ((i&1)!=0 ? fx : 1.f-fx) * ((i>>1)!=0 ? fz : 1.f-fz);
    ret.travelTime += k*(float(t.travelTime)*0.001f+MinTime);
    ret.depth      += k*(float(t.depth)*0.1f+MinDepth);
    ret.dir        += Vec2(float(t.dirX),float(t.dirZ))*(k/127.f);
    ret.open       += k*float(t.open)/255.f;
    ret.sea        += k*float(t.sea)/255.f;
    }
  return ret;
  }
