#include "windowholes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

using namespace Tempest;

namespace {

struct Corner {
  Vec3 at;       // x along the wall, y up, z into it, from the middle of the hole
  Vec3 pos;
  Vec2 uv;
  Vec3 normal;
  };

using Poly = std::vector<Corner>;

static Corner mix(const Corner& a, const Corner& b, float k) {
  Corner c;
  c.at     = a.at     + (b.at    -a.at    )*k;
  c.pos    = a.pos    + (b.pos   -a.pos   )*k;
  c.uv     = a.uv     + (b.uv    -a.uv    )*k;
  c.normal = a.normal + (b.normal-a.normal)*k;
  return c;
  }

// the part of the polygon with sign*(at[axis]-bound) >= 0
static Poly clip(const Poly& in, int axis, float bound, float sign) {
  Poly ret;
  auto dist = [&](const Corner& c) { return sign*((axis==0 ? c.at.x : (axis==1 ? c.at.y : c.at.z)) - bound); };
  for(size_t i=0; i<in.size(); ++i) {
    const Corner& a  = in[i];
    const Corner& b  = in[(i+1)%in.size()];
    const float   da = dist(a), db = dist(b);
    if(da>=0)
      ret.push_back(a);
    if((da>=0)!=(db>=0))
      ret.push_back(mix(a, b, da/(da-db)));
    }
  if(ret.size()<3)
    ret.clear();
  return ret;
  }

static float area(const Poly& p) {
  float ret = 0;
  for(size_t i=2; i<p.size(); ++i)
    ret += Vec3::crossProduct(p[i-1].pos-p[0].pos, p[i].pos-p[0].pos).length()*0.5f;
  return ret;
  }

// portals of rooms are part of the mesh, but not walls
static bool isWall(const zenkit::Material& m) {
  const std::string_view n = m.name;
  return !(n.starts_with("P:") || n.starts_with("PI:") || n.starts_with("PN:"));
  }

static Vec3 toLocal(const WindowHole& h, const Vec3& p) {
  const Vec3 d = p - h.center;
  return Vec3(Vec3::dotProduct(d,h.side), d.y, -Vec3::dotProduct(d,h.normal));
  }

static Poly triangle(const zenkit::Mesh& mesh, size_t i, const WindowHole& h) {
  Poly ret(3);
  for(size_t r=0; r<3; ++r) {
    const auto& v = mesh.vertices[mesh.polygons.vertex_indices [i*3+r]];
    const auto& f = mesh.features[mesh.polygons.feature_indices[i*3+r]];
    ret[r].pos    = Vec3(v.x,v.y,v.z);
    ret[r].at     = toLocal(h, ret[r].pos);
    ret[r].uv     = Vec2(f.texture.x,f.texture.y);
    ret[r].normal = Vec3(f.normal.x,f.normal.y,f.normal.z);
    }
  return ret;
  }

struct Opening {
  float x0, x1, y0, y1;
  };

static Opening outerRect(const WindowHole& h) { return {-h.halfW, h.halfW, -h.halfH, h.halfH}; }
static Opening innerRect(const WindowHole& h) { return {h.shiftX-h.innerW, h.shiftX+h.innerW, h.shiftY-h.innerH, h.shiftY+h.innerH}; }
static Opening both(const WindowHole& h) {
  const Opening a = outerRect(h), b = innerRect(h);
  return {std::min(a.x0,b.x0), std::max(a.x1,b.x1), std::min(a.y0,b.y0), std::max(a.y1,b.y1)};
  }

static bool near(const Poly& t, const WindowHole& h, float depth) {
  Vec3 lo(1e9f,1e9f,1e9f), hi(-1e9f,-1e9f,-1e9f);
  for(auto& c:t) {
    lo = Vec3(std::min(lo.x,c.at.x), std::min(lo.y,c.at.y), std::min(lo.z,c.at.z));
    hi = Vec3(std::max(hi.x,c.at.x), std::max(hi.y,c.at.y), std::max(hi.z,c.at.z));
    }
  const Opening r = both(h);
  return hi.x>r.x0 && lo.x<r.x1 && hi.y>r.y0 && lo.y<r.y1 && hi.z>-4.f && lo.z<depth;
  }

// the part inside the prism of the opening
static Poly within(Poly p, const Opening& r, float depth) {
  p = clip(p, 0, r.x0,  1.f);
  p = clip(p, 0, r.x1, -1.f);
  p = clip(p, 1, r.y0,  1.f);
  p = clip(p, 1, r.y1, -1.f);
  p = clip(p, 2, -4.f,      1.f);
  p = clip(p, 2,  depth,   -1.f);
  return p;
  }

// towards which side of the wall a triangle faces: +1 street, -1 room, 0 neither
static int facing(const Poly& t, const WindowHole& h) {
  Vec3 g = Vec3::crossProduct(t[1].pos-t[0].pos, t[2].pos-t[0].pos);
  if(g.length()<0.001f)
    return 0;
  g = Vec3::normalize(g);
  if(Vec3::dotProduct(g, t[0].normal+t[1].normal+t[2].normal)<0)
    g = g*(-1.f);
  const float d = Vec3::dotProduct(g, h.normal);
  return d>0.93f ? 1 : (d<-0.93f ? -1 : 0);
  }
}

