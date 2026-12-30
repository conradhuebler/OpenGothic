#include "skyvis.h"

#include <zenkit/MultiResolutionMesh.hh>
#include <zenkit/Stream.hh>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <string>
#include <thread>
#include <unordered_map>

using namespace Tempest;

namespace {

struct V3 {
  float x = 0, y = 0, z = 0;
  V3() = default;
  V3(float x, float y, float z) : x(x), y(y), z(z) {}
  V3(const Vec3& v) : x(v.x), y(v.y), z(v.z) {}
  V3    operator+(const V3& b) const { return {x+b.x, y+b.y, z+b.z}; }
  V3    operator-(const V3& b) const { return {x-b.x, y-b.y, z-b.z}; }
  V3    operator*(float s) const { return {x*s, y*s, z*s}; }
  float operator[](int i) const { return i==0 ? x : (i==1 ? y : z); }
  };

inline float dot(const V3& a, const V3& b) {
  return a.x*b.x + a.y*b.y + a.z*b.z;
  }

inline V3 cross(const V3& a, const V3& b) {
  return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
  }

inline V3 normalized(const V3& a) {
  const float l = std::sqrt(dot(a, a));
  return l>0 ? a*(1.f/l) : V3(0, 1, 0);
  }

// PCG hash (O'Neill), in the form of Jarzynski, Olano, "Hash Functions for GPU Rendering", JCGT 9(3), 2020, supplement
inline uint32_t pcg(uint32_t& state) {
  state = state*747796405u + 2891336453u;
  const uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state)*277803737u;
  return (word >> 22u) ^ word;
  }

inline float rnd(uint32_t& state) {
  return float(pcg(state) >> 8)*(1.f/16777216.f);
  }

inline V3 uniformSphere(uint32_t& state) {
  const float y = 1.f - 2.f*rnd(state);
  const float r = std::sqrt(std::max(0.f, 1.f - y*y));
  const float a = 2.f*float(M_PI)*rnd(state);
  return {r*std::cos(a), y, r*std::sin(a)};
  }

// a direction around n with a density of cos/pi
inline V3 cosineAround(const V3& n, uint32_t& state) {
  const V3 d = n + uniformSphere(state)*0.999f;
  return normalized(d);
  }

const V3 Axis[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

constexpr float    RayOffset   = 2.f;    // cm off a surface, the levels reach 2 km from their origin
constexpr float    NormalBias  = 30.f;   // cm a surface is sampled in front of itself
constexpr float    InvalidBack = 0.15f;  // share of rays on far sides from which a probe counts as in the rock
constexpr uint32_t FileMagic   = 0x5653474F; // "OGSV"
constexpr uint32_t FileVersion = 11;

struct Tri {
  V3    v0, e1, e2, n;
  float albedo;
  };

// what is known of a texture
struct TexInfo {
  bool  solid  = true;
  float albedo = -1; // unknown
  };

struct Node {
  float    lo[3];
  uint32_t first; // inner: its two children are first and first+1
  float    hi[3];
  uint32_t count; // 0 for an inner node
  };

} // namespace

struct SkyVis::Tracer::Impl {
  std::vector<Tri>  tri;
  std::vector<Node> node;

  void build(const Geometry& g);
  bool trace(const V3& o, const V3& d, float tMax, float& tHit, uint32_t& id) const;
  // luminance along a path that starts at o towards d, for a sky of luminance 1 (or sky(d))
  float path(V3 o, V3 d, int bounces, float albedo, uint32_t& rng, bool& firstBack, bool& firstMiss,
             const std::function<float(const Vec3&)>* sky, float ground, float* firstT = nullptr) const;
  };

