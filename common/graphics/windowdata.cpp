#include "windowdata.h"

#include <Tempest/Log>

#include <zenkit/MultiResolutionMesh.hh>
#include <zenkit/Stream.hh>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <map>
#include <tuple>
#include <unordered_map>

#include "resources.h"

using namespace Tempest;

namespace {

struct Painted {
  std::string_view  texture;
  WindowData::Style style;
  WindowData::Side  side;
  float             u0, v0, u1, v1; // the glass in the texture, the painted frame stays outside
  };

// Chosen by looking at the textures of the game. Not windows, although named so: boarded windows (_SMALL_02), the bare hole of about 30 cm in the stone base of the city
// houses (NW_CITY_FACHWERKBASEMENT_WINDOW_01: no glass, lit it looked like a lamp in the wall), the stone disc and
// column of the monastery (_06, _09), the cloth of the window frames (OBJ_CITY_WINDOWOODIN) and pictures
// (BILD_KIRCHE). Facades are on the outside of houses; where they face into a sector of a room, that must not turn them into windows of the room
// Closed shutters: they stay as they are, except where the room behind has a window of its own, see WindowData::shutters
const Painted shutterFields[] = {
  {"NW_CITY_WINDOW_01",                  WindowData::Opening, WindowData::Outside, .386f,.194f, .664f,.550f},
  {"NW_CITY_WINDOW_02",                  WindowData::Opening, WindowData::Outside, .230f,.180f, .750f,.630f},
  {"NW_CITY_WINDOW_03",                  WindowData::Opening, WindowData::Outside, .230f,.180f, .754f,.630f},
  {"NW_CITY_STONEWALL_WINDOW_01",        WindowData::Opening, WindowData::Outside, .408f,.326f, .580f,.606f},
  };

const Painted wallWindows[] = {
  {"NW_CITY_RICH_WINDOW_01",             WindowData::Leaded,  WindowData::Outside, .361f,.221f, .627f,.600f},
  {"OW_OLDCAMP_WINDOW_01",               WindowData::Opening, WindowData::Outside, .422f,.180f, .617f,.766f},
  {"OW_OLDCAMP_WINDOW_02",               WindowData::Opening, WindowData::Outside, .471f,.328f, .568f,.623f},
  {"OW_OLDCAMP_WINDOW_03",               WindowData::Opening, WindowData::Outside, .465f,.299f, .576f,.648f},
  {"OW_OLDCAMP_WINDOWINSIDE_01",         WindowData::Opening, WindowData::Inside,  .443f,.285f, .557f,.637f},
  {"NW_MONASTERY_WINDOW_01",             WindowData::Stained, WindowData::Unknown, .414f,.008f, .541f,1.f  },
  {"NW_MONASTERY_WINDOW_10",             WindowData::Stained, WindowData::Unknown, .416f,.012f, .539f,1.f  },
  {"NW_MONASTERY_WINDOW_11",             WindowData::Stained, WindowData::Unknown, .121f,.121f, .879f,.879f},
  {"NW_SHIP_WALLWINDOWS_01",             WindowData::Lattice, WindowData::Unknown, .070f,.195f, .178f,.281f},
  {"NW_SHIP_WALLWINDOWS_01",             WindowData::Lattice, WindowData::Unknown, .328f,.195f, .432f,.281f},
  {"NW_SHIP_WALLWINDOWS_01",             WindowData::Lattice, WindowData::Unknown, .572f,.195f, .680f,.281f},
  {"NW_SHIP_WALLWINDOWS_01",             WindowData::Lattice, WindowData::Unknown, .818f,.195f, .922f,.281f},
  };

// the glass of the window frames NW_CITY_WINDOW_*; on furniture and walls the texture is something else
const Painted frameGlass = {"OBJ_CITY_WINDOWSTONE_01", WindowData::Leaded, WindowData::Unknown, 0,0,1,1};

struct Corner {
  Vec3 pos;
  Vec2 uv;
  };

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(char& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

static std::string baseName(std::string_view s) {
  auto ret = upper(s);
  auto dot = ret.rfind('.');
  if(dot!=std::string::npos)
    ret.resize(dot);
  return ret;
  }

// [PATCHES] realWindowsSkip
static bool isListed(std::string_view list, std::string_view texture) {
  const auto name = baseName(texture);
  while(!list.empty()) {
    const auto comma = list.find(',');
    auto item = list.substr(0, comma);
    list.remove_prefix(comma==std::string_view::npos ? list.size() : comma+1);
    while(!item.empty() && std::isspace(static_cast<unsigned char>(item.front())))
      item.remove_prefix(1);
    while(!item.empty() && std::isspace(static_cast<unsigned char>(item.back())))
      item.remove_suffix(1);
    const bool prefix = !item.empty() && item.back()=='*';
    if(prefix)
      item.remove_suffix(1);
    if(item.empty())
      continue;
    const auto want = baseName(item);
    if(prefix ? name.starts_with(want) : name==want)
      return true;
    }
  return false;
  }

static bool isTranslucentGlass(const zenkit::Material& m) {
  if(m.alpha_func!=zenkit::AlphaFunction::BLEND && m.alpha_func!=zenkit::AlphaFunction::MULTIPLY &&
     m.alpha_func!=zenkit::AlphaFunction::MULTIPLY_ALT)
    return false;
  if(m.group==zenkit::MaterialGroup::WATER)
    return false;
  const auto name = upper(m.texture);
  for(auto i:{"WINDOW","GLAS","FENSTER"})
    if(name.find(i)!=std::string::npos)
      return true;
  return false;
  }

// Sutherland-Hodgman against one side of the pane in the texture
static void clip(std::vector<Corner>& poly, std::vector<Corner>& tmp, int axis, float bound, float sign) {
  tmp.clear();
  auto dist = [&](const Corner& c) { return sign*((axis==0 ? c.uv.x : c.uv.y) - bound); };
  for(size_t i=0; i<poly.size(); ++i) {
    const Corner& a  = poly[i];
    const Corner& b  = poly[(i+1)%poly.size()];
    const float   da = dist(a), db = dist(b);
    if(da>=0)
      tmp.push_back(a);
    if((da>=0)!=(db>=0)) {
      const float k = da/(da-db);
      tmp.push_back({a.pos + (b.pos-a.pos)*k, a.uv + (b.uv-a.uv)*k});
      }
    }
  poly.swap(tmp);
  }

static float area(const Vec3& a, const Vec3& b, const Vec3& c) {
  return Vec3::crossProduct(b-a, c-a).length()*0.5f;
  }
}

struct WindowData::Builder {
  struct Group {
    Pane              pane;
    Vec3              right, down;   // unit axes of the pane
    Vec3              origin;        // a point of it
    Vec2              originUv;
    Vec2              gradR, gradD;  // texture per cm along the axes
    std::vector<Vec3> vert;
    float             covered = 0;
    float             full    = 0;   // of the whole pane in the texture
    };
  using Key = std::tuple<int,int,int,int,int,int,int,int>;