bool WindowHoles::fits(const zenkit::Mesh& mesh, WindowHole& h, float wall) {
  float outerArea = 0, innerArea = 0, biggest = 0;
  float outer = 1e9f, inner = -1e9f;
  const float depth = wall+10.f;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    const uint32_t mat = mesh.polygons.material_indices[i];
    Poly t = triangle(mesh, i, h);
    if(!near(t, h, depth) || mat>=mesh.materials.size() || !isWall(mesh.materials[mat]))
      continue;
    const int  side = facing(t, h);
    // each face against its own opening, anything else against both
    const Poly in   = within(t, side>0 ? outerRect(h) : (side<0 ? innerRect(h) : both(h)), depth);
    const float a   = area(in);
    if(a<2.f)
      continue;
    float z0 = 1e9f, z1 = -1e9f;
    for(auto& c:in) {
      z0 = std::min(z0,c.at.z);
      z1 = std::max(z1,c.at.z);
      }
    // the faces of walls are not quite flat: planks stand out by some cm, old walls lean
    if(side>0 && z1<wall-6.f) {
      if(outer<1e8f && std::abs(z0-outer)>9.f)
        return false;
      outer = std::min(outer,z0);
      outerArea += a;
      }
    else if(side<0 && z0>wall-10.f && z1<wall+9.f) {
      innerArea += a;
      inner = std::max(inner,z1);
      if(a>biggest) {
        biggest    = a;
        h.material = mat;
        h.light    = mesh.features[mesh.polygons.feature_indices[i*3]].light;
        }
      }
    else {
      return false;
      }
    }
  const float full = 4.f*h.halfW*h.halfH, fullIn = 4.f*h.innerW*h.innerH;
  if(outer>1e8f || outerArea<0.96f*full || innerArea<0.96f*fullIn || outerArea>1.06f*full || innerArea>1.06f*fullIn)
    return false;
  h.outer = outer;
  h.inner = inner;
  return true;
  }