void SkyVis::Tracer::Impl::build(const Geometry& g) {
  const size_t count = g.idx.size()/3;
  std::vector<V3>       lo(count), hi(count), mid(count);
  std::vector<uint32_t> order(count);
  for(size_t i=0; i<count; ++i) {
    const V3 a = g.vert[g.idx[i*3+0]], b = g.vert[g.idx[i*3+1]], c = g.vert[g.idx[i*3+2]];
    lo[i]    = V3(std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::min({a.z, b.z, c.z}));
    hi[i]    = V3(std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}), std::max({a.z, b.z, c.z}));
    mid[i]   = (lo[i]+hi[i])*0.5f;
    order[i] = uint32_t(i);
    }

  node.clear();
  node.reserve(count/2+16);
  node.push_back(Node{});
  struct Job {
    uint32_t node, first, count;
    };
  std::vector<Job> stack = {{0, 0, uint32_t(count)}};
  constexpr int Bins = 16;
  while(!stack.empty()) {
    const Job j = stack.back();
    stack.pop_back();

    V3 bl(1e30f, 1e30f, 1e30f), bh(-1e30f, -1e30f, -1e30f), cl = bl, ch = bh;
    for(uint32_t i=j.first; i<j.first+j.count; ++i) {
      const uint32_t t = order[i];
      bl = V3(std::min(bl.x, lo[t].x), std::min(bl.y, lo[t].y), std::min(bl.z, lo[t].z));
      bh = V3(std::max(bh.x, hi[t].x), std::max(bh.y, hi[t].y), std::max(bh.z, hi[t].z));
      cl = V3(std::min(cl.x, mid[t].x), std::min(cl.y, mid[t].y), std::min(cl.z, mid[t].z));
      ch = V3(std::max(ch.x, mid[t].x), std::max(ch.y, mid[t].y), std::max(ch.z, mid[t].z));
      }
    Node n;
    n.lo[0] = bl.x; n.lo[1] = bl.y; n.lo[2] = bl.z;
    n.hi[0] = bh.x; n.hi[1] = bh.y; n.hi[2] = bh.z;
    n.first = j.first;
    n.count = j.count;

    const V3  ext  = ch-cl;
    const int axis = ext.x>=ext.y && ext.x>=ext.z ? 0 : (ext.y>=ext.z ? 1 : 2);
    uint32_t  cut  = 0;
    if(j.count>4 && ext[axis]>1e-3f) {
      // binned surface area heuristic along the longest axis (Wald, "On fast Construction of SAH-based Bounding
      // Volume Hierarchies", IEEE Symposium on Interactive Ray Tracing 2007, doi:10.1109/RT.2007.4342588)
      struct Bin {
        V3       lo = V3(1e30f, 1e30f, 1e30f), hi = V3(-1e30f, -1e30f, -1e30f);
        uint32_t n = 0;
        } bin[Bins];
      const float scale = float(Bins)/ext[axis];
      auto binOf = [&](uint32_t t) { return std::clamp(int((mid[t][axis]-cl[axis])*scale), 0, Bins-1); };
      for(uint32_t i=j.first; i<j.first+j.count; ++i) {
        const uint32_t t = order[i];
        Bin&           b = bin[binOf(t)];
        b.lo = V3(std::min(b.lo.x, lo[t].x), std::min(b.lo.y, lo[t].y), std::min(b.lo.z, lo[t].z));
        b.hi = V3(std::max(b.hi.x, hi[t].x), std::max(b.hi.y, hi[t].y), std::max(b.hi.z, hi[t].z));
        ++b.n;
        }
      auto area = [](const V3& l, const V3& h) {
        const V3 e = h-l;
        return e.x*e.y + e.y*e.z + e.z*e.x;
        };
      float    left[Bins] = {}, best = std::numeric_limits<float>::max();
      uint32_t leftN[Bins] = {};
      int      split = -1;
      V3       l(1e30f, 1e30f, 1e30f), h(-1e30f, -1e30f, -1e30f);
      uint32_t c = 0;
      for(int i=0; i<Bins-1; ++i) {
        if(bin[i].n>0) {
          l = V3(std::min(l.x, bin[i].lo.x), std::min(l.y, bin[i].lo.y), std::min(l.z, bin[i].lo.z));
          h = V3(std::max(h.x, bin[i].hi.x), std::max(h.y, bin[i].hi.y), std::max(h.z, bin[i].hi.z));
          }
        c       += bin[i].n;
        left[i]  = c>0 ? area(l, h)*float(c) : 0.f;
        leftN[i] = c;
        }
      l = V3(1e30f, 1e30f, 1e30f);
      h = V3(-1e30f, -1e30f, -1e30f);
      c = 0;
      for(int i=Bins-1; i>0; --i) {
        if(bin[i].n>0) {
          l = V3(std::min(l.x, bin[i].lo.x), std::min(l.y, bin[i].lo.y), std::min(l.z, bin[i].lo.z));
          h = V3(std::max(h.x, bin[i].hi.x), std::max(h.y, bin[i].hi.y), std::max(h.z, bin[i].hi.z));
          }
        c += bin[i].n;
        if(c==0 || leftN[i-1]==0)
          continue;
        const float cost = left[i-1] + area(l, h)*float(c);
        if(cost<best) {
          best  = cost;
          split = i;
          }
        }
      if(split>0) {
        auto it = std::partition(order.begin()+j.first, order.begin()+j.first+j.count, [&](uint32_t t) { return binOf(t)<split; });
        cut = uint32_t(it-order.begin()) - j.first;
        }
      if(cut==0 || cut==j.count) {
        // many triangles on one spot
        cut = (j.count>16) ? j.count/2 : 0;
        if(cut!=0)
          std::nth_element(order.begin()+j.first, order.begin()+j.first+cut, order.begin()+j.first+j.count,
                           [&](uint32_t a, uint32_t b) { return mid[a][axis]<mid[b][axis]; });
        }
      }
    if(cut!=0) {
      n.count = 0;
      n.first = uint32_t(node.size());
      node.push_back(Node{});
      node.push_back(Node{});
      stack.push_back({n.first, j.first, cut});
      stack.push_back({n.first+1, j.first+cut, j.count-cut});
      }
    node[j.node] = n;
    }

  tri.resize(count);
  for(size_t i=0; i<count; ++i) {
    const uint32_t t = order[i];
    const V3 a = g.vert[g.idx[t*3+0]], b = g.vert[g.idx[t*3+1]], c = g.vert[g.idx[t*3+2]];
    tri[i].v0 = a;
    tri[i].e1 = b-a;
    tri[i].e2 = c-a;
    tri[i].n  = normalized(cross(tri[i].e1, tri[i].e2));
    tri[i].albedo = t<g.albedo.size() ? float(g.albedo[t])*(1.f/255.f) : -1.f;
    }
  }

bool SkyVis::Tracer::Impl::trace(const V3& o, const V3& d, float tMax, float& tHit, uint32_t& id) const {
  if(node.empty() || tri.empty())
    return false;
  const float inv[3] = {1.f/(std::abs(d.x)>1e-12f ? d.x : 1e-12f), 1.f/(std::abs(d.y)>1e-12f ? d.y : 1e-12f),
                        1.f/(std::abs(d.z)>1e-12f ? d.z : 1e-12f)};
  const float org[3] = {o.x, o.y, o.z};
  auto        box    = [&](const Node& n, float limit) {
    float t0 = 0, t1 = limit;
    for(int a=0; a<3; ++a) {
      const float x0 = (n.lo[a]-org[a])*inv[a], x1 = (n.hi[a]-org[a])*inv[a];
      t0 = std::max(t0, std::min(x0, x1));
      t1 = std::min(t1, std::max(x0, x1));
      }
    return t0<=t1 ? t0 : -1.f;
    };

  uint32_t stack[64];
  int      top  = 0;
  bool     any  = false;
  float    best = tMax;
  if(box(node[0], best)<0)
    return false;
  stack[top++] = 0;
  while(top>0) {
    const Node& n = node[stack[--top]];
    if(n.count>0) {
      // Moeller, Trumbore, "Fast, Minimum Storage Ray-Triangle Intersection", Journal of Graphics Tools 2(1), 1997,
      // doi:10.1080/10867651.1997.10487468
      for(uint32_t i=n.first; i<n.first+n.count; ++i) {
        const Tri&  t   = tri[i];
        const V3    p   = cross(d, t.e2);
        const float det = dot(t.e1, p);
        if(std::abs(det)<1e-12f)
          continue;
        const float f = 1.f/det;
        const V3    s = o-t.v0;
        const float u = dot(s, p)*f;
        if(u<0.f || u>1.f)
          continue;
        const V3    q = cross(s, t.e1);
        const float v = dot(d, q)*f;
        if(v<0.f || u+v>1.f)
          continue;
        const float dist = dot(t.e2, q)*f;
        if(dist>0.f && dist<best) {
          best = dist;
          id   = i;
          any  = true;
          }
        }
      continue;
      }
    const float a = box(node[n.first], best), b = box(node[n.first+1], best);
    if(a>=0 && b>=0) {
      if(top+2>64)
        continue;
      // the nearer one is looked at first
      stack[top++] = a<b ? n.first+1 : n.first;
      stack[top++] = a<b ? n.first : n.first+1;
      }
    else if(a>=0) {
      stack[top++] = n.first;
      }
    else if(b>=0) {
      stack[top++] = n.first+1;
      }
    }
  tHit = best;
  return any;
  }