  WindowData&          out;
  std::string_view     skip;
  std::map<Key,Group>  groups;
  std::vector<Corner>  poly, tmp;

  uint16_t textureId(std::string_view name) {
    for(size_t i=0; i<out.textures.size(); ++i)
      if(out.textures[i]==name)
        return uint16_t(i);
    out.textures.emplace_back(name);
    return uint16_t(out.textures.size()-1);
    }

  void add(const Corner (&c)[3], Vec3 normal, const Painted& w, int rect, std::string_view texture, bool glass, Side side) {
    // the texture is affine over the triangle: position = c0 + T*du + B*dv
    const Vec3  e1  = c[1].pos-c[0].pos, e2 = c[2].pos-c[0].pos;
    const Vec2  d1  = c[1].uv -c[0].uv,  d2 = c[2].uv -c[0].uv;
    const float det = d1.x*d2.y - d2.x*d1.y;
    if(std::abs(det)<1e-6f)
      return;
    const Vec3 t = (e1*d2.y - e2*d1.y)*(1.f/det);
    const Vec3 b = (e2*d1.x - e1*d2.x)*(1.f/det);

    Vec3 geom = Vec3::crossProduct(e1,e2);
    if(geom.length()<1.f)
      return;
    geom = Vec3::normalize(geom);
    if(Vec3::dotProduct(geom,normal)<0)
      geom = geom*(-1.f);

    Vec3 right = Vec3::normalize(t);
    Vec3 down  = b - right*Vec3::dotProduct(b,right);
    if(down.length()<0.001f)
      return;
    down = Vec3::normalize(down);

    const Vec2 lo(std::min({c[0].uv.x,c[1].uv.x,c[2].uv.x}), std::min({c[0].uv.y,c[1].uv.y,c[2].uv.y}));
    const Vec2 hi(std::max({c[0].uv.x,c[1].uv.x,c[2].uv.x}), std::max({c[0].uv.y,c[1].uv.y,c[2].uv.y}));
    const int  k0 = int(std::floor(lo.x-w.u1)), k1 = int(std::ceil(hi.x-w.u0));
    const int  l0 = int(std::floor(lo.y-w.v1)), l1 = int(std::ceil(hi.y-w.v0));
    if(k1-k0>32 || l1-l0>32)
      return;

    for(int k=k0; k<=k1; ++k)
      for(int l=l0; l<=l1; ++l) {
        const float u0 = w.u0+float(k), u1 = w.u1+float(k), v0 = w.v0+float(l), v1 = w.v1+float(l);
        if(hi.x<=u0 || lo.x>=u1 || hi.y<=v0 || lo.y>=v1)
          continue;
        poly.assign(c, c+3);
        clip(poly, tmp, 0, u0,  1.f);
        clip(poly, tmp, 0, u1, -1.f);
        clip(poly, tmp, 1, v0,  1.f);
        clip(poly, tmp, 1, v1, -1.f);
        if(poly.size()<3)
          continue;
        const Vec3 mid = c[0].pos + t*(0.5f*(u0+u1)-c[0].uv.x) + b*(0.5f*(v0+v1)-c[0].uv.y);
        const Key  key(textureId(texture), rect, int(std::round(mid.x/20.f)), int(std::round(mid.y/20.f)),
                       int(std::round(mid.z/20.f)), int(std::round(geom.x*3.f)), int(std::round(geom.y*3.f)),
                       int(std::round(geom.z*3.f)));
        auto& g = groups[key];
        if(g.vert.empty()) {
          g.pane.normal  = geom;
          g.pane.texture = textureId(texture);
          g.pane.style   = w.style;
          g.pane.glass   = glass;
          g.pane.side    = side;
          g.right        = right;
          g.down         = down;
          g.origin       = c[0].pos;
          g.originUv     = c[0].uv;
          // texture per cm along the axes: the inverse of (t,b) applied to them
          const float tt  = Vec3::dotProduct(t,t), tb = Vec3::dotProduct(t,b), bb = Vec3::dotProduct(b,b);
          const float inv = 1.f/(tt*bb-tb*tb);
          auto grad = [&](const Vec3& dir) {
            const float pt = Vec3::dotProduct(t,dir), pb = Vec3::dotProduct(b,dir);
            return Vec2((bb*pt-tb*pb)*inv, (tt*pb-tb*pt)*inv);
            };
          g.gradR = grad(right);
          g.gradD = grad(down);
          g.full  = area(Vec3(), t*(w.u1-w.u0), b*(w.v1-w.v0))*2.f;
          }
        for(size_t i=2; i<poly.size(); ++i) {
          g.vert.push_back(poly[0].pos);
          g.vert.push_back(poly[i-1].pos);
          g.vert.push_back(poly[i].pos);
          g.covered += area(poly[0].pos, poly[i-1].pos, poly[i].pos);
          }
        }
    }

