#include "backdropmesh.h"
#include "barriermesh.h"

#include <zenkit/World.hh>

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace {

using Kind = BackdropMesh::Kind;

// The level mesh also holds things that are no land: portals of rooms, occluders and leaves painted on flat faces
Kind kindOf(const zenkit::Material& m) {
  if(m.group==zenkit::MaterialGroup::WATER)
    return Kind::Water;
  auto upper = [](std::string s) {
    for(auto& c:s)
      c = char(std::toupper(uint8_t(c)));
    return s;
    };
  const std::string name = upper(m.name), tex = upper(m.texture);
  // FULLALPHA: walls nobody sees, as around the sea of Khorinis
  if(tex.empty() || tex.find("FULLALPHA")!=std::string::npos || tex.find("INVISIBLE")!=std::string::npos || name.rfind("P:",0)==0 || name.rfind("PI:",0)==0 || name.find("GHOSTOCCLUDER")!=std::string::npos)
    return Kind::Hidden;
  for(auto key:{"LEAF","LEAVES","BUSH","PLANT","BRANCH","FERN","TREETOP","TREE_","_TREE","SPIDERWEB"})
    if(tex.find(key)!=std::string::npos && tex.find("BARK")==std::string::npos && tex.find("STUMP")==std::string::npos)
      return Kind::Foliage;
  for(auto key:{"WFALL","WATERFALL","LIGHTDECAL","SPIDERWEB"})
    if(tex.find(key)!=std::string::npos)
      return Kind::Hidden;
  // the camps, mines and orc places of the Valley of Mines, as Gothic 1 named their textures
  for(auto key:{"OCOD","OCID","NCOD","NCID","PCOD","PCID","OMID","OMWA","OMFL","OTFL","OTWA","OTID","ORK"})
    if(tex.rfind(key,0)==0)
      return Kind::Built;
  // rock and ground by name, whatever else the name says
  for(auto key:{"NATURE","CANYONWALL","MOUNTAIN","SURFACE"})
    if(tex.find(key)!=std::string::npos && tex.find("WALLTRANS")==std::string::npos)
      return Kind::Land;
  for(auto key:{"WALL","WOOD","ROOF","HOUSE","TEMPLE","MAYA","CITY","MONASTERY","HARBOUR","HAFEN","TENT","STRAW","BAMB",
                "STAIRS","FENCE","BEAM","BRETTER","LATTEN","RELIEF","ORNAMENT","STATUE","PILLAR","SHRINE","WINDOW","REMAINS",
                "HUT","GOLDMINE","DUNGEON","OLDCAMP","ORC","BROKENSTONE","DIELEN","MATTE","MISC"})
    if(tex.find(key)!=std::string::npos)
      return Kind::Built;
  return Kind::Land;
  }

bool isSnow(const zenkit::Material& m) {
  std::string tex = m.texture;
  for(auto& c:tex)
    c = char(std::toupper(uint8_t(c)));
  for(auto key:{"SNOW","SCHNEE","ICEDRAGON","_ICE_","GLACIER"})
    if(tex.find(key)!=std::string::npos)
      return true;
  return false;
  }

// The lairs of the dragons stand out by their ground: from afar it is rock like the rest
bool isLair(const zenkit::Material& m) {
  std::string tex = m.texture;
  for(auto& c:tex)
    c = char(std::toupper(uint8_t(c)));
  for(auto key:{"FIREDRAGON","STONEDRAGON","SWAMPDRAGON","VOLCANO","LAVA"})
    if(tex.find(key)!=std::string::npos)
      return true;
  return false;
  }

// Snow is seen only near the highest peak that bears it: below that line the far land is plain rock. Returns the line in
// the current level, and in `rock` a mountain of the level to take its look from
float snowLine(const zenkit::Mesh& mesh, const BackdropMesh::Place& place, float sea, size_t& rock) {
  rock = size_t(-1);
  for(size_t i=0; i<mesh.materials.size(); ++i)
    if(kindOf(mesh.materials[i])==Kind::Land && !isSnow(mesh.materials[i]) && !isLair(mesh.materials[i]) &&
       (mesh.materials[i].texture.find("MOUNTAIN")!=std::string::npos || mesh.materials[i].texture.find("Mountain")!=std::string::npos)) {
      rock = i;
      break;
      }
  float top = -1e9f;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    if(!isSnow(mesh.materials[mesh.polygons.material_indices[i]]))
      continue;
    for(int k=0; k<3; ++k)
      top = std::max(top, mesh.vertices[mesh.polygons.vertex_indices[i*3+size_t(k)]].y + place.offset[1]);
    }
  return top>-1e8f ? sea + 0.7f*(top-sea) : -1e9f;
  }

// Calls fn(x,z,y) for every point of the field a triangle covers as seen from above
template<class F>
void forPoints(float cell, const float p[3][3], const F& fn) {
  const float d    = (p[1][0]-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(p[1][2]-p[0][2]);
  if(std::fabs(d)<1.f)
    return; // a wall: its height is that of the land above and below it
  const int x0 = int(std::ceil (std::min({p[0][0],p[1][0],p[2][0]})/cell));
  const int x1 = int(std::floor(std::max({p[0][0],p[1][0],p[2][0]})/cell));
  const int z0 = int(std::ceil (std::min({p[0][2],p[1][2],p[2][2]})/cell));
  const int z1 = int(std::floor(std::max({p[0][2],p[1][2],p[2][2]})/cell));
  for(int z=z0; z<=z1; ++z)
    for(int x=x0; x<=x1; ++x) {
      const float px = float(x)*cell, pz = float(z)*cell;
      const float u  = ((px-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(pz-p[0][2]))/d;
      const float v  = ((p[1][0]-p[0][0])*(pz-p[0][2]) - (px-p[0][0])*(p[1][2]-p[0][2]))/d;
      if(u<-0.001f || v<-0.001f || u+v>1.001f)
        continue;
      fn(x, z, p[0][1] + u*(p[1][1]-p[0][1]) + v*(p[2][1]-p[0][1]));
      }
  }

void triangle(const zenkit::Mesh& mesh, size_t i, const BackdropMesh::Place& place, float p[3][3]) {
  for(int k=0; k<3; ++k) {
    const auto& v = mesh.vertices[mesh.polygons.vertex_indices[i*3+size_t(k)]];
    p[k][0] = v.x;
    p[k][1] = v.y;
    p[k][2] = v.z;
    place.apply(p[k]);
    }
  }

// The height of the largest flat water of a level
float seaLevelOf(const zenkit::Mesh& mesh) {
  std::unordered_map<int,double> area;
  const BackdropMesh::Place zero;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    if(mesh.materials[mesh.polygons.material_indices[i]].group!=zenkit::MaterialGroup::WATER)
      continue;
    float p[3][3];
    triangle(mesh,i,zero,p);
    if(std::max({p[0][1],p[1][1],p[2][1]}) - std::min({p[0][1],p[1][1],p[2][1]})>5.f)
      continue;
    const float a = std::fabs((p[1][0]-p[0][0])*(p[2][2]-p[0][2]) - (p[2][0]-p[0][0])*(p[1][2]-p[0][2]));
    area[int(std::lround(p[0][1]/10.f))] += a;
    }
  float  ret  = -1e9f;
  double best = 0;
  for(auto& i:area)
    if(i.second>best) {
      best = i.second;
      ret  = float(i.first)*10.f;
      }
  return ret;
  }

}

BackdropMesh::Kind BackdropMesh::kindOf(const zenkit::Material& m) {
  return ::kindOf(m);
  }

bool BackdropMesh::isTree(const std::string& name) {
  bool tree = false;
  for(auto key:{"TREE","PINE","_FIR","TANNE","BAUM","OAK","BIRCH","PALM"})
    tree = tree || name.find(key)!=std::string::npos;
  for(auto key:{"HOUSE","HUT","PLANK","LADDER","BRIDGE","STUMP","TRUNK","ROOT"})
    tree = tree && name.find(key)==std::string::npos;
  return tree;
  }