float SkyVis::Tracer::Impl::path(V3 o, V3 d, int bounces, float albedo, uint32_t& rng, bool& firstBack, bool& firstMiss,
                                 const std::function<float(const Vec3&)>* sky, float ground, float* firstT) const {
  float through = 1;
  if(firstT!=nullptr)
    *firstT = 1e9f;
  firstBack     = false;
  firstMiss     = false;
  for(int depth=0;; ++depth) {
    float    t  = 0;
    uint32_t id = 0;
    if(!trace(o, d, 1e9f, t, id)) {
      firstMiss = (depth==0);
      // Below the horizon lies the sea or land beyond the level, lit by the whole sky
      if(d.y<0)
        return through*albedo*ground;
      return through*(sky!=nullptr ? (*sky)(Vec3(d.x, d.y, d.z)) : 1.f);
      }
    const Tri& tr = tri[id];
    if(depth==0 && firstT!=nullptr)
      *firstT = t;
    if(dot(tr.n, d)>0) {
      firstBack = (depth==0);
      return 0;
      }
    if(depth>=bounces)
      return 0;
    through *= tr.albedo>=0 ? tr.albedo : albedo;
    o = o + d*t + tr.n*RayOffset;
    d = cosineAround(tr.n, rng);
    }
  }

SkyVis::Tracer::Tracer(const Geometry& g) : impl(new Impl()) {
  impl->build(g);
  }

SkyVis::Tracer::~Tracer() {
  }

bool SkyVis::Tracer::trace(const Vec3& from, const Vec3& dir, float tMax, Hit& hit) const {
  uint32_t id = 0;
  if(!impl->trace(from, dir, tMax, hit.t, id))
    return false;
  const Tri& t = impl->tri[id];
  hit.back     = dot(t.n, V3(dir))>0;
  hit.normal   = hit.back ? Vec3(-t.n.x, -t.n.y, -t.n.z) : Vec3(t.n.x, t.n.y, t.n.z);
  return true;
  }

void SkyVis::Tracer::gather(const Vec3& pos, uint32_t seed, const Quality& q, float total[6], float direct[6], float& back) const {
  uint32_t rng = seed*2654435761u + 12345u;
  // spherical Fibonacci directions, turned at random as a whole
  const float u1 = rnd(rng), u2 = rnd(rng)*2.f*float(M_PI), u3 = rnd(rng)*2.f*float(M_PI);
  const V3    qv(std::sqrt(1-u1)*std::sin(u2), std::sqrt(1-u1)*std::cos(u2), std::sqrt(u1)*std::sin(u3));
  const float qw = std::sqrt(u1)*std::cos(u3);

  double sumT[6] = {}, sumD[6] = {};
  int    backs   = 0;
  for(int i=0; i<q.rays; ++i) {
    const float y = 1.f - (2.f*float(i)+1.f)/float(q.rays);
    const float r = std::sqrt(std::max(0.f, 1.f-y*y));
    const float a = float(i)*2.3999632f;
    const V3    v(r*std::cos(a), y, r*std::sin(a));
    const V3    d = v + cross(qv, cross(qv, v) + v*qw)*2.f;

    bool        firstBack = false, firstMiss = false;
    const float lum = impl->path(pos, d, q.bounces, q.albedo, rng, firstBack, firstMiss, nullptr, 1.f);
    backs += firstBack ? 1 : 0;
    if(lum<=0)
      continue;
    for(int k=0; k<6; ++k) {
      const float c = dot(d, Axis[k]);
      if(c<=0)
        continue;
      sumT[k] += double(lum*c);
      if(firstMiss && d.y>=0)
        sumD[k] += double(c);
      }
    }
  // irradiance = integral of L cos over the sphere = 4 pi * mean; in units of pi (the level surface under the sky)
  const double norm = 4.0/double(q.rays);
  for(int k=0; k<6; ++k) {
    total[k]  = float(sumT[k]*norm);
    direct[k] = float(sumD[k]*norm);
    }
  back = float(backs)/float(q.rays);
  }

auto SkyVis::Tracer::irradiance(const Vec3& pos, const Vec3& n, int rays, int bounces, float albedo, uint32_t seed,
                                const std::function<float(const Vec3&)>* sky, float ground) const -> Reference {
  uint32_t rng = seed*2246822519u + 99991u;
  const V3 nn  = normalized(V3(n));
  const V3 o   = V3(pos) + nn*RayOffset;
  double   total = 0, direct = 0;
  for(int i=0; i<rays; ++i) {
    const V3    d = cosineAround(nn, rng);
    bool        firstBack = false, firstMiss = false;
    const float lum = impl->path(o, d, bounces, albedo, rng, firstBack, firstMiss, sky, ground);
    total += double(lum);
    if(firstMiss && d.y>=0)
      direct += double(lum);
    }
  // cosine weighted directions: the mean of L is irradiance/pi
  return Reference{total/double(rays), direct/double(rays)};
  }

uint64_t SkyVis::Geometry::hash() const {
  uint64_t h   = 0x9E3779B97F4A7C15ull ^ (uint64_t(vert.size())<<32) ^ uint64_t(idx.size());
  auto     mix = [&h](uint64_t v) {
    h ^= v;
    h *= 0xff51afd7ed558ccdull;
    h ^= h>>33;
    };
  for(auto& v:vert) {
    uint32_t b[3];
    std::memcpy(b, &v, sizeof(b));
    mix(uint64_t(b[0]) | (uint64_t(b[1])<<32));
    mix(uint64_t(b[2]));
    }
  for(size_t i=0; i+1<idx.size(); i+=2)
    mix(uint64_t(idx[i]) | (uint64_t(idx[i+1])<<32));
  // The albedo is left out: a texture pack must not make the game compute a level anew that was computed ahead
  return h;
  }

uint32_t SkyVis::Quality::tag() const {
  uint32_t h   = 2166136261u;
  auto     mix = [&h](uint32_t v) { h = (h ^ v)*16777619u; };
  uint32_t f[3];
  std::memcpy(&f[0], &voxel, 4);
  std::memcpy(&f[1], &albedo, 4);
  std::memcpy(&f[2], &tolerance, 4);
  mix(f[0]);
  mix(f[1]);
  mix(f[2]);
  mix(uint32_t(rays));
  mix(uint32_t(bounces));
  mix(FileVersion);
  return h!=0 ? h : 1;
  }

// The numbers of both are measured, see docs/sky-visibility.md
SkyVis::Quality SkyVis::quick() {
  Quality q;
  // the spacing decides how much light gets through walls, the rays hardly matter
  q.voxel   = 200;
  q.rays    = 64;
  q.bounces = 3;
  return q;
  }

SkyVis::Quality SkyVis::fine() {
  Quality q;
  q.voxel   = 200;
  q.rays    = 256;
  // closed places of bright stone or snow get most of their light after the third time it is thrown back
  q.bounces = 6;
  return q;
  }