  void finish() {
    for(auto& [key,g]:groups) {
      // slivers: texture coordinates that run a little over the edge of the texture
      if(g.covered<200.f || (!g.pane.glass && g.covered<g.full*0.12f))
        continue;
      Vec2 lo(1e9f,1e9f), hi(-1e9f,-1e9f);
      for(auto& p:g.vert) {
        const Vec3 d = p-g.origin;
        const Vec2 q(Vec3::dotProduct(d,g.right), Vec3::dotProduct(d,g.down));
        lo.x = std::min(lo.x,q.x); hi.x = std::max(hi.x,q.x);
        lo.y = std::min(lo.y,q.y); hi.y = std::max(hi.y,q.y);
        }
      const Vec2 mid  = (lo+hi)*0.5f;
      const Vec2 half = (hi-lo)*0.5f;
      if(half.x<5.f || half.y<5.f)
        continue;
      Pane p = g.pane;
      p.center = g.origin + g.right*mid.x + g.down*mid.y;
      p.u      = g.right*half.x;
      p.v      = g.down *half.y;
      p.uv     = g.originUv + g.gradR*mid.x + g.gradD*mid.y;
      p.uvU    = g.gradR*half.x;
      p.uvV    = g.gradD*half.y;
      p.firstVertex = uint32_t(out.vertices.size());
      p.vertexCount = uint32_t(g.vert.size());
      out.vertices.insert(out.vertices.end(), g.vert.begin(), g.vert.end());
      out.panes.push_back(p);
      }
    }

