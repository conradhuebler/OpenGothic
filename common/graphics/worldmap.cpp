#include "worldmap.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numeric>
#include <string>
#include <unordered_map>
#include <thread>

static constexpr float NoHeight = -std::numeric_limits<float>::max();

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    if(c>='a' && c<='z')
      c = char(c-'a'+'A');
  return ret;
  }

static bool has(const std::string& s, const char* part) {
  return s.find(part)!=std::string::npos;
  }

// f(begin,end) over bands of rows, one thread per band
template<class F>
static void parallel(int rows, const F& f) {
  const int n = std::clamp(int(std::thread::hardware_concurrency()), 1, 8);
  std::vector<std::thread> th;
  for(int i=1; i<n; ++i)
    th.emplace_back([&,i]{ f(rows*i/n, rows*(i+1)/n); });
  f(0, rows/n);
  for(auto& t:th)
    t.join();
  }

WorldMap::Kind WorldMap::kindOf(const zenkit::Material& m) {
  if(m.group==zenkit::MaterialGroup::WATER) {
    const auto name = upper(m.texture);
    return has(name,"FALL") ? None : Water;
    }
  const auto name = upper(m.texture);
  if(name.empty() || has(name,"DECAL") || has(name,"ALPHA") || has(name,"OCCLUDER") || has(name,"WFALL") ||
     has(name,"WATERFALL") || has(name,"BARK") || has(name,"PLANT") || has(name,"ROPE") || has(name,"SPIDER"))
    return None;
  if(has(name,"NATURE_TREE") || has(name,"NEEDLE") || has(name,"BRANCH") || has(name,"LEAVE"))
    return Leaves;
  if((has(name,"ROOF") || has(name,"DACH") || has(name,"STRAWHUT") || has(name,"TENT") ||
      has(name,"SHIP_WOODWALL") || has(name,"SHIP_HULL")) && !has(name,"INSIDE"))
    return Roof;
  if((has(name,"PATH") || has(name,"PFLASTER") || has(name,"_WEG") || has(name,"STREET")) &&
     !has(name,"TRANS") && !has(name,"BORDER"))
    return Path;
  return Ground;
  }

WorldMap::WorldMap(const zenkit::World& world) {
  auto& mesh = world.world_mesh;
  auto& idx  = mesh.polygons.vertex_indices;
  auto& mat  = mesh.polygons.material_indices;

  std::vector<Kind> kinds(mesh.materials.size());
  for(size_t i=0; i<kinds.size(); ++i)
    kinds[i] = kindOf(mesh.materials[i]);

  // Bounds of what one can walk: the connected parts of the way net. A point on its own, as the one dead bodies are
  // put at or a ship far out, does not stretch the map
  if(world.way_net!=nullptr) {
    auto& points = world.way_net->points;
    std::unordered_map<const zenkit::WayPoint*,size_t> index;
    for(size_t i=0; i<points.size(); ++i)
      index[points[i].get()] = i;
    std::vector<size_t> parent(points.size());
    std::iota(parent.begin(), parent.end(), size_t(0));
    auto root = [&](size_t i) {
      while(parent[i]!=i)
        i = parent[i] = parent[parent[i]];
      return i;
      };
    for(auto& [u,v]:world.way_net->edges) {
      auto iu = index.find(u.get()), iv = index.find(v.get());
      if(iu!=index.end() && iv!=index.end())
        parent[root(iu->second)] = root(iv->second);
      }
    std::vector<size_t> size(points.size(),0);
    for(size_t i=0; i<points.size(); ++i)
      ++size[root(i)];
    const size_t largest = size.empty() ? 0 : *std::max_element(size.begin(), size.end());
    bool first = true;
    for(size_t i=0; i<points.size(); ++i) {
      if(size[root(i)]<std::min<size_t>(5,largest))
        continue;
      const float x = points[i]->position.x, z = points[i]->position.z;
      if(first)
        ways = {x,z,x,z};
      ways = {std::min(ways.x0,x), std::min(ways.z0,z), std::max(ways.x1,x), std::max(ways.z1,z)};
      first = false;
      }
    }

  // Ceilings over the ways, coarse: enough to tell a cave from the open
  constexpr int Coarse = 512;
  std::vector<float> ceiling;
  const float cw = std::max(ways.w(),1.f)/float(Coarse), ch = std::max(ways.h(),1.f)/float(Coarse);
  if(!ways.isEmpty())
    ceiling.assign(Coarse*Coarse, NoHeight);

  tris.reserve(mat.size()/2);
  for(size_t i=0; i<mat.size(); ++i) {
    if(mat[i]>=kinds.size() || i*3+2>=idx.size())
      continue;
    Kind kind = kinds[mat[i]];
    if(kind==None)
      continue;
    Tri t;
    for(size_t r=0; r<3; ++r) {
      const auto& v = mesh.vertices[idx[i*3+r]];
      t.x[r] = v.x;
      t.y[r] = v.y;
      t.z[r] = v.z;
      }
    const float ux = t.x[1]-t.x[0], uy = t.y[1]-t.y[0], uz = t.z[1]-t.z[0];
    const float vx = t.x[2]-t.x[0], vy = t.y[2]-t.y[0], vz = t.z[2]-t.z[0];
    const float nx = uy*vz-uz*vy, ny = uz*vx-ux*vz, nz = ux*vy-uy*vx;
    const float len = std::sqrt(nx*nx+ny*ny+nz*nz);
    if(len<=0.f)
      continue;
    const float up = -ny/len; // by the winding of the level
    if(kind==Leaves) {
      // crowns that are part of the level mesh: one tree for a triangle of them of some size
      if(len>2.f*1e4f*4.f && (i%3)==0)
        trees.push_back({(t.x[0]+t.x[1]+t.x[2])/3.f, (t.z[0]+t.z[1]+t.z[2])/3.f, has(upper(mesh.materials[mat[i]].texture),"NEEDLE")});
      continue;
      }
    if(up<-0.5f && !ceiling.empty()) {
      const float x0 = std::min({t.x[0],t.x[1],t.x[2]}), x1 = std::max({t.x[0],t.x[1],t.x[2]});
      const float z0 = std::min({t.z[0],t.z[1],t.z[2]}), z1 = std::max({t.z[0],t.z[1],t.z[2]});
      const float y  = std::max({t.y[0],t.y[1],t.y[2]});
      for(int z=std::max(0,int((z0-ways.z0)/ch)); z<=std::min(Coarse-1,int((z1-ways.z0)/ch)); ++z)
        for(int x=std::max(0,int((x0-ways.x0)/cw)); x<=std::min(Coarse-1,int((x1-ways.x0)/cw)); ++x) {
          auto& c = ceiling[size_t(z*Coarse+x)];
          c = std::max(c,y);
          }
      }
    const float minUp = (kind==Roof) ? 0.15f : 0.35f;
    if(kind!=Water && up<minUp)
      continue;
    t.kind = kind;
    tris.push_back(t);
    }
  tris.shrink_to_fit();

  std::function<void(const zenkit::VirtualObject&)> visit = [&](const zenkit::VirtualObject& vob) {
    addTree(vob);
    for(auto& i:vob.children)
      visit(*i);
    };
  for(auto& i:world.world_vobs)
    visit(*i);
  trees.shrink_to_fit();

  if(!ceiling.empty() && world.way_net!=nullptr) {
    size_t covered = 0, total = 0;
    for(auto& p:world.way_net->points) {
      const int x = int((p->position.x-ways.x0)/cw), z = int((p->position.z-ways.z0)/ch);
      if(x<0 || z<0 || x>=Coarse || z>=Coarse)
        continue;
      ++total;
      if(ceiling[size_t(z*Coarse+x)] > p->position.y+200.f)
        ++covered;
      }
    indoor = total>0 && covered*10>total*7;
    }
  }