float BackdropMesh::Clearance::at(float x, float z) const {
  const float fx = x/cell-float(x0), fz = z/cell-float(z0);
  const int   ix = int(std::floor(fx)), iz = int(std::floor(fz));
  if(ix<0 || iz<0 || ix+1>=w || iz+1>=h)
    return 1e9f;
  const float  u  = fx-float(ix), v = fz-float(iz);
  const size_t at = size_t(ix+iz*w);
  const float  a  = dist[at]           + (dist[at+1]          -dist[at]          )*u;
  const float  b  = dist[at+size_t(w)] + (dist[at+size_t(w)+1]-dist[at+size_t(w)])*u;
  return a + (b-a)*v;
  }

void BackdropMesh::Place::apply(float p[3]) const {
  const float a = yaw*3.14159265f/180.f;
  const float c = std::cos(a), s = std::sin(a);
  const float x = p[0], z = p[2];
  p[0] = x*c - z*s + offset[0];
  p[1] = p[1]      + offset[1];
  p[2] = x*s + z*c + offset[2];
  }

bool BackdropMesh::Bay::holds(float x, float z) const {
  for(auto& c:at)
    if(c.radius>0.f && std::hypot(x-c.x, z-c.z)<c.radius)
      return true;
  return false;
  }

bool BackdropMesh::Footprint::own(int x, int z) const {
  x -= x0;
  z -= z0;
  if(x<0 || z<0 || x>=w || z>=h)
    return false;
  return mask[size_t(x+z*w)]!=0;
  }

bool BackdropMesh::Footprint::covers(float x, float z) const {
  return own(int(std::lround(x/cell)), int(std::lround(z/cell)));
  }

// Where the worlds of the game lie, seen from Khorinis, see docs/distant-lands.md. The Valley of Mines: the two level
// changes of the ore trail on one spot, the two seas on one height, turned 15 degrees to the left as seen from the pass.
// Jharkendar: the dialogues of the game put it beyond the mountains in the northeast of Khorinis (+x east, +z north).
// For the game it lies there, unturned, its pirate coast to the open sea, on no land of Khorinis. Odyssee's worlds have it
// in their own coordinates (MODADDONWORLD, at zero).
namespace {

struct Known final {
  const char*         stem;
  int                 family;       // the worlds of one game see each other
  BackdropMesh::Place place;
  float               island[2][2]; // spots with land, so a world of a mod under the same name is told apart
  BackdropMesh::Bay   bay;
  float               only[3] = {}; // a spot with ground at this height (x, y, z) that only this edition of the world has
  bool                edition = false;
  };

// the water off the quays of Khorinis, south of the harbour
constexpr BackdropMesh::Bay Harbour = {{{-14000, -56000, 22000}}};
// L'Hiver: the sea with islands the mod laid around the tongue of land behind the ore trail, where its coast way
// runs, and the foot of the cliffs between that and the harbour. Not the water off the quays: there lies the coast the
// mod gave the Valley in its northwest, 350 m south of them, and one swims over to it (docs/crossing.md). With near
// land as a barrier none of them stays
constexpr BackdropMesh::Bay SeaLHiver = {{{20000, -64000, 24000}, {4000, -37000, 16000}}, 25000, 0};
// and in all its lands the neighbours keep 250 m off the ways: the lands are laid into each other
constexpr BackdropMesh::Bay KeptOffLHiver = {{}, 25000};

// L'Hiver Edition (Spine 201) keeps the names of the game's worlds but adds land: Khorinis runs 260 m further south
// behind the ore trail, down to a sea with islands, and the Valley of Mines got a coast with islands in its northwest; a
// third way (the coast way) joins the two at sea level. The lands lie against each other, no strait between
// (eine-welt/werkzeug/lhiver_fuge.py): the Valley turned by the weighted mean of what the walking directions at the
// three changes of level say (ore trail and mine 1, coast way 0.1) and moved by the weighted fit of the three pairs of
// points; Jharkendar moved towards Khorinis until the rims meet. The three changes do not fit one place
// (docs/distant-lands.md), so 16 ha of Khorinis and the Valley lie on each other. The level one stands in is whole;
// seen from the third, the Valley keeps that ground, as the more compact of the two, then Khorinis: the order of
// these rows. Heights from the seas (-667, -4028, -2151). Told by ground that only L'Hiver has; these rows come first.
constexpr Known known[] = {
  {"OLDWORLD",      2, {{ 42650, 3361, -74610}, 29}, {{-30103, 34428}, {  6930, 42036}}, KeptOffLHiver, {-30103, -2321, 34428}, true},
  {"NEWWORLD",      2, {{     0,    0,      0},  0}, {{ 29059,-57681}, { 82640, 29946}}, SeaLHiver,     { 29059,   116,-57681}, true},
  {"ADDONWORLD",    2, {{ 91419, 1484,  95058},  0}, {{-28121, 23623}, {  4703, -2188}}, KeptOffLHiver, {-28121, -1543, 23623}, true},
  {"NEWWORLD",      0, {{     0,    0,      0},  0}, {{ 30696,-46102}, { 82640, 29946}}, Harbour},
  {"OLDWORLD",      0, {{ 34882, 3330, -88499}, 15}, {{  6930, 42036}, {  5613, 25887}}},
  {"ADDONWORLD",    0, {{ 92938, 1424,  97148},  0}, {{  4703, -2188}, {  4703, -2188}}},
  {"MODNEWWORLD",   1, {{     0,    0,      0},  0}, {{ 30696,-46102}, { 82640, 29946}}, Harbour},
  {"MODOLDWORLD",   1, {{ 34882, 3330, -88499}, 15}, {{  6930, 42036}, {  5613, 25887}}},
  {"MODADDONWORLD", 1, {{     0,    0,      0},  0}, {{101686, 46667}, {132197, 26963}}},
  };

// where `other` lies, seen from `from`
BackdropMesh::Place seenFrom(const Known& from, const Known& other) {
  BackdropMesh::Place back;
  back.yaw = -from.place.yaw;
  float p[3];
  for(int i=0; i<3; ++i)
    p[i] = other.place.offset[i]-from.place.offset[i];
  back.apply(p);
  BackdropMesh::Place ret;
  for(int i=0; i<3; ++i)
    ret.offset[i] = p[i];
  ret.yaw = other.place.yaw-from.place.yaw;
  return ret;
  }
}

