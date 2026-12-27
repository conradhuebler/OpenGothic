#include "shipkit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

namespace {

struct V3 { float x=0, y=0, z=0; };
V3    operator-(V3 a, V3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
V3    cross(V3 a, V3 b)     { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
float dot(V3 a, V3 b)       { return a.x*b.x+a.y*b.y+a.z*b.z; }

struct Builder {
  zenkit::MultiResolutionMesh mesh;

  zenkit::SubMesh& material(const char* texture, bool collide) {
    for(auto& s:mesh.sub_meshes)
      if(s.mat.texture==texture && s.mat.disable_collision==!collide)
        return s;
    zenkit::SubMesh s;
    s.mat.name              = texture;
    s.mat.texture           = texture;
    s.mat.group             = zenkit::MaterialGroup::WOOD;
    s.mat.color             = {255,255,255,255};
    s.mat.smooth_angle      = 60;
    s.mat.texture_scale     = {1,1};
    s.mat.disable_collision = !collide;
    mesh.materials.push_back(s.mat);
    mesh.sub_meshes.push_back(std::move(s));
    return mesh.sub_meshes.back();
    }

  // a triangle seen from the side that `n` points to; the game takes cross(b-a,c-a) away from the viewer
  void face(zenkit::SubMesh& s, V3 a, V3 b, V3 c, V3 n) {
    V3 k = cross(b-a,c-a);
    if(dot(k,k)<1.f)
      return; // the ends of the hull run together
    if(dot(k,n)>0) {
      std::swap(b,c);
      k = cross(b-a,c-a);
      }
    const float len = std::sqrt(dot(k,k));
    const V3    fn  = {-k.x/len, -k.y/len, -k.z/len};
    zenkit::MeshTriangle t = {};
    int i = 0;
    for(V3 p:{a,b,c}) {
      // texture by the two axes the face lies in, one repeat per 2 m
      const float ax = std::abs(fn.x), ay = std::abs(fn.y), az = std::abs(fn.z);
      const float u  = (ax>ay && ax>az ? p.z : p.x)/200.f;
      const float v  = (ay>ax && ay>az ? p.z : -p.y)/200.f;
      t.wedges[i++] = uint16_t(s.wedges.size());
      s.wedges.push_back({{fn.x,fn.y,fn.z}, {u,v}, uint16_t(mesh.positions.size())});
      mesh.positions.push_back({p.x,p.y,p.z});
      mesh.normals.push_back({fn.x,fn.y,fn.z});
      }
    s.triangles.push_back(t);
    }

  // seen from both sides
  void sheet(zenkit::SubMesh& s, V3 a, V3 b, V3 c, V3 d) {
    V3 n = cross(b-a,d-a);
    if(dot(n,n)<1.f)
      n = cross(c-b,a-b); // two corners in one, at the ends
    const V3 m = {-n.x,-n.y,-n.z};
    face(s,a,b,c,n); face(s,a,c,d,n);
    face(s,a,b,c,m); face(s,a,c,d,m);
    }

  // an eight sided beam from a to b, upright or across the ship
  void beam(zenkit::SubMesh& s, V3 a, V3 b, float r) {
    const bool upright = std::abs(b.y-a.y)>std::abs(b.z-a.z);
    for(int i=0; i<8; ++i) {
      const float w0 = float(i)*float(M_PI)/4.f, w1 = float(i+1)*float(M_PI)/4.f;
      auto at = [&](V3 o, float w) {
        const float c = std::cos(w)*r, d = std::sin(w)*r;
        return upright ? V3{o.x+c, o.y, o.z+d} : V3{o.x+c, o.y+d, o.z};
        };
      const float wm = (w0+w1)*0.5f;
      const V3    n  = upright ? V3{std::cos(wm),0,std::sin(wm)} : V3{std::cos(wm),std::sin(wm),0};
      face(s,at(a,w0),at(a,w1),at(b,w1),n);
      face(s,at(a,w0),at(b,w1),at(b,w0),n);
      face(s,b,at(b,w0),at(b,w1),b-a);
      }
    }

  zenkit::MultiResolutionMesh finish() {
    if(mesh.positions.empty())
      return {};
    zenkit::Vec3 lo = mesh.positions[0], hi = lo;
    for(auto& p:mesh.positions) {
      lo = {std::min(lo.x,p.x), std::min(lo.y,p.y), std::min(lo.z,p.z)};
      hi = {std::max(hi.x,p.x), std::max(hi.y,p.y), std::max(hi.z,p.z)};
      }
    mesh.bbox.min = lo;
    mesh.bbox.max = hi;
    return std::move(mesh);
    }
  };

// The lines of the hull, measured at the frame of the game: by the distance from the middle
const float stations[9] = {   0,  100,  200,  300,  400,  500,  560,  600,  650};
const float keel    [9] = {-168, -166, -165, -162, -154, -136, -106,  -60,   30};
const float beamAt  [9] = { 192,  190,  183,  173,  158,  130,  104,   82,   20};
const float gunwale [9] = {  80,   80,   80,   80,   82,   90,  100,  112,  134};

float line(float x, const float (&value)[9]) {
  x = std::abs(x);
  for(int i=1; i<9; ++i)
    if(x<=stations[i])
      return value[i-1] + (value[i]-value[i-1])*(x-stations[i-1])/(stations[i]-stations[i-1]);
  return value[8];
  }

// u: 0 at the keel, 1 at the gunwale
V3 skin(float x, float u, float side) {
  const float k = line(x,keel), g = line(x,gunwale);
  const float w = line(x,beamAt)*std::pow(std::sin(std::min(u/0.75f,1.f)*float(M_PI)*0.5f),0.5f);
  return {x, k+(g-k)*u, side*w};
  }

// gate: -1 or 1, the side that is open down to the deck in the middle; 0 none
void planks(Builder& b, float from, float to, float gate) {
  auto& s = b.material("NW_SHIP_HULL_01.TGA",true);
  // stations along the hull; the gate lies between two of them
  static const float xs[] = {-650,-600,-560,-500,-400,-300,-200,-90,0,90,200,300,400,500,560,600,650};
  const int rows = 4;
  for(size_t i=0; i+1<std::size(xs); ++i)
    for(float side:{-1.f,1.f})
      for(int r=0; r<rows; ++r) {
        const float u0 = from+(to-from)*float(r)/rows, u1 = from+(to-from)*float(r+1)/rows;
        V3 p0 = skin(xs[i],u0,side), p1 = skin(xs[i+1],u0,side), p2 = skin(xs[i+1],u1,side), p3 = skin(xs[i],u1,side);
        if(side==gate && xs[i]>=-90 && xs[i+1]<=90) {
          if(p0.y>=ShipKit::DeckY && p1.y>=ShipKit::DeckY)
            continue;
          p2.y = std::min(p2.y,ShipKit::DeckY);
          p3.y = std::min(p3.y,ShipKit::DeckY);
          }
        b.sheet(s,p0,p1,p2,p3);
        }
  }

float deckWidth(float x) {
  const float k = line(x,keel), g = line(x,gunwale);
  const float u = std::clamp((ShipKit::DeckY-k)/(g-k), 0.f, 1.f);
  return std::abs(skin(x,u,1.f).z);
  }

void deck(Builder& b) {
  auto& s = b.material("NW_CITY_WOOD_01.TGA",true);
  for(int i=-6; i<6; ++i) {
    const float x0 = float(i)*100.f, x1 = x0+100.f, w0 = deckWidth(x0), w1 = deckWidth(x1);
    b.sheet(s, {x0,ShipKit::DeckY,-w0}, {x1,ShipKit::DeckY,-w1}, {x1,ShipKit::DeckY,w1}, {x0,ShipKit::DeckY,w0});
    }
  }

// low enough to stand under the roof of the shipyard
void mast(Builder& b) {
  auto& s = b.material("NW_CITY_WOODBEAM_02.TGA",true);
  b.beam(s, {60,ShipKit::DeckY,0}, {60,590,0}, 15);
  b.beam(s, {74,500,-230}, {74,500,230}, 8);
  }

void sail(Builder& b) {
  auto& s = b.material("NW_SHIP_SAIL_01.TGA",false);
  const int nz = 8, ny = 6;
  auto at = [&](int i, int j) {
    const float z = -210.f + 420.f*float(i)/nz;
    const float v = float(j)/ny; // from the yard down
    const float belly = 80.f*std::cos(z/210.f*float(M_PI)*0.5f)*std::sin(v*float(M_PI)*0.8f);
    return V3{84.f+belly, 494.f-304.f*v, z};
    };
  for(int i=0; i<nz; ++i)
    for(int j=0; j<ny; ++j)
      b.sheet(s,at(i,j),at(i+1,j),at(i+1,j+1),at(i,j+1));
  }

// from the edge of the deck (the origin) out by `reach`, to -z for a reach above zero, up by `rise`
void gangway(Builder& b, float reach, float rise) {
  auto& s = b.material("NW_CITY_WOOD_01.TGA",true);
  const float half = 65;
  b.sheet(s, {-half,0,0}, {half,0,0}, {half,rise,-reach}, {-half,rise,-reach});
  b.sheet(s, {-half,-8,0}, {half,-8,0}, {half,rise-8,-reach}, {-half,rise-8,-reach});
  for(float side:{-half,half})
    b.sheet(s, {side,-8,0}, {side,0,0}, {side,rise,-reach}, {side,rise-8,-reach});
  }

std::string partName(std::string_view name) {
  std::string ret(name.substr(0,name.rfind('.')));
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }
}

bool ShipKit::isPart(std::string_view name) {
  return partName(name).starts_with("OG_SHIP_");
  }

auto ShipKit::build(std::string_view name) -> zenkit::MultiResolutionMesh {
  const auto n = partName(name);
  Builder    b;
  if(n=="OG_SHIP_PLANKS_LOW")
    planks(b,0.f,0.5f,0.f);
  else if(n=="OG_SHIP_PLANKS_HIGH")
    planks(b,0.5f,1.f,1.f);  // open to the left: the frame of the shipyard has planks of its own on the right
  else if(n=="OG_SHIP_PLANKS_HIGH_RIGHT")
    planks(b,0.5f,1.f,-1.f);
  else if(n=="OG_SHIP_DECK")
    deck(b);
  else if(n=="OG_SHIP_MAST")
    mast(b);
  else if(n=="OG_SHIP_SAIL")
    sail(b);
  else if(n.starts_with("OG_SHIP_GANGWAY_")) {
    // OG_SHIP_GANGWAY_<reach>_<rise>, cm; below zero: to the left, down
    char*      end   = nullptr;
    const long reach = std::strtol(n.c_str()+16,&end,10);
    const long rise  = end!=nullptr && *end=='_' ? std::strtol(end+1,nullptr,10) : 0;
    if(reach!=0)
      gangway(b, float(std::clamp(reach,-3000l,3000l)), float(std::clamp(rise,-2000l,2000l)));
    }
  return b.finish();
  }