void WorldMap::addTree(const zenkit::VirtualObject& vob) {
  if(vob.visual==nullptr || vob.type==zenkit::VirtualObjectType::oCItem)
    return;
  const auto name = upper(vob.visual->name);
  if(!(has(name,"TREE") || has(name,"TANNE") || has(name,"PINE") || has(name,"PALM") || has(name,"BIRKE") || has(name,"EICHE")))
    return;
  if(has(name,"STUMP") || has(name,"STAMM") || has(name,"TRUNK") || has(name,"LOG"))
    return;
  trees.push_back({vob.position.x, vob.position.z, has(name,"TANNE") || has(name,"PINE")});
  }

WorldMap::Area WorldMap::choose(const Area& req, bool whole) const {
  Area all = ways;
  if(all.isEmpty())
    return req;
  const float m = std::max(all.w(),all.h())*0.035f;
  all = {all.x0-m, all.z0-m, all.x1+m, all.z1+m};
  if(whole || req.isEmpty())
    return all;
  // a part of the level, as the map of a town: as asked for, unless it lies mostly beside the level
  const float ix = std::min(req.x1,all.x1) - std::max(req.x0,all.x0);
  const float iz = std::min(req.z1,all.z1) - std::max(req.z0,all.z0);
  const float common = std::max(ix,0.f)*std::max(iz,0.f);
  if(common < 0.4f*std::min(req.w()*req.h(), all.w()*all.h()))
    return all;
  return req;
  }

WorldMap::View WorldMap::wholeView(uint32_t width, uint32_t height) {
  return {width, height, 0, 0, width, height, float(std::max(width,height))/1536.f};
  }

void WorldMap::imageSize(const Area& area, uint32_t longSide, uint32_t& width, uint32_t& height) {
  const float a = area.isEmpty() ? 1.f : std::clamp(area.w()/area.h(), 0.4f, 2.5f);
  width  = a>=1.f ? longSide : uint32_t(float(longSide)*a);
  height = a>=1.f ? uint32_t(float(longSide)/a) : longSide;
  }