namespace {
// Where each world of the game has its highest points, one per cell of a raster of 6 by 6 over it, in cm
struct Print final {
  const char* stem;
  int         count;
  float       at[36][3];
  };

constexpr Print prints[] = {
  {"NEWWORLD", 34, {{-39707,-702,-58755}, {-6344,-259,-68676}, {11405,11177,-60558}, {33922,5339,-53625},
    {-35891,-702,-32662}, {-12418,1057,-41957}, {17398,7355,-40577}, {29883,8878,-25170},
    {73499,8415,-27580}, {82433,9594,-26173}, {-34892,795,-881}, {-10029,6599,-15253},
    {19008,7586,-19408}, {29605,10094,-15450}, {61959,6855,-20912}, {86307,10105,-19658},
    {-34642,124,7447}, {-20481,2073,4698}, {12809,7258,24427}, {43502,10133,26733},
    {63864,10338,28121}, {83474,8447,23233}, {-30743,1693,59424}, {-29598,1894,59757},
    {20537,4181,32678}, {32005,13866,42996}, {70682,14934,52859}, {83173,17599,52208},
    {-30808,946,61775}, {-23513,3472,61549}, {5485,-702,81508}, {26396,-702,83431},
    {72337,7011,62414}, {81721,11248,64121}}},
  {"OLDWORLD", 35, {{-49500,10500,-41000}, {-41193,10960,-47134}, {11186,20014,-45070}, {17403,19502,-45775},
    {47787,7724,-42803}, {85965,-4027,-47400}, {-55497,18600,-29260}, {-45512,14706,-27250},
    {13400,16400,-38000}, {17750,16016,-38395}, {57563,6048,-38150}, {82965,-4027,-30900},
    {-59238,16564,-10092}, {-40903,8083,-15712}, {-4741,5910,-2710}, {18382,3351,-13630},
    {48557,474,-2323}, {96465,-4027,-11500}, {-65691,15253,4024}, {-44799,14300,24200},
    {13078,11259,22651}, {16800,7800,24600}, {48391,-713,3822}, {101465,-4027,23500},
    {-49351,15800,34552}, {-16271,14671,45149}, {-10625,16240,40018}, {23412,10822,46000},
    {69365,-4027,42900}, {80365,-4027,44900}, {-26961,13476,47121}, {14171,13106,49233},
    {16886,14291,50985}, {66365,-4027,59400}, {91365,-4027,46900}}},
  {"ADDONWORLD", 31, {{-95239,-2124,-22043}, {-65949,-2124,-23521}, {-42986,-2124,-15306}, {-27434,2992,-15138},
    {7868,3006,-34692}, {26473,1381,-19645}, {-94859,-2124,1367}, {-66749,14,7515},
    {-38808,3005,-1093}, {-9664,5531,6197}, {-5218,9632,8413}, {33601,4236,8142},
    {-104775,-2124,25625}, {-66341,-772,10379}, {-52098,-96,19430}, {-18030,3773,10654},
    {-5582,10312,9743}, {33801,4175,8749}, {-92446,-2124,55423}, {-66023,-2124,45907},
    {-39299,-2028,53129}, {-22828,974,36067}, {692,1649,32262}, {25943,-2965,35790},
    {-91613,-2124,77480}, {-75519,-2124,75370}, {-37278,-343,57029}, {-31848,423,56968},
    {-5607,-2124,61236}, {-66614,-2124,90403}, {-56651,-2124,88668}}},
  };
}

std::string BackdropMesh::builtOn(const zenkit::Mesh& level) {
  // a level that shares three of four of them is that land
  auto cell = [](float x, float y, float z) {
    return std::array<long,3>{std::lround(x/10.f), std::lround(y/10.f), std::lround(z/10.f)};
    };
  std::map<std::array<long,3>,bool> have;
  for(auto& p:prints)
    for(int i=0; i<p.count; ++i)
      have[cell(p.at[i][0],p.at[i][1],p.at[i][2])] = false;
  float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
  for(auto& v:level.vertices) {
    lo[0] = std::min(lo[0],v.x);
    hi[0] = std::max(hi[0],v.x);
    lo[1] = std::min(lo[1],v.z);
    hi[1] = std::max(hi[1],v.z);
    auto at = have.find(cell(v.x,v.y,v.z));
    if(at!=have.end())
      at->second = true;
    }
  for(auto& p:prints) {
    int   hit = 0;
    float a[2] = {1e9f,1e9f}, b[2] = {-1e9f,-1e9f};
    for(int i=0; i<p.count; ++i) {
      hit += have[cell(p.at[i][0],p.at[i][1],p.at[i][2])] ? 1 : 0;
      a[0] = std::min(a[0],p.at[i][0]);
      b[0] = std::max(b[0],p.at[i][0]);
      a[1] = std::min(a[1],p.at[i][2]);
      b[1] = std::max(b[1],p.at[i][2]);
      }
    if(4*hit>=3*p.count && hi[0]-lo[0]<2.f*(b[0]-a[0]) && hi[1]-lo[1]<2.f*(b[1]-a[1]))
      return p.stem;
    }
  return "";
  }

namespace {
// whether the level has ground (no water) over the spot within 3 m of its height
bool groundAt(const zenkit::Mesh& mesh, const float at[3]) {
  const size_t tris = mesh.polygons.material_indices.size();
  for(size_t i=0; i<tris; ++i) {
    const auto* id = &mesh.polygons.vertex_indices[i*3];
    const auto& a  = mesh.vertices[id[0]];
    const auto& b  = mesh.vertices[id[1]];
    const auto& c  = mesh.vertices[id[2]];
    if(std::min({a.x,b.x,c.x})>at[0] || std::max({a.x,b.x,c.x})<at[0] ||
       std::min({a.z,b.z,c.z})>at[2] || std::max({a.z,b.z,c.z})<at[2])
      continue;
    const float d = (b.z-c.z)*(a.x-c.x) + (c.x-b.x)*(a.z-c.z);
    if(std::fabs(d)<1e-3f)
      continue;
    const float u = ((b.z-c.z)*(at[0]-c.x) + (c.x-b.x)*(at[2]-c.z))/d;
    const float v = ((c.z-a.z)*(at[0]-c.x) + (a.x-c.x)*(at[2]-c.z))/d;
    if(u<0 || v<0 || u+v>1)
      continue;
    const float y = u*a.y + v*b.y + (1.f-u-v)*c.y;
    if(std::fabs(y-at[1])>300.f)
      continue;
    const auto kind = kindOf(mesh.materials[mesh.polygons.material_indices[i]]);
    if(kind==Kind::Land || kind==Kind::Built)
      return true;
    }
  return false;
  }
}

std::vector<BackdropMesh::Neighbour> BackdropMesh::ofGame(const std::string& stem, const float (*&island)[2], Bay& bay,
                                                          const zenkit::Mesh* level, const char** edition) {
  std::vector<Neighbour> ret;
  island = nullptr;
  bay    = Bay();
  for(auto& from:known) {
    if(stem!=from.stem)
      continue;
    if(from.edition && (level==nullptr || !groundAt(*level,from.only)))
      continue;
    island = from.island;
    bay    = from.bay;
    for(auto& other:known)
      if(other.family==from.family && &other!=&from)
        ret.push_back({std::string(other.stem)+".ZEN", seenFrom(from,other), from.edition});
    if(from.edition && edition!=nullptr)
      *edition = "L'Hiver Edition";
    break;
    }
  return ret;
  }

float BackdropMesh::dustOf(const zenkit::Mesh& mesh, const ColorOf& colorOf) {
  std::vector<uint32_t> colors(mesh.materials.size(),0);
  std::vector<uint8_t>  seen  (mesh.materials.size(),0);
  double rgb[3] = {}, total = 0;
  for(size_t i=0; i<mesh.polygons.material_indices.size(); ++i) {
    const auto mat = mesh.polygons.material_indices[i];
    if(kindOf(mesh.materials[mat])!=Kind::Land)
      continue;
    if(seen[mat]==0) {
      seen  [mat] = 1;
      colors[mat] = colorOf(mesh.materials[mat]);
      }
    const auto* id = &mesh.polygons.vertex_indices[i*3];
    const auto& a  = mesh.vertices[id[0]];
    const auto& b  = mesh.vertices[id[1]];
    const auto& d  = mesh.vertices[id[2]];
    const double area = std::fabs(double(b.x-a.x)*double(d.z-a.z) - double(d.x-a.x)*double(b.z-a.z));
    for(int k=0; k<3; ++k)
      rgb[k] += area*double((colors[mat]>>(8*k))&0xFF);
    total += area;
    }
  if(total<=0)
    return 0;
  const float r = float(rgb[0]/total), g = float(rgb[1]/total), b = float(rgb[2]/total);
  auto step = [](float lo, float hi, float v) {
    const float t = std::clamp((v-lo)/(hi-lo), 0.f, 1.f);
    return t*t*(3.f-2.f*t);
    };
  // warm and light. Measured: a desert 0.67 and 111, Khorinis 0.48 and 49, Jharkendar 0.36 and 96
  return step(0.52f, 0.64f, (r-b)/std::max(r,1.f)) * step(65.f, 95.f, 0.3f*r + 0.55f*g + 0.15f*b);
  }

void BackdropMesh::dropTextures(Data& data, const std::function<bool(uint32_t)>& present) {
  for(auto& v:data.vertices) {
    // NoTexture is all ones of the index bits: setting them leaves the flags alone
    const uint32_t id = v.tex & NoTexture;
    if(id!=NoTexture && !present(id))
      v.tex |= NoTexture;
    }
  }

