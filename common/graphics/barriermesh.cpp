#include "barriermesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace {

// distances over a field of points, from those that hold less: two sweeps, up to 8 % too long along the diagonals
void spread(std::vector<float>& d, int w, int h, float cell) {
  const float diag = cell*1.41421f;
  auto from = [&](int x, int z, int dx, int dz, float step) {
    if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
      return;
    float& l = d[size_t(x+z*w)];
    l = std::min(l, d[size_t(x+dx+(z+dz)*w)]+step);
    };
  for(int pass=0; pass<2; ++pass) {
    for(int z=0; z<h; ++z)
      for(int x=0; x<w; ++x) {
        from(x,z,-1,0,cell); from(x,z,0,-1,cell); from(x,z,-1,-1,diag); from(x,z,1,-1,diag);
        }
    for(int z=h-1; z>=0; --z)
      for(int x=w-1; x>=0; --x) {
        from(x,z,1,0,cell); from(x,z,0,1,cell); from(x,z,1,1,diag); from(x,z,-1,1,diag);
        }
    }
  }

float hash(int x, int z) {
  uint32_t h = uint32_t(x)*0x8da6b343u ^ uint32_t(z)*0xd8163841u;
  h ^= h>>13;
  h *= 0x5bd1e995u;
  h ^= h>>15;
  return float(h&0xFFFF)/65535.f;
  }

// 0..1, smooth, one bump per `size` cm
float noise(float x, float z, float size) {
  x /= size;
  z /= size;
  const float fx = std::floor(x), fz = std::floor(z);
  const int   ix = int(fx), iz = int(fz);
  float       u  = x-fx, v = z-fz;
  u = u*u*(3.f-2.f*u);
  v = v*v*(3.f-2.f*v);
  const float a = hash(ix,iz)   + (hash(ix+1,iz)  -hash(ix,iz)  )*u;
  const float b = hash(ix,iz+1) + (hash(ix+1,iz+1)-hash(ix,iz+1))*u;
  return a + (b-a)*v;
  }

bool has(const std::string& text, const char* key) {
  return std::search(text.begin(), text.end(), key, key+std::strlen(key),
                     [](char a, char b) { return std::toupper(uint8_t(a))==b; })!=text.end();
  }

}

struct BarrierMesh::Corner final {
  float pos[3] = {};
  float uv[2]  = {};
  float n[3]   = {};
  float s      = 0; // how far inside what is kept; cut at 0

  static Corner mix(const Corner& a, const Corner& b, float t) {
    Corner r;
    for(int i=0; i<3; ++i) {
      r.pos[i] = a.pos[i] + (b.pos[i]-a.pos[i])*t;
      r.n[i]   = a.n[i]   + (b.n[i]  -a.n[i]  )*t;
      }
    for(int i=0; i<2; ++i)
      r.uv[i] = a.uv[i] + (b.uv[i]-a.uv[i])*t;
    r.s = a.s + (b.s-a.s)*t;
    return r;
    }
  };

// steep land that is neither snow nor sand, by material; `whole`: all land of it
static void steepLand(const zenkit::Mesh& mesh, std::vector<double>& steep, std::vector<double>& whole,
                      const BackdropMesh::Clearance* near = nullptr) {
  steep.assign(mesh.materials.size(),0.0);
  whole.assign(mesh.materials.size(),0.0);
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    const auto  mat = mesh.polygons.material_indices[i];
    const auto& m   = mesh.materials[mat];
    if(BackdropMesh::kindOf(m)!=BackdropMesh::Kind::Land || mesh.polygons.flags[i].is_portal)
      continue;
    const auto& a = mesh.vertices[mesh.polygons.vertex_indices[i*3]];
    const auto& b = mesh.vertices[mesh.polygons.vertex_indices[i*3+1]];
    const auto& c = mesh.vertices[mesh.polygons.vertex_indices[i*3+2]];
    const float nx = (b.y-a.y)*(c.z-a.z) - (b.z-a.z)*(c.y-a.y);
    const float ny = (b.z-a.z)*(c.x-a.x) - (b.x-a.x)*(c.z-a.z);
    const float nz = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
    const float l  = std::hypot(nx,ny,nz);
    // only what faces the land of the neighbours: within 50 m before its foot, or behind it
    if(near!=nullptr && near->at(a.x,a.z)<-5000.f)
      continue;
    whole[mat] += double(l);
    if(std::fabs(ny)<0.6f*l && !has(m.texture,"SNOW") && !has(m.texture,"SAND") && !has(m.texture,"_FAKE"))
      steep[mat] += double(l);
    }
  }