namespace {

struct Rgb {
  float r, g, b;
  };

uint32_t hash(int x, int y, uint32_t seed) {
  uint32_t h = uint32_t(x)*0x8da6b343u ^ uint32_t(y)*0xd8163841u ^ seed*0xcb1ab31fu;
  h ^= h>>13;
  h *= 0x7ed55d16u;
  return h ^ (h>>16);
  }

float rnd(int x, int y, uint32_t seed) {
  return float(hash(x,y,seed)&0xffffff)/float(0x1000000);
  }

float smooth(float a, float b, float v) {
  const float t = std::clamp((v-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

float noise(float x, float y, uint32_t seed) {
  const float fx = std::floor(x), fy = std::floor(y);
  const int   ix = int(fx), iy = int(fy);
  float tx = x-fx, ty = y-fy;
  tx = tx*tx*(3.f-2.f*tx);
  ty = ty*ty*(3.f-2.f*ty);
  const float a = rnd(ix,iy,seed),   b = rnd(ix+1,iy,seed);
  const float c = rnd(ix,iy+1,seed), d = rnd(ix+1,iy+1,seed);
  return (a+(b-a)*tx)*(1.f-ty) + (c+(d-c)*tx)*ty;
  }

float fbm(float x, float y, uint32_t seed, int octaves) {
  float ret = 0, amp = 0.5f;
  for(int i=0; i<octaves; ++i) {
    ret += noise(x,y,seed+uint32_t(i))*amp;
    x *= 2.03f;
    y *= 2.03f;
    amp *= 0.5f;
    }
  return ret/(1.f-amp*2.f);
  }

struct Field {
  int w = 0, h = 0;
  std::vector<float> v;

  Field() = default;
  Field(int cols, int rows, float init=0) : w(cols), h(rows), v(size_t(cols)*size_t(rows), init) {}

  float&       at(int x, int y)       { return v[size_t(y)*size_t(w)+size_t(x)]; }
  const float& at(int x, int y) const { return v[size_t(y)*size_t(w)+size_t(x)]; }
  float get(int x, int y) const { return at(std::clamp(x,0,w-1), std::clamp(y,0,h-1)); }
  float sample(float x, float y) const {
    const float fx = std::floor(x), fy = std::floor(y);
    const int   ix = int(fx), iy = int(fy);
    const float tx = x-fx, ty = y-fy;
    return (get(ix,iy)*(1-tx)+get(ix+1,iy)*tx)*(1-ty) + (get(ix,iy+1)*(1-tx)+get(ix+1,iy+1)*tx)*ty;
    }

  // three box passes, close to a gaussian
  void blur(int radius) {
    if(radius<1)
      return;
    std::vector<float> tmp(v.size());
    for(int pass=0; pass<3; ++pass) {
      parallel(h, [&](int b, int e) {
        for(int y=b; y<e; ++y) {
          float sum = 0;
          for(int i=-radius; i<=radius; ++i)
            sum += get(i,y);
          for(int x=0; x<w; ++x) {
            tmp[size_t(y*w+x)] = sum/float(radius*2+1);
            sum += get(x+radius+1,y) - get(x-radius,y);
            }
          }
        });
      v.swap(tmp);
      parallel(w, [&](int b, int e) {
        for(int x=b; x<e; ++x) {
          float sum = 0;
          for(int i=-radius; i<=radius; ++i)
            sum += get(x,i);
          for(int y=0; y<h; ++y) {
            tmp[size_t(y*w+x)] = sum/float(radius*2+1);
            sum += get(x,y+radius+1) - get(x,y-radius);
            }
          }
        });
      v.swap(tmp);
      }
    }
  };

// distance in pixels to the nearest pixel of the set, chamfer 3-4
Field distanceTo(const std::vector<uint8_t>& set, int w, int h) {
  Field d(w,h,1e9f);
  for(size_t i=0; i<set.size(); ++i)
    if(set[i])
      d.v[i] = 0;
  auto relax = [&](int x, int y, int dx, int dy, float c) {
    if(x+dx>=0 && x+dx<w && y+dy>=0 && y+dy<h)
      d.at(x,y) = std::min(d.at(x,y), d.at(x+dx,y+dy)+c);
    };
  for(int y=0; y<h; ++y)
    for(int x=0; x<w; ++x) {
      relax(x,y,-1,0,1); relax(x,y,0,-1,1); relax(x,y,-1,-1,1.414f); relax(x,y,1,-1,1.414f);
      }
  for(int y=h-1; y>=0; --y)
    for(int x=w-1; x>=0; --x) {
      relax(x,y,1,0,1); relax(x,y,0,1,1); relax(x,y,1,1,1.414f); relax(x,y,-1,1,1.414f);
      }
  return d;
  }

struct Canvas {
  int w = 0, h = 0;
  std::vector<Rgb> px;

  Canvas(int cols, int rows) : w(cols), h(rows), px(size_t(cols)*size_t(rows)) {}

  Rgb& at(int x, int y) { return px[size_t(y)*size_t(w)+size_t(x)]; }

  void blend(int x, int y, const Rgb& c, float a) {
    if(x<0 || y<0 || x>=w || y>=h || a<=0.f)
      return;
    auto& p = at(x,y);
    a = std::min(a,1.f);
    p.r += (c.r-p.r)*a;
    p.g += (c.g-p.g)*a;
    p.b += (c.b-p.b)*a;
    }

  // a stroke of the pen from a to b, its width runs from wa to wb
  void line(float ax, float ay, float bx, float by, float wa, float wb, const Rgb& c, float alpha) {
    const float r  = std::max(wa,wb)*0.5f+1.f;
    const int   x0 = int(std::floor(std::min(ax,bx)-r)), x1 = int(std::ceil(std::max(ax,bx)+r));
    const int   y0 = int(std::floor(std::min(ay,by)-r)), y1 = int(std::ceil(std::max(ay,by)+r));
    const float dx = bx-ax, dy = by-ay, len2 = std::max(dx*dx+dy*dy, 1e-6f);
    for(int y=y0; y<=y1; ++y)
      for(int x=x0; x<=x1; ++x) {
        const float t  = std::clamp(((float(x)-ax)*dx + (float(y)-ay)*dy)/len2, 0.f, 1.f);
        const float ex = float(x)-ax-dx*t, ey = float(y)-ay-dy*t;
        const float cover = (wa+(wb-wa)*t)*0.5f + 0.5f - std::sqrt(ex*ex+ey*ey);
        blend(x,y,c,std::clamp(cover,0.f,1.f)*alpha);
        }
    }

  void disc(float cx, float cy, float r, const Rgb& c, float alpha) {
    line(cx,cy,cx,cy,r*2,r*2,c,alpha);
    }

  void triangle(float ax, float ay, float bx, float by, float cx, float cy, const Rgb& col, float alpha) {
    const float area = (bx-ax)*(cy-ay) - (by-ay)*(cx-ax);
    if(std::abs(area)<1e-3f)
      return;
    for(int y=int(std::min({ay,by,cy})); y<=int(std::max({ay,by,cy}))+1; ++y)
      for(int x=int(std::min({ax,bx,cx})); x<=int(std::max({ax,bx,cx}))+1; ++x) {
        const float qx = float(x)-ax, qy = float(y)-ay;
        const float v = (qx*(cy-ay) - qy*(cx-ax))/area;
        const float u = (qy*(bx-ax) - qx*(by-ay))/area;
        if(v>=0 && u>=0 && u+v<=1)
          blend(x,y,col,alpha);
        }
    }

  void ring(float cx, float cy, float r, float width, const Rgb& c, float alpha) {
    const int n = std::max(16, int(r*3));
    for(int i=0; i<n; ++i) {
      const float a = 6.2831853f*float(i)/float(n), b = 6.2831853f*float(i+1)/float(n);
      line(cx+r*std::cos(a), cy+r*std::sin(a), cx+r*std::cos(b), cy+r*std::sin(b), width, width, c, alpha);
      }
    }
  };

const Rgb Ink      = { 52, 32, 18};
const Rgb Sepia    = {112, 76, 40};
const Rgb SeaTint  = {138,150,132};
const Rgb Meadow   = {168,158, 92};
const Rgb RoofFill = {128, 60, 38};
const Rgb PathFill = {232,212,166};
const Rgb Leaf     = {112,112, 58};
const Rgb Needle   = { 82, 92, 52};

// A rose of eight points with the letter N above it
void compass(Canvas& c, float cx, float cy, float r) {
  c.disc(cx,cy,r*1.08f,{222,200,152},0.75f);
  c.ring(cx,cy,r*0.72f,1.6f,Ink,0.8f);
  c.ring(cx,cy,r*0.64f,0.9f,Ink,0.6f);
  for(int i=0; i<32; ++i) {
    const float a = 6.2831853f*float(i)/32.f;
    c.line(cx+std::cos(a)*r*0.64f, cy+std::sin(a)*r*0.64f, cx+std::cos(a)*r*0.72f, cy+std::sin(a)*r*0.72f, 1,1, Ink, 0.6f);
    }
  auto point = [&](float a, float len, float wid) {
    const float tx = cx+std::sin(a)*len,        ty = cy-std::cos(a)*len;
    const float lx = cx+std::sin(a-1.5708f)*wid, ly = cy-std::cos(a-1.5708f)*wid;
    const float rx = cx+std::sin(a+1.5708f)*wid, ry = cy-std::cos(a+1.5708f)*wid;
    c.triangle(tx,ty,lx,ly,cx,cy,{238,220,178},1.f);
    c.triangle(tx,ty,rx,ry,cx,cy,Ink,0.92f);
    c.line(tx,ty,lx,ly,1.4f,1.4f,Ink,0.95f);
    c.line(tx,ty,rx,ry,1.4f,1.4f,Ink,0.95f);
    c.line(lx,ly,cx,cy,1.f,1.f,Ink,0.8f);
    };
  for(int i=0; i<4; ++i)
    point(0.7854f+1.5708f*float(i), r*0.62f, r*0.11f);
  for(int i=0; i<4; ++i)
    point(1.5708f*float(i), i==0 ? r*1.02f : r*0.92f, r*0.15f);
  c.disc(cx,cy,r*0.08f,{238,220,178},1.f);
  c.ring(cx,cy,r*0.08f,1.4f,Ink,1.f);
  // N
  const float nh = r*0.30f, nw = r*0.22f, ny = cy-r*1.14f;
  c.line(cx-nw/2, ny,    cx-nw/2, ny-nh, 3.f,3.f, Ink,1.f);
  c.line(cx-nw/2, ny-nh, cx+nw/2, ny,    4.f,4.f, Ink,1.f);
  c.line(cx+nw/2, ny,    cx+nw/2, ny-nh, 3.f,3.f, Ink,1.f);
  }

void leafTree(Canvas& c, float x, float y, float s, uint32_t seed) {
  // shadow, trunk, crown of three lobes
  c.line(x+s*0.25f, y+s*0.55f, x+s*1.0f, y+s*0.55f, s*0.45f, s*0.1f, Ink, 0.22f);
  c.line(x, y-s*0.1f, x, y+s*0.6f, s*0.22f, s*0.26f, Ink, 0.9f);
  const float j = rnd(int(seed),3,7)-0.5f;
  const float lx[3] = {x-s*0.33f, x+s*0.33f, x+j*s*0.2f};
  const float ly[3] = {y-s*0.28f, y-s*0.28f, y-s*0.62f};
  for(int i=0; i<3; ++i)
    c.disc(lx[i],ly[i],s*0.45f+0.9f,Ink,0.85f);
  for(int i=0; i<3; ++i)
    c.disc(lx[i],ly[i],s*0.45f-0.2f,Leaf,1.f);
  c.disc(x-s*0.22f, y-s*0.6f,  s*0.25f, {168,160,96},0.8f);
  c.disc(x+s*0.28f, y-s*0.22f, s*0.22f, Ink,0.25f);
  }

void firTree(Canvas& c, float x, float y, float s) {
  c.line(x+s*0.2f, y+s*0.6f, x+s*0.9f, y+s*0.6f, s*0.4f, s*0.1f, Ink, 0.22f);
  c.line(x, y+s*0.2f, x, y+s*0.65f, s*0.2f, s*0.22f, Ink, 0.9f);
  const float top = y-s*1.15f, base = y+s*0.3f, half = s*0.58f;
  c.triangle(x,top,x-half,base,x,base,{122,126,72},1.f);
  c.triangle(x,top,x,base,x+half,base,Needle,1.f);
  c.line(x,top,x-half,base,1.1f,1.1f,Ink,0.9f);
  c.line(x,top,x+half,base,1.1f,1.1f,Ink,0.95f);
  c.line(x-half,base,x+half,base,1.f,1.f,Ink,0.8f);
  }

}

std::vector<uint8_t> WorldMap::render(const Area& area, const View& view) const {
  const int W = int(view.width), H = int(view.height);
  if(view.w<1 || view.h<1 || W<16 || H<16 || area.isEmpty())
    return {};
  const float unit  = view.pen; // sizes of pen and symbols
  const bool  whole = view.x<=0 && view.y<=0 && view.x+int(view.w)>=W && view.y+int(view.h)>=H;
  // a part is drawn with a margin, as far as strokes, symbols and blurs reach, and cut out afterwards
  const int margin = whole ? 0 : int(150.f*unit);
  const int ox = std::max(0, view.x-margin), oy = std::max(0, view.y-margin);
  const int w  = std::min(W, view.x+int(view.w)+margin)-ox, h = std::min(H, view.y+int(view.h)+margin)-oy;
  if(w<1 || h<1)
    return {};
  const float pxPerCm = float(W)/area.w();
  // on a map of a small area the symbols grow with what they stand for, less than the houses do
  const float symbol  = unit*std::clamp(std::sqrt(pxPerCm/(unit*0.012f)), 1.f, 1.6f);

  // --- the level seen from above ---
  Field                ground(w,h,NoHeight), water(w,h,NoHeight);
  std::vector<uint8_t> topKind(size_t(w)*size_t(h), None);
  Field                roofY(w,h,NoHeight), pathY(w,h,NoHeight);

  parallel(h, [&](int rowBegin, int rowEnd) {
    for(auto& t:tris) {
      float px[3], py[3];
      for(int r=0; r<3; ++r) {
        px[r] = (t.x[r]-area.x0)*pxPerCm-0.5f-float(ox);
        py[r] = (area.z1-t.z[r])/area.h()*float(H)-0.5f-float(oy);
        }
      const int y0 = std::max(rowBegin, int(std::ceil (std::min({py[0],py[1],py[2]}))));
      const int y1 = std::min(rowEnd-1, int(std::floor(std::max({py[0],py[1],py[2]}))));
      if(y0>y1)
        continue;
      const int x0 = std::max(0,   int(std::ceil (std::min({px[0],px[1],px[2]}))));
      const int x1 = std::min(w-1, int(std::floor(std::max({px[0],px[1],px[2]}))));
      if(x0>x1)
        continue;
      const float d = (px[1]-px[0])*(py[2]-py[0]) - (py[1]-py[0])*(px[2]-px[0]);
      if(std::abs(d)<1e-6f)
        continue;
      Field& f = t.kind==Water ? water : (t.kind==Roof ? roofY : (t.kind==Path ? pathY : ground));
      for(int y=y0; y<=y1; ++y)
        for(int x=x0; x<=x1; ++x) {
          const float qx = float(x)-px[0], qy = float(y)-py[0];
          const float v = (qx*(py[2]-py[0]) - qy*(px[2]-px[0]))/d;
          const float u = (qy*(px[1]-px[0]) - qx*(py[1]-py[0]))/d;
          if(v<-1e-3f || u<-1e-3f || u+v>1.002f)
            continue;
          f.at(x,y) = std::max(f.at(x,y), t.y[0] + (t.y[1]-t.y[0])*v + (t.y[2]-t.y[0])*u);
          }
      }
    });

  const size_t count = size_t(w)*size_t(h);
  std::vector<uint8_t> sea(count,0), land(count,0), roof(count,0), path(count,0);
  Field height_(w,h,NoHeight);
  for(size_t i=0; i<count; ++i) {
    const float g = std::max({ground.v[i], pathY.v[i], roofY.v[i]});
    const float s = water.v[i];
    if(s!=NoHeight && s>g+15.f) {
      sea[i] = 1;
      continue;
      }
    if(g==NoHeight)
      continue;
    land[i] = 1;
    // floors inside a house are below its roof, a path below a gate or a bridge above it is not to be seen
    roof[i] = roofY.v[i]!=NoHeight && roofY.v[i]>=std::max(ground.v[i],pathY.v[i])-60.f;
    path[i] = !roof[i] && pathY.v[i]!=NoHeight && pathY.v[i]>=ground.v[i]-60.f;
    height_.v[i] = std::max({ground.v[i], pathY.v[i], roofY.v[i]!=NoHeight && ground.v[i]==NoHeight ? roofY.v[i] : NoHeight});
    }

  // Small gaps of the mesh take the side they are on; what is farther from the level stays bare parchment
  {
  const auto dSea  = distanceTo(sea, w,h);
  const auto dLand = distanceTo(land,w,h);
  for(size_t i=0; i<count; ++i) {
    if(sea[i] || land[i] || std::min(dSea.v[i],dLand.v[i])>6.f*unit)
      continue;
    if(dSea.v[i]<dLand.v[i])
      sea[i] = 1; else
      land[i] = 1;
    }
  }

  // puddles of a few pixels would only be blots of ink
  {
  const size_t least = size_t(70.f*unit*unit);
  std::vector<uint8_t> seen(count,0);
  std::vector<int>     pool;
  for(size_t start=0; start<count; ++start) {
    if(!sea[start] || seen[start])
      continue;
    pool.assign(1,int(start));
    seen[start] = 1;
    for(size_t i=0; i<pool.size(); ++i) {
      const int x = pool[i]%w, y = pool[i]/w;
      const int nb[4] = {x>0 ? pool[i]-1 : -1, x+1<w ? pool[i]+1 : -1, y>0 ? pool[i]-w : -1, y+1<h ? pool[i]+w : -1};
      for(int n:nb)
        if(n>=0 && sea[size_t(n)] && !seen[size_t(n)]) {
          seen[size_t(n)] = 1;
          pool.push_back(n);
          }
      }
    if(pool.size()>=least)
      continue;
    for(int i:pool) {
      sea [size_t(i)] = 0;
      land[size_t(i)] = 1;
      }
    }
  }

  // heights without holes, from the neighbors, then smoothed
  Field elev(w,h,0), known(w,h,0);
  for(size_t i=0; i<count; ++i)
    if(height_.v[i]!=NoHeight) {
      elev.v[i]  = height_.v[i];
      known.v[i] = 1;
      }
  Field fine = elev, fineW = known;
  const int br = std::max(1,int(3*unit));
  fine.blur(br);
  fineW.blur(br);
  Field wide = elev, wideW = known;
  wide.blur(br*6);
  wideW.blur(br*6);
  for(size_t i=0; i<count; ++i) {
    const float wf = wide.v[i]/std::max(wideW.v[i],1e-5f);
    fine.v[i] = fineW.v[i]>0.2f ? fine.v[i]/fineW.v[i] : wf;
    wide.v[i] = wf;
    }

  // slope as rise per run, downhill direction
  Field slope(w,h,0), gx(w,h,0), gy(w,h,0);
  const float cmPerPx = 1.f/pxPerCm;
  parallel(h, [&](int b, int e) {
    for(int y=b; y<e; ++y)
      for(int x=0; x<w; ++x) {
        const float dx = (fine.get(x+2,y)-fine.get(x-2,y))/(4.f*cmPerPx);
        const float dy = (fine.get(x,y+2)-fine.get(x,y-2))/(4.f*cmPerPx);
        gx.at(x,y) = dx;
        gy.at(x,y) = dy;
        slope.at(x,y) = std::sqrt(dx*dx+dy*dy);
        }
    });
  Field rough = slope;
  rough.blur(br*3);

  auto soft = [&](const std::vector<uint8_t>& m, int radius) {
    Field f(w,h,0);
    for(size_t i=0; i<count; ++i)
      f.v[i] = m[i];
    f.blur(radius);
    return f;
    };
  const int   r1     = std::max(1,int(std::lround(unit)));
  const Field seaF   = soft(sea, r1);
  const Field seaW   = soft(sea, r1*4);
  const Field roofF  = soft(roof,r1);
  const Field pathF  = soft(path,r1*2);
  const auto  dShore = distanceTo(land,w,h);
  const Field shadow = soft(roof,r1*2);

  // the pen does not follow the triangles exactly
  auto wobble = [&](int x, int y, float amp, float& wx, float& wy) {
    const float nx = float(x+ox)/(14.f*unit), ny = float(y+oy)/(14.f*unit);
    wx = float(x) + (fbm(nx, ny, 11, 3)-0.5f)*amp*unit;
    wy = float(y) + (fbm(nx, ny, 23, 3)-0.5f)*amp*unit;
    };

  // --- paper, water, land, paths, houses ---
  Canvas c(w,h);
  parallel(h, [&](int rowBegin, int rowEnd) {
    for(int y=rowBegin; y<rowEnd; ++y)
      for(int x=0; x<w; ++x) {
        const float fx = float(x+ox)/unit, fy = float(y+oy)/unit;
        Rgb p = {218,194,146};
        const float cloud = fbm(fx/230.f, fy/230.f, 1, 5)-0.5f;
        const float stain = smooth(0.56f,0.78f, fbm(fx/90.f, fy/90.f, 2, 5));
        const float grain = fbm(fx/2.5f, fy/2.5f, 3, 2)-0.5f;
        const float fibre = noise(fx/14.f, fy/1.6f, 4)-0.5f;
        const float k = 1.f + cloud*0.22f + grain*0.09f + fibre*0.035f;
        p = {p.r*k - stain*16.f, p.g*k - stain*20.f, p.b*k - stain*22.f};
        c.at(x,y) = p;

        float wx, wy;
        wobble(x,y,5.f,wx,wy);
        const float s = seaF.sample(wx,wy);
        const float d = dShore.sample(wx,wy)/unit;
        if(s>0.5f) {
          const float wash = smooth(0.f,70.f,d);
          c.blend(x,y,SeaTint,0.36f+0.16f*wash);
          // lines that follow the coast, weaker and more broken farther out
          static const float at[4]    = {6.f, 13.f, 22.f, 34.f};
          static const float alpha[4] = {0.70f, 0.52f, 0.36f, 0.22f};
          for(int i=0; i<4; ++i) {
            const float dist = std::abs(d-at[i]);
            if(dist<1.2f && noise(fx/26.f, fy/26.f, 40u+uint32_t(i))>0.2f+0.09f*float(i))
              c.blend(x,y,Ink,alpha[i]*smooth(1.2f,0.3f,dist));
            }
          } else {
          // land: a wash of meadow green in the flat, brown with the height of the slope
          if(land[size_t(y*w+x)]) {
            const float m  = fbm(fx/60.f, fy/60.f, 5, 4);
            const float sl = rough.sample(wx,wy);
            c.blend(x,y,Meadow,0.30f*smooth(0.35f,0.7f,m)*(1.f-smooth(0.3f,0.7f,sl)));
            c.blend(x,y,Sepia,0.26f*smooth(0.45f,1.6f,sl));
            // light from the north west
            const float dx = gx.sample(wx,wy), dy = gy.sample(wx,wy);
            const float lit = std::clamp((dx+dy)*0.5f, -1.f, 1.f);
            if(lit<0)
              c.blend(x,y,Ink,-lit*0.24f); else
              c.blend(x,y,{244,230,194},lit*0.5f);
            }
          const float pa = pathF.sample(wx,wy);
          if(pa>0.3f) {
            c.blend(x,y,PathFill,smooth(0.3f,0.6f,pa)*0.9f);
            c.blend(x,y,Sepia,smooth(0.3f,0.42f,pa)*smooth(0.68f,0.5f,pa)*0.75f);
            }
          const float sh = shadow.sample(wx-4.f*unit,wy-4.f*unit);
          c.blend(x,y,Ink,smooth(0.2f,0.8f,sh)*0.35f);
          }
        // coast
        const float line = 1.f - smooth(0.06f,0.42f,std::abs(s-0.5f));
        // a thinner pen for brooks and ponds
        c.blend(x,y,Ink,line*(0.35f+0.6f*smooth(0.2f,0.5f,seaW.sample(wx,wy))));
        }
    });

  // --- hachures: short strokes down the slope, as the old maps show hills ---
  {
  const float step = 7.f*unit;
  for(int iy=int(float(oy)/step); float(iy)*step<float(oy+h); ++iy)
    for(int ix=std::max(0,int(float(ox)/step)-1); float(ix)*step<float(ox+w); ++ix) {
      const float x = (float(ix)+0.15f+0.7f*rnd(ix,iy,50)+((iy&1)?0.5f:0.f))*step-float(ox);
      const float y = (float(iy)+0.15f+0.7f*rnd(ix,iy,51))*step-float(oy);
      const int   px = int(x), py = int(y);
      if(x<0.f || y<0.f || px>=w || py>=h)
        continue;
      if(!land[size_t(py*w+px)] || roofF.at(px,py)>0.1f)
        continue;
      const float s = slope.at(px,py);
      const float t = smooth(0.55f,1.8f,s);
      if(t<=0.f || rnd(ix,iy,52)>0.35f+t)
        continue;
      const float dx = -gx.at(px,py)/std::max(s,1e-3f), dy = -gy.at(px,py)/std::max(s,1e-3f);
      const float len = (5.f+6.f*t)*unit;
      // the shaded side is drawn heavier
      const float dark = 0.5f+0.5f*std::clamp((dx+dy)*0.7f, -1.f, 1.f);
      c.line(x-dx*len*0.5f, y-dy*len*0.5f, x+dx*len*0.5f, y+dy*len*0.5f,
             (0.9f+1.4f*dark)*unit, 0.4f*unit, Ink, (0.25f+0.45f*t)*(0.55f+0.45f*dark));
      }
  }

  // --- peaks: where the ground stands out over its surroundings ---
  {
  Field prom = elev;
  Field low  = elev, lowW = known;
  const int rr = std::max(4,int(28.f*unit));
  low.blur(rr);
  lowW.blur(rr);
  for(size_t i=0; i<count; ++i)
    prom.v[i] = fine.v[i] - low.v[i]/std::max(lowW.v[i],1e-5f);
  struct Peak { int x, y; float p; };
  std::vector<Peak> peaks;
  const float cell = 30.f*unit;
  for(int iy=int(float(oy)/cell); float(iy)*cell<float(oy+h); ++iy)
    for(int ix=int(float(ox)/cell); float(ix)*cell<float(ox+w); ++ix) {
      Peak best = {0,0,0};
      for(int gy_=int(float(iy)*cell); gy_<int(float(iy+1)*cell); gy_+=2)
        for(int gx_=int(float(ix)*cell); gx_<int(float(ix+1)*cell); gx_+=2) {
          const int x = gx_-ox, y = gy_-oy;
          if(x<0 || y<0 || x>=w || y>=h)
            continue;
          if(land[size_t(y*w+x)] && prom.at(x,y)>best.p && rough.at(x,y)>0.6f)
            best = {x,y,prom.at(x,y)};
          }
      if(best.p>500.f)
        peaks.push_back(best);
      }
  // of two close ones the higher stays
  std::vector<Peak> used;
  for(auto& p:peaks) {
    bool free = true;
    for(auto& u:peaks) {
      const bool higher = u.p>p.p || (u.p==p.p && (u.y<p.y || (u.y==p.y && u.x<p.x)));
      if(higher && std::hypot(float(u.x-p.x), float((u.y-p.y))*1.5f)<30.f*unit) {
        free = false;
        break;
        }
      }
    if(free)
      used.push_back(p);
    }
  std::sort(used.begin(), used.end(), [](const Peak& a, const Peak& b){ return a.y<b.y; });
  for(auto& p:used) {
    const float size = (10.f+12.f*smooth(500.f,3500.f,p.p))*symbol;
    const float x    = float(p.x), y = float(p.y), base = y+size*0.6f;
    // the ridge from the left foot over the summit to the right one, never twice the same
    float rx[5] = {-1.25f, -0.55f, 0.f, 0.60f, 1.30f};
    float ry[5] = { 0.60f, -0.02f, -0.75f, -0.10f, 0.60f};
    for(int i=0; i<5; ++i) {
      if(i>0 && i<4) {
        rx[i] += (rnd(p.x+ox,p.y+oy,60u+uint32_t(i))-0.5f)*0.3f;
        ry[i] += (rnd(p.x+ox,p.y+oy,64u+uint32_t(i))-0.5f)*0.3f;
        }
      rx[i] = x+rx[i]*size;
      ry[i] = y+ry[i]*size;
      }
    // paper under the ridge, fading towards its foot, shaded right of the summit
    for(int i=0; i<4; ++i)
      for(int px=int(rx[i]); px<int(rx[i+1]); ++px) {
        const float t   = (float(px)-rx[i])/std::max(rx[i+1]-rx[i],1e-3f);
        const float top = ry[i]+(ry[i+1]-ry[i])*t;
        for(int py=int(top); py<=int(base); ++py) {
          const float fade = 1.f-smooth(0.45f,1.f,(float(py)-top)/std::max(base-top,1.f));
          c.blend(px,py,{216,192,144},fade*0.95f);
          if(float(px)>rx[2]+(float(py)-ry[2])*0.25f)
            c.blend(px,py,Sepia,fade*0.55f);
          }
        }
    for(int i=1; i<5; ++i) {
      const float t = float(i)/5.f;
      const float ex = rx[2]+(rx[4]-rx[2])*t*0.9f, ey = ry[2]+(base-ry[2])*t*0.8f;
      c.line(ex,ey,ex-size*0.3f*t-size*0.08f,ey+(base-ey)*0.75f, 1.2f*unit,0.4f*unit, Ink,0.7f);
      }
    for(int i=0; i<4; ++i) {
      const float wa = (i==0 ? 0.6f : (i==3 ? 2.2f : 1.9f))*unit;
      const float wb = (i==0 ? 1.7f : (i==3 ? 0.5f : 2.0f))*unit;
      c.line(rx[i],ry[i],rx[i+1],ry[i+1],wa,wb,Ink,0.92f);
      }
    }
  }

  // --- houses ---
  {
  Field roofSharp = roofF;
  parallel(h, [&](int rowBegin, int rowEnd) {
    for(int y=rowBegin; y<rowEnd; ++y)
      for(int x=0; x<w; ++x) {
        float wx, wy;
        wobble(x,y,2.5f,wx,wy);
        const float r = roofSharp.sample(wx,wy);
        if(r<0.15f)
          continue;
        const float tone = (noise(float(x+ox)/(9.f*unit), float(y+oy)/(9.f*unit), 70)-0.5f)*40.f;
        c.blend(x,y,{RoofFill.r+tone, RoofFill.g+tone*0.6f, RoofFill.b+tone*0.4f}, smooth(0.35f,0.6f,r));
        c.blend(x,y,Ink,(1.f-smooth(0.08f,0.34f,std::abs(r-0.45f)))*0.95f);
        // the roofs have their own slopes
        const float e = roofY.sample(wx+1.5f*unit,wy+1.5f*unit), f = roofY.sample(wx-1.5f*unit,wy-1.5f*unit);
        if(r>0.7f && e!=NoHeight && f!=NoHeight && std::abs(e-f)<600.f)
          c.blend(x,y,(e-f)>0 ? Ink : Rgb{232,196,150}, std::min(std::abs(e-f)/160.f,1.f)*0.42f);
        }
    });
  }

  // --- woods ---
  {
  const float cell = 16.f*symbol;
  const int   gx0 = int(float(ox)/cell), gy0 = int(float(oy)/cell);
  const int   tw = int(float(ox+w)/cell)+1-gx0, th = int(float(oy+h)/cell)+1-gy0;
  std::vector<uint16_t> num(size_t(tw)*size_t(th),0), fir(num.size(),0);
  for(auto& t:trees) {
    const float x = (t.x-area.x0)*pxPerCm, y = (area.z1-t.z)/area.h()*float(H);
    if(x<float(ox) || y<float(oy) || x>=float(ox+w) || y>=float(oy+h))
      continue;
    const size_t i = size_t(int(y/cell)-gy0)*size_t(tw)+size_t(int(x/cell)-gx0);
    if(num[i]<0xffff)
      ++num[i];
    if(t.conifer)
      ++fir[i];
    }
  for(int ty=0; ty<th; ++ty)
    for(int tx=0; tx<tw; ++tx) {
      const size_t i = size_t(ty*tw+tx);
      if(num[i]==0)
        continue;
      const int   x  = tx+gx0, y = ty+gy0;
      const float px = (float(x)+0.2f+0.6f*rnd(x,y,80)+((y&1)?0.3f:-0.1f))*cell-float(ox);
      const float py = (float(y)+0.2f+0.6f*rnd(x,y,81))*cell-float(oy);
      const int   ix = std::clamp(int(px),0,w-1), iy = std::clamp(int(py),0,h-1);
      if(!land[size_t(iy*w+ix)] || roofF.at(ix,iy)>0.02f || pathF.at(ix,iy)>0.2f)
        continue;
      const float s = (7.2f+2.2f*rnd(x,y,82)+(num[i]>2 ? 1.f : 0.f))*symbol;
      if(fir[i]*2>num[i])
        firTree(c,px,py,s); else
        leafTree(c,px,py,s,hash(x,y,83));
      }
  }

  // --- compass rose, in the corner with the least on it ---
  if(whole) {
  const float r  = 62.f*unit;
  const float mx = r*1.9f, my = r*2.1f;
  const float cx[4] = {mx, float(w)-mx, mx, float(w)-mx};
  const float cy[4] = {my, my, float(h)-r*1.7f, float(h)-r*1.7f};
  int best = 0;
  float bestCost = 1e30f;
  for(int i=0; i<4; ++i) {
    float cost = 0;
    for(int y=int(cy[i]-r*1.5f); y<int(cy[i]+r*1.3f); y+=3)
      for(int x=int(cx[i]-r*1.2f); x<int(cx[i]+r*1.2f); x+=3) {
        if(x<0 || y<0 || x>=w || y>=h)
          continue;
        const size_t k = size_t(y*w+x);
        cost += roof[k] ? 6.f : (path[k] ? 4.f : (land[k] ? 1.f : (sea[k] ? 0.15f : 0.f)));
        }
    if(cost<bestCost) {
      bestCost = cost;
      best     = i;
      }
    }
  compass(c, cx[best], cy[best], r);
  }

  // --- frame, aged and torn edge ---
  const int cutX = view.x-ox, cutY = view.y-oy, cutW = int(view.w), cutH = int(view.h);
  std::vector<uint8_t> out(size_t(cutW)*size_t(cutH)*4, 0);
  {
  const float in = 16.f*unit;
  const float l = -float(ox), t = -float(oy), r = float(W-ox), b = float(H-oy);
  auto rect = [&](float d, float pen) {
    c.line(l+d,t+d,r-d,t+d,pen,pen,Ink,0.8f);
    c.line(l+d,b-d,r-d,b-d,pen,pen,Ink,0.8f);
    c.line(l+d,t+d,l+d,b-d,pen,pen,Ink,0.8f);
    c.line(r-d,t+d,r-d,b-d,pen,pen,Ink,0.8f);
    };
  rect(in,     3.f*unit);
  rect(in+7.f*unit, 1.2f*unit);
  parallel(cutH, [&](int rowBegin, int rowEnd) {
    for(int y=rowBegin; y<rowEnd; ++y)
      for(int x=0; x<cutW; ++x) {
        const int lx = x+cutX, ly = y+cutY;
        if(lx<0 || ly<0 || lx>=w || ly>=h)
          continue;
        const int   gxp = lx+ox, gyp = ly+oy;
        const float fx = float(gxp)/unit, fy = float(gyp)/unit;
        const float edge = float(std::min({gxp, gyp, W-1-gxp, H-1-gyp}))/unit;
        if(edge<80.f) {
          const float rag  = (fbm(fx/28.f, fy/28.f, 90, 4)-0.35f)*18.f;
          const float burn = 1.f-smooth(0.f,60.f,edge-rag);
          c.blend(lx,ly,{112,72,36},burn*burn*0.75f);
          }
        const float rag   = edge<30.f ? (fbm(fx/28.f, fy/28.f, 90, 4)-0.35f)*18.f : 0.f;
        const float alpha = std::clamp((edge-std::max(rag,0.f))*unit, 0.f, 1.f);
        auto& p = c.at(lx,ly);
        uint8_t* o = &out[size_t(y*cutW+x)*4];
        o[0] = uint8_t(std::clamp(p.r,0.f,255.f));
        o[1] = uint8_t(std::clamp(p.g,0.f,255.f));
        o[2] = uint8_t(std::clamp(p.b,0.f,255.f));
        o[3] = uint8_t(alpha*255.f);
        }
    });
  }
  return out;
  }