uint32_t BackdropMesh::Data::texture(const std::string& name) {
  if(name.empty())
    return NoTexture;
  auto [it,added] = textureIds.emplace(name,uint32_t(textures.size()));
  if(added)
    textures.push_back(name);
  return it->second;
  }

float BackdropMesh::floorOf(const zenkit::Mesh& mesh) {
  float low = 1e9f;
  for(auto id:mesh.polygons.vertex_indices)
    low = std::min(low, mesh.vertices[id].y);
  return low<1e8f ? low-500.f : 0.f;
  }

BackdropMesh::Footprint BackdropMesh::footprint(const zenkit::Mesh& mesh, float Cell, const float* seaLevel) {
  Footprint ret;
  ret.cell     = Cell;
  ret.seaLevel = seaLevel!=nullptr ? *seaLevel : seaLevelOf(mesh);

  const Place  zero;
  const size_t tris    = mesh.polygons.material_indices.size();
  if(tris==0)
    return ret;

  float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
  for(auto id:mesh.polygons.vertex_indices) {
    const auto& v = mesh.vertices[id];
    lo[0] = std::min(lo[0],v.x); hi[0] = std::max(hi[0],v.x);
    lo[1] = std::min(lo[1],v.z); hi[1] = std::max(hi[1],v.z);
    }
  constexpr int Edge = 8;
  ret.x0 = int(std::floor(lo[0]/Cell)) - Edge;
  ret.z0 = int(std::floor(lo[1]/Cell)) - Edge;
  ret.w  = int(std::ceil (hi[0]/Cell)) + Edge - ret.x0 + 1;
  ret.h  = int(std::ceil (hi[1]/Cell)) + Edge - ret.z0 + 1;

  const int w = ret.w, h = ret.h;
  std::vector<uint8_t> land(size_t(w)*size_t(h),0);
  ret.height.assign(land.size(),-1e9f);
  for(size_t i=0; i<tris; ++i) {
    const auto kind = kindOf(mesh.materials[mesh.polygons.material_indices[i]]);
    if((kind!=Kind::Land && kind!=Kind::Built) || mesh.polygons.flags[i].is_portal)
      continue;
    float p[3][3];
    triangle(mesh,i,zero,p);
    if(std::max({p[0][1],p[1][1],p[2][1]})<ret.seaLevel+30.f)
      continue;
    forPoints(Cell,p,[&](int x, int z, float y) {
      if(y<=ret.seaLevel+30.f)
        return;
      const size_t at = size_t((x-ret.x0) + (z-ret.z0)*w);
      land[at]       = 1;
      ret.height[at] = std::max(ret.height[at],y);
      });
    }

  // Close narrow gaps, then everything that no way from the border leads to lies inside the level
  auto grow = [w,h](std::vector<uint8_t>& m, uint8_t value) {
    auto src = m;
    for(int z=1; z+1<h; ++z)
      for(int x=1; x+1<w; ++x) {
        const size_t at = size_t(x+z*w);
        if(src[at]!=value && (src[at-1]==value || src[at+1]==value || src[at-size_t(w)]==value || src[at+size_t(w)]==value))
          m[at] = value;
        }
    };
  grow(land,1); grow(land,1);
  grow(land,0); grow(land,0);

  std::vector<uint8_t> outside(land.size(),0);
  std::vector<size_t>  stack = {0};
  outside[0] = 1;
  while(!stack.empty()) {
    const size_t at = stack.back();
    stack.pop_back();
    const int x = int(at%size_t(w)), z = int(at/size_t(w));
    const int nb[4][2] = {{x-1,z},{x+1,z},{x,z-1},{x,z+1}};
    for(auto& n:nb) {
      if(n[0]<0 || n[1]<0 || n[0]>=w || n[1]>=h)
        continue;
      const size_t j = size_t(n[0]+n[1]*w);
      if(land[j] || outside[j])
        continue;
      outside[j] = 1;
      stack.push_back(j);
      }
    }

  ret.mask.resize(land.size());
  for(size_t i=0; i<land.size(); ++i)
    ret.mask[i] = outside[i] ? 0 : 1;
  return ret;
  }

void BackdropMesh::add(Data& out, Field& f, const zenkit::Mesh& mesh, const Place& place, float seaLevel,
                       const ColorOf& colorOf) {
  const float  Cell = f.cell;
  const size_t tris = mesh.polygons.material_indices.size();
  if(tris==0)
    return;

  std::vector<uint32_t> colors(mesh.materials.size());
  std::vector<Kind>     kinds (mesh.materials.size());
  std::vector<uint32_t> texs  (mesh.materials.size(),NoTexture);
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    kinds [i] = kindOf(mesh.materials[i]);
    colors[i] = (kinds[i]==Kind::Land || kinds[i]==Kind::Foliage) ? colorOf(mesh.materials[i]) : 0;
    if(kinds[i]==Kind::Land && colors[i]!=0)
      texs[i] = out.texture(mesh.materials[i].texture);
    }

  float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
  for(auto id:mesh.polygons.vertex_indices) {
    const auto& v    = mesh.vertices[id];
    float       p[3] = {v.x, v.y, v.z};
    place.apply(p);
    lo[0] = std::min(lo[0],p[0]); hi[0] = std::max(hi[0],p[0]);
    lo[1] = std::min(lo[1],p[2]); hi[1] = std::max(hi[1],p[2]);
    }
  // grow the field to hold this level too
  int x0 = int(std::floor(lo[0]/Cell))-1, z0 = int(std::floor(lo[1]/Cell))-1;
  int x1 = int(std::ceil (hi[0]/Cell))+2, z1 = int(std::ceil (hi[1]/Cell))+2;
  if(!f.points.empty()) {
    x0 = std::min(x0,f.x0);
    z0 = std::min(z0,f.z0);
    x1 = std::max(x1,f.x0+f.w);
    z1 = std::max(z1,f.z0+f.h);
    }
  if(x0!=f.x0 || z0!=f.z0 || x1-x0!=f.w || z1-z0!=f.h) {
    std::vector<Point> next(size_t(x1-x0)*size_t(z1-z0));
    for(int z=0; z<f.h; ++z)
      for(int x=0; x<f.w; ++x)
        next[size_t((x+f.x0-x0) + (z+f.z0-z0)*(x1-x0))] = f.points[size_t(x+z*f.w)];
    f.points = std::move(next);
    f.x0 = x0; f.z0 = z0;
    f.w  = x1-x0; f.h = z1-z0;
    }

  const float sea = seaLevel>-1e8f ? seaLevel : -1e9f;
  // land above the sea that an earlier level holds and keeps
  std::vector<uint8_t> taken;
  if(f.kept) {
    taken.resize(f.points.size());
    for(size_t i=0; i<taken.size(); ++i)
      taken[i] = f.points[i].y>sea+SeaMargin ? 1 : 0;
    }
  size_t      rock = 0;
  const float line = snowLine(mesh,place,sea,rock);
  for(size_t i=0; i<tris; ++i) {
    const auto mat  = mesh.polygons.material_indices[i];
    const bool land = colors[mat]!=0 && !mesh.polygons.flags[i].is_portal;
    if(!land && kinds[mat]!=Kind::Water)
      continue;
    float p[3][3];
    triangle(mesh,i,place,p);
    forPoints(Cell,p,[&](int x, int z, float y) {
      const size_t at = size_t((x-f.x0) + (z-f.z0)*f.w);
      if(!taken.empty() && taken[at]!=0)
        return;
      auto& pt = f.points[at];
      if(kinds[mat]==Kind::Water) {
        pt.wet = pt.wet || std::fabs(y-sea)<200.f;
        }
      else if(kinds[mat]==Kind::Foliage) {
        if(y>pt.leafY) {
          pt.leafY = y;
          pt.leaf  = colors[mat];
          }
        }
      else if(y>pt.y) {
        const bool   bare = rock!=size_t(-1) && (isLair(mesh.materials[mat]) || (y<line && isSnow(mesh.materials[mat])));
        const size_t look = bare ? rock : size_t(mat);
        pt.y     = y;
        pt.color = colors[look];
        pt.tex   = texs[look];
        pt.snowLine = -1e9f;
        if(!bare && rock!=size_t(-1) && isSnow(mesh.materials[mat])) {
          pt.snowLine  = line;
          pt.bareColor = colors[rock];
          pt.bareTex   = texs[rock];
          }
        }
      });
    }
  }