// cm of land one length of the texture covers, by material: the root of area over area in the texture
static std::vector<float> texelSpan(const zenkit::Mesh& mesh) {
  std::vector<double> land(mesh.materials.size(),0.0), tex(mesh.materials.size(),0.0);
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    const auto  mat = mesh.polygons.material_indices[i];
    const auto& a = mesh.vertices[mesh.polygons.vertex_indices[i*3]];
    const auto& b = mesh.vertices[mesh.polygons.vertex_indices[i*3+1]];
    const auto& c = mesh.vertices[mesh.polygons.vertex_indices[i*3+2]];
    const auto& ta = mesh.features[mesh.polygons.feature_indices[i*3]].texture;
    const auto& tb = mesh.features[mesh.polygons.feature_indices[i*3+1]].texture;
    const auto& tc = mesh.features[mesh.polygons.feature_indices[i*3+2]].texture;
    const float nx = (b.y-a.y)*(c.z-a.z) - (b.z-a.z)*(c.y-a.y);
    const float ny = (b.z-a.z)*(c.x-a.x) - (b.x-a.x)*(c.z-a.z);
    const float nz = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
    land[mat] += double(std::hypot(nx,ny,nz));
    tex [mat] += double(std::fabs((tb.x-ta.x)*(tc.y-ta.y) - (tc.x-ta.x)*(tb.y-ta.y)));
    }
  std::vector<float> ret(mesh.materials.size(),0.f);
  for(size_t i=0; i<ret.size(); ++i)
    if(tex[i]>0 && land[i]>0)
      ret[i] = float(std::sqrt(land[i]/tex[i]));
  return ret;
  }

auto BarrierMesh::rockOf(const zenkit::Mesh& mesh, const BackdropMesh::Clearance* near) -> const zenkit::Material* {
  std::vector<double> steep, whole;
  steepLand(mesh,steep,whole,near);
  size_t best = size_t(-1);
  for(size_t i=0; i<steep.size(); ++i)
    if(steep[i]>0 && (best==size_t(-1) || steep[i]>steep[best]))
      best = i;
  return best==size_t(-1) ? nullptr : &mesh.materials[best];
  }

BarrierMesh::BarrierMesh(const BackdropMesh::Footprint& own, const zenkit::Mesh* level) {
  sea   = own.seaLevel;
  clear = std::make_shared<BackdropMesh::Clearance>();
  auto& c = *clear;
  // the footprint, and room for what stands around it
  const int scale = std::max(1, int(std::lround(own.cell/Cell)));
  const int pad   = int((Reach + 2.f*Strait + OffWays)/Cell) + 8;
  c.cell = Cell;
  c.x0   = own.x0*scale - pad;
  c.z0   = own.z0*scale - pad;
  c.w    = own.w*scale + 2*pad;
  c.h    = own.h*scale + 2*pad;
  const int    w = c.w, h = c.h;
  const size_t count = size_t(w)*size_t(h);

  std::vector<float> ways(count,1e9f), land(count,1e9f), inland(count,0.f);
  for(size_t i=0; i+1<own.walked.size(); i+=2) {
    const int x = int(std::lround(own.walked[i]/Cell))-c.x0, z = int(std::lround(own.walked[i+1]/Cell))-c.z0;
    if(x>=0 && z>=0 && x<w && z<h)
      ways[size_t(x+z*w)] = 0.f;
    }
  // land of the level, and where it rises high
  std::vector<float> high(count,1e9f);
  for(int z=0; z<h; ++z)
    for(int x=0; x<w; ++x) {
      const float px = float(x+c.x0)*Cell, pz = float(z+c.z0)*Cell;
      const int   ox = int(std::floor(px/own.cell+0.5f)), oz = int(std::floor(pz/own.cell+0.5f));
      if(!own.own(ox,oz)) {
        inland[size_t(x+z*w)] = 0.f;
        continue;
        }
      land  [size_t(x+z*w)] = 0.f;
      inland[size_t(x+z*w)] = 1e9f;
      if(own.height[size_t(ox-own.x0+(oz-own.z0)*own.w)]>=sea+CliffHigh)
        high[size_t(x+z*w)] = 0.f;
      }
  spread(ways,w,h,Cell);
  spread(high,w,h,Cell);
  spread(inland,w,h,Cell);
  // A cliff far from the ways: only what lies RimIn into it is kept, so the neighbour joins its face. Any other
  // land is kept off as a whole
  std::vector<float> cliff(count,1e9f), core(count,1e9f);
  off.assign(count,0);
  for(size_t i=0; i<count; ++i) {
    if(land[i]>0.f)
      continue;
    off[i] = ways[i]<=(high[i]>CliffNear ? FarWays-FarFade : CliffWays-CliffFade) ? 1 : 0;
    if(high[i]>CliffNear)
      continue;
    land[i] = 1e9f;
    if(ways[i]<CliffWays)
      cliff[i] = 0.f;
    else if(inland[i]>=RimIn)
      core[i] = 0.f;
    }
  spread(land,w,h,Cell);
  spread(cliff,w,h,Cell);
  spread(core,w,h,Cell);

  // how far outside of what is kept free: the ways, the land and the bays
  std::vector<float> keep(count);
  for(int z=0; z<h; ++z)
    for(int x=0; x<w; ++x) {
      const size_t at = size_t(x+z*w);
      float        k  = std::min({ways[at]-OffWays, land[at]-OffLand*std::clamp((FarWays-ways[at])/FarFade,0.f,1.f),
                                  cliff[at]-OffLand*std::clamp((CliffWays-ways[at])/CliffFade,0.f,1.f), core[at]});
      const float  px = float(x+c.x0)*Cell, pz = float(z+c.z0)*Cell;
      for(auto& b:own.bay.at)
        if(b.radius>0.f)
          k = std::min(k, std::hypot(px-b.x, pz-b.z)-b.radius);
      keep[at] = k;
      }
  // and the water between two pieces of it: grown by Strait, then shrunk again, what stays in between is kept too
  std::vector<float> back(count);
  for(size_t i=0; i<count; ++i)
    back[i] = keep[i]<Strait ? 1e9f : 0.f;
  spread(back,w,h,Cell);
  c.dist.resize(count);
  for(size_t i=0; i<count; ++i)
    c.dist[i] = (keep[i]<=0.f || back[i]>Strait) ? 0.f : 1e9f;
  spread(c.dist,w,h,Cell);
  // inside: negative, so the cliffs can be cut where it is nought
  // before the foot: how far, for the rock of the level that faces it
  std::vector<float> before(count);
  for(size_t i=0; i<count; ++i)
    before[i] = c.dist[i]>0.f ? 0.f : 1e9f;
  spread(before,w,h,Cell);
  if(level!=nullptr) {
    BackdropMesh::Clearance probe = c;
    for(size_t i=0; i<count; ++i)
      if(c.dist[i]<=0.f)
        probe.dist[i] = -before[i];
    ownRock = rockOf(*level,&probe);
    if(ownRock==nullptr)
      ownRock = rockOf(*level);
    if(ownRock!=nullptr) {
      const float span = texelSpan(*level)[size_t(ownRock-level->materials.data())];
      if(span>100.f)
        rockSpan = span;
      }
    }
  for(size_t i=0; i<count; ++i)
    if(c.dist[i]<=0.f)
      c.dist[i] = -Cell;
  shore.assign(count,0);
  }

