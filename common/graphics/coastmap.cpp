#include "coastmap.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

using namespace Tempest;

// Only water this large is a sea, in m^2. The seas of Khorinis and Jharkendar have around a million, lakes a few thousand
static constexpr double MinSeaArea = 100000;
// So much of the rim of the water, in cm, has to end in nothing for the sea to go on beyond the level
static constexpr float  MinOpenRim = 50000;
// Height range of a swell modelled into the mesh of a still sea, in steps of 50 cm
static constexpr int    SwellBand  = 20;
// of a sloping sea: what each half meter of its height holds at least, m^2, and how much it slopes at least, cm
static constexpr double MinSlopeArea = 10000;
static constexpr float  MinSlope     = 300;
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

  // No wave gets through: land, and what lies under a rock or a bridge without being water
  bool isBlocked(size_t i) const { return kind[i]==Land || (kind[i]==Void && ceiling[i]!=NoCeiling); }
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

static float smoothstep(float a, float b, float v) {
  const float t = std::clamp((v-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

CoastMap::CoastMap(const zenkit::Mesh& mesh) {
  // The islands of some mods stand in water that never moves. It gets no coast, but an open sea all the same
  const bool waves = findSea(mesh, true);
  if(!waves && !findSea(mesh, false))
    return;
  Grid g;
  rasterize(mesh, g, waves);
  Vec3 open;
  const bool edge = findEdge(g, &open);
  // the dry land of a sloping sea is judged against its foot
  const float mid = level;
  if(tilt>0.f)
    level = lowest;
  atEdge = edge && !floodsLand(mesh);
  level = mid;
  if(edge && !atEdge)
    side = open;
  if(!waves)
    return;
  if(tilt>0.f) {
    packOpen();
    return;
    }
  dropSmallIslands(g);
  std::vector<float> time, exposed, lit, arrive;
  travelTime(g, time);
  findSwell(g, time);
  exposure(g, exposed, lit);
  arrival(g, time, lit, arrive);
  pack(g, time, exposed, arrive);
  }

static bool isWater(const zenkit::Material& m, bool waves) {
  return waves ? isSeaMaterial(m) : m.group==zenkit::MaterialGroup::WATER;
  }

bool CoastMap::findSea(const zenkit::Mesh& mesh, bool waves) {
  struct Level {
    double area = 0;
    double y    = 0;
    double wave = 0;
    Vec2   min  = { std::numeric_limits<float>::max(),  std::numeric_limits<float>::max()};
    Vec2   max  = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
    };
  std::map<int,Level> levels, slopes;

  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;
  for(size_t i=0; i<mat.size(); ++i) {
    if(!isWater(mesh.materials[mat[i]], waves))
      continue;
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    const bool flat = std::max({a.y,b.y,c.y})-std::min({a.y,b.y,c.y})<=10.f;
    // Such a sea may have its swell modelled into the mesh: level enough is all that is asked, no waterfalls
    if(!waves) {
      const float nx = (b.y-a.y)*(c.z-a.z) - (b.z-a.z)*(c.y-a.y);
      const float nz = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
      const float ny = std::abs(doubleArea(a,b,c));
      if(ny*ny<4.f*(nx*nx+nz*nz))
        continue;
      }
    const double area = 0.5e-4*std::abs(doubleArea(a,b,c));
    const float y = waves && flat ? a.y : (a.y+b.y+c.y)/3.f;
    auto add = [&](Level& l) {
      l.area += area;
      l.y    += area*double(y);
      l.wave += area*double(mesh.materials[mat[i]].wave_max_amplitude);
      for(auto* p:{&a,&b,&c}) {
        l.min = Vec2(std::min(l.min.x,p->x), std::min(l.min.y,p->z));
        l.max = Vec2(std::max(l.max.x,p->x), std::max(l.max.y,p->z));
        }
      };
    if(!waves || flat)
      add(levels[int(std::lround(y/50.f))]);
    // gentle enough for a sheet of a sloping sea, no waterfall
    const float ex = std::max({a.x,b.x,c.x})-std::min({a.x,b.x,c.x});
    const float ez = std::max({a.z,b.z,c.z})-std::min({a.z,b.z,c.z});
    if(waves && std::max({a.y,b.y,c.y})-std::min({a.y,b.y,c.y})<=0.02f*std::max(ex,ez))
      add(slopes[int(std::lround(y/50.f))]);
    }

  // Heights of a modelled swell count as one sea
  const int band = waves ? 0 : SwellBand;
  Level     all;
  const Level* sea = nullptr;
  Level        best;
  for(auto& [first,unused]:levels) {
    all = Level();
    int last = first;
    for(auto it=levels.find(first); it!=levels.end() && it->first<=first+band; ++it) {
      auto& l = it->second;
      all.area += l.area;
      all.y    += l.y;
      all.wave += l.wave;
      all.min   = Vec2(std::min(all.min.x,l.min.x), std::min(all.min.y,l.min.y));
      all.max   = Vec2(std::max(all.max.x,l.max.x), std::max(all.max.y,l.max.y));
      last      = it->first;
      }
    if(all.area>=MinSeaArea && (sea==nullptr || all.area>best.area)) {
      best   = all;
      sea    = &best;
      lowest = float(first)*50.f;
      swell  = float(last-first)*50.f;
      }
    }
  if(sea==nullptr)
    return false;

  // Water with waves may lie on a slope, as the bay of a desert of Odyssee, 6 m over 2 km: then it is one sea, not the
  // flattest part of it, or the rest stands still behind a ruled line. Every half meter of the slope holds some of it
  int from = int(std::lround(lowest/50.f)), to = from;
  if(waves) {
    auto holds = [&](int i) { auto it = slopes.find(i); return it!=slopes.end() && it->second.area>=MinSlopeArea; };
    while(holds(from-1))
      --from;
    while(holds(to+1))
      ++to;
    if(float(to-from)*50.f>=MinSlope) {
      best = Level();
      for(int i=from; i<=to; ++i) {
        auto& l = slopes[i];
        best.area += l.area;
        best.y    += l.y;
        best.wave += l.wave;
        best.min   = Vec2(std::min(best.min.x,l.min.x), std::min(best.min.y,l.min.y));
        best.max   = Vec2(std::max(best.max.x,l.max.x), std::max(best.max.y,l.max.y));
        }
      tilt = float(to-from)*25.f;
      }
    }

  level     = float(sea->y/sea->area);
  amplitude = float(sea->wave/sea->area);
  if(waves)
    lowest = level;
  if(tilt>0.f) {
    level  = float(from+to)*25.f;
    lowest = float(from)*50.f;
    swell  = 2.f*tilt;
    }
  // the map reaches over the still sheets above the sea as well (rasterize)
  Level whole = *sea;
  for(size_t i=0; i<mat.size(); ++i) {
    if(mesh.materials[mat[i]].group!=zenkit::MaterialGroup::WATER)
      continue;
    for(int k=0; k<3; ++k) {
      const auto& p = mesh.vertices[idx[i*3+size_t(k)]];
      if(p.y-level>50.f && p.y-level<100.f) {
        whole.min = Vec2(std::min(whole.min.x,p.x), std::min(whole.min.y,p.z));
        whole.max = Vec2(std::max(whole.max.x,p.x), std::max(whole.max.y,p.z));
        }
      }
    }
  const Vec2 size = whole.max-whole.min;
  cellSize = std::max(200.f, std::max(size.x,size.y)/1000.f);
  // A border around the water, so the land behind it is known
  origin   = whole.min - Vec2(cellSize*4.f, cellSize*4.f);
  w        = int(std::ceil(size.x/cellSize))+8;
  h        = int(std::ceil(size.y/cellSize))+8;
  return true;
  }

void CoastMap::rasterize(const zenkit::Mesh& mesh, Grid& g, bool waves) const {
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
      // A mod may lay a second sheet of its sea a little higher, of water that never moves: Odyssee's off Jharkendar lies
      // 72 cm up, a hundred hectares. Without a place in the map it stands in the sea as a smooth slab with a ruled edge
      const float up = a.y-level;
      if((isWater(m,waves) && std::abs(up)<50.f+swell) || (up>50.f && up<100.f+swell))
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

// Water with nothing beside it, neither water nor land, is where the level was cut off
bool CoastMap::findEdge(const Grid& g, Vec3* openSide) const {
  int  rim = 0;
  Vec2 out, at;
  for(int z=1; z+1<h; ++z)
    for(int x=1; x+1<w; ++x) {
      const size_t i = size_t(z*w+x);
      if(g.kind[i]!=Grid::Sea)
        continue;
      for(size_t n:{i-1, i+1, i-size_t(w), i+size_t(w)})
        if(g.kind[n]==Grid::Void && g.ceiling[n]==NoCeiling) {
          ++rim;
          at  += Vec2(float(x),float(z));
          out += Vec2(float(int(n%size_t(w))-x), float(int(n/size_t(w))-z));
          break;
          }
      }
  const float len = std::sqrt(out.x*out.x + out.y*out.y);
  if(openSide!=nullptr && rim>0 && len>0.f) {
    const Vec2 dir  = out*(1.f/len);
    const Vec2 mean = origin + (at*(1.f/float(rim)) + Vec2(0.5f,0.5f))*cellSize;
    // half a kilometer back from the middle of the rim
    *openSide = Vec3(dir.x, dir.y, mean.x*dir.x + mean.y*dir.y - 50000.f);
    }
  return float(rim)*cellSize>=MinOpenRim;
  }

void CoastMap::packOpen() {
  // the same all over (openCoast in open_sea.frag); two cells a side tell coastAt of the slope
  w = h    = 2;
  cellSize = 2e8f;
  origin   = Vec2(-cellSize, -cellSize);
  Texel t;
  t.travelTime = uint16_t((50.f-MinTime)*1000.f);
  t.depth      = uint16_t((2000.f-MinDepth)*10.f);
  t.open       = 255;
  t.sea        = 255;
  texels.assign(4, t);
  }

// A level of an island has its low ground under its water, or open toward it. A desert or an inland valley with a lake
// that reaches the rim of the mesh has wide ground below the level of that lake, shut in by land: an open sea would fill
// it. On a raster of 5 m: the ground below the level without water over it, with land in 7 of 8 directions within 1 km,
// against the water. Measured over the installed worlds: a desert of Odyssee 1.8, all others at most 0.12
bool CoastMap::floodsLand(const zenkit::Mesh& mesh) const {
  constexpr float C     = 500.f;
  constexpr int   reach = 200;
  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;
  Vec2 lo = { std::numeric_limits<float>::max(),  std::numeric_limits<float>::max()};
  Vec2 hi = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
  for(auto id:idx) {
    const auto& v = mesh.vertices[id];
    lo = Vec2(std::min(lo.x,v.x), std::min(lo.y,v.z));
    hi = Vec2(std::max(hi.x,v.x), std::max(hi.y,v.z));
    }
  const int gw = std::min(4000, int((hi.x-lo.x)/C)+3), gh = std::min(4000, int((hi.y-lo.y)/C)+3);
  std::vector<float>   ground(size_t(gw)*size_t(gh), -1e9f);
  std::vector<uint8_t> water (size_t(gw)*size_t(gh), 0);
  for(size_t i=0; i<mat.size(); ++i) {
    const auto& m = mesh.materials[mat[i]];
    const bool  isWaterFace = m.group==zenkit::MaterialGroup::WATER;
    // invisible walls around a level are no ground
    if(!isWaterFace && (m.disable_collision || m.texture.find("FULLALPHA")!=std::string::npos))
      continue;
    float p[3][3];
    for(int k=0; k<3; ++k) {
      const auto& v = mesh.vertices[idx[i*3+size_t(k)]];
      p[k][0] = (v.x-lo.x)/C+1.f;
      p[k][1] = v.y;
      p[k][2] = (v.z-lo.y)/C+1.f;
      }
    const float d = (p[1][0]-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(p[1][2]-p[0][2]);
    if(std::fabs(d)<1e-6f)
      continue;
    const int x0 = std::max(0,    int(std::ceil (std::min({p[0][0],p[1][0],p[2][0]}))));
    const int x1 = std::min(gw-1, int(std::floor(std::max({p[0][0],p[1][0],p[2][0]}))));
    const int z0 = std::max(0,    int(std::ceil (std::min({p[0][2],p[1][2],p[2][2]}))));
    const int z1 = std::min(gh-1, int(std::floor(std::max({p[0][2],p[1][2],p[2][2]}))));
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x) {
        const float u  = ((float(x)-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(float(z)-p[0][2]))/d;
        const float vv = ((p[1][0]-p[0][0])*(float(z)-p[0][2]) - (float(x)-p[0][0])*(p[1][2]-p[0][2]))/d;
        if(u<-0.001f || vv<-0.001f || u+vv>1.001f)
          continue;
        const float  y  = p[0][1] + u*(p[1][1]-p[0][1]) + vv*(p[2][1]-p[0][1]);
        const size_t at = size_t(x) + size_t(z)*size_t(gw);
        if(!isWaterFace)
          ground[at] = std::max(ground[at],y);
        else if(std::fabs(y-level)<100.f)
          water[at] = 1;
        }
    }

  static const int dirs[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,-1},{1,-1},{-1,1}};
  std::vector<uint8_t> sides(ground.size(),0);
  std::vector<int>     away (ground.size(),0);
  for(auto& dir:dirs)
    for(int k=0; k<gh; ++k) {
      const int z = dir[1]>0 ? gh-1-k : k;
      for(int i=0; i<gw; ++i) {
        const int    x  = dir[0]>0 ? gw-1-i : i;
        const size_t at = size_t(x)+size_t(z)*size_t(gw);
        const int    nx = x+dir[0], nz = z+dir[1];
        if(nx<0 || nz<0 || nx>=gw || nz>=gh) {
          away[at] = reach+1;
          continue;
          }
        const size_t n = size_t(nx)+size_t(nz)*size_t(gw);
        away[at] = ground[n]>level+30.f ? 1 : std::min(away[n]+1, reach+1);
        if(away[at]<=reach)
          ++sides[at];
        }
      }
  size_t wet = 0, shut = 0;
  for(size_t i=0; i<ground.size(); ++i) {
    if(water[i]!=0) {
      if(ground[i]<=level+30.f)
        ++wet;
      }
    else if(ground[i]>-1e8f && ground[i]<level-150.f && sides[i]>=7)
      ++shut;
    }
  // 5 ha of it at least: a few hollows by a small sea are no reason
  return shut>2000 && shut*2>wet;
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

// The swell comes in from the open sea and runs to the land: from where the water lies to where the largest piece of
// land does. A sea all around its island has no such side, there the swell keeps the direction of the wind
void CoastMap::findSwell(const Grid& g, const std::vector<float>& time) {
  std::vector<uint8_t> seen(g.kind.size(), 0);
  std::vector<int>     land, largest;
  for(int start=0; start<w*h; ++start) {
    if(g.kind[size_t(start)]!=Grid::Land || seen[size_t(start)]!=0)
      continue;
    land.assign(1,start);
    seen[size_t(start)] = 1;
    for(size_t i=0; i<land.size(); ++i) {
      const int x = land[i]%w, z = land[i]/w;
      if(x==0 || z==0 || x==w-1 || z==h-1)
        continue;
      for(int next:{land[i]-1, land[i]+1, land[i]-w, land[i]+w}) {
        if(g.kind[size_t(next)]!=Grid::Land || seen[size_t(next)]!=0)
          continue;
        seen[size_t(next)] = 1;
        land.push_back(next);
        }
      }
    if(land.size()>largest.size())
      largest.swap(land);
    }
  if(largest.empty())
    return;

  double lx = 0, lz = 0;
  for(int i:largest) {
    lx += double(i%w);
    lz += double(i/w);
    }
  lx /= double(largest.size());
  lz /= double(largest.size());

  // Water far from any shore counts for more than a bay
  double sx = 0, sz = 0, sum = 0;
  for(size_t i=0; i<g.kind.size(); ++i) {
    if(g.kind[i]!=Grid::Sea)
      continue;
    const double k = double(std::clamp(time[i], 0.f, 20.f));
    sx  += k*double(int(i)%w);
    sz  += k*double(int(i)/w);
    sum += k;
    }
  if(sum<=0)
    return;
  const Vec2  d = Vec2(float(lx-sx/sum), float(lz-sz/sum));
  const float l = d.length();
  if(l<0.08f*std::sqrt(float(w)*float(w) + float(h)*float(h)))
    return;
  swellDir = d/l;
  }

// How much of the swell gets to each place: all of it where the way to the open sea is clear, none right behind land.
// The swell does not come from one direction only, so a shadow fills up behind an island, and over a long stretch of
// water the wind raises new waves. exposed: 0..1; lit: 1 where the way straight against the swell is clear
void CoastMap::exposure(const Grid& g, std::vector<float>& exposed, std::vector<float>& lit) const {
  const size_t count = size_t(w)*size_t(h);
  exposed.assign(count, 0.f);
  lit    .assign(count, 0.f);

  std::vector<float> s(count);
  auto sweep = [&](float turn, float regrow) {
    const float co = std::cos(turn), si = std::sin(turn);
    const Vec2  u  = {swellDir.x*co - swellDir.y*si, swellDir.x*si + swellDir.y*co};
    const bool  alongX = std::abs(u.x)>=std::abs(u.y);
    const float major  = alongX ? u.x : u.y;
    const float slope  = (alongX ? u.y : u.x)/std::abs(major);
    const float gain   = regrow*std::sqrt(1.f+slope*slope)*cellSize;
    const int   n      = alongX ? w : h, m = alongX ? h : w;
    for(int a=0; a<n; ++a) {
      const int line = major>0.f ? a : n-1-a;
      const int prev = major>0.f ? line-1 : line+1;
      for(int b=0; b<m; ++b) {
        const size_t id = alongX ? size_t(b*w+line) : size_t(line*w+b);
        if(g.isBlocked(id)) {
          s[id] = 0.f;
          continue;
          }
        float up = 1.f;
        if(a>0) {
          // the cell the swell came through, one line back
          const float fb = float(b)-slope;
          const int   b0 = int(std::floor(fb));
          const float f  = fb-float(b0);
          auto at = [&](int i) {
            if(i<0 || i>=m)
              return 1.f;
            return s[alongX ? size_t(i*w+prev) : size_t(prev*w+i)];
            };
          up = at(b0)*(1.f-f) + at(b0+1)*f;
          }
        s[id] = std::min(1.f, up+gain);
        }
      }
    };

  sweep(0.f, 0.f);
  lit = s;
  // Full again after a kilometer and a half of open water
  static const float turn[5] = {0.f, -0.26f, 0.26f, -0.52f, 0.52f}, share[5] = {0.30f, 0.22f, 0.22f, 0.13f, 0.13f};
  for(int i=0; i<5; ++i) {
    sweep(turn[i], 1.f/150000.f);
    for(size_t r=0; r<count; ++r)
      exposed[r] += share[i]*s[r];
    }
  }

// When a wave that comes in from the open sea gets to each place: |grad T| = 1/speed again, but started as a straight
// front on the side of the map the swell comes from. Land lets nothing through, so the front bends around islands and
// headlands and closes behind them (first arrival), and turns to the shore where shallow water slows it down
void CoastMap::arrival(const Grid& g, const std::vector<float>& time, const std::vector<float>& lit, std::vector<float>& arrive) const {
  static constexpr float Far = 1e9f;
  const size_t count = size_t(w)*size_t(h);
  const float  deep  = waveSpeed(1e6f);

  std::vector<float>   slow(count);
  std::vector<uint8_t> blocked(count), fixed(count,0);
  for(size_t i=0; i<count; ++i) {
    blocked[i] = g.isBlocked(i) ? 1 : 0;
    slow[i]    = cellSize/waveSpeed(blocked[i]!=0 ? 0.f : level-g.ground[i]);
    }

  arrive.assign(count,Far);
  auto plane = [&](int x, int z) {
    return (float(x)*swellDir.x + float(z)*swellDir.y)*cellSize/deep;
    };
  size_t seeds = 0;
  for(int z=0; z<h; ++z)
    for(int x=0; x<w; ++x) {
      const size_t i = size_t(z*w+x);
      if(blocked[i]!=0)
        continue;
      const float ux = float(x)-2.f*swellDir.x, uz = float(z)-2.f*swellDir.y;
      if(ux>=0.f && uz>=0.f && ux<=float(w-1) && uz<=float(h-1))
        continue;
      arrive[i] = plane(x,z);
      fixed [i] = 1;
      ++seeds;
      }
  if(seeds==0) {
    // Land all along that side: the front starts in the middle of the sea
    float far = 0;
    for(size_t i=0; i<count; ++i)
      if(blocked[i]==0)
        far = std::max(far,time[i]);
    for(int z=0; z<h; ++z)
      for(int x=0; x<w; ++x) {
        const size_t i = size_t(z*w+x);
        if(blocked[i]!=0 || lit[i]<0.999f || time[i]<0.5f*far)
          continue;
        arrive[i] = plane(x,z);
        fixed [i] = 1;
        }
    }
  float first = Far;
  for(size_t i=0; i<count; ++i)
    first = std::min(first,arrive[i]);
  if(first==Far) {
    arrive.assign(count,0.f);
    return;
    }
  for(size_t i=0; i<count; ++i)
    if(fixed[i]!=0)
      arrive[i] -= first;

  // Around a headland the front needs more than one round of sweeps
  auto solve = [&](bool land, int rounds) {
    bool changed = false;
    for(int pass=0; pass<rounds*4; ++pass) {
      const bool fx = (pass&1)!=0, fz = (pass&2)!=0;
      if((pass&3)==0)
        changed = false;
      for(int iz=1; iz+1<h; ++iz)
        for(int ix=1; ix+1<w; ++ix) {
          const size_t i = size_t((fz ? h-1-iz : iz)*w + (fx ? w-1-ix : ix));
          if(fixed[i]!=0 || (blocked[i]!=0)!=land)
            continue;
          const float a = std::min(arrive[i-1],         arrive[i+1]);
          const float b = std::min(arrive[i-size_t(w)], arrive[i+size_t(w)]);
          if(std::min(a,b)>=Far)
            continue;
          const float s = slow[i];
          const float d = std::abs(a-b);
          const float t = d>=s ? std::min(a,b)+s : 0.5f*(a+b+std::sqrt(2.f*s*s-d*d));
          if(t<arrive[i]-1e-4f) {
            arrive[i] = t;
            changed   = true;
            }
          }
      if(!changed && (pass&3)==3)
        break;
      }
    };
  // Land is no way for a wave: it comes last and only takes its times from the sea, for the water that runs up a beach
  solve(false, 24);

  float last = 0;
  for(size_t i=0; i<count; ++i)
    if(arrive[i]<Far)
      last = std::max(last,arrive[i]);
  // Water at the height of the sea that no wave from outside gets to, a pool behind a bar: there the waves run to the
  // nearest shore, as on every sea before the swell had a direction
  for(size_t i=0; i<count; ++i)
    if(blocked[i]==0 && arrive[i]>=Far) {
      arrive[i] = last + 60.f - time[i];
      fixed [i] = 1;
      }
  solve(true, 4);
  for(size_t i=0; i<count; ++i)
    arrive[i] = std::min(arrive[i],last+70.f);
  for(int x=0; x<w; ++x) {
    arrive[size_t(x)]         = arrive[size_t(w+x)];
    arrive[size_t((h-1)*w+x)] = arrive[size_t((h-2)*w+x)];
    }
  for(int z=0; z<h; ++z) {
    arrive[size_t(z*w)]     = arrive[size_t(z*w+1)];
    arrive[size_t(z*w+w-1)] = arrive[size_t(z*w+w-2)];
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

void CoastMap::pack(const Grid& g, const std::vector<float>& rawTime, const std::vector<float>& exposed, const std::vector<float>& rawArrive) {
  const size_t count = size_t(w)*size_t(h);
  auto time = rawTime, arrive = rawArrive;
  blur(time,1);
  blur(time,1);
  blur(arrive,1);
  blur(arrive,1);

  std::vector<float> dirX(count,0.f), dirZ(count,0.f), depth(count), open(count);
  for(int z=1; z+1<h; ++z)
    for(int x=1; x+1<w; ++x) {
      const size_t i  = size_t(z*w+x);
      // The waves run to where they arrive later
      const float  gx = arrive[i+1]-arrive[i-1], gz = arrive[i+size_t(w)]-arrive[i-size_t(w)];
      const float  l  = std::sqrt(gx*gx+gz*gz);
      if(l<1e-5f)
        continue;
      dirX[i] = gx/l;
      dirZ[i] = gz/l;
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
    const float o = std::clamp((open[i]-0.10f)/0.25f, 0.f, 1.f);
    // Behind land a third of the sea is left: what bends around it and what the wind raises there
    // Beyond the map the open sea is drawn at full strength, so the shelter ends before the rim, without a seam
    const int   rim = std::min(std::min(int(i)%w, int(i)/w), std::min(w-1-int(i)%w, h-1-int(i)/w));
    const float e   = 1.f - (0.7f - 0.7f*std::clamp(exposed[i], 0.f, 1.f))*smoothstep(2.f, 60.f, float(rim));
    auto& t = texels[i];
    t.travelTime = uint16_t(quant((time[i]-MinTime)*1000.f, 65535.f));
    t.depth      = uint16_t(quant((depth[i]-MinDepth)*10.f, 65535.f));
    t.dirX       = int8_t(std::lround(dirX[i]*127.f));
    t.dirZ       = int8_t(std::lround(dirZ[i]*127.f));
    t.open       = uint8_t(quant(o*o*(3.f-2.f*o)*e*255.f, 255.f));
    t.sea        = 255;
    t.arrival    = arrive[i];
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
    ret.arrival    += k*t.arrival;
    }
  return ret;
  }

static float valueHash(int x, int z) {
  // wangHash in shader/common.glsl
  uint32_t seed = uint32_t(x)*73856093u ^ uint32_t(z)*19349663u;
  seed  = (seed ^ 61u) ^ (seed >> 16);
  seed *= 9u;
  seed  = seed ^ (seed >> 4);
  seed *= 0x27d4eb2du;
  seed  = seed ^ (seed >> 15);
  return float(seed & 0xFFFFu)/65535.f;
  }

static float valueNoise(float x, float z) {
  const int   ix = int(std::floor(x)), iz = int(std::floor(z));
  const float fx = x-float(ix), fz = z-float(iz);
  const float ux = fx*fx*(3.f-2.f*fx), uz = fz*fz*(3.f-2.f*fz);
  const float a  = valueHash(ix,iz)*(1.f-ux)   + valueHash(ix+1,iz)*ux;
  const float b  = valueHash(ix,iz+1)*(1.f-ux) + valueHash(ix+1,iz+1)*ux;
  return a*(1.f-uz) + b*uz;
  }

// Follows seaWave() in shader/water/coast.glsl line by line, keep both alike
CoastMap::Wave CoastMap::wave(float x, float z, uint32_t tickCount, float seaState, float seaRich) const {
  static constexpr float Pi     = float(M_PI);
  static constexpr float Period = 512.f;
  static constexpr int   Count  = 96;
  const Vec2             wind   = swellDir;

  Wave ret;
  const auto c = sample(x,z);
  if(c.sea<=0.f)
    return ret;
  const float time     = float(tickCount%512000u)*0.001f;
  const float dirLen   = c.dir.length();
  const float shore    = c.sea*smoothstep(0.35f, 0.8f, dirLen)*(1.f-smoothstep(8.f, 18.f, c.travelTime));
  const float strength = c.sea*c.open*seaState;

  const float swell = strength*(1.f-shore)*smoothstep(0.f, 300.f, c.depth);
  if(swell>0.f) {
    static const float len[3] = {3900,2600,1700}, height[3] = {22,12,8}, turn[3] = {-0.12f,0.28f,-0.42f};
    for(int i=0; i<3; ++i) {
      const float k     = 2.f*Pi/len[i];
      const float s     = std::sin(turn[i]), co = std::cos(turn[i]);
      const Vec2  dir   = {wind.x*co - wind.y*s, wind.x*s + wind.y*co};
      const float speed = std::round(std::sqrt(981.f*k)*Period/(2.f*Pi))*(2.f*Pi/Period);
      ret.height += height[i]*swell*std::cos((dir.x*x + dir.y*z)*k - time*speed);
      }
    }

  float surf = 0;
  if(shore>0.f) {
    const float power  = std::max(strength, 0.15f*c.sea*seaState);
    const float depth  = std::max(c.depth, 0.f);
    const float bend   = 0.45f*valueNoise(x*0.00025f, z*0.00025f) + 0.12f*valueNoise(x*0.0009f+17.f, z*0.0009f+17.f);
    const float t      = (time - c.arrival)*float(Count)/Period + bend;
    const float phase  = t-std::floor(t);
    const int   id     = ((int(std::floor(t+0.5f))%Count)+Count)%Count;
    const float set    = 0.45f + 0.55f*valueNoise(x*0.0007f+float(id)*7.31f, z*0.0007f+float(id)*3.77f);
    const float green  = 46.f*power*std::pow(400.f/std::clamp(depth,40.f,400.f), 0.25f);
    const float limit  = 0.78f*depth*0.6f + 9.f*std::min(power, 3.f);
    const float beach  = smoothstep(-90.f, -10.f, c.depth);
    const float height = std::min(green*set, limit)*beach;
    const float level  = 0.35f*std::min(green*0.7f, limit)*beach;
    // the breaking crest, see coastWaves and plunging in coast.glsl
    const float ratio  = green*set/std::max(limit,1.f);
    const float gate   = smoothstep(0.35f, 0.65f, valueNoise(x*0.0009f+float(id)*5.17f, z*0.0009f+float(id)*9.31f));
    const float slope  = 2.f*std::sqrt(depth/981.f)/std::max(c.travelTime, 0.3f);
    const float xi     = slope/std::sqrt(std::max(height, 1.f)/4441.f);
    const float plunge = smoothstep(0.5f, 1.2f, xi)*(1.f - smoothstep(3.3f, 5.f, xi))*gate*beach;
    const float lean   = smoothstep(0.35f, 0.9f, ratio)*(0.45f + 0.55f*gate)*smoothstep(0.f, 60.f, c.depth);
    const float broke  = smoothstep(0.85f, 1.2f, ratio);

    const float sharp  = 4.5f - 3.5f*smoothstep(40.f, 400.f, depth);
    const float low    = std::exp(-2.f*sharp);
    const float a      = 2.f*Pi*phase;
    const float a1     = a  - 0.8f*lean*std::sin(a)*std::sin(a);
    const float a2     = a1 - 0.75f*plunge*lean*std::sin(a1)*std::sin(a1);
    float       crest  = (std::exp(sharp*(std::cos(a2)-1.f)) - low)/(1.f - low);
    const float swashW = 1.f - smoothstep(20.f, 90.f, c.depth);
    if(swashW>0.f) {
      const float run  = std::exp(-3.f*phase)*(1.f - smoothstep(0.35f, 0.5f, phase));
      const float u    = std::clamp((phase-0.82f)/0.18f, 0.f, 1.f);
      const float rise = u*u*(3.f-2.f*u);
      crest += (std::max(run, rise) - crest)*swashW;
      }
    const float standing = height*(1.f - 0.3f*broke*plunge);

    ret.height += (standing*crest - level)*shore;
    surf        = shore*power*crest*smoothstep(0.75f, 1.25f, ratio);
    }

  // the extra waves of a heavy sea, see windSea in coast.glsl
  const float rich = seaRich*c.sea*c.open*smoothstep(50.f, 300.f, c.depth)*(1.f-0.5f*shore);
  if(rich>0.f) {
    static const float len[11]  = {1400,1070,830,640,500,390,300,235,185,147,118};
    static const float turn[11] = {0.55f,-0.70f,0.15f,-1.05f,0.95f,-0.35f,1.30f,-1.40f,0.35f,-0.90f,0.75f};
    const float dx = x - wind.x*time*250.f, dz = z - wind.y*time*250.f;
    const float g0 = 0.35f + 1.3f*valueNoise(dx/2300.f+3.f, dz/2300.f+61.f);
    const float g1 = 0.35f + 1.3f*valueNoise((dx*0.8f+dz*0.6f)/1500.f, (dz*0.8f-dx*0.6f)/1500.f);
    for(int i=0; i<11; ++i) {
      const float k     = 2.f*Pi/len[i];
      const float s     = std::sin(turn[i]), co = std::cos(turn[i]);
      const Vec2  dir   = {wind.x*co - wind.y*s, wind.x*s + wind.y*co};
      const float speed = std::round(std::sqrt(981.f*k)*Period/(2.f*Pi))*(2.f*Pi/Period);
      ret.height += 0.014f*len[i]*rich*(i%2==0 ? g0 : g1)*std::cos((dir.x*x + dir.y*z)*k - time*speed + float(i)*2.4f);
      }
    }

  Vec2 dir = wind*(1.f-shore);
  if(dirLen>0.f)
    dir += c.dir*(shore/dirLen);
  const float l = dir.length();
  if(l>0.f)
    ret.dir = dir/l;
  // A steady push where waves run, a shove when a breaking crest passes
  ret.push = std::clamp(0.4f*strength + 0.6f*surf, 0.f, 1.f);
  return ret;
  }