void BackdropMesh::finish(Data& out, Field& f, const Footprint& own, float sink) {
  if(f.points.empty())
    return;
  const float Cell  = f.cell;
  const int   x0    = f.x0, z0 = f.z0, w = f.w, h = f.h;
  auto&       field = f.points;
  const float sea   = own.seaLevel>-1e8f ? own.seaLevel : -1e9f;

  // single points that fell between two triangles
  auto src = field;
  for(int z=1; z+1<h; ++z)
    for(int x=1; x+1<w; ++x) {
      const size_t at = size_t(x+z*w);
      if(src[at].y>-1e8f)
        continue;
      float sum = 0;
      int   num = 0;
      for(size_t n:{at-1, at+1, at-size_t(w), at+size_t(w)})
        if(src[n].y>-1e8f) {
          sum += src[n].y;
          ++num;
          field[at].color = src[n].color;
          field[at].tex   = src[n].tex;
          }
      if(num>=3)
        field[at].y = sum/float(num);
      }

  // Holes inside the land, where camps and buildings were left out, are closed from their rims
  {
    std::vector<uint8_t> outside(field.size(),0);
    std::vector<size_t>  stack = {0};
    outside[0] = 1;
    while(!stack.empty()) {
      const size_t at = stack.back();
      stack.pop_back();
      const int x = int(at%size_t(w)), z = int(at/size_t(w));
      const int nb[4][2] = {{x-1,z},{x+1,z},{x,z-1},{x,z+1}};
      for(auto& n:nb) {
        if(n[0]<0 || n[1]<0 || n[0]>=w || n[1]>=h)
          continue;
        const size_t j = size_t(n[0]+n[1]*w);
        if(outside[j] || field[j].y>-1e8f)
          continue;
        outside[j] = 1;
        stack.push_back(j);
        }
      }
    std::vector<size_t> holes;
    for(size_t i=0; i<field.size(); ++i)
      if(!outside[i] && field[i].y<=-1e8f)
        holes.push_back(i);
    // a hole lies inside the field, so all four neighbours exist
    while(!holes.empty()) {
      std::vector<std::pair<size_t,Point>> filled;
      std::vector<size_t>                  left;
      for(auto at:holes) {
        float sum = 0;
        int   num = 0;
        Point p;
        for(size_t n:{at-1, at+1, at-size_t(w), at+size_t(w)})
          if(field[n].y>-1e8f) {
            sum += field[n].y;
            ++num;
            p = field[n];
            }
        if(num==0) {
          left.push_back(at);
          continue;
          }
        p.y    = sum/float(num);
        p.leaf = 0;
        filled.emplace_back(at,p);
        }
      if(filled.empty())
        break;
      for(auto& i:filled)
        field[i.first] = i.second;
      holes = std::move(left);
      }
    }

  // the bay: open sea, with the flanks around it coming down to the water. After the holes are closed, or it would be
  // filled again
  auto inBay = [&](int x, int z) {
    return own.bay.holds(float(x+x0)*Cell, float(z+z0)*Cell);
    };
  for(int z=0; z<h; ++z)
    for(int x=0; x<w; ++x)
      if(inBay(x,z))
        field[size_t(x+z*w)].y = -1e9f;

  // how far each point is from the nearest way point of the level, in cm; kept off them, the neighbours end
  std::vector<float> walk;
  const float        keepOff = own.near!=nullptr ? 1.f : own.bay.keepOff;
  if(own.near!=nullptr) {
    // near land stands there as a barrier: the stand-in begins behind it, at its full height
    walk.resize(field.size());
    for(int z=0; z<h; ++z)
      for(int x=0; x<w; ++x) {
        walk[size_t(x+z*w)] = own.near->at(float(x+x0)*Cell, float(z+z0)*Cell)<own.nearEnd ? 0.f : 1e9f;
        if(walk[size_t(x+z*w)]<keepOff)
          field[size_t(x+z*w)].y = -1e9f;
        }
    }
  else if(own.bay.keepOff>0.f && !own.walked.empty()) {
    walk.assign(field.size(),1e9f);
    for(size_t i=0; i+1<own.walked.size(); i+=2) {
      const int x = int(std::lround(own.walked[i]/Cell))-x0, z = int(std::lround(own.walked[i+1]/Cell))-z0;
      if(x>=0 && z>=0 && x<w && z<h)
        walk[size_t(x+z*w)] = 0.f;
      }
    // and KeepOffLand off any land of the level: its islands and shores have no way points
    for(int z=0; z<h; ++z)
      for(int x=0; x<w; ++x)
        if(own.own(x+x0,z+z0))
          walk[size_t(x+z*w)] = std::min(walk[size_t(x+z*w)], std::max(0.f,own.bay.keepOff-KeepOffLand));
    auto from = [&](int x, int z, int dx, int dz, float step) {
      if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
        return;
      float& l = walk[size_t(x+z*w)];
      l = std::min(l, walk[size_t(x+dx+(z+dz)*w)]+step);
      };
    const float diag = Cell*1.41421f;
    for(int pass=0; pass<2; ++pass) {
      for(int z=0; z<h; ++z)
        for(int x=0; x<w; ++x) {
          from(x,z,-1,0,Cell); from(x,z,0,-1,Cell); from(x,z,-1,-1,diag); from(x,z,1,-1,diag);
          }
      for(int z=h-1; z>=0; --z)
        for(int x=w-1; x>=0; --x) {
          from(x,z,1,0,Cell); from(x,z,0,1,Cell); from(x,z,1,1,diag); from(x,z,-1,1,diag);
          }
      }
    for(size_t i=0; i<field.size(); ++i)
      if(walk[i]<keepOff)
        field[i].y = -1e9f;
    }

  // Ground below the sea is sea floor, unless no sea lies over it and land surrounds it: a basin among the mountains,
  // as parts of Jharkendar, which stays land. Sea floor taken for land would lie in the open sea as a flat plate, where
  // the sea surface of a level ends before its mesh does
  if(sea>-1e8f) {
    constexpr float Around = 30000.f; // how far the land around a basin may be
    const int       reach  = int(Around/Cell);
    static constexpr int dirs[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,-1},{1,-1},{-1,1}};
    std::vector<uint8_t> sides(field.size(),0);
    std::vector<int>     away (field.size(),0);
    for(auto& d:dirs) {
      // against the direction, so the point ahead is done first
      for(int k=0; k<h; ++k) {
        const int z = d[1]>0 ? h-1-k : k;
        for(int i=0; i<w; ++i) {
          const int    x  = d[0]>0 ? w-1-i : i;
          const size_t at = size_t(x+z*w);
          const int    nx = x+d[0], nz = z+d[1];
          if(nx<0 || nz<0 || nx>=w || nz>=h) {
            away[at] = reach+1;
            continue;
            }
          const size_t n = size_t(nx+nz*w);
          away[at] = field[n].y>sea ? 1 : std::min(away[n]+1, reach+1);
          if(away[at]<=reach)
            ++sides[at];
          }
        }
      }
    for(size_t i=0; i<field.size(); ++i) {
      auto& pt = field[i];
      if(!pt.wet && sides[i]>=7 && pt.y>sea-6000.f && pt.y<sea+BasinFloor)
        pt.y = sea+BasinFloor;
      }
    }

  // Nothing where the current level has land of its own, but for one row of points under its edge, so no crack shows
  // between the two
  auto ownAt = [&](int x, int z) { return own.own(x+x0,z+z0); };
  std::vector<float> ownY(field.size(),-1e9f);
  for(int z=0; z<h; ++z)
    for(int x=0; x<w; ++x) {
      if(!ownAt(x,z))
        continue;
      const size_t i = size_t(x+z*w);
      ownY[i] = std::max(own.height[size_t((x+x0-own.x0) + (z+z0-own.z0)*own.w)], sea);
      const bool edge = !ownAt(x-1,z) || !ownAt(x+1,z) || !ownAt(x,z-1) || !ownAt(x,z+1);
      if(edge && field[i].y>sea && ownY[i]>sea+200.f)
        field[i].y = std::min(field[i].y, ownY[i]-200.f); else
        field[i].y = -1e9f;
      }

  // Where the field ends the mountains have no other side. Their flanks are made up, no steeper than Slope: down to
  // the sea where the neighbour's mesh ends, and up from the height of the own land where that cut it off, so a pass
  // closes instead of dropping to the sea behind the last rock of the level
  if(sea>-1e8f) {
    std::vector<float>  limit(field.size(),1e9f);
    std::vector<size_t> stack = {0};
    const float shore = sea-Slope*Cell;
    limit[0] = shore;
    while(!stack.empty()) {
      const size_t at = stack.back();
      stack.pop_back();
      const int x = int(at%size_t(w)), z = int(at/size_t(w));
      const int nb[4][2] = {{x-1,z},{x+1,z},{x,z-1},{x,z+1}};
      for(auto& n:nb) {
        if(n[0]<0 || n[1]<0 || n[0]>=w || n[1]>=h)
          continue;
        const size_t j = size_t(n[0]+n[1]*w);
        if(field[j].y>-1e8f || ownAt(n[0],n[1]) || limit[j]<=shore)
          continue;
        limit[j] = shore;
        stack.push_back(j);
        }
      }
    for(size_t i=0; i<field.size(); ++i)
      if(ownY[i]>-1e8f)
        limit[i] = ownY[i];
    for(int z=0; z<h; ++z)
      for(int x=0; x<w; ++x)
        if(inBay(x,z) && ownY[size_t(x+z*w)]<=-1e8f)
          limit[size_t(x+z*w)] = shore;
    // kept off the ways: sea up to that distance, then a shore that rises gently, whatever stood there
    for(size_t i=0; i<walk.size(); ++i)
      if(ownY[i]<=-1e8f)
        limit[i] = std::min(limit[i], walk[i]<keepOff ? shore : sea-100.f+KeepOffSlope*(walk[i]-keepOff));
    const float side = Slope*Cell, corner = side*1.41421f;
    auto from = [&](int x, int z, int dx, int dz, float step) {
      if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
        return;
      float& l = limit[size_t(x+z*w)];
      l = std::min(l, limit[size_t(x+dx+(z+dz)*w)]+step);
      };
    // twice: the seeds have heights of their own
    for(int pass=0; pass<2; ++pass) {
      for(int z=0; z<h; ++z)
        for(int x=0; x<w; ++x) {
          from(x,z,-1,0,side); from(x,z,0,-1,side); from(x,z,-1,-1,corner); from(x,z,1,-1,corner);
          }
      for(int z=h-1; z>=0; --z)
        for(int x=w-1; x>=0; --x) {
          from(x,z,1,0,side); from(x,z,0,1,side); from(x,z,1,1,corner); from(x,z,-1,1,corner);
          }
      }
    std::vector<size_t> cut;
    for(size_t i=0; i<field.size(); ++i)
      if(ownY[i]<=-1e8f && field[i].y>limit[i]) {
        field[i].y = limit[i];
        if(field[i].y<field[i].snowLine) {
          field[i].color = field[i].bareColor;
          field[i].tex   = field[i].bareTex;
          }
        cut.push_back(i);
        }
    // the steps of the field show on a made up flank: rounded off
    for(int pass=0; pass<8; ++pass) {
      const auto prev = field;
      for(auto at:cut) {
        const int x = int(at%size_t(w)), z = int(at/size_t(w));
        float sum = 0;
        int   num = 0;
        for(int dz=-1; dz<=1; ++dz)
          for(int dx=-1; dx<=1; ++dx) {
            if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
              continue;
            const float y = prev[size_t(x+dx+(z+dz)*w)].y;
            if(y>-1e8f) {
              sum += y;
              ++num;
              }
            }
        field[at].y = sum/float(num);
        }
      }
    // and their colours run into each other, the ground they were taken from is gone
    for(int pass=0; pass<6; ++pass) {
      const auto prev = field;
      for(auto at:cut) {
        const int x = int(at%size_t(w)), z = int(at/size_t(w));
        uint32_t  mixed = 0;
        for(int c=0; c<24; c+=8) {
          float sum = 0, num = 0;
          for(int dz=-1; dz<=1; ++dz)
            for(int dx=-1; dx<=1; ++dx) {
              if(x+dx<0 || z+dz<0 || x+dx>=w || z+dz>=h)
                continue;
              const auto& n = prev[size_t(x+dx+(z+dz)*w)];
              if(n.y>-1e8f) {
                sum += float((n.color>>c)&0xFF);
                num += 1.f;
                }
              }
          mixed |= uint32_t(sum/num)<<c;
          }
        field[at].color = mixed;
        }
      }
    }

  // one colour per point is patchy where textures change: each leans toward its neighbours
  {
    const auto prev = field;
    for(int z=1; z+1<h; ++z)
      for(int x=1; x+1<w; ++x) {
        const size_t at = size_t(x+z*w);
        if(prev[at].y<=-1e8f)
          continue;
        uint32_t mixed = 0;
        for(int c=0; c<24; c+=8) {
          float sum = 2.f*float((prev[at].color>>c)&0xFF), num = 2.f;
          for(size_t n:{at-1, at+1, at-size_t(w), at+size_t(w)})
            if(prev[n].y>-1e8f) {
              sum += float((prev[n].color>>c)&0xFF);
              num += 1.f;
              }
          mixed |= uint32_t(sum/num)<<c;
          }
        field[at].color = mixed;
        }
  }

  auto height = [&](int x, int z, float fallback) {
    if(x<0 || z<0 || x>=w || z>=h)
      return fallback;
    const float y = field[size_t(x+z*w)].y;
    return y>-1e8f ? y : fallback;
    };

  auto packNormal = [](float x, float y, float z) {
    const float l = std::sqrt(x*x+y*y+z*z);
    auto b = [l](float v) { return uint32_t(uint8_t(int8_t(std::lround(127.f*v/l)))); };
    return b(x) | (b(y)<<8) | (b(z)<<16);
    };

  std::vector<uint32_t> id(field.size(),uint32_t(-1));
  auto vertex = [&](int x, int z) {
    auto& ret = id[size_t(x+z*w)];
    if(ret!=uint32_t(-1))
      return ret;
    const auto& pt = field[size_t(x+z*w)];
    Vertex v;
    v.pos[0] = float(x+x0)*Cell;
    v.pos[1] = pt.y-sink;
    v.pos[2] = float(z+z0)*Cell;
    // A rock face in a field of points is a stair, whose steps face east and north in turn and would be lit in
    // stripes: where it is steep the slope is taken over 7 points, which is the face and not its steps
    {
      float       gx = height(x-1,z,pt.y)-height(x+1,z,pt.y), gz = height(x,z-1,pt.y)-height(x,z+1,pt.y);
      const float t  = std::clamp((std::hypot(gx,gz)/(2.f*Cell)-0.6f)/0.6f, 0.f, 1.f);
      if(t>0.f) {
        gx += ((height(x-3,z,pt.y)-height(x+3,z,pt.y))/3.f - gx)*t;
        gz += ((height(x,z-3,pt.y)-height(x,z+3,pt.y))/3.f - gz)*t;
        }
      v.normal = packNormal(gx, 2.f*Cell, gz);
    }
    v.color  = pt.color | 0xFF000000u;
    if(pt.tex!=NoTexture)
      v.tex = pt.tex | Triplanar;
    // a wood shows as darker, greener ground
    if(pt.leaf!=0 && pt.leafY>pt.y) {
      uint32_t mixed = 0xFF000000u;
      for(int c=0; c<24; c+=8) {
        const float ground = float((pt.color>>c)&0xFF), leaf = float((pt.leaf>>c)&0xFF);
        mixed |= uint32_t(ground*0.35f + leaf*0.65f*0.8f)<<c;
        }
      v.color = mixed;
      v.tex   = NoTexture;
      }
    // the alpha of a point of the field: how far it stands above its surroundings, 128 level with them. Ridges and
    // hollows are what a far land is read by (backdrop.frag)
    {
      const int k   = std::max(1,int(std::lround(1500.f/Cell)));
      float     sum = 0;
      int       num = 0;
      for(int dz=-k; dz<=k; dz+=k)
        for(int dx=-k; dx<=k; dx+=k)
          if(dx!=0 || dz!=0) {
            sum += height(x+dx,z+dz,pt.y);
            ++num;
            }
      const float c = std::clamp((pt.y - sum/float(num))/(float(k)*Cell*0.35f), -1.f, 1.f);
      v.color = (v.color&0x00FFFFFFu) | (uint32_t(128.f+127.f*c)<<24);
      v.tex  |= Triplanar;
      }
    ret = uint32_t(out.vertices.size());
    out.vertices.push_back(v);
    return ret;
    };

  const size_t firstIndex = out.indices.size();
  // The texture of a triangle is that of its first corner: the highest one, so a rock face has the look of the land
  // above it throughout. Taken as they come, every other triangle of a face had the look of its foot: a comb of teeth
  auto face = [&](uint32_t a, uint32_t b, uint32_t c) {
    const float ya = out.vertices[a].pos[1], yb = out.vertices[b].pos[1], yc = out.vertices[c].pos[1];
    if(yb>ya && yb>=yc) {
      const uint32_t t = a;
      a = b; b = c; c = t;
      }
    else if(yc>ya && yc>yb) {
      const uint32_t t = c;
      c = b; b = a; a = t;
      }
    out.indices.push_back(a);
    out.indices.push_back(b);
    out.indices.push_back(c);
    };
  for(int z=0; z+1<h; ++z)
    for(int x=0; x+1<w; ++x) {
      const int  cx[4] = {x,x+1,x+1,x}, cz[4] = {z,z,z+1,z+1};
      int        have[4] = {}, n = 0;
      float      top = -1e9f;
      for(int k=0; k<4; ++k)
        if(field[size_t(cx[k]+cz[k]*w)].y>-1e8f) {
          have[n++] = k;
          top = std::max(top,field[size_t(cx[k]+cz[k]*w)].y);
          }
      if(n<3 || top<=sea-200.f)
        continue;
      uint32_t v[4] = {};
      for(int k=0; k<n; ++k)
        v[k] = vertex(cx[have[k]],cz[have[k]]);
      face(v[0],v[1],v[2]);
      if(n==4)
        face(v[0],v[2],v[3]);
      }

  // skirts down to the sea where the field ends, so it does not hang in the air
  if(sea<=-1e8f)
    return;
  std::unordered_map<uint64_t,int> edges;
  auto key = [](uint32_t a, uint32_t b) { return (uint64_t(std::min(a,b))<<32) | std::max(a,b); };
  const size_t lastIndex = out.indices.size();
  for(size_t i=firstIndex; i<lastIndex; i+=3)
    for(int k=0; k<3; ++k)
      edges[key(out.indices[i+size_t(k)], out.indices[i+size_t((k+1)%3)])]++;
  // Walls with vertices of their own: lit as walls facing out. With the normal of the ground above they would be lit
  // as if they lay open to the sky, and stand bright in the land. The rim of a field is a stair: each corner faces
  // the mean of the two pieces of wall that meet in it, else the wall is lit in stripes
  struct Wall final {
    uint32_t a = 0, b = 0;
    float    nx = 0, nz = 0;
    };
  std::vector<Wall>                           walls;
  std::unordered_map<uint32_t,std::array<float,2>> facing;
  for(size_t i=firstIndex; i<lastIndex; i+=3)
    for(int k=0; k<3; ++k) {
      const uint32_t a = out.indices[i+size_t(k)], b = out.indices[i+size_t((k+1)%3)];
      if(edges[key(a,b)]!=1 || std::max(out.vertices[a].pos[1], out.vertices[b].pos[1])<sea+10.f)
        continue;
      const uint32_t third = out.indices[i+size_t((k+2)%3)];
      const Vertex&  va = out.vertices[a];
      const Vertex&  vb = out.vertices[b];
      float  nx = vb.pos[2]-va.pos[2], nz = va.pos[0]-vb.pos[0];
      if(nx*(out.vertices[third].pos[0]-va.pos[0]) + nz*(out.vertices[third].pos[2]-va.pos[2])>0) {
        nx = -nx;
        nz = -nz;
        }
      const float l = std::max(1e-3f,std::hypot(nx,nz));
      walls.push_back({a,b,nx/l,nz/l});
      for(uint32_t v:{a,b}) {
        auto& f = facing[v];
        f[0] += nx/l;
        f[1] += nz/l;
        }
      }
  for(auto& w:walls) {
    Vertex va = out.vertices[w.a], vb = out.vertices[w.b];
    for(auto* v:{&va,&vb}) {
      const auto& f  = facing[v==&va ? w.a : w.b];
      float       nx = f[0], nz = f[1];
      if(std::hypot(nx,nz)<0.2f) {
        nx = w.nx;
        nz = w.nz;
        }
      v->normal = packNormal(nx,0.2f*std::hypot(nx,nz),nz);
      v->color  = (v->color&0x00FFFFFFu) | 0x80000000u;
      }
    const uint32_t first = uint32_t(out.vertices.size());
    out.vertices.push_back(va);
    out.vertices.push_back(vb);
    va.pos[1] = vb.pos[1] = sea-400.f;
    out.vertices.push_back(vb);
    out.vertices.push_back(va);
    out.indices.insert(out.indices.end(), {first,first+1,first+2, first,first+2,first+3});
    }
  }