zenkit::Mesh WindowHoles::cut(const zenkit::Mesh& mesh) const {
  zenkit::Mesh ret = mesh;
  auto& poly = ret.polygons;

  zenkit::PolygonList out;
  auto copy = [&](size_t i) {
    out.material_indices.push_back(poly.material_indices[i]);
    if(i<poly.lightmap_indices.size())
      out.lightmap_indices.push_back(poly.lightmap_indices[i]);
    if(i<poly.flags.size())
      out.flags.push_back(poly.flags[i]);
    };
  auto emit = [&](const Corner (&c)[3], uint32_t mat, uint32_t light, size_t like) {
    for(auto& v:c) {
      out.vertex_indices .push_back(uint32_t(ret.vertices.size()));
      out.feature_indices.push_back(uint32_t(ret.features.size()));
      ret.vertices.push_back(zenkit::Vec3(v.pos.x,v.pos.y,v.pos.z));
      zenkit::VertexFeature f = {};
      f.texture = zenkit::Vec2(v.uv.x,v.uv.y);
      f.light   = light;
      f.normal  = zenkit::Vec3(v.normal.x,v.normal.y,v.normal.z);
      ret.features.push_back(f);
      }
    out.material_indices.push_back(mat);
    if(like<poly.lightmap_indices.size())
      out.lightmap_indices.push_back(-1);
    if(like<poly.flags.size())
      out.flags.push_back(poly.flags[like]);
    };

  // which way round the triangles of this mesh go, seen from their front
  float winding = 1;
  std::vector<size_t> sample(holes.size(), size_t(-1));

  const size_t count = poly.material_indices.size();
  for(size_t i=0; i<count; ++i) {
    std::vector<Poly> parts;
    bool touched = false;
    const uint32_t mat = poly.material_indices[i];
    for(size_t r=0; r<holes.size(); ++r) {
      auto& h = holes[r];
      Poly t = triangle(mesh, i, h);
      if(!near(t, h, h.inner+4.f) || mat>=mesh.materials.size() || !isWall(mesh.materials[mat]))
        continue;
      const int side = facing(t,h);
      const Opening open = side>0 ? outerRect(h) : innerRect(h);
      if(side==0 || area(within(t, open, h.inner+4.f))<0.5f)
        continue;
      if(!touched) {
        parts.push_back(triangle(mesh, i, h));
        touched = true;
        sample[r] = i;
        const Vec3 g = Vec3::crossProduct(t[1].pos-t[0].pos, t[2].pos-t[0].pos);
        winding = Vec3::dotProduct(g, t[0].normal+t[1].normal+t[2].normal)<0 ? -1.f : 1.f;
        }
      // what lies left, right, below and above of the opening
      std::vector<Poly> next;
      for(auto& p:parts) {
        for(auto& c:p)
          c.at = toLocal(h, c.pos);
        const Poly mid = clip(clip(p, 0, open.x0, 1.f), 0, open.x1, -1.f);
        for(auto& q:{clip(p, 0, open.x0, -1.f), clip(p, 0, open.x1, 1.f),
                     clip(mid, 1, open.y0, -1.f), clip(mid, 1, open.y1, 1.f)})
          if(!q.empty() && area(q)>0.2f)
            next.push_back(q);
        }
      parts = std::move(next);
      }
    if(!touched) {
      for(size_t r=0; r<3; ++r) {
        out.vertex_indices .push_back(poly.vertex_indices [i*3+r]);
        out.feature_indices.push_back(poly.feature_indices[i*3+r]);
        }
      copy(i);
      continue;
      }
    const uint32_t light = mesh.features[poly.feature_indices[i*3]].light;
    for(auto& p:parts)
      for(size_t r=2; r<p.size(); ++r) {
        const Corner c[3] = {p[0], p[r-1], p[r]};
        emit(c, mat, light, i);
        }
    }

  // the sides of the openings
  for(size_t r=0; r<holes.size(); ++r) {
    auto& h = holes[r];
    if(sample[r]==size_t(-1))
      continue;
    const Vec3 up(0,1,0), into = h.normal*(-1.f);
    auto at = [&](float x, float y, float z) { return h.center + h.side*x + up*y + into*z; };
    // from the rectangle on the outer face to the one on the inner face
    const Opening a = outerRect(h), b = innerRect(h);
    const Vec3 middle = at(0.25f*(a.x0+a.x1+b.x0+b.x1), 0.25f*(a.y0+a.y1+b.y0+b.y1), 0.5f*(h.outer+h.inner));
    const float ax[4] = {a.x0, a.x1, a.x1, a.x0}, ay[4] = {a.y0, a.y0, a.y1, a.y1};
    const float bx[4] = {b.x0, b.x1, b.x1, b.x0}, by[4] = {b.y0, b.y0, b.y1, b.y1};
    for(int e=0; e<4; ++e) {
      const int n = (e+1)%4;
      const float len = std::abs(ax[n]-ax[e]) + std::abs(ay[n]-ay[e]);
      Corner q[4];
      q[0].pos = at(ax[e],ay[e],h.outer); q[0].uv = Vec2(0,       h.outer/200.f);
      q[1].pos = at(ax[n],ay[n],h.outer); q[1].uv = Vec2(len/200, h.outer/200.f);
      q[2].pos = at(bx[n],by[n],h.inner); q[2].uv = Vec2(len/200, h.inner/200.f);
      q[3].pos = at(bx[e],by[e],h.inner); q[3].uv = Vec2(0,       h.inner/200.f);
      Vec3 normal = Vec3::crossProduct(q[1].pos-q[0].pos, q[3].pos-q[0].pos);
      if(normal.length()<0.01f)
        continue;
      normal = Vec3::normalize(normal);
      if(Vec3::dotProduct(normal, middle-(q[0].pos+q[2].pos)*0.5f)<0)
        normal = normal*(-1.f);
      for(auto& c:q)
        c.normal = normal;
      for(auto k:{std::array<int,3>{0,1,2}, std::array<int,3>{0,2,3}}) {
        Corner c[3] = {q[k[0]], q[k[1]], q[k[2]]};
        const Vec3 g = Vec3::crossProduct(c[1].pos-c[0].pos, c[2].pos-c[0].pos);
        if(Vec3::dotProduct(g,normal)*winding<0)
          std::swap(c[1],c[2]);
        emit(c, h.material, h.light, sample[r]);
        }
      }
    }
  poly = std::move(out);
  return ret;
  }

bool WindowHoles::isHoledFrame(const Vec3& pos) const {
  for(auto& h:holes) {
    const Vec3 at = toLocal(h, pos);
    const Opening r  = at.z<h.inner*0.5f ? outerRect(h) : innerRect(h);
    if(at.x>r.x0-25.f && at.x<r.x1+25.f && at.y>r.y0-45.f && at.y<r.y1+45.f && at.z>-60.f && at.z<h.inner+40.f)
      return true;
    }
  return false;
  }