// Values are kept as their cube root: a cave needs steps of a thousandth of the daylight, the open land does not
float SkyVis::decode(uint8_t v) {
  const float e = float(v)*(1.f/255.f);
  return 1.5f*e*e*e;
  }

uint8_t SkyVis::encode(float v) {
  const float e = std::cbrt(std::clamp(v, 0.f, 1.5f)/1.5f);
  return uint8_t(std::lround(e*255.f));
  }

float SkyVis::irradiance(const float v[6], const Vec3& n) {
  return n.x*n.x*v[n.x>=0 ? 0 : 1] + n.y*n.y*v[n.y>=0 ? 2 : 3] + n.z*n.z*v[n.z>=0 ? 4 : 5];
  }

float SkyVis::openIrradiance(const Vec3& n, float albedo) {
  // level land under an even sky: all of the sky from above, half of it and half of the land from the side, the
  // land alone from below
  const float side = 0.5f + 0.5f*albedo;
  return (n.x*n.x + n.z*n.z)*side + n.y*n.y*(n.y>=0 ? 1.f : albedo);
  }

// The albedo the renderer gives a texel (textureAlbedo, shader/lighting/tonemapping.glsl), for the mean colour of a
// texture
static float albedoOf(uint32_t bgra) {
  float sum = 0;
  for(int k=0; k<3; ++k) {
    const float c = float((bgra>>(8*k))&0xFF)*(1.f/255.f);
    const float x = std::clamp(std::pow(c, 2.2f)*0.78f+0.001f, 0.f, 1.f);
    sum += (-0.59f*x + 0.03f - std::sqrt(-1.0127f*x*x + 1.3702f*x + 0.0009f))/(2.f*(2.43f*x - 2.51f))*5.f;
    }
  return sum/3.f;
  }

// Whether a material stops the light, and how much of it the material throws back (below zero: not known)
static bool blocksLight(const zenkit::Material& m, const SkyVis::Opener& open, std::unordered_map<std::string, TexInfo>& known,
                        float& albedo) {
  albedo = -1;
  if(m.texture.empty()) {
    albedo = albedoOf(uint32_t(m.color.b) | (uint32_t(m.color.g)<<8) | (uint32_t(m.color.r)<<16));
    return m.group!=zenkit::MaterialGroup::WATER && m.color.a==255 &&
           (m.alpha_func==zenkit::AlphaFunction::NONE || m.alpha_func==zenkit::AlphaFunction::DEFAULT);
    }
  auto it = known.find(m.texture);
  if(it==known.end()) {
    // As the renderer has it (Material::loadAlphaFunc): a texture without an alpha channel is solid, one with it is
    // cut out, as leaves, fences and gratings are. Those let the sky through here
    TexInfo     info;
    std::string name = m.texture;
    for(auto& c:name)
      c = char(std::toupper(uint8_t(c)));
    const size_t dot = name.rfind('.');
    if(dot!=std::string::npos)
      name.resize(dot);
    name += "-C.TEX";
    try {
      if(auto rd = open(name)) {
        // head of a compiled texture: "ZTEX", version, format, width, height, mip levels, reference width and
        // height, mean colour
        uint32_t h[9];
        for(auto& w:h)
          w = rd->read_uint();
        if(h[0]==0x5845545A) {
          const auto f = zenkit::TextureFormat(h[2]);
          info.solid  = f==zenkit::TextureFormat::DXT1 || f==zenkit::TextureFormat::R5G6B5 || f==zenkit::TextureFormat::R8G8B8 ||
                        f==zenkit::TextureFormat::B8G8R8 || f==zenkit::TextureFormat::P8;
          info.albedo = albedoOf(h[8]);
          }
        }
      }
    catch(...) {
      }
    it = known.emplace(m.texture, info).first;
    }
  albedo = it->second.albedo;
  if(m.group==zenkit::MaterialGroup::WATER)
    return false;
  if(m.alpha_func!=zenkit::AlphaFunction::NONE && m.alpha_func!=zenkit::AlphaFunction::DEFAULT)
    return false;
  return it->second.solid;
  }

// a surface that threw back all of the light would never let a closed room get dark
static uint8_t albedoByte(float a, float fallback) {
  return uint8_t(std::lround(std::clamp(a>=0 ? a : fallback, 0.02f, 0.85f)*255.f));
  }

namespace {
struct Collector {
  SkyVis::Geometry&                                 out;
  const SkyVis::Opener&                             open;
  std::unordered_map<std::string, TexInfo>          textures;
  std::unordered_map<std::string, SkyVis::Geometry> meshes;

  const SkyVis::Geometry& mesh(const std::string& visual) {
    auto it = meshes.find(visual);
    if(it!=meshes.end())
      return it->second;
    SkyVis::Geometry g;
    std::string      name = visual;
    for(auto& c:name)
      c = char(std::toupper(uint8_t(c)));
    const size_t dot = name.rfind('.');
    if(dot!=std::string::npos && name.substr(dot)==".3DS") {
      name.resize(dot);
      name += ".MRM";
      try {
        if(auto rd = open(name)) {
          zenkit::MultiResolutionMesh m;
          m.load(rd.get());
          g.vert.reserve(m.positions.size());
          for(auto& p:m.positions)
            g.vert.emplace_back(p.x, p.y, p.z);
          for(auto& s:m.sub_meshes) {
            float albedo = -1;
            if(!blocksLight(s.mat, open, textures, albedo))
              continue;
            for(auto& t:s.triangles) {
              for(int k=2; k>=0; --k)
                g.idx.push_back(s.wedges[t.wedges[k]].index);
              g.albedo.push_back(albedoByte(albedo, SkyVis::Quality().albedo));
              }
            }
          }
        }
      catch(...) {
        g = SkyVis::Geometry();
        }
      }
    return meshes.emplace(visual, std::move(g)).first->second;
    }