namespace {

uint32_t packedNormal(float x, float y, float z) {
  const float l = std::sqrt(x*x+y*y+z*z);
  if(l<=0.f)
    return 0x007F00u;
  auto b = [l](float v) { return uint32_t(uint8_t(int8_t(std::lround(127.f*v/l)))); };
  return b(x) | (b(y)<<8) | (b(z)<<16);
  }

// a direction turns with the place, but does not move
void turn(const BackdropMesh::Place& place, float d[3]) {
  BackdropMesh::Place p;
  p.yaw = place.yaw;
  p.apply(d);
  }

}

void BackdropMesh::addObject(Data& out, const zenkit::MultiResolutionMesh& mesh, const float pos[3], const float rot[9],
                             const Place& place, const ColorOf& colorOf) {
  auto rotate = [rot](float x, float y, float z, float r[3]) {
    for(int k=0; k<3; ++k)
      r[k] = rot[k]*x + rot[3+k]*y + rot[6+k]*z;
    };
  for(auto& sub:mesh.sub_meshes) {
    const auto kind = kindOf(sub.mat);
    if(kind!=Kind::Land && kind!=Kind::Foliage)
      continue;
    const uint32_t color = colorOf(sub.mat), tex = out.texture(sub.mat.texture);
    const uint32_t first = uint32_t(out.vertices.size());
    for(auto& w:sub.wedges) {
      const auto& s = mesh.positions[w.index];
      float p[3], n[3];
      rotate(s.x,s.y,s.z,p);
      rotate(w.normal.x,w.normal.y,w.normal.z,n);
      for(int k=0; k<3; ++k)
        p[k] += pos[k];
      place.apply(p);
      turn(place,n);
      Vertex v;
      v.pos[0] = p[0]; v.pos[1] = p[1]; v.pos[2] = p[2];
      v.normal = packedNormal(n[0],n[1],n[2]);
      v.color  = color;
      v.uv[0]  = w.texture.x;
      v.uv[1]  = w.texture.y;
      v.tex    = tex;
      out.vertices.push_back(v);
      }
    for(auto& t:sub.triangles)
      for(int k=0; k<3; ++k)
        out.indices.push_back(first+t.wedges[k]);
    }
  }