bool BarrierMesh::standsOff(float x, float z) const {
  const int ix = int(std::lround(x/Cell))-clear->x0, iz = int(std::lround(z/Cell))-clear->z0;
  return ix>=0 && iz>=0 && ix<clear->w && iz<clear->h && off[size_t(ix+iz*clear->w)]!=0;
  }

float BarrierMesh::cap(float x, float z, float e) const {
  if(e<=0.f)
    return sea - CliffDepth + CliffSlope*e;
  // rock: bumps that grow behind the foot, which stays where it is
  const float amp  = std::min(e*0.45f, 1100.f);
  const float n    = 0.5f*noise(x,z,4500.f) + 0.3f*noise(x,z,1800.f) + 0.2f*noise(x,z,650.f);
  const float lean = 0.8f + 0.45f*noise(x,z,6000.f);
  return sea - CliffDepth + CliffSlope*lean*e + amp*(2.f*n-1.f);
  }

// `height`: the lowest land around each point; what lies deeper is not the skin of the land
// `test` 1: only the skin of the land, 2: only where `height` has a value at all (water over land)
void BarrierMesh::emit(const Corner tri[3], uint32_t material, int depth, int topOnly, const std::vector<float>& height) {
  float edge = 0;
  int   longest = 0;
  for(int i=0; i<3; ++i) {
    const auto& a = tri[i];
    const auto& b = tri[(i+1)%3];
    const float l = std::hypot(a.pos[0]-b.pos[0], a.pos[1]-b.pos[1], a.pos[2]-b.pos[2]);
    if(l>edge) {
      edge    = l;
      longest = i;
      }
    }
  const float lo = std::min({tri[0].s,tri[1].s,tri[2].s}), hi = std::max({tri[0].s,tri[1].s,tri[2].s});
  if(hi<-2.5f*edge)
    return;
  if(edge>600.f && depth<16 && lo<2.5f*edge) {
    // The line of the cut bends: smaller pieces follow it. Halved at its longest side, which the triangle on the
    // other side of it halves at the same place, so the cut is one line
    const auto& a = tri[longest];
    const auto& b = tri[(longest+1)%3];
    const auto& o = tri[(longest+2)%3];
    Corner      m = Corner::mix(a,b,0.5f);
    const float e = clear->at(m.pos[0], m.pos[2]);
    m.s = std::min(cap(m.pos[0],m.pos[2],e)-m.pos[1], Reach-e);
    const Corner one[3] = {a,m,o}, two[3] = {m,b,o};
    emit(one,material,depth+1,topOnly,height);
    emit(two,material,depth+1,topOnly,height);
    return;
    }
  if(hi<=0.f)
    return;
  Corner poly[4];
  int    num = 0;
  for(int i=0; i<3; ++i) {
    const auto& a = tri[i];
    const auto& b = tri[(i+1)%3];
    if(a.s>=0.f)
      poly[num++] = a;
    if((a.s>=0.f)!=(b.s>=0.f))
      poly[num++] = Corner::mix(a,b,a.s/(a.s-b.s));
    }
  if(num<3)
    return;
  if(topOnly) {
    // only the skin of the land: what lies under it are caves, rooms and the undersides of overhangs
    float c[3] = {};
    for(int i=0; i<num; ++i)
      for(int k=0; k<3; ++k)
        c[k] += poly[i].pos[k]/float(num);
    const int x = int(std::lround(c[0]/Cell))-clear->x0, z = int(std::lround(c[2]/Cell))-clear->z0;
    if(x<0 || z<0 || x>=clear->w || z>=clear->h)
      return;
    const float low = height[size_t(x+z*clear->w)];
    if(low<=-1e8f || (topOnly==1 && c[1]<low-300.f))
      return;
    }
  auto& m = out.land;
  for(int t=0; t+2<num; ++t) {
    const Corner* v[3] = {&poly[0], &poly[t+1], &poly[t+2]};
    m.polygons.material_indices.push_back(material);
    out.part.push_back(part);
    for(auto* p:v) {
      zenkit::VertexFeature f = {};
      f.texture = zenkit::Vec2(p->uv[0], p->uv[1]);
      f.light   = 0xFFFFFFFF;
      const float l = std::hypot(p->n[0],p->n[1],p->n[2]);
      f.normal  = l>0.f ? zenkit::Vec3(p->n[0]/l, p->n[1]/l, p->n[2]/l) : zenkit::Vec3(0,1,0);
      m.polygons.vertex_indices .push_back(uint32_t(m.vertices.size()));
      m.polygons.feature_indices.push_back(uint32_t(m.features.size()));
      m.vertices.push_back(zenkit::Vec3(p->pos[0], p->pos[1], p->pos[2]));
      m.features.push_back(f);
      }
    }
  }