  void addMaterial(const zenkit::Material& m, const Corner (&c)[3], const Vec3& normal, bool frame, Side side) {
    if(!skip.empty() && isListed(skip, m.texture))
      return;
    if(isTranslucentGlass(m)) {
      const Painted whole = {"", Stained, Unknown, 0,0,1,1};
      add(c, normal, whole, 0, m.texture, true, side);
      return;
      }
    const auto name = baseName(m.texture);
    if(frame) {
      if(name==frameGlass.texture)
        add(c, normal, frameGlass, 0, m.texture, false, side);
      return;
      }
    int rect = 0;
    for(auto& w:wallWindows) {
      if(name==w.texture)
        add(c, normal, w, rect, m.texture, false, w.side!=Unknown ? w.side : side);
      ++rect;
      }
    for(auto& w:shutterFields) {
      if(name==w.texture)
        add(c, normal, w, rect, m.texture, false, w.side);
      ++rect;
      }
    }

  void addWorldMesh(const zenkit::Mesh& mesh) {
    std::vector<uint8_t> wanted(mesh.materials.size(), 0);
    for(size_t i=0; i<mesh.materials.size(); ++i) {
      auto& m = mesh.materials[i];
      const auto name = baseName(m.texture);
      wanted[i] = isTranslucentGlass(m);
      for(auto& w:wallWindows)
        wanted[i] |= (name==w.texture);
      for(auto& w:shutterFields)
        wanted[i] |= (name==w.texture);
      }
    const auto& poly = mesh.polygons;
    for(size_t i=0; i<poly.material_indices.size(); ++i) {
      const uint32_t mat = poly.material_indices[i];
      if(mat>=wanted.size() || !wanted[mat])
        continue;
      Corner c[3];
      for(size_t r=0; r<3; ++r) {
        const auto& p  = mesh.vertices[poly.vertex_indices  [i*3+r]];
        const auto& uv = mesh.features[poly.feature_indices[i*3+r]].texture;
        c[r] = {Vec3(p.x,p.y,p.z), Vec2(uv.x,uv.y)};
        }
      const auto& n = mesh.features[poly.feature_indices[i*3]].normal;
      addMaterial(mesh.materials[mat], c, Vec3(n.x,n.y,n.z), false, Unknown);
      }
    }