// The trees of a level, stood on the finished field: where it has no ground there is none
static void addTrees(BackdropMesh::Data& out, const zenkit::World& w, const BackdropMesh::Place& place,
                     const BackdropMesh::Field& field, float seaLevel, const BackdropMesh::OpenFile& open,
                     const BackdropMesh::ColorOf& color, size_t& budget) {
  std::unordered_map<std::string,std::unique_ptr<zenkit::MultiResolutionMesh>> meshes;
  auto ground = [&field](float x, float z, float& y) {
    const int cx = int(std::floor(x/field.cell))-field.x0, cz = int(std::floor(z/field.cell))-field.z0;
    if(cx<0 || cz<0 || cx+1>=field.w || cz+1>=field.h)
      return false;
    y = 1e9f;
    for(int i=0; i<4; ++i) {
      const float p = field.points[size_t(cx+i%2 + (cz+i/2)*field.w)].y;
      if(p<=-1e8f)
        return false;
      y = std::min(y,p);
      }
    return true;
    };
  std::vector<const zenkit::VirtualObject*> stack;
  for(auto& v:w.world_vobs)
    stack.push_back(v.get());
  while(!stack.empty()) {
    auto* vob = stack.back();
    stack.pop_back();
    for(auto& c:vob->children)
      stack.push_back(c.get());
    if(vob->visual==nullptr || vob->type==zenkit::VirtualObjectType::oCItem ||
       (vob->visual->type!=zenkit::VisualType::MESH && vob->visual->type!=zenkit::VisualType::MULTI_RESOLUTION_MESH))
      continue;
    std::string name = vob->visual->name;
    for(auto& c:name)
      c = char(std::toupper(uint8_t(c)));
    if(!BackdropMesh::isTree(name))
      continue;
    if(auto at = name.rfind('.'); at!=std::string::npos)
      name.resize(at);
    name += ".MRM";
    auto [it,added] = meshes.try_emplace(name);
    if(added) {
      if(auto read = open(name)) {
        try {
          auto mesh = std::make_unique<zenkit::MultiResolutionMesh>();
          mesh->load(read.get());
          it->second = std::move(mesh);
          }
        catch(const std::exception&) {
          }
        }
      }
    if(it->second==nullptr)
      continue;
    const auto& box = it->second->bbox;
    if(box.max.y-box.min.y<600.f)
      continue;
    float p[3] = {vob->position.x, vob->position.y, vob->position.z};
    place.apply(p);
    float y = 0;
    // no tree where the sea hides its ground
    if(!ground(p[0],p[2],y) || y<seaLevel+BackdropMesh::SeaMargin)
      continue;
    // only where the field is the ground the tree stood on, not a made up slope or another rock above it
    const float foot = p[1]+box.min.y;
    if(std::fabs(y-foot)>600.f)
      continue;
    size_t tris = 0;
    for(auto& s:it->second->sub_meshes)
      tris += s.triangles.size();
    if(tris>budget)
      continue;
    budget -= tris;
    // the foot of its box a little in the ground
    const float pos[3] = {vob->position.x, y-box.min.y-40.f-place.offset[1], vob->position.z};
    float       rot[9];
    for(int c=0; c<3; ++c) {
      rot[c*3+0] = vob->rotation.columns[c].x;
      rot[c*3+1] = vob->rotation.columns[c].y;
      rot[c*3+2] = vob->rotation.columns[c].z;
      }
    BackdropMesh::addObject(out, *it->second, pos, rot, place, color);
    }
  }

