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

static bool near(const Poly& t, const WindowHole& h, float depth) {
  Vec3 lo(1e9f,1e9f,1e9f), hi(-1e9f,-1e9f,-1e9f);
  for(auto& c:t) {
    lo = Vec3(std::min(lo.x,c.at.x), std::min(lo.y,c.at.y), std::min(lo.z,c.at.z));
    hi = Vec3(std::max(hi.x,c.at.x), std::max(hi.y,c.at.y), std::max(hi.z,c.at.z));
    }
  return hi.x>-h.halfW && lo.x<h.halfW && hi.y>-h.halfH && lo.y<h.halfH && hi.z>-4.f && lo.z<depth;
  }

// the part inside the prism of the opening
static Poly within(Poly p, const WindowHole& h, float depth) {
  p = clip(p, 0, -h.halfW,  1.f);
  p = clip(p, 0,  h.halfW, -1.f);
  p = clip(p, 1, -h.halfH,  1.f);
  p = clip(p, 1,  h.halfH, -1.f);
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
  float outer = 1e9f, inner = wall;
  const float depth = wall+4.f;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    const uint32_t mat = mesh.polygons.material_indices[i];
    Poly t = triangle(mesh, i, h);
    if(!near(t, h, depth) || mat>=mesh.materials.size() || !isWall(mesh.materials[mat]))
      continue;
    const int  side = facing(t, h);
    const Poly in   = within(t, h, depth);
    const float a   = area(in);
    if(a<2.f)
      continue;
    float z0 = 1e9f, z1 = -1e9f;
    for(auto& c:in) {
      z0 = std::min(z0,c.at.z);
      z1 = std::max(z1,c.at.z);
      }
    if(side>0 && z1<wall-6.f) {
      if(outer<1e8f && std::abs(z0-outer)>2.5f)
        return false;
      outer = std::min(outer,z0);
      outerArea += a;
      }
    else if(side<0 && z0>wall-3.f && z1<wall+3.f) {
      innerArea += a;
      inner = z0;
      if(a>biggest) {
        biggest    = a;
        h.material = mat;
        h.light    = mesh.features[mesh.polygons.feature_indices[i*3]].light;
        }
      }
    else {
      return false; // a beam, a floor or the like in the wall
      }
    }
  const float full = 4.f*h.halfW*h.halfH;
  if(outer>1e8f || outerArea<0.96f*full || innerArea<0.96f*full || outerArea>1.06f*full || innerArea>1.06f*full)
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
      if(facing(t,h)==0 || area(within(t, h, h.inner+4.f))<0.5f)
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
        const Poly mid = clip(clip(p, 0, -h.halfW, 1.f), 0, h.halfW, -1.f);
        for(auto& q:{clip(p, 0, -h.halfW, -1.f), clip(p, 0, h.halfW, 1.f),
                     clip(mid, 1, -h.halfH, -1.f), clip(mid, 1, h.halfH, 1.f)})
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
    const Vec3 up(0,1,0), into = h.normal*(-1.f);
    auto at = [&](float x, float y, float z) { return h.center + h.side*x + up*y + into*z; };
    struct Face { float x0,y0, x1,y1; Vec3 normal; };
    const Face faces[4] = {
      {-h.halfW,-h.halfH, -h.halfW, h.halfH, h.side       },
      { h.halfW, h.halfH,  h.halfW,-h.halfH, h.side*(-1.f)},
      { h.halfW,-h.halfH, -h.halfW,-h.halfH, up           },
      {-h.halfW, h.halfH,  h.halfW, h.halfH, up*(-1.f)    },
      };
    for(auto& f:faces) {
      const float len = std::abs(f.x1-f.x0) + std::abs(f.y1-f.y0);
      Corner q[4];
      q[0].pos = at(f.x0,f.y0,h.outer); q[0].uv = Vec2(0,       h.outer/200.f);
      q[1].pos = at(f.x1,f.y1,h.outer); q[1].uv = Vec2(len/200, h.outer/200.f);
      q[2].pos = at(f.x1,f.y1,h.inner); q[2].uv = Vec2(len/200, h.inner/200.f);
      q[3].pos = at(f.x0,f.y0,h.inner); q[3].uv = Vec2(0,       h.inner/200.f);
      for(auto& c:q)
        c.normal = f.normal;
      for(auto k:{std::array<int,3>{0,1,2}, std::array<int,3>{0,2,3}}) {
        Corner c[3] = {q[k[0]], q[k[1]], q[k[2]]};
        const Vec3 g = Vec3::crossProduct(c[1].pos-c[0].pos, c[2].pos-c[0].pos);
        if(Vec3::dotProduct(g,f.normal)*winding<0)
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
    if(std::abs(at.x)<h.halfW+40.f && std::abs(at.y)<h.halfH+60.f && at.z>-60.f && at.z<h.inner+40.f)
      return true;
    }
  return false;
  }