  std::unordered_map<std::string,std::unique_ptr<zenkit::MultiResolutionMesh>> meshes;

  const zenkit::MultiResolutionMesh* loadMesh(const std::string& name) {
    auto it = meshes.find(name);
    if(it!=meshes.end())
      return it->second.get();
    std::unique_ptr<zenkit::MultiResolutionMesh> ret;
    if(const auto* entry = Resources::vdfsIndex().find(name + ".MRM")) {
      try {
        auto reader = entry->open_read();
        ret = std::make_unique<zenkit::MultiResolutionMesh>();
        ret->load(reader.get());
        }
      catch(const std::exception& e) {
        Log::e("windows: unable to read ",name,": ",e.what());
        ret.reset();
        }
      }
    return meshes.emplace(name, std::move(ret)).first->second.get();
    }

  // the bounds of what stands near a window. From the mesh: the boxes the world file keeps are often cubes of some metres
  // around a lamp, a fire or a carpet
  void addObject(const zenkit::VirtualObject& vob) {
    if(vob.visual==nullptr || vob.type==zenkit::VirtualObjectType::oCItem || !vob.show_visual)
      return;
    const auto type = vob.visual->type;
    if(type==zenkit::VisualType::PARTICLE_EFFECT || type==zenkit::VisualType::AI_CAMERA || type==zenkit::VisualType::DECAL)
      return;
    // the frames of windows are known as panes
    const auto name = baseName(vob.visual->name);
    // plants stand out of doors and their leaves are air for the most part
    if(name.starts_with("NW_CITY_WINDOW_") || name.starts_with("NW_NATURE_"))
      return;
    const Vec3 at(vob.position.x, vob.position.y, vob.position.z);
    const bool close = std::any_of(out.panes.begin(), out.panes.end(), [&at](const Pane& p) {
      return !p.glass && (p.center-at).quadLength()<700.f*700.f;
      });
    if(!close)
      return;

    const auto* mesh = (type==zenkit::VisualType::MESH || type==zenkit::VisualType::MULTI_RESOLUTION_MESH) ? loadMesh(name) : nullptr;
    if(mesh==nullptr) {
      // models such as beds and chests: the box of the world file, if it is not one of the cubes
      const auto& b = vob.bbox;
      const float x = b.max.x-b.min.x, y = b.max.y-b.min.y, z = b.max.z-b.min.z;
      if(std::max({x,y,z})<480.f)
        out.objects.push_back({Vec3(b.min.x,b.min.y,b.min.z), Vec3(b.max.x,b.max.y,b.max.z)});
      return;
      }
    // a box for every triangle: the box of a whole bed or fireplace takes much air with it
    const auto& rot = vob.rotation;
    auto place = [&](const zenkit::Vec3& v) {
      return at + Vec3(rot.columns[0].x*v.x + rot.columns[1].x*v.y + rot.columns[2].x*v.z,
                       rot.columns[0].y*v.x + rot.columns[1].y*v.y + rot.columns[2].y*v.z,
                       rot.columns[0].z*v.x + rot.columns[1].z*v.y + rot.columns[2].z*v.z);
      };
    for(const auto& sm:mesh->sub_meshes)
      for(const auto& t:sm.triangles) {
        Box box = {Vec3(1e9f,1e9f,1e9f), Vec3(-1e9f,-1e9f,-1e9f)};
        for(size_t r=0; r<3; ++r) {
          const Vec3 q = place(mesh->positions[sm.wedges[t.wedges[r]].index]);
          box.lo = Vec3(std::min(box.lo.x,q.x), std::min(box.lo.y,q.y), std::min(box.lo.z,q.z));
          box.hi = Vec3(std::max(box.hi.x,q.x), std::max(box.hi.y,q.y), std::max(box.hi.z,q.z));
          }
        out.objects.push_back(box);
        }
    }