size_t BackdropMesh::hanging(const Data& data, size_t first, size_t last, float seaLevel) {
  // by place, not by vertex: walls have vertices of their own
  struct Hash {
    size_t operator()(const std::array<float,3>& p) const {
      return std::hash<float>()(p[0]) ^ (std::hash<float>()(p[1])*31) ^ (std::hash<float>()(p[2])*1009);
      }
    };
  std::unordered_map<std::array<float,3>,uint32_t,Hash> places;
  std::vector<uint32_t>                                 at;
  std::unordered_map<uint64_t,int>                      edges;
  auto place = [&](uint32_t v) {
    const std::array<float,3> p = {data.vertices[v].pos[0], data.vertices[v].pos[1], data.vertices[v].pos[2]};
    auto [it,added] = places.emplace(p,uint32_t(at.size()));
    if(added)
      at.push_back(v);
    return it->second;
    };
  auto key = [](uint32_t a, uint32_t b) { return (uint64_t(std::min(a,b))<<32) | std::max(a,b); };
  for(size_t i=first; i+2<last; i+=3) {
    const uint32_t c[3] = {place(data.indices[i]), place(data.indices[i+1]), place(data.indices[i+2])};
    for(int k=0; k<3; ++k)
      edges[key(c[k],c[(k+1)%3])]++;
    }
  size_t ret = 0;
  for(auto& e:edges) {
    const auto& a = data.vertices[at[size_t(e.first>>32)]];
    const auto& b = data.vertices[at[size_t(e.first&0xFFFFFFFF)]];
    // the sides of the walls are vertical and reach the sea: only open edges aloft count
    const bool vertical = a.pos[0]==b.pos[0] && a.pos[2]==b.pos[2];
    if(e.second==1 && !vertical && std::max(a.pos[1],b.pos[1])>=seaLevel+10.f)
      ++ret;
    }
  return ret;
  }

std::vector<std::string> BackdropMesh::compose(Data& out, const zenkit::Mesh& level, const std::vector<Neighbour>& list,
                                               const Footprint& own, int detail, const OpenFile& open,
                                               const ColorOf& colorOf, BarrierMesh* near) {
  std::vector<std::string> errors;
  // the level itself beyond its draw distance: the outer shape of its land, so no cave mouth or hidden place shows
  {
    Field     mine;
    Footprint none;
    none.seaLevel = own.seaLevel;
    add(out, mine, level, Place(), own.seaLevel, colorOf);
    finish(out, mine, none, 100.f);
    for(auto& v:out.vertices)
      v.tex |= OwnLand;
    out.ownIndices = out.indices.size();
    out.treeStart  = out.indices.size();
    }
  if(detail<0 || list.empty())
    return errors;

  // all neighbours in one field, so land that two of them hold is there once
  const Footprint  fine = detail>0 ? footprint(level,FineCell,&own.seaLevel) : Footprint();
  Footprint        cut  = detail>0 ? fine : own;
  cut.bay    = own.bay;
  cut.walked = own.walked;
  if(near!=nullptr) {
    cut.near    = near->clearance();
    cut.nearEnd = BarrierMesh::Reach-BarrierMesh::Overlap;
    }
  Field            field;
  field.cell = cut.cell;
  struct Level {
    std::unique_ptr<zenkit::World> world;
    Place                          place;
    };
  std::vector<Level> levels;
  for(auto& i:list) {
    try {
      auto read = open(i.zen);
      if(read==nullptr)
        continue;
      auto w = std::make_unique<zenkit::World>();
      w->load(read.get(), zenkit::GameVersion::GOTHIC_2);
      add(out, field, w->world_mesh, i.place, own.seaLevel, colorOf);
      if(near!=nullptr)
        near->add(w->world_mesh, i.place, &w->world_vobs);
      field.kept    = field.kept || i.keeps;
      w->world_mesh = zenkit::Mesh();
      if(detail>0)
        levels.push_back({std::move(w), i.place});
      }
    catch(const std::exception& e) {
      errors.push_back("unable to load "+i.zen+": "+e.what());
      }
    }
  finish(out, field, cut, 0.f);
  out.treeStart = out.indices.size();
  size_t budget = 1200000; // triangles of trees, over all neighbours
  for(auto& i:levels) {
    try {
      addTrees(out, *i.world, i.place, field, own.seaLevel, open, colorOf, budget);
      }
    catch(const std::exception& e) {
      errors.push_back(std::string("unable to add trees: ")+e.what());
      }
    }
  return errors;
  }
