#include "meadowmap.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>

using namespace Tempest;

static uint64_t tileKey(int x, int z) {
  return (uint64_t(uint32_t(x))<<32) | uint32_t(z);
  }

static bool contains(const std::string& s, const char* part) {
  return s.find(part)!=std::string::npos;
  }

// Ground that can be a meadow: earth, or named as grass land. Sand, fields and lake beds are green in places of
// their textures but grow none
static bool isGround(const zenkit::Material& m) {
  std::string name = m.texture;
  for(auto& c:name)
    c = char(std::toupper(uint8_t(c)));
  if(name.empty() || contains(name,"DECAL"))
    return false;
  const bool grassy = contains(name,"GRASS") || contains(name,"MEADOW") || contains(name,"WIESE") ||
                      contains(name,"WALDBODEN") || contains(name,"WBODEN");
  if(contains(name,"BURNED") || (!grassy && (contains(name,"SAND") || contains(name,"ACKER") || contains(name,"SEEBODEN"))))
    return false;
  // no dead or dry land
  if(contains(name,"WASTELAND") || contains(name,"VOLCANO") || contains(name,"DESERT"))
    return false;
  if(m.group==zenkit::MaterialGroup::EARTH)
    return true;
  return m.group==zenkit::MaterialGroup::UNDEFINED && grassy;
  }

MeadowMap::MeadowMap(const zenkit::Mesh& mesh, const std::vector<std::shared_ptr<zenkit::VirtualObject>>& vobs) {
  for(auto& i:vobs)
    if(i!=nullptr)
      addTrampled(*i);
  auto& idx  = mesh.polygons.vertex_indices;
  auto& fidx = mesh.polygons.feature_indices;
  auto& mat  = mesh.polygons.material_indices;

  std::vector<uint32_t> texOf(mesh.materials.size(), uint32_t(-1));
  for(size_t i=0; i<mesh.materials.size(); ++i) {
    if(!isGround(mesh.materials[i]))
      continue;
    auto& name = mesh.materials[i].texture;
    auto  it   = std::find(textures.begin(), textures.end(), name);
    texOf[i] = uint32_t(it-textures.begin());
    if(it==textures.end())
      textures.push_back(name);
    }

  for(size_t i=0; i<mat.size(); ++i) {
    if(mat[i]>=texOf.size() || texOf[mat[i]]==uint32_t(-1) || i*3+2>=idx.size() || i*3+2>=fidx.size())
      continue;
    Triangle t;
    t.texture = texOf[mat[i]];
    for(size_t r=0; r<3; ++r) {
      const auto& v = mesh.vertices[idx[i*3+r]];
      const auto& f = mesh.features[fidx[i*3+r]];
      t.pos[r] = Vec3(v.x, v.y, v.z);
      t.uv[r]  = Vec2(f.texture.x, f.texture.y);
      }
    // flat enough to stand on
    const Vec3  n = Vec3::crossProduct(t.pos[1]-t.pos[0], t.pos[2]-t.pos[0]);
    const float l = n.length();
    if(l<=0.f || std::abs(n.y)<0.75f*l)
      continue;

    const uint32_t id = uint32_t(triangles.size());
    triangles.push_back(t);
    const float x0 = std::min({t.pos[0].x, t.pos[1].x, t.pos[2].x}), x1 = std::max({t.pos[0].x, t.pos[1].x, t.pos[2].x});
    const float z0 = std::min({t.pos[0].z, t.pos[1].z, t.pos[2].z}), z1 = std::max({t.pos[0].z, t.pos[1].z, t.pos[2].z});
    for(int z=int(std::floor(z0/Tile)); z<=int(std::floor(z1/Tile)); ++z)
      for(int x=int(std::floor(x0/Tile)); x<=int(std::floor(x1/Tile)); ++x)
        tiles[tileKey(x,z)].push_back(id);
    }
  triangles.shrink_to_fit();

  if(!triangles.empty())
    buildCover(mesh);
  }