  void addVob(const zenkit::VirtualObject& vob) {
    if(vob.visual==nullptr || vob.type==zenkit::VirtualObjectType::oCItem || !vob.show_visual)
      return;
    if(vob.visual->type!=zenkit::VisualType::MESH && vob.visual->type!=zenkit::VisualType::MULTI_RESOLUTION_MESH)
      return;
    const auto name  = baseName(vob.visual->name);
    const bool frame = name.starts_with("NW_CITY_WINDOW_");
    // Furniture uses the textures of walls, so of the meshes only the window frames count, and real glass of a mesh
    // that is called a window: no mesh of the installed games and mods has any
    if(!frame && name.find("WINDOW")==std::string::npos && name.find("FENSTER")==std::string::npos &&
       name.find("GLAS")==std::string::npos)
      return;
    const auto* mesh = loadMesh(name);
    if(mesh==nullptr)
      return;
    const Side side = !frame ? Unknown :
                      name.find("_IN_") !=std::string::npos ? Inside :
                      name.find("_OUT_")!=std::string::npos ? Outside : Unknown;

    const auto& rot = vob.rotation;
    auto turn = [&rot](const zenkit::Vec3& v) {
      return Vec3(rot.columns[0].x*v.x + rot.columns[1].x*v.y + rot.columns[2].x*v.z,
                  rot.columns[0].y*v.x + rot.columns[1].y*v.y + rot.columns[2].y*v.z,
                  rot.columns[0].z*v.x + rot.columns[1].z*v.y + rot.columns[2].z*v.z);
      };
    const Vec3 at(vob.position.x, vob.position.y, vob.position.z);

    for(const auto& sm:mesh->sub_meshes) {
      if(!isTranslucentGlass(sm.mat) && !(frame && baseName(sm.mat.texture)==frameGlass.texture))
        continue;
      for(const auto& t:sm.triangles) {
        Corner c[3];
        Vec3   n;
        for(size_t r=0; r<3; ++r) {
          const auto& w = sm.wedges[t.wedges[r]];
          c[r] = {turn(mesh->positions[w.index]) + at, Vec2(w.texture.x,w.texture.y)};
          n    = turn(w.normal);
          }
        addMaterial(sm.mat, c, n, frame, side);
        }
      }
    }
  };

static uint64_t nextSerial() {
  static std::atomic<uint64_t> count{0};
  return ++count;
  }

void WindowData::renew() {
  serial = nextSerial();
  }

WindowData::WindowData(const zenkit::Mesh& mesh, const zenkit::World& world, std::string_view skip) : serial(nextSerial()) {
  Builder b{*this, skip, {}, {}, {}, {}};
  b.addWorldMesh(mesh);
  std::vector<const zenkit::VirtualObject*> stack;
  for(auto& vob:world.world_vobs)
    stack.push_back(vob.get());
  while(!stack.empty()) {
    auto* vob = stack.back();
    stack.pop_back();
    for(auto& child:vob->children)
      stack.push_back(child.get());
    b.addVob(*vob);
    }
  b.finish();
  // the shutters are kept apart from the windows
  std::erase_if(panes, [this](const Pane& p) {
    const auto name = baseName(textures[p.texture]);
    for(auto& w:shutterFields)
      if(name==w.texture) {
        shutters.push_back(p);
        return true;
        }
    return false;
    });
  for(auto& vob:world.world_vobs)
    stack.push_back(vob.get());
  while(!stack.empty()) {
    auto* vob = stack.back();
    stack.pop_back();
    for(auto& child:vob->children)
      stack.push_back(child.get());
    b.addObject(*vob);
    }

  size_t glass = 0;
  for(auto& p:panes)
    glass += p.glass ? 1 : 0;
  if(!panes.empty())
    Log::i("windows: ",panes.size()," panes, ",glass," of them real glass");
  }