void BarrierMesh::add(const zenkit::Mesh& mesh, const BackdropMesh::Place& place, const Vobs* objects) {
  using Kind = BackdropMesh::Kind;
  const auto&  c     = *clear;
  const int    w     = c.w, h = c.h;
  const size_t count = size_t(w)*size_t(h);
  const size_t tris  = mesh.polygons.material_indices.size();
  if(tris==0)
    return;
  const float ang = place.yaw*3.14159265f/180.f;
  const float cs  = std::cos(ang), sn = std::sin(ang);

  // woods painted on faces that stand on the land (..._FAKE): shown, but no ground
  std::vector<Kind>    kinds(mesh.materials.size());
  std::vector<uint8_t> painted(mesh.materials.size(),0);
  for(size_t i=0; i<kinds.size(); ++i) {
    kinds[i]   = BackdropMesh::kindOf(mesh.materials[i]);
    painted[i] = kinds[i]==Kind::Land && has(mesh.materials[i].texture,"_FAKE") ? 1 : 0;
    }

  auto corner = [&](size_t tri, int k) {
    const auto& v = mesh.vertices[mesh.polygons.vertex_indices[tri*3+size_t(k)]];
    Corner      r;
    r.pos[0] = v.x; r.pos[1] = v.y; r.pos[2] = v.z;
    place.apply(r.pos);
    return r;
    };

  // the land seen from above: its height and what it is made of, and which way its triangles are wound
  std::vector<float>    height(count,-1e9f), built(count,-1e9f);
  std::vector<uint32_t> ground(count,uint32_t(-1));
  std::vector<double>   steep(mesh.materials.size(),0.0);
  double                wound = 0;
  for(size_t i=0; i<tris; ++i) {
    const auto mat  = mesh.polygons.material_indices[i];
    const auto kind = kinds[mat];
    if((kind!=Kind::Land && kind!=Kind::Built) || painted[mat] || mesh.polygons.flags[i].is_portal)
      continue;
    const Corner p[3] = {corner(i,0), corner(i,1), corner(i,2)};
    const float  nx = (p[1].pos[1]-p[0].pos[1])*(p[2].pos[2]-p[0].pos[2]) - (p[1].pos[2]-p[0].pos[2])*(p[2].pos[1]-p[0].pos[1]);
    const float  ny = (p[1].pos[2]-p[0].pos[2])*(p[2].pos[0]-p[0].pos[0]) - (p[1].pos[0]-p[0].pos[0])*(p[2].pos[2]-p[0].pos[2]);
    const float  nz = (p[1].pos[0]-p[0].pos[0])*(p[2].pos[1]-p[0].pos[1]) - (p[1].pos[1]-p[0].pos[1])*(p[2].pos[0]-p[0].pos[0]);
    if(kind==Kind::Land) {
      wound += double(ny);
      if(std::fabs(ny)<0.6f*std::hypot(nx,ny,nz) && !has(mesh.materials[mat].texture,"SNOW") && !has(mesh.materials[mat].texture,"SAND"))
        steep[mat] += double(std::hypot(nx,ny,nz));
      }
    if(std::fabs(ny)<1.f)
      continue;
    const int x0 = std::max(0,   int(std::ceil (std::min({p[0].pos[0],p[1].pos[0],p[2].pos[0]})/Cell))-c.x0);
    const int x1 = std::min(w-1, int(std::floor(std::max({p[0].pos[0],p[1].pos[0],p[2].pos[0]})/Cell))-c.x0);
    const int z0 = std::max(0,   int(std::ceil (std::min({p[0].pos[2],p[1].pos[2],p[2].pos[2]})/Cell))-c.z0);
    const int z1 = std::min(h-1, int(std::floor(std::max({p[0].pos[2],p[1].pos[2],p[2].pos[2]})/Cell))-c.z0);
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x) {
        const size_t at = size_t(x+z*w);
        if(c.dist[at]<=0.f || c.dist[at]>Reach+4.f*Cell)
          continue;
        const float px = float(x+c.x0)*Cell, pz = float(z+c.z0)*Cell;
        const float u  = ((px-p[0].pos[0])*(p[2].pos[2]-p[0].pos[2]) - (p[2].pos[0]-p[0].pos[0])*(pz-p[0].pos[2]))/-ny;
        const float v  = ((p[1].pos[0]-p[0].pos[0])*(pz-p[0].pos[2]) - (px-p[0].pos[0])*(p[1].pos[2]-p[0].pos[2]))/-ny;
        if(u<-0.001f || v<-0.001f || u+v>1.001f)
          continue;
        const float y = p[0].pos[1] + u*(p[1].pos[1]-p[0].pos[1]) + v*(p[2].pos[1]-p[0].pos[1]);
        if(kind==Kind::Built) {
          built[at] = std::max(built[at],y);
          }
        else if(y>height[at]) {
          height[at] = y;
          ground[at] = mat;
          }
        }
    }
  const float dir = wound>=0 ? 1.f : -1.f;
  uint32_t    rock = uint32_t(-1);
  for(size_t i=0; i<steep.size(); ++i)
    if(steep[i]>0 && (rock==uint32_t(-1) || steep[i]>steep[rock]))
      rock = uint32_t(i);
  if(rock==uint32_t(-1))
    return;

  // ground under what was built there (not shown) is closed from around it
  for(int pass=0; pass<60; ++pass) {
    bool any = false;
    auto src = height;
    for(int z=1; z+1<h; ++z)
      for(int x=1; x+1<w; ++x) {
        const size_t at = size_t(x+z*w);
        if(src[at]>-1e8f || built[at]<=-1e8f)
          continue;
        float sum = 0;
        int   num = 0;
        for(size_t n:{at-1,at+1,at-size_t(w),at+size_t(w)})
          if(src[n]>-1e8f) {
            sum += src[n];
            ++num;
            ground[at] = ground[n];
            }
        if(num>0) {
          height[at] = sum/float(num);
          any = true;
          }
        }
    if(!any)
      break;
    }

  // The body under the skin: nowhere above it, and cut by the cliff. `skin`: the lowest land within 7.5 m, to tell
  // a rock face, which reaches down to it, from a cave
  std::vector<float>   body(count,-1e9f), skin(count,-1e9f), edge(count,-1e9f);
  std::vector<uint8_t> cliff(count,0);
  for(int z=3; z+3<h; ++z)
    for(int x=3; x+3<w; ++x) {
      const size_t at = size_t(x+z*w);
      const float  e  = c.dist[at];
      if(height[at]<=-1e8f || e<=0.f || e>Reach+4.f*Cell)
        continue;
      float low = height[at], wide = height[at];
      for(int dz=-3; dz<=3; ++dz)
        for(int dx=-3; dx<=3; ++dx) {
          const float y = height[size_t(x+dx+(z+dz)*w)];
          if(y>-1e8f)
            wide = std::min(wide,y);
          if(std::abs(dx)<=1 && std::abs(dz)<=1)
            low = std::min(low,y);
          }
      skin[at] = wide;
      if(low<=-1e8f || e>Reach)
        continue;
      low -= 25.f;
      const float top = cap(float(x+c.x0)*Cell, float(z+c.z0)*Cell, e);
      // where the cliff cuts the land its face is the body, up to the land itself
      cliff[at] = top<height[at]-10.f ? 1 : 0;
      body[at]  = low;
      edge[at]  = std::min(height[at]-25.f,top);
      if(std::min(height[at],top)>sea+20.f) {
        shore[at] = 1;
        this->top = std::max(this->top, std::min(height[at],top));
        out.area += Cell*Cell*1e-4f;
        }
      }

  // At the cliff and beside it the body is the land as it is, so the crest is one line; farther in it sinks under
  // the skin
  {
    std::vector<float> far(count);
    for(size_t i=0; i<count; ++i)
      far[i] = cliff[i] ? 0.f : 1e9f;
    spread(far,w,h,Cell);
    for(size_t i=0; i<count; ++i) {
      if(body[i]<=-1e8f)
        continue;
      const float t = std::clamp((far[i]-2.f*Cell)/(4.f*Cell), 0.f, 1.f);
      body[i] = std::max(edge[i] + (std::min(body[i],edge[i])-edge[i])*t, sea-CliffDepth);
      }
  }

  auto& m = out.land;
  // The rock of the level instead of that of the neighbour: on cliff and body, and on what the neighbour has of
  // rock itself, which is every material more of which is steep than not
  std::vector<uint32_t> remap(mesh.materials.size(),uint32_t(-1));
  std::vector<float>    stretch(mesh.materials.size(),1.f); // of its texture, so the rock of the level keeps its grain
  if(ownRock!=nullptr) {
    const auto span = texelSpan(mesh);
    std::vector<double> steepOf, whole;
    steepLand(mesh,steepOf,whole);
    uint32_t mine = uint32_t(-1);
    for(size_t i=0; i<m.materials.size(); ++i)
      if(m.materials[i].name==ownRock->name && m.materials[i].texture==ownRock->texture)
        mine = uint32_t(i);
    if(mine==uint32_t(-1)) {
      mine = uint32_t(m.materials.size());
      m.materials.push_back(*ownRock);
      }
    for(size_t i=0; i<remap.size(); ++i)
      if(i==rock || (whole[i]>0 && steepOf[i]>0.5*whole[i])) {
        remap[i] = mine;
        if(span[i]>0.f)
          stretch[i] = span[i]/rockSpan;
        }
    }
  auto material = [&](uint32_t id) {
    if(remap[id]==uint32_t(-1)) {
      remap[id] = uint32_t(m.materials.size());
      m.materials.push_back(mesh.materials[id]);
      }
    return remap[id];
    };

  const std::vector<float> none;
  const size_t             before = m.polygons.material_indices.size();
  for(int z=1; z+2<h; ++z)
    for(int x=1; x+2<w; ++x) {
      const size_t at[4] = {size_t(x+z*w), size_t(x+1+z*w), size_t(x+(z+1)*w), size_t(x+1+(z+1)*w)};
      float        hi   = -1e9f;
      bool         all  = true, face = false;
      for(auto i:at) {
        all  = all && body[i]>-1e8f;
        hi   = std::max(hi,body[i]);
        face = face || cliff[i]!=0;
        }
      if(!all || hi<sea-800.f)
        continue;
      Corner q[4];
      for(int k=0; k<4; ++k) {
        const int gx = x+(k&1), gz = z+(k>>1);
        q[k].pos[0] = float(gx+c.x0)*Cell;
        q[k].pos[1] = body[at[k]];
        q[k].pos[2] = float(gz+c.z0)*Cell;
        auto val = [&](int ax, int az) {
          const float y = body[size_t(ax+az*w)];
          return y>-1e8f ? y : body[at[k]];
          };
        q[k].n[0] = (val(gx-1,gz)-val(gx+1,gz))/(2.f*Cell);
        q[k].n[1] = 1.f;
        q[k].n[2] = (val(gx,gz-1)-val(gx,gz+1))/(2.f*Cell);
        // Laid from above, which stretches it up to twice on the cliff, as on the rock of the level itself. Laid
        // from the side per triangle, or moved up the slope per point, it broke into a herringbone at every triangle
        // turned, so its rows do not run along the grid of the points
        q[k].uv[0] = (q[k].pos[0]*0.8f - q[k].pos[2]*0.6f)/rockSpan;
        q[k].uv[1] = (q[k].pos[0]*0.6f + q[k].pos[2]*0.8f)/rockSpan;
        q[k].s     = 1.f;
        }
      // a steep piece is rock, whatever grows above it
      float lowest = q[0].pos[1];
      for(auto& v:q)
        lowest = std::min(lowest,v.pos[1]);
      const bool     steep = hi-lowest>1.2f*Cell;
      const uint32_t look  = material(face || steep || ground[at[0]]==uint32_t(-1) ? rock : ground[at[0]]);
      // wound like the land of the neighbour, face up; split along the diagonal that bends less
      const bool flat03 = std::fabs(q[0].pos[1]-q[3].pos[1])<std::fabs(q[1].pos[1]-q[2].pos[1]);
      const int  order[2][3] = {{0,2,flat03 ? 3 : 1}, {flat03 ? 0 : 1, flat03 ? 3 : 2, flat03 ? 1 : 3}};
      for(auto& o:order) {
        Corner t[3] = {q[o[0]], q[dir>0 ? o[1] : o[2]], q[dir>0 ? o[2] : o[1]]};
        part = face ? 2 : 1;
        emit(t,look,99,0,none);
        }
      }
  out.body += m.polygons.material_indices.size()-before;

  // water stays where its bed is land above the sea: a lake or a river, not a swamp or lava at the level of the sea
  std::vector<float> bed(count,-1e9f);
  for(size_t i=0; i<count; ++i)
    if(height[i]>sea+50.f)
      bed[i] = -1e8f+1.f;
  // the land itself
  part = 0;
  const size_t first = m.polygons.material_indices.size();
  for(size_t i=0; i<tris; ++i) {
    const auto mat  = mesh.polygons.material_indices[i];
    const auto kind = kinds[mat];
    if((kind!=Kind::Land && kind!=Kind::Water) || mesh.polygons.flags[i].is_portal)
      continue;
    Corner p[3] = {corner(i,0), corner(i,1), corner(i,2)};
    float  lo = 1e9f, hi = -1e9f;
    bool   in = false;
    for(int k=0; k<3; ++k) {
      auto& v = p[k];
      auto& f = mesh.features[mesh.polygons.feature_indices[i*3+size_t(k)]];
      v.uv[0] = f.texture.x*stretch[mat];
      v.uv[1] = f.texture.y*stretch[mat];
      v.n[0]  = f.normal.x*cs - f.normal.z*sn;
      v.n[1]  = f.normal.y;
      v.n[2]  = f.normal.x*sn + f.normal.z*cs;
      const float e = c.at(v.pos[0], v.pos[2]);
      v.s = std::min(cap(v.pos[0],v.pos[2],e)-v.pos[1], Reach-e);
      in  = in || (e>-1e8f && e<1e8f);
      lo  = std::min(lo,v.pos[1]);
      hi  = std::max(hi,v.pos[1]);
      }
    if(!in || hi<sea-300.f)
      continue;
    // the sea of the neighbour is the sea of the level; its lakes and rivers stay
    if(kind==Kind::Water && lo<sea+100.f)
      continue;
    const float ny = (p[1].pos[2]-p[0].pos[2])*(p[2].pos[0]-p[0].pos[0]) - (p[1].pos[0]-p[0].pos[0])*(p[2].pos[2]-p[0].pos[2]);
    const float nx = (p[1].pos[1]-p[0].pos[1])*(p[2].pos[2]-p[0].pos[2]) - (p[1].pos[2]-p[0].pos[2])*(p[2].pos[1]-p[0].pos[1]);
    const float nz = (p[1].pos[0]-p[0].pos[0])*(p[2].pos[1]-p[0].pos[1]) - (p[1].pos[1]-p[0].pos[1])*(p[2].pos[0]-p[0].pos[0]);
    if(!painted[mat] && ny*dir < -0.7f*std::hypot(nx,ny,nz))
      continue; // faces down: the underside of an overhang or a roof of rock; a rock face may lean
    if(kind==Kind::Water)
      emit(p, material(mat), 0, 2, bed); else
      emit(p, material(mat), 0, painted[mat] ? 0 : 1, skin);
    }
  out.real += m.polygons.material_indices.size()-first;

  // its trees, where they stand on land that is shown; the stand-ins have theirs behind
  if(objects==nullptr)
    return;
  std::vector<const zenkit::VirtualObject*> stack;
  for(auto& v:*objects)
    stack.push_back(v.get());
  while(!stack.empty() && out.objects.size()<6000) {
    auto* vob = stack.back();
    stack.pop_back();
    for(auto& child:vob->children)
      stack.push_back(child.get());
    if(vob->visual==nullptr || vob->type==zenkit::VirtualObjectType::oCItem ||
       (vob->visual->type!=zenkit::VisualType::MESH && vob->visual->type!=zenkit::VisualType::MULTI_RESOLUTION_MESH))
      continue;
    std::string name = vob->visual->name;
    for(auto& ch:name)
      ch = char(std::toupper(uint8_t(ch)));
    if(!BackdropMesh::isTree(name))
      continue;
    Object o;
    o.pos[0] = vob->position.x; o.pos[1] = vob->position.y; o.pos[2] = vob->position.z;
    place.apply(o.pos);
    const float e = c.at(o.pos[0],o.pos[2]);
    if(e<=0.f || e>Reach-Overlap)
      continue;
    const int x = int(std::lround(o.pos[0]/Cell))-c.x0, z = int(std::lround(o.pos[2]/Cell))-c.z0;
    if(x<0 || z<0 || x>=w || z>=h)
      continue;
    const float y = height[size_t(x+z*w)];
    // not where the cliff took its ground, nor in a cave under the land
    if(y<=-1e8f || y<sea+50.f || cap(o.pos[0],o.pos[2],e)<y+100.f || o.pos[1]<y-1500.f)
      continue;
    for(int k=0; k<3; ++k) {
      const auto& col = vob->rotation.columns[k];
      o.rot[k*3+0] = col.x*cs - col.z*sn;
      o.rot[k*3+1] = col.y;
      o.rot[k*3+2] = col.x*sn + col.z*cs;
      }
    o.ground = y;
    o.visual = vob->visual->name;
    out.objects.push_back(std::move(o));
    }
  }