void MeadowMap::buildCover(const zenkit::Mesh& mesh) {
  auto& idx = mesh.polygons.vertex_indices;
  auto& mat = mesh.polygons.material_indices;
  // Leaves of the canopy that is part of the level mesh have no material group and are no roof
  auto solid = [&](size_t i) {
    const auto g = mesh.materials[mat[i]].group;
    return g!=zenkit::MaterialGroup::UNDEFINED && g!=zenkit::MaterialGroup::WATER;
    };

  Vec2 min = { std::numeric_limits<float>::max(),  std::numeric_limits<float>::max()};
  Vec2 max = {-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};
  for(auto& t:triangles)
    for(auto& v:t.pos) {
      min = Vec2(std::min(min.x,v.x), std::min(min.y,v.z));
      max = Vec2(std::max(max.x,v.x), std::max(max.y,v.z));
      }
  const float size = std::max(max.x-min.x, max.y-min.y);
  cellSize = std::max(100.f, size/4000.f);
  origin   = min - Vec2(cellSize, cellSize);
  w        = int(std::ceil((max.x-min.x)/cellSize))+2;
  h        = int(std::ceil((max.y-min.y)/cellSize))+2;
  cover.assign(size_t(w)*size_t(h), -std::numeric_limits<float>::max());

  const float inv = 1.f/cellSize;
  for(size_t i=0; i<mat.size(); ++i) {
    if(!solid(i))
      continue;
    const auto& a = mesh.vertices[idx[i*3+0]];
    const auto& b = mesh.vertices[idx[i*3+1]];
    const auto& c = mesh.vertices[idx[i*3+2]];
    // in cells, with the centers of the cells on whole numbers
    const float ax = (a.x-origin.x)*inv-0.5f, az = (a.z-origin.y)*inv-0.5f;
    const float bx = (b.x-origin.x)*inv-0.5f, bz = (b.z-origin.y)*inv-0.5f;
    const float cx = (c.x-origin.x)*inv-0.5f, cz = (c.z-origin.y)*inv-0.5f;
    const float area = (bx-ax)*(cz-az) - (bz-az)*(cx-ax);
    if(std::abs(area)<1e-6f)
      continue;
    const int   x0 = std::max(0,   int(std::ceil (std::min({ax,bx,cx}))));
    const int   x1 = std::min(w-1, int(std::floor(std::max({ax,bx,cx}))));
    const int   z0 = std::max(0,   int(std::ceil (std::min({az,bz,cz}))));
    const int   z1 = std::min(h-1, int(std::floor(std::max({az,bz,cz}))));
    const float d  = 1.f/area;
    for(int z=z0; z<=z1; ++z)
      for(int x=x0; x<=x1; ++x) {
        const float px = float(x)-ax, pz = float(z)-az;
        const float v  = (px*(cz-az) - pz*(cx-ax))*d;
        const float u  = (pz*(bx-ax) - px*(bz-az))*d;
        if(v<-1e-4f || u<-1e-4f || u+v>1.0001f)
          continue;
        auto& t = cover[size_t(z*w+x)];
        t = std::max(t, a.y + (b.y-a.y)*v + (c.y-a.y)*u);
        }
    }
  }

size_t MeadowMap::byteSize() const {
  size_t ret = triangles.capacity()*sizeof(Triangle) + cover.capacity()*sizeof(float);
  for(auto& [key,i]:tiles)
    ret += i.capacity()*sizeof(i[0]) + 32;
  return ret;
  }

const std::vector<uint32_t>* MeadowMap::tile(int x, int z) const {
  auto it = tiles.find(tileKey(x,z));
  return it==tiles.end() ? nullptr : &it->second;
  }

float MeadowMap::solidHeight(float x, float z) const {
  const int cx = int(std::floor((x-origin.x)/cellSize));
  const int cz = int(std::floor((z-origin.y)/cellSize));
  if(cx<0 || cz<0 || cx>=w || cz>=h)
    return -std::numeric_limits<float>::max();
  return cover[size_t(cz*w+cx)];
  }

float MeadowMap::green(uint8_t r, uint8_t g, uint8_t b, bool path) {
  auto smooth = [](float a, float b, float x) {
    const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
    return t*t*(3.f-2.f*t);
    };
  const float gr  = float(g)/std::max(float(r),1.f);
  const float bg  = float(b)/std::max(float(g),1.f);
  const float ret = smooth(path ? 0.86f : 0.80f, path ? 0.99f : 0.95f, gr) *
                    (1.f-smooth(path ? 0.34f : 0.46f, path ? 0.46f : 0.64f, bg)) *
                    smooth(20.f,36.f,float(g));
  // a trace of green in dirt grows nothing
  return smooth(0.15f, 0.8f, ret);
  }

bool MeadowMap::isPath(uint32_t texture) const {
  const auto& name = textures[texture];
  return name.find("PATH")!=std::string::npos || name.find("WEG")!=std::string::npos;
  }

bool MeadowMap::isShaded(uint32_t texture) const {
  return textures[texture].find("DARKWOOD")!=std::string::npos;
  }

void MeadowMap::addTrampled(const zenkit::VirtualObject& vob) {
  for(auto& i:vob.children)
    if(i!=nullptr)
      addTrampled(*i);
  if(vob.visual==nullptr)
    return;
  std::string name = vob.visual->name;
  for(auto& c:name)
    c = char(std::toupper(uint8_t(c)));

  auto has    = [&name](const char* s) { return name.find(s)!=std::string::npos; };
  // Whether a camp fire burns or not: the place counts. Torches on walls show some of the same flames, but the
  // height over the ground tells them apart where the plants are planted
  float radius = 0;
  if(has("LAMP"))
    return; // lamp posts, some are called fire places
  if(has("FIREPLACE") || has("CAMPFIRE") || (name.starts_with("FIRE") && name.ends_with(".PFX") && !has("SMOKE")))
    radius = 300;
  else if(name.starts_with("BSFIRE") || name.starts_with("BARBQ") || name.starts_with("CAULDRON") || name.starts_with("PAN_") || name.starts_with("STOVE"))
    radius = 200;
  else if(name.starts_with("BENCH"))
    radius = 120;
  if(radius<=0)
    return;

  const Trample t = {Vec3(vob.position.x, vob.position.y, vob.position.z), radius};
  const float   r = radius*1.2f; // the edge is irregular
  ++trampleSpots;
  for(int z=int(std::floor((t.pos.z-r)/Tile)); z<=int(std::floor((t.pos.z+r)/Tile)); ++z)
    for(int x=int(std::floor((t.pos.x-r)/Tile)); x<=int(std::floor((t.pos.x+r)/Tile)); ++x)
      trampledTiles[tileKey(x,z)].push_back(t);
  }

const std::vector<MeadowMap::Trample>* MeadowMap::trampled(int x, int z) const {
  auto it = trampledTiles.find(tileKey(x,z));
  return it==trampledTiles.end() ? nullptr : &it->second;
  }