  void add(const zenkit::VirtualObject& vob) {
    // What never moves: plain objects of the level. Doors, gates, chests and items are left out, a closed door
    // lets the daylight through here
    const bool fixed = vob.type==zenkit::VirtualObjectType::zCVob || vob.type==zenkit::VirtualObjectType::zCVobStair;
    if(fixed && vob.show_visual && vob.visual!=nullptr && vob.visual->type==zenkit::VisualType::MULTI_RESOLUTION_MESH) {
      const auto& g = mesh(vob.visual->name);
      if(!g.idx.empty()) {
        V3 lo(1e30f, 1e30f, 1e30f), hi(-1e30f, -1e30f, -1e30f);
        for(auto i:g.idx) {
          const V3 v = g.vert[i];
          lo = V3(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
          hi = V3(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
          }
        const V3 ext = hi-lo;
        // smaller things do not change the light on the scale of the grid
        if(dot(ext, ext)>150.f*150.f) {
          const uint32_t base = uint32_t(out.vert.size());
          const auto&    r    = vob.rotation.columns;
          for(auto& v:g.vert)
            out.vert.emplace_back(r[0].x*v.x + r[1].x*v.y + r[2].x*v.z + vob.position.x,
                                  r[0].y*v.x + r[1].y*v.y + r[2].y*v.z + vob.position.y,
                                  r[0].z*v.x + r[1].z*v.y + r[2].z*v.z + vob.position.z);
          for(auto i:g.idx)
            out.idx.push_back(base+i);
          out.albedo.insert(out.albedo.end(), g.albedo.begin(), g.albedo.end());
          }
        }
      }
    for(auto& c:vob.children)
      if(c!=nullptr)
        add(*c);
    }
  };
} // namespace

SkyVis::Geometry SkyVis::collect(const zenkit::World& world, const Opener& open, bool objects) {
  Geometry  g;
  Collector c{g, open, {}, {}};

  const auto& mesh = world.world_mesh;
  const auto& idx  = mesh.polygons.vertex_indices;
  const auto& mat  = mesh.polygons.material_indices;
  g.vert.reserve(mesh.vertices.size());
  for(auto& v:mesh.vertices)
    g.vert.emplace_back(v.x, v.y, v.z);
  std::vector<uint8_t> solid(mesh.materials.size()), albedo(mesh.materials.size());
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    float a  = -1;
    solid[i]  = blocksLight(mesh.materials[i], open, c.textures, a) ? 1 : 0;
    albedo[i] = albedoByte(a, Quality().albedo);
    }
  g.idx.reserve(idx.size());
  double land = 0, landAlbedo = 0;
  for(size_t i=0; i<mat.size(); ++i) {
    if(solid[mat[i]]==0)
      continue;
    {
      // the land as the sky sees it: what faces up
      const V3    a = V3(g.vert[idx[i*3]]), b = V3(g.vert[idx[i*3+2]]), cc = V3(g.vert[idx[i*3+1]]);
      const float up = cross(b-a, cc-a).y;
      if(up>0) {
        land       += double(up);
        landAlbedo += double(up)*double(albedo[mat[i]])/255.0;
        }
    }
    g.albedo.push_back(albedo[mat[i]]);
    // the level has its triangles clockwise, seen from the front
    g.idx.push_back(idx[i*3+0]);
    g.idx.push_back(idx[i*3+2]);
    g.idx.push_back(idx[i*3+1]);
    }
  g.levelTriangles = g.idx.size()/3;
  g.landAlbedo     = land>0 ? float(landAlbedo/land) : Quality().albedo;
  if(objects)
    for(auto& v:world.world_vobs)
      if(v!=nullptr)
        c.add(*v);
  return g;
  }

// Triangle against a box around center with half size h (Akenine-Moeller, "Fast 3D Triangle-Box Overlap Testing",
// Journal of Graphics Tools 6(1), 2001, doi:10.1080/10867651.2001.10487535), by separating axes
static bool triangleInBox(V3 a, V3 b, V3 c, const V3& center, float h) {
  a = a-center;
  b = b-center;
  c = c-center;
  const V3 v[3] = {a, b, c};
  for(int k=0; k<3; ++k) {
    const float lo = std::min({a[k], b[k], c[k]}), hi = std::max({a[k], b[k], c[k]});
    if(lo>h || hi<-h)
      return false;
    }
  const V3 e[3] = {b-a, c-b, a-c};
  const V3 n    = cross(e[0], e[1]);
  if(std::abs(dot(n, a)) > h*(std::abs(n.x)+std::abs(n.y)+std::abs(n.z)))
    return false;
  for(int i=0; i<3; ++i)
    for(int k=0; k<3; ++k) {
      const V3    ax = cross(Axis[k*2], e[i]);
      const float p0 = dot(v[0], ax), p1 = dot(v[1], ax), p2 = dot(v[2], ax);
      const float r  = h*(std::abs(ax.x)+std::abs(ax.y)+std::abs(ax.z));
      if(std::min({p0, p1, p2})>r || std::max({p0, p1, p2})<-r)
        return false;
      }
  return true;
  }

// invalid probes take the mean of their valid neighbours, so that a blend that has nothing else finds a value
static void dilate(SkyVis::Probe* p, int nx, int ny, int nz, int passes) {
  std::vector<uint8_t> known(size_t(nx)*size_t(ny)*size_t(nz));
  for(size_t i=0; i<known.size(); ++i)
    known[i] = p[i].valid;
  std::vector<std::pair<size_t, SkyVis::Probe>> next;
  for(int pass=0; pass<passes; ++pass) {
    next.clear();
    for(int z=0; z<nz; ++z)
      for(int y=0; y<ny; ++y)
        for(int x=0; x<nx; ++x) {
          const size_t at = size_t(x) + size_t(nx)*(size_t(y) + size_t(ny)*size_t(z));
          if(known[at])
            continue;
          float sum[6] = {};
          int   n      = 0;
          static const int off[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
          for(auto& o:off) {
            const int ax = x+o[0], ay = y+o[1], az = z+o[2];
            if(ax<0 || ay<0 || az<0 || ax>=nx || ay>=ny || az>=nz)
              continue;
            const size_t b = size_t(ax) + size_t(nx)*(size_t(ay) + size_t(ny)*size_t(az));
            if(!known[b])
              continue;
            for(int k=0; k<6; ++k)
              sum[k] += SkyVis::decode(p[b].v[k]);
            ++n;
            }
          if(n==0)
            continue;
          SkyVis::Probe r = p[at];
          for(int k=0; k<6; ++k)
            r.v[k] = SkyVis::encode(sum[k]/float(n));
          next.emplace_back(at, r);
          }
    if(next.empty())
      break;
    for(auto& i:next) {
      p[i.first]     = i.second;
      known[i.first] = 1;
      }
    }
  }

static uint32_t probeSeed(int x, int y, int z) {
  return uint32_t(x)*73856093u ^ uint32_t(y)*19349663u ^ uint32_t(z)*83492791u;
  }

SkyVis SkyVis::bake(const Geometry& g, const Tracer& tracer, const Quality& q, Stats* stats, const std::function<bool()>& cancel) {
  const auto start = std::chrono::steady_clock::now();
  SkyVis     r;
  if(g.idx.empty())
    return r;
  // the extent of the level itself: an object far outside must not blow up the grid
  const size_t levelIdx = std::min(g.idx.size(), (g.levelTriangles>0 ? g.levelTriangles : g.idx.size()/3)*3);
  V3 lo(1e30f, 1e30f, 1e30f), hi(-1e30f, -1e30f, -1e30f);
  for(size_t i=0; i<levelIdx; ++i) {
    const V3 v = g.vert[g.idx[i]];
    lo = V3(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
    hi = V3(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
    }
  r.cell         = q.voxel*float(BrickCells);
  r.albedo       = g.landAlbedo>0 ? g.landAlbedo : q.albedo;
  r.qualityTag   = q.tag();
  r.geometryHash = g.hash();
  // room above the land for what stands and flies there
  lo = lo - V3(r.cell*0.5f, r.cell*0.125f, r.cell*0.5f);
  hi = hi + V3(r.cell*0.5f, 1000.f, r.cell*0.5f);
  r.origin = Vec3(lo.x, lo.y, lo.z);
  for(int k=0; k<3; ++k)
    r.dims[k] = std::max(1, int(std::ceil((hi[k]-lo[k])/r.cell)));
  const int    nx = r.dims[0], ny = r.dims[1], nz = r.dims[2];
  const int    px = nx+1, py = ny+1, pz = nz+1;
  const size_t cells = size_t(nx)*size_t(ny)*size_t(nz);

  // cells with a surface in them, or close by: a surface is sampled a little in front of itself
  std::vector<uint8_t> flagged(cells, 0);
  {
    const float pad  = NormalBias + 1.f;
    const float half = r.cell*0.5f + pad;
    for(size_t t=0; t+2<g.idx.size(); t+=3) {
      const V3 a = g.vert[g.idx[t]], b = g.vert[g.idx[t+1]], c = g.vert[g.idx[t+2]];
      int      c0[3], c1[3];
      bool     out = false;
      for(int k=0; k<3; ++k) {
        const float mn = std::min({a[k], b[k], c[k]}) - pad, mx = std::max({a[k], b[k], c[k]}) + pad;
        c0[k] = int(std::floor((mn-lo[k])/r.cell));
        c1[k] = int(std::floor((mx-lo[k])/r.cell));
        out  |= c1[k]<0 || c0[k]>=r.dims[k];
        c0[k] = std::max(c0[k], 0);
        c1[k] = std::min(c1[k], r.dims[k]-1);
        }
      if(out)
        continue;
      for(int z=c0[2]; z<=c1[2]; ++z)
        for(int y=c0[1]; y<=c1[1]; ++y)
          for(int x=c0[0]; x<=c1[0]; ++x) {
            uint8_t& f = flagged[size_t(x) + size_t(nx)*(size_t(y) + size_t(ny)*size_t(z))];
            if(f)
              continue;
            const V3 center = lo + V3(float(x)+0.5f, float(y)+0.5f, float(z)+0.5f)*r.cell;
            if(triangleInBox(a, b, c, center, half))
              f = 1;
            }
      }
  }

  const int threads = q.threads>0 ? q.threads : std::max(1, int(std::thread::hardware_concurrency())-2);
  auto      run     = [&](size_t count, size_t step, const std::function<void(size_t)>& fn) {
    std::atomic<size_t>      next{0};
    std::vector<std::thread> pool;
    auto                     work = [&]() {
      for(;;) {
        const size_t i = next.fetch_add(step);
        if(i>=count || (cancel && cancel()))
          return;
        for(size_t k=i; k<std::min(count, i+step); ++k)
          fn(k);
        }
      };
    for(int i=1; i<threads; ++i)
      pool.emplace_back(work);
    work();
    for(auto& t:pool)
      t.join();
    };
  Quality land = q;
  land.albedo  = r.albedo;
  auto probeAt = [&](const V3& pos, uint32_t seed) {
    float total[6], direct[6], back = 0;
    tracer.gather(Vec3(pos.x, pos.y, pos.z), seed, land, total, direct, back);
    Probe p;
    for(int k=0; k<6; ++k)
      p.v[k] = encode(total[k]);
    p.valid = back<InvalidBack ? 1 : 0;
    return p;
    };

  // the coarse grid; a probe has its random numbers by its place in the fine grid, so that bricks meet it exactly
  r.coarse.resize(size_t(px)*size_t(py)*size_t(pz));
  run(r.coarse.size(), 64, [&](size_t i) {
    const int x = int(i % size_t(px)), y = int((i/size_t(px)) % size_t(py)), z = int(i/(size_t(px)*size_t(py)));
    r.coarse[i] = probeAt(lo + V3(float(x), float(y), float(z))*r.cell, probeSeed(x*BrickCells, y*BrickCells, z*BrickCells));
    });
  dilate(r.coarse.data(), px, py, pz, 4);
  r.index.assign(cells, 0);
  if(cancel && cancel())
    return SkyVis();

  std::vector<uint32_t> todo;
  for(size_t i=0; i<cells; ++i)
    if(flagged[i])
      todo.push_back(uint32_t(i));
  constexpr int    B  = BrickProbes;
  constexpr size_t BB = size_t(B)*B*B;
  constexpr size_t CC = size_t(BrickCells)*BrickCells*BrickCells;
  std::vector<std::unique_ptr<Probe[]>>    kept(todo.size());
  std::vector<std::unique_ptr<uint64_t[]>> keptSees(todo.size());
  const float                           tol = q.tolerance;
  run(todo.size(), 1, [&](size_t job) {
    const size_t c  = todo[job];
    const int    cx = int(c % size_t(nx)), cy = int((c/size_t(nx)) % size_t(ny)), cz = int(c/(size_t(nx)*size_t(ny)));
    std::unique_ptr<Probe[]> brick(new Probe[BB]);
    int                      differs = 0;
    for(int z=0; z<B; ++z)
      for(int y=0; y<B; ++y)
        for(int x=0; x<B; ++x) {
          const int gx = cx*BrickCells+x, gy = cy*BrickCells+y, gz = cz*BrickCells+z;
          const V3  pos = lo + V3(float(gx), float(gy), float(gz))*q.voxel;
          Probe&    p   = brick[size_t(x) + size_t(B)*(size_t(y) + size_t(B)*size_t(z))];
          p = probeAt(pos, probeSeed(gx, gy, gz));
          if(!p.valid)
            continue;
          // does the coarse grid say the same here?
          float       c6[6];
          const float gp[3] = {float(cx)+float(x)/float(BrickCells), float(cy)+float(y)/float(BrickCells),
                               float(cz)+float(z)/float(BrickCells)};
          r.sampleCoarse(gp, Vec3(pos.x, pos.y, pos.z), Vec3(0, 0, 0), c6);
          for(int k=0; k<6; ++k)
            differs += std::abs(std::cbrt(decode(p.v[k])/1.5f) - std::cbrt(std::min(c6[k], 1.5f)/1.5f))>tol ? 1 : 0;
          }
    // one or two values may differ by the noise of the rays alone
    if(differs<3)
      return;
    // Which corners of a cell are seen from the middle of each of its eight parts: light does not blend across a
    // wall. A bit per part and corner
    std::unique_ptr<uint64_t[]> sees(new uint64_t[CC]);
    for(int z=0; z<BrickCells; ++z)
      for(int y=0; y<BrickCells; ++y)
        for(int x=0; x<BrickCells; ++x) {
          uint64_t mask = 0;
          int valid = 0;
          for(int i=0; i<8; ++i)
            valid += brick[size_t(x+(i&1)) + size_t(B)*(size_t(y+((i>>1)&1)) + size_t(B)*size_t(z+((i>>2)&1)))].valid ? 1 : 0;
          for(int part=0; part<8 && valid>0; ++part) {
            // The middle of a part may lie under the floor or in a wall while the part has air in it: then the
            // first place around it that sees a corner stands for the part
            uint8_t best = 0;
            int     bestN = -1;
            for(int c=0; c<9 && bestN<1; ++c) {
              const float j  = 0.2f;
              const V3    in = c==0 ? V3(0, 0, 0) : V3(((c-1)&1) ? j : -j, ((c-1)&2) ? j : -j, ((c-1)&4) ? j : -j);
              const V3    from = lo + (V3(float(cx*BrickCells+x), float(cy*BrickCells+y), float(cz*BrickCells+z)) + in +
                                       V3((part&1) ? 0.75f : 0.25f, (part&2) ? 0.75f : 0.25f, (part&4) ? 0.75f : 0.25f))*q.voxel;
              uint8_t     seen = 0;
              int         n    = 0;
              for(int i=0; i<8; ++i) {
                const int xi = x+(i&1), yi = y+((i>>1)&1), zi = z+((i>>2)&1);
                if(!brick[size_t(xi) + size_t(B)*(size_t(yi) + size_t(B)*size_t(zi))].valid)
                  continue;
                const V3    to  = lo + V3(float(cx*BrickCells+xi), float(cy*BrickCells+yi), float(cz*BrickCells+zi))*q.voxel;
                const V3    d   = to-from;
                const float len = std::sqrt(dot(d, d));
                Tracer::Hit h;
                if(!tracer.trace(Vec3(from.x, from.y, from.z), Vec3(d.x/len, d.y/len, d.z/len), len, h)) {
                  seen |= uint8_t(1u<<i);
                  ++n;
                  }
                }
              if(n>bestN) {
                bestN = n;
                best  = seen;
                }
              }
            mask |= uint64_t(best)<<(part*8);
            }
          sees[size_t(x) + size_t(BrickCells)*(size_t(y) + size_t(BrickCells)*size_t(z))] = mask;
          }
    dilate(brick.get(), B, B, B, B);
    kept[job]     = std::move(brick);
    keptSees[job] = std::move(sees);
    });
  if(cancel && cancel())
    return SkyVis();

  size_t count = 0;
  for(auto& k:kept)
    count += k!=nullptr ? 1 : 0;
  r.bricks.resize(count*BB);
  r.sees.resize(count*CC);
  count = 0;
  for(size_t i=0; i<kept.size(); ++i) {
    if(kept[i]==nullptr)
      continue;
    std::memcpy(&r.bricks[count*BB], kept[i].get(), BB*sizeof(Probe));
    std::memcpy(&r.sees[count*CC], keptSees[i].get(), CC*sizeof(uint64_t));
    r.index[todo[i]] = uint32_t(++count);
    }
  if(stats!=nullptr) {
    stats->seconds     = std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    stats->bricksTried = todo.size();
    stats->bricksKept  = count;
    stats->probes      = r.coarse.size() + todo.size()*BB;
    }
  return r;
  }

// Blend of the eight probes around a place. Probes in the rock do not count, those behind the surface count little,
// and those the place does not see count for nothing: they are in another room. sees: SkyVis::sees of the cell
static void blend(const SkyVis::Probe* p[8], const float f[3], const V3 at[8], const V3& pos, const V3& n, float spacing,
                  uint64_t sees, float out[6]) {
  // what the middles of the eight parts of the cell see, blended to the place
  float part[8];
  {
    float g[3];
    for(int k=0; k<3; ++k)
      g[k] = std::clamp(f[k]*2.f-0.5f, 0.f, 1.f);
    for(int i=0; i<8; ++i)
      part[i] = ((i&1) ? g[0] : 1.f-g[0])*((i&2) ? g[1] : 1.f-g[1])*((i&4) ? g[2] : 1.f-g[2]);
  }
  const bool surface = dot(n, n)>0.25f;
  float      sum[3][6] = {};
  float      wsum[3]   = {};
  for(int i=0; i<8; ++i) {
    const float tri = ((i&1) ? f[0] : 1.f-f[0])*((i&2) ? f[1] : 1.f-f[1])*((i&4) ? f[2] : 1.f-f[2]);
    const float w   = tri*(p[i]->valid ? 1.f : 0.f);
    // in front of the surface: 1, behind it: 0
    const float front = surface ? std::clamp(dot(at[i]-pos, n)/spacing*4.f+0.5f, 0.f, 1.f) : 1.f;
    float       seen  = 0;
    for(int k=0; k<8; ++k)
      seen += ((sees>>(k*8+i))&1) ? part[k] : 0.f;
    const float ws[3] = {w*front*seen, w*(0.02f+0.98f*front), tri};
    for(int l=0; l<3; ++l) {
      for(int k=0; k<6; ++k)
        sum[l][k] += SkyVis::decode(p[i]->v[k])*ws[l];
      wsum[l] += ws[l];
      }
    }
  // without a probe that is seen the others have to do, and in the rock all of them
  const int l = wsum[0]>1e-3f ? 0 : (wsum[1]>1e-4f ? 1 : 2);
  for(int k=0; k<6; ++k)
    out[k] = sum[l][k]/std::max(wsum[l], 1e-6f);
  }

void SkyVis::sampleCoarse(const float g[3], const Vec3& pos, const Vec3& n, float out[6]) const {
  int   c[3];
  float f[3];
  for(int k=0; k<3; ++k) {
    c[k] = std::clamp(int(std::floor(g[k])), 0, dims[k]-1);
    f[k] = std::clamp(g[k]-float(c[k]), 0.f, 1.f);
    }
  const size_t px = size_t(dims[0])+1, py = size_t(dims[1])+1;
  const Probe* p[8];
  V3           at[8];
  for(int i=0; i<8; ++i) {
    const int x = c[0]+(i&1), y = c[1]+((i>>1)&1), z = c[2]+((i>>2)&1);
    p[i]  = &coarse[size_t(x) + px*(size_t(y) + py*size_t(z))];
    at[i] = V3(origin) + V3(float(x), float(y), float(z))*cell;
    }
  blend(p, f, at, V3(pos), V3(n), cell, ~uint64_t(0), out);
  }

void SkyVis::sample(const Vec3& pos, const Vec3& n, float out[6]) const {
  if(isEmpty()) {
    for(int k=0; k<6; ++k)
      out[k] = openIrradiance(Vec3(Axis[k].x, Axis[k].y, Axis[k].z), albedo);
    return;
    }
  const V3 at = V3(pos) + V3(n)*NormalBias;
  float    g[3];
  int      c[3];
  for(int k=0; k<3; ++k) {
    g[k] = std::clamp((at[k]-V3(origin)[k])/cell, 0.f, float(dims[k]));
    c[k] = std::clamp(int(std::floor(g[k])), 0, dims[k]-1);
    }
  const uint32_t id = index[size_t(c[0]) + size_t(dims[0])*(size_t(c[1]) + size_t(dims[1])*size_t(c[2]))];
  if(id==0) {
    sampleCoarse(g, pos, n, out);
    return;
    }
  constexpr int B     = BrickProbes;
  const Probe*  brick = &bricks[size_t(id-1)*size_t(B)*B*B];
  const float   voxel = cell/float(BrickCells);
  int           b[3];
  float         f[3];
  for(int k=0; k<3; ++k) {
    const float l = (g[k]-float(c[k]))*float(BrickCells);
    b[k] = std::clamp(int(std::floor(l)), 0, BrickCells-1);
    f[k] = std::clamp(l-float(b[k]), 0.f, 1.f);
    }
  const Probe* p[8];
  V3           pp[8];
  for(int i=0; i<8; ++i) {
    const int x = b[0]+(i&1), y = b[1]+((i>>1)&1), z = b[2]+((i>>2)&1);
    p[i]  = &brick[size_t(x) + size_t(B)*(size_t(y) + size_t(B)*size_t(z))];
    pp[i] = V3(origin) + V3(float(c[0]), float(c[1]), float(c[2]))*cell + V3(float(x), float(y), float(z))*voxel;
    }
  const uint64_t mask = sees[size_t(id-1)*size_t(BrickCells)*BrickCells*BrickCells + size_t(b[0]) +
                             size_t(BrickCells)*(size_t(b[1]) + size_t(BrickCells)*size_t(b[2]))];
  blend(p, f, pp, V3(pos), V3(n), voxel, mask, out);
  }

namespace {
struct FileHeader {
  uint32_t magic     = FileMagic;
  uint32_t version   = FileVersion;
  uint64_t geometry  = 0;
  uint32_t quality   = 0;
  float    albedo    = 0;
  float    origin[3] = {};
  float    cell      = 0;
  int32_t  dims[3]   = {};
  uint32_t bricks    = 0;
  };
} // namespace

std::filesystem::path SkyVis::cacheFile(std::string_view world, uint64_t geometryHash) {
  char hex[32] = {};
  std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(geometryHash));
  std::string name(world);
  for(auto& c:name)
    c = char(std::tolower(uint8_t(c)));
  return std::filesystem::path("cache") / (name + ".skyvis-" + hex + ".bin");
  }

bool SkyVis::save(const std::filesystem::path& path) const {
  if(isEmpty())
    return false;
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  auto tmp = path;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if(!f)
      return false;
    FileHeader h;
    h.geometry  = geometryHash;
    h.quality   = qualityTag;
    h.albedo    = albedo;
    h.origin[0] = origin.x;
    h.origin[1] = origin.y;
    h.origin[2] = origin.z;
    h.cell      = cell;
    for(int k=0; k<3; ++k)
      h.dims[k] = dims[k];
    h.bricks = uint32_t(bricks.size()/(size_t(BrickProbes)*BrickProbes*BrickProbes));
    f.write(reinterpret_cast<const char*>(&h), sizeof(h));
    f.write(reinterpret_cast<const char*>(index.data()), std::streamsize(index.size()*sizeof(index[0])));
    f.write(reinterpret_cast<const char*>(coarse.data()), std::streamsize(coarse.size()*sizeof(Probe)));
    f.write(reinterpret_cast<const char*>(bricks.data()), std::streamsize(bricks.size()*sizeof(Probe)));
    f.write(reinterpret_cast<const char*>(sees.data()), std::streamsize(sees.size()*sizeof(sees[0])));
    if(!f)
      return false;
  }
  std::filesystem::rename(tmp, path, ec);
  return !ec;
  }

bool SkyVis::load(const std::filesystem::path& path, uint64_t geometry) {
  *this = SkyVis();
  std::ifstream f(path, std::ios::binary);
  if(!f)
    return false;
  FileHeader h;
  f.read(reinterpret_cast<char*>(&h), sizeof(h));
  if(!f || h.magic!=FileMagic || h.version!=FileVersion || h.geometry!=geometry)
    return false;
  for(int k=0; k<3; ++k)
    if(h.dims[k]<=0 || h.dims[k]>4096)
      return false;
  const size_t cells  = size_t(h.dims[0])*size_t(h.dims[1])*size_t(h.dims[2]);
  const size_t probes = size_t(h.dims[0]+1)*size_t(h.dims[1]+1)*size_t(h.dims[2]+1);
  const size_t fine   = size_t(h.bricks)*size_t(BrickProbes)*BrickProbes*BrickProbes;
  if(cells>(size_t(1)<<28) || fine>(size_t(1)<<30))
    return false;
  index.resize(cells);
  coarse.resize(probes);
  bricks.resize(fine);
  sees.resize(size_t(h.bricks)*size_t(BrickCells)*BrickCells*BrickCells);
  f.read(reinterpret_cast<char*>(index.data()), std::streamsize(index.size()*sizeof(index[0])));
  f.read(reinterpret_cast<char*>(coarse.data()), std::streamsize(coarse.size()*sizeof(Probe)));
  f.read(reinterpret_cast<char*>(bricks.data()), std::streamsize(bricks.size()*sizeof(Probe)));
  f.read(reinterpret_cast<char*>(sees.data()), std::streamsize(sees.size()*sizeof(sees[0])));
  bool ok = bool(f);
  for(auto i:index)
    ok &= i<=h.bricks;
  if(!ok) {
    *this = SkyVis();
    return false;
    }
  geometryHash = h.geometry;
  qualityTag   = h.quality;
  albedo       = h.albedo;
  origin       = Vec3(h.origin[0], h.origin[1], h.origin[2]);
  cell         = h.cell;
  for(int k=0; k<3; ++k)
    dims[k] = h.dims[k];
  return true;
  }