BarrierMesh::Result BarrierMesh::finish() {
  auto&     c = *clear;
  const int w = c.w, h = c.h;
  // vertices of one place and look are one, so the meshlets come out well filled
  {
    auto& m = out.land;
    struct Key {
      float v[8];
      bool  operator==(const Key& k) const { return std::memcmp(v,k.v,sizeof(v))==0; }
      };
    struct Hash {
      size_t operator()(const Key& k) const {
        size_t r = 0;
        for(float f:k.v)
          r = r*31 + std::hash<float>()(f);
        return r;
        }
      };
    std::unordered_map<Key,uint32_t,Hash> map;
    std::vector<zenkit::Vec3>          vert;
    std::vector<zenkit::VertexFeature> feat;
    for(size_t i=0; i<m.polygons.vertex_indices.size(); ++i) {
      auto& v = m.vertices[m.polygons.vertex_indices[i]];
      auto& f = m.features[m.polygons.feature_indices[i]];
      Key   k = {{v.x+0.f,v.y+0.f,v.z+0.f, f.texture.x+0.f,f.texture.y+0.f, f.normal.x+0.f,f.normal.y+0.f,f.normal.z+0.f}};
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
    m.polygons.flags.assign(m.polygons.material_indices.size(), zenkit::PolygonFlagSet{});
    m.polygons.lightmap_indices.assign(m.polygons.material_indices.size(), -1);
  }
  if(out.land.polygons.material_indices.empty())
    return std::move(out);

  // the wall: a line around the land above the sea, WallOff before it, from deep in the sea to above its top
  std::vector<float> d(size_t(w)*size_t(h));
  for(size_t i=0; i<d.size(); ++i)
    d[i] = shore[i] ? 0.f : 1e9f;
  spread(d,w,h,Cell);
  out.wallLow  = sea - 6000.f;
  out.wallHigh = top + 3000.f;
  zenkit::Material stone;
  stone.name  = "BARRIER";
  stone.group = zenkit::MaterialGroup::STONE;
  auto& m = out.wall;
  m.materials.push_back(stone);
  auto piece = [&](float ax, float az, float bx, float bz) {
    if(std::hypot(ax-bx,az-bz)<1.f)
      return;
    out.line.insert(out.line.end(), {ax,az,bx,bz});
    // in storeys, so no triangle is a splinter
    const int   storeys = std::max(1, int(std::ceil((out.wallHigh-out.wallLow)/2500.f)));
    const float step    = (out.wallHigh-out.wallLow)/float(storeys);
    for(int i=0; i<storeys; ++i) {
      const float y0 = out.wallLow+step*float(i), y1 = y0+step;
      // both ways round: a ray is stopped only by the front of a triangle
      const float q[12][3] = {{ax,y0,az},{bx,y0,bz},{bx,y1,bz}, {ax,y0,az},{bx,y1,bz},{ax,y1,az},
                              {ax,y0,az},{bx,y1,bz},{bx,y0,bz}, {ax,y0,az},{ax,y1,az},{bx,y1,bz}};
      for(int t=0; t<4; ++t) {
        m.polygons.material_indices.push_back(0);
        for(int k=0; k<3; ++k) {
          zenkit::VertexFeature f = {};
          f.light  = 0xFFFFFFFF;
          f.normal = zenkit::Vec3(0,1,0);
          m.polygons.vertex_indices .push_back(uint32_t(m.vertices.size()));
          m.polygons.feature_indices.push_back(uint32_t(m.features.size()));
          m.vertices.push_back(zenkit::Vec3(q[t*3+k][0], q[t*3+k][1], q[t*3+k][2]));
          m.features.push_back(f);
          }
        }
      }
    };
  for(int z=0; z+1<h; ++z)
    for(int x=0; x+1<w; ++x) {
      // where the line of that distance crosses the four sides of a square of points
      const float v[4]  = {d[size_t(x+z*w)]-WallOff, d[size_t(x+1+z*w)]-WallOff, d[size_t(x+1+(z+1)*w)]-WallOff, d[size_t(x+(z+1)*w)]-WallOff};
      const float px[4] = {float(x+c.x0)*Cell, float(x+1+c.x0)*Cell, float(x+1+c.x0)*Cell, float(x+c.x0)*Cell};
      const float pz[4] = {float(z+c.z0)*Cell, float(z+c.z0)*Cell, float(z+1+c.z0)*Cell, float(z+1+c.z0)*Cell};
      float cut[4][2];
      int   num = 0;
      for(int k=0; k<4; ++k) {
        const int n = (k+1)%4;
        if((v[k]<0.f)==(v[n]<0.f))
          continue;
        // from the same end in both squares that share the side, so their pieces meet to the bit
        const int   a = (px[k]<px[n] || pz[k]<pz[n]) ? k : n, b = a==k ? n : k;
        const float t = v[a]/(v[a]-v[b]);
        cut[num][0] = px[a] + (px[b]-px[a])*t;
        cut[num][1] = pz[a] + (pz[b]-pz[a])*t;
        ++num;
        }
      if(num==2) {
        piece(cut[0][0],cut[0][1],cut[1][0],cut[1][1]);
        }
      else if(num==4) {
        // a saddle: either pairing closes the line
        piece(cut[0][0],cut[0][1],cut[1][0],cut[1][1]);
        piece(cut[2][0],cut[2][1],cut[3][0],cut[3][1]);
        }
      }
  m.polygons.flags.assign(m.polygons.material_indices.size(), zenkit::PolygonFlagSet{});
  m.polygons.lightmap_indices.assign(m.polygons.material_indices.size(), -1);
  return std::move(out);
  }
