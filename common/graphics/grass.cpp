#include "grass.h"

#include <Tempest/Device>
#include <Tempest/Log>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

#include "graphics/meadowmap.h"
#include "graphics/roofmap.h"
#include "graphics/sceneglobals.h"
#include "graphics/shaders.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

static constexpr float Tile          = MeadowMap::Tile;
static constexpr float GrassSpacing  = 30; // cm between two clumps at 100 %
static constexpr float FlowerSpacing = 55;
static constexpr float HerbSpacing   = 48; // nettles and St John's wort
static constexpr int   Species       = 9;  // as in materials/grass.vert
// how often the flowers lead a patch: daisy, poppy, cornflower, buttercup, bellflower, red and white clover, yarrow,
// lady's smock
static constexpr float SpeciesWeight[Species] = {1.f, 0.9f, 0.85f, 1.f, 0.85f, 1.f, 1.f, 0.9f, 0.85f};
// flowers and yellow herbs are thinned less than grass, as materials/grass.vert does
static constexpr float BloomThin     = 0.6f;
// Nothing is to appear in sight: tiles are planted this far beyond the view distance, and get their finer version
// this long before it is needed; what comes late all the same grows in
static constexpr float  PlantAhead = 1200; // cm
static constexpr float  Early      = 1200; // cm
static constexpr double GrowTime   = 1.2;  // s

static float smooth(float a, float b, float x) {
  const float t = std::clamp((x-a)/(b-a), 0.f, 1.f);
  return t*t*(3.f-2.f*t);
  }

// Plants of a rank below this are drawn at a horizontal distance, as the fades of materials/grass.vert. thin:
// [PATCHES] grassThinning, 1 as tuned
static uint32_t rankAt(float d, float range, float thin) {
  float k = 1.f + (0.35f-1.f)*smooth(1200.f, 3000.f, d);
  k *= 1.f + (0.4f-1.f)*smooth(3000.f, 7000.f, d);
  const float share = std::min(std::pow(k,thin)*1.3f, std::clamp((range-d)/(0.2f*range), 0.f, 1.f));
  return std::min(256u, uint32_t(std::ceil(share*256.f)));
  }

// Beyond this a flower is a speck of colour; each between this and 1.35 times this, as materials/grass.vert
static float speckStart(float thin) {
  return thin>0.f ? std::max(3000.f/thin, 1600.f) : std::numeric_limits<float>::max()*0.5f;
  }

static uint32_t hashU(int x, int z, uint32_t salt) {
  uint32_t h = uint32_t(x)*0x8da6b343u + uint32_t(z)*0xd8163841u + salt*0xcb1ab31fu;
  h ^= h>>13;
  h *= 0x5bd1e995u;
  h ^= h>>15;
  return h;
  }

static float hashF(int x, int z, uint32_t salt) {
  return float(hashU(x,z,salt)>>8)/float(1u<<24);
  }

static float noise(float x, float z, uint32_t salt) {
  const float ix = std::floor(x), iz = std::floor(z);
  const float fx = x-ix, fz = z-iz;
  const float ux = fx*fx*(3.f-2.f*fx), uz = fz*fz*(3.f-2.f*fz);
  const int   a  = int(ix), b = int(iz);
  const float p  = hashF(a,b,salt)   + (hashF(a+1,b,salt)  -hashF(a,b,salt))  *ux;
  const float q  = hashF(a,b+1,salt) + (hashF(a+1,b+1,salt)-hashF(a,b+1,salt))*ux;
  return p + (q-p)*uz;
  }

static float nearest(int x, int z, const Vec3& camera) {
  const float dx = std::max({float(x)*Tile-camera.x, camera.x-float(x+1)*Tile, 0.f});
  const float dz = std::max({float(z)*Tile-camera.z, camera.z-float(z+1)*Tile, 0.f});
  return std::sqrt(dx*dx + dz*dz);
  }

Grass::Grass() = default;
Grass::~Grass() = default;

void Grass::clear() {
  map.reset();
  grounds.clear();
  tiles  = std::vector<Patch>();
  clumps = std::vector<Clump>();
  draws.clear();
  rays.clear();
  for(size_t i=0; i<Resources::MaxFramesInFlight; ++i) {
    dirty[i].clear();
    if(!gpu[i].isEmpty())
      Resources::recycle(std::move(gpu[i]));
    gpu[i] = StorageBuffer();
    }
  }

const Grass::Ground& Grass::ground(uint32_t texture) {
  auto& g = grounds[texture];
  if(g.loaded)
    return g;
  g.loaded = true;
  Pixmap pm = Resources::loadTexturePixmap(map->textures[texture]);
  if(pm.isEmpty())
    return g;
  if(pm.format()!=TextureFormat::RGBA8)
    pm = Pixmap(pm, TextureFormat::RGBA8);
  // the colour of a spot of some hand's breadth, not of single texels
  g.w = std::min<uint32_t>(pm.w(), 64);
  g.h = std::min<uint32_t>(pm.h(), 64);
  g.rgb.resize(size_t(g.w)*g.h*3);
  const auto* px = reinterpret_cast<const uint8_t*>(pm.data());
  for(uint32_t y=0; y<g.h; ++y)
    for(uint32_t x=0; x<g.w; ++x) {
      const uint32_t x0 = x*pm.w()/g.w, x1 = (x+1)*pm.w()/g.w;
      const uint32_t y0 = y*pm.h()/g.h, y1 = (y+1)*pm.h()/g.h;
      uint32_t sum[3] = {}, n = 0;
      for(uint32_t i=y0; i<y1; ++i)
        for(uint32_t r=x0; r<x1; ++r, ++n)
          for(int c=0; c<3; ++c)
            sum[c] += px[(size_t(i)*pm.w()+r)*4+size_t(c)];
      for(int c=0; c<3; ++c)
        g.rgb[(size_t(y)*g.w+x)*3+size_t(c)] = uint8_t(sum[c]/std::max(n,1u));
      }
  return g;
  }

void Grass::plant(const World& world, Patch& tile, const Class& cls, std::vector<Clump>& out) {
  Clump* grass  = out.data();
  Clump* flower = out.data()+cls.grass;
  Clump* herb   = out.data()+cls.grass+cls.flower;
  tile.grass  = 0;
  tile.flower = 0;
  tile.herb   = 0;
  tile.nettle = 0;
  tile.wort   = 0;
  tile.minY   =  std::numeric_limits<float>::max();
  tile.maxY   = -std::numeric_limits<float>::max();

  const auto* list = map->tile(tile.x, tile.z);
  if(list==nullptr)
    return;

  const auto*    worn   = map->trampled(tile.x, tile.z);
  const RoofMap* roof   = world.roofMap();
  auto*          physic = world.physic();

  // things standing on the ground, one ray per half meter, asked only where something is to grow
  static constexpr int RayCells = 16;
  auto [cached,fresh] = rays.try_emplace((uint64_t(uint32_t(tile.x))<<32) | uint32_t(tile.z));
  if(fresh)
    cached->second.fill(std::numeric_limits<float>::quiet_NaN());
  float* standing = cached->second.data();
  auto blocked = [&](float x, float y, float z) {
    const int cx = std::clamp(int((x-float(tile.x)*Tile)/Tile*RayCells), 0, RayCells-1);
    const int cz = std::clamp(int((z-float(tile.z)*Tile)/Tile*RayCells), 0, RayCells-1);
    float&    h  = standing[cz*RayCells+cx];
    if(std::isnan(h)) {
      // at the middle of the cell, so that a tile planted anew finds the same
      const float rx = float(tile.x)*Tile + (float(cx)+0.5f)*Tile/RayCells;
      const float rz = float(tile.z)*Tile + (float(cz)+0.5f)*Tile/RayCells;
      const auto hit = physic->landRay(Vec3(rx, y+130.f, rz), 170.f);
      h = hit.hasCol ? hit.v.y : -std::numeric_limits<float>::max();
      }
    return h>y+14.f;
    };

  // the colour of the ground at a place of a triangle
  auto colorAt = [this](const MeadowMap::Triangle& t, float u, float v) -> const uint8_t* {
    const Vec2  uv = t.uv[0] + (t.uv[1]-t.uv[0])*u + (t.uv[2]-t.uv[0])*v;
    const auto& g  = ground(t.texture);
    if(g.rgb.empty())
      return nullptr;
    const uint32_t tx = std::min(uint32_t((uv.x-std::floor(uv.x))*float(g.w)), g.w-1);
    const uint32_t ty = std::min(uint32_t((uv.y-std::floor(uv.y))*float(g.h)), g.h-1);
    return &g.rgb[(size_t(ty)*g.w+tx)*3];
    };

  struct Spot {
    float    y   = -std::numeric_limits<float>::max();
    float    u   = 0, v = 0;
    uint32_t tri = uint32_t(-1);
    };
  std::vector<Spot> spots;
  // of the herbs: how green the ground at each spot is, below zero for none, and whether it is of a path
  struct Around {
    float green = -1;
    bool  path  = false;
    };
  std::vector<Around> around;

  for(int kind=0; kind<3; ++kind) {
    const bool     isFlower = kind==1;
    const bool     isHerb   = kind==2;
    const int      percent  = isFlower ? flowerPercent : (isHerb ? std::max(grassPercent,flowerPercent) : grassPercent);
    const uint32_t cap      = isFlower ? flowerCap : (isHerb ? herbCap : grassCap);
    const uint32_t room     = isFlower ? cls.flower : (isHerb ? cls.herb : cls.grass);
    if(percent<=0 || cap==0)
      continue;
    const int   n    = int(std::lround(std::sqrt(float(cap))));
    const float step = Tile/float(n);
    const uint32_t salt = uint32_t(kind)*100;
    const float x0 = float(tile.x)*Tile, z0 = float(tile.z)*Tile;
    auto place = [&](int i, int j) {
      const int gx = tile.x*n+i, gz = tile.z*n+j;
      return Vec2(x0 + (float(i)+0.05f+0.9f*hashF(gx,gz,salt+1))*step,
                  z0 + (float(j)+0.05f+0.9f*hashF(gx,gz,salt+2))*step);
      };

    // every place of the grid has a rank of its own, the same whenever the tile is planted
    std::vector<uint32_t> rank(size_t(n)*size_t(n));
    for(uint32_t i=0; i<rank.size(); ++i)
      rank[i] = i;
    for(uint32_t i=uint32_t(rank.size()); i>1; --i)
      std::swap(rank[i-1], rank[hashU(tile.x, tile.z, salt+1000+i)%i]);
    for(auto& r:rank)
      r = uint32_t(uint64_t(r)*256u/rank.size());

    spots.assign(size_t(n)*size_t(n), Spot());
    for(uint32_t id:*list) {
      const auto& t = map->triangles[id];
      const float ax = t.pos[0].x, az = t.pos[0].z;
      const float bx = t.pos[1].x-ax, bz = t.pos[1].z-az;
      const float cx = t.pos[2].x-ax, cz = t.pos[2].z-az;
      const float area = bx*cz - bz*cx;
      if(std::abs(area)<1e-3f)
        continue;
      const int i0 = std::max(0,   int(std::floor((std::min({t.pos[0].x,t.pos[1].x,t.pos[2].x})-x0)/step)));
      const int i1 = std::min(n-1, int(std::floor((std::max({t.pos[0].x,t.pos[1].x,t.pos[2].x})-x0)/step)));
      const int j0 = std::max(0,   int(std::floor((std::min({t.pos[0].z,t.pos[1].z,t.pos[2].z})-z0)/step)));
      const int j1 = std::min(n-1, int(std::floor((std::max({t.pos[0].z,t.pos[1].z,t.pos[2].z})-z0)/step)));
      for(int j=j0; j<=j1; ++j)
        for(int i=i0; i<=i1; ++i) {
          // the herbs look at their neighbours
          if(!isHerb && rank[size_t(j*n+i)]>=(isFlower ? cls.bloom : cls.rank))
            continue;
          const Vec2  p = place(i,j);
          const float px = p.x-ax, pz = p.y-az;
          const float u = (px*cz - pz*cx)/area;
          const float v = (pz*bx - px*bz)/area;
          if(u<-1e-4f || v<-1e-4f || u+v>1.0001f)
            continue;
          const float y = t.pos[0].y + (t.pos[1].y-t.pos[0].y)*u + (t.pos[2].y-t.pos[0].y)*v;
          auto& s = spots[size_t(j*n+i)];
          if(y>s.y)
            s = Spot{y,u,v,id};
          }
      }

    uint32_t count = 0;
    Clump*   dst   = isHerb ? herb : (isFlower ? flower : grass);
    if(isHerb) {
      around.assign(size_t(n)*size_t(n), Around());
      for(int j=0; j<n; ++j)
        for(int i=0; i<n; ++i) {
          const auto& s = spots[size_t(j*n+i)];
          if(s.tri==uint32_t(-1))
            continue;
          const auto&    t = map->triangles[s.tri];
          const uint8_t* c = colorAt(t, s.u, s.v);
          if(c!=nullptr)
            around[size_t(j*n+i)] = Around{MeadowMap::green(c[0],c[1],c[2],map->isPath(t.texture)), map->isPath(t.texture)};
          }
      }
    for(int j=0; j<n; ++j)
      for(int i=0; i<n; ++i) {
        const auto& s = spots[size_t(j*n+i)];
        const uint32_t most = (isFlower || isHerb) ? cls.bloom : cls.rank;
        if(s.tri==uint32_t(-1) || rank[size_t(j*n+i)]>=most)
          continue;
        const auto& t  = map->triangles[s.tri];
        const Vec2  at = place(i,j);
        const int   gx = tile.x*n+i, gz = tile.z*n+j;

        const uint8_t* c = colorAt(t, s.u, s.v);
        if(c==nullptr)
          continue;
        const float    green = MeadowMap::green(c[0], c[1], c[2], map->isPath(t.texture));
        if(green<0.05f && !isHerb)
          continue;

        // thick and thin patches
        const float lush = smooth(0.25f,0.75f, 0.65f*noise(at.x/900.f, at.y/900.f, 7) + 0.35f*noise(at.x/260.f, at.y/260.f, 8));
        uint32_t species = 0;
        if(isHerb) {
          // the neighbouring spots of the tile: edges of the meadow and verges of paths
          bool edge = false, verge = false, meadow = false;
          for(int dj=-4; dj<=4; dj+=2)
            for(int di=-4; di<=4; di+=2) {
              const int a = i+di, b = j+dj;
              if(a<0 || b<0 || a>=n || b>=n)
                continue;
              const auto& o = around[size_t(b*n+a)];
              if(o.path && (std::abs(di)<=2 && std::abs(dj)<=2))
                verge = true;
              if(o.green>0.5f)
                meadow = true;
              else if(o.green<0.15f && o.green>=0.f)
                edge = true;
              }
          // rock or a wall of the level right beside
          bool wall = false;
          for(const Vec2 d:{Vec2(130,0), Vec2(-130,0), Vec2(0,130), Vec2(0,-130)}) {
            const float top = map->solidHeight(at.x+d.x, at.y+d.y);
            wall = wall || (top>s.y+90.f && top<s.y+600.f);
            }
          const bool wet = roof!=nullptr && !roof->isEmpty() &&
                           std::max(roof->sampleWater(at.x+220.f,at.y), roof->sampleWater(at.x,at.y+220.f))>s.y-90.f;
          // the bare floor of the dark woods, near what is green
          const bool shade = map->isShaded(t.texture) && meadow;
          // on a path only its overgrown verge
          if(map->isPath(t.texture) && green<0.2f)
            continue;

          // beside rock and water only where the ground is green: not on gravel and pebbles
          const bool  damp   = shade || ((wall || wet) && green>0.2f);
          const float stand  = smooth(0.50f,0.66f, noise(at.x/330.f, at.y/330.f, 31));
          const float nettle = (damp ? 0.9f : ((verge || edge) && green>0.2f ? 0.45f : 0.f))*stand*
                               float(grassPercent)/float(percent);
          // St John's wort is rare: small patches here and there on dry verges
          const float patch  = smooth(0.68f,0.76f, noise(at.x/300.f, at.y/300.f, 33));
          const float wort   = (!damp && !wall && !wet && green>0.25f && (verge || edge) ? 0.35f*patch : 0.f)*
                               float(flowerPercent)/float(percent);
          // dandelions anywhere in the meadow, more where the grass is short and along the paths
          const float yellow = smooth(0.48f,0.66f, noise(at.x/380.f, at.y/380.f, 35));
          const float dandy  = (!damp && green>0.25f ? (0.5f*yellow+0.09f+(verge ? 0.15f : 0.f))*(1.f-0.35f*lush) : 0.f)*
                               float(flowerPercent)/float(percent);
          const float pick   = hashF(gx,gz,salt+3);
          if(pick<nettle) {
            // nettles are thinned as the grass is: one too many is left out, not taken for another herb
            if(rank[size_t(j*n+i)]>=cls.rank)
              continue;
            species = 1;
            }
          else if(pick<nettle+wort)
            species = 0;
          else if(pick<nettle+wort+dandy)
            species = 2;
          else
            continue;
          }
        else if(isFlower) {
          if(green<0.35f || lush<0.15f)
            continue;
          // flowers stand in clumps, few of them alone
          const float patch = smooth(0.48f,0.68f, noise(at.x/420.f, at.y/420.f, 9));
          if(hashF(gx,gz,salt+3) > green*(0.9f*patch+0.04f))
            continue;
          float best = -1;
          for(int k=0; k<Species; ++k) {
            const float v = SpeciesWeight[k]*noise(at.x/1100.f, at.y/1100.f, uint32_t(20+k));
            if(v>best) {
              best    = v;
              species = uint32_t(k);
              }
            }
          // a meadow is mixed: now and then another one
          if(hashF(gx,gz,salt+4)<0.25f)
            species = hashU(gx,gz,salt+5)%Species;
          } else {
          if(hashF(gx,gz,salt+3) > green*(0.35f+0.65f*lush))
            continue;
          }

        // under rock, a roof or a floor of the level, under water, or under something standing there
        if(map->solidHeight(at.x,at.y)>s.y+150.f)
          continue;
        if(roof!=nullptr && !roof->isEmpty() && roof->sampleWater(at.x,at.y)>s.y-5.f)
          continue;
        if(blocked(at.x,s.y,at.y))
          continue;

        // around camp fires, cooking places and benches the ground is trodden down
        float tread = 1; // 0 in the middle of such a place, 1 outside
        if(worn!=nullptr) {
          const float edge = 0.8f + 0.4f*noise(at.x/90.f, at.y/90.f, 41);
          for(const auto& w:*worn) {
            // on this ground; torches up on walls and posts trample nothing
            if(w.pos.y-s.y>110.f || s.y-w.pos.y>80.f)
              continue;
            const float d = std::sqrt((at.x-w.pos.x)*(at.x-w.pos.x) + (at.y-w.pos.z)*(at.y-w.pos.z));
            tread = std::min(tread, smooth(0.6f, 1.f, d/(w.radius*edge)));
            // nothing grows out of the fire itself
            if(d<w.radius*0.22f)
              tread = -1;
            }
          }
        // no flowers and herbs there; the grass stays, thinner and shorter
        if(tread<0.f || ((isFlower || isHerb) && tread<1.f) ||
           (tread<1.f && hashF(gx,gz,salt+11)>0.4f+0.6f*tread))
          continue;

        Vec3 nrm = Vec3::crossProduct(t.pos[1]-t.pos[0], t.pos[2]-t.pos[0]);
        nrm = Vec3::normalize(nrm);
        if(nrm.y<0)
          nrm = nrm*(-1.f);

        const float r      = hashF(gx,gz,salt+6);
        float       height = (13.f+19.f*lush)*(0.75f+0.5f*r)*(0.6f+0.4f*green)*(0.45f+0.55f*tread);
        // where dandelions are many the grass is short, so their leaves show
        if(!isFlower && !isHerb && flowerPercent>0)
          height *= 1.f-0.4f*smooth(0.48f,0.66f, noise(at.x/380.f, at.y/380.f, 35));
        if(isFlower) {
          static constexpr float Tall[Species] = {1.f,1.f,1.f,1.f,1.f, 0.8f,0.6f,1.35f,1.f};
          height = (24.f+20.f*lush)*(0.85f+0.3f*r)*Tall[species];
          }
        if(isHerb)
          // a stand of nettles is highest in its middle
          height = species==1 ? (50.f+35.f*lush)*(0.75f+0.5f*r)*(0.6f+0.4f*smooth(0.50f,0.72f, noise(at.x/330.f, at.y/330.f, 31)))
                              : (species==2 ? (13.f+16.f*lush)*(0.8f+0.4f*r) : (55.f+20.f*lush)*(0.85f+0.3f*r));

        Clump cl;
        cl.x     = at.x;
        cl.y     = s.y;
        cl.z     = at.y;
        cl.color = uint32_t(c[0]) | (uint32_t(c[1])<<8) | (uint32_t(c[2])<<16) |
                   (uint32_t(std::clamp(height,1.f,255.f))<<24);
        cl.info  = (hashU(gx,gz,salt+7)&0xFFFFu) | (rank[size_t(j*n+i)]<<16) | (species<<24);
        auto snorm = [](float v) { return uint32_t(uint16_t(int16_t(std::lround(std::clamp(v,-1.f,1.f)*32767.f)))); };
        cl.slope = snorm(nrm.x) | (snorm(nrm.z)<<16);
        if(count<room)
          dst[count++] = cl;
        tile.minY = std::min(tile.minY, s.y);
        tile.maxY = std::max(tile.maxY, s.y);
        }

    // by rank, so drawing the first part of them thins a tile evenly
    std::stable_sort(dst, dst+count, [](const Clump& a, const Clump& b) { return ((a.info>>16)&0xFF)<((b.info>>16)&0xFF); });
    if(isHerb) {
      // by kind, each is drawn with vertices of its own: nettles, St John's wort, dandelions; every part stays in
      // the order of its rank
      auto mid = std::stable_partition(dst, dst+count, [](const Clump& a) { return (a.info>>24)==1; });
      auto end = std::stable_partition(mid, dst+count, [](const Clump& a) { return (a.info>>24)==0; });
      tile.nettle = uint32_t(mid-dst);
      tile.wort   = uint32_t(end-mid);
      }
    if(isHerb)
      tile.herb   = count;
    else if(isFlower)
      tile.flower = count;
    else
      tile.grass  = count;
    }
  }

// the sizes of the slots and their places in the buffer, by the settings
void Grass::setup() {
  static constexpr float From[Classes] = {0.f, 3000.f, 6000.f};
  auto side = [](float spacing, int percent) {
    return percent<=0 ? 0u : uint32_t(std::ceil(Tile/spacing*std::sqrt(float(percent)*0.01f)));
    };
  grassCap  = side(GrassSpacing, grassPercent);
  grassCap *= grassCap;
  flowerCap  = side(FlowerSpacing, flowerPercent);
  flowerCap *= flowerCap;
  herbCap    = side(HerbSpacing, std::max(grassPercent,flowerPercent));
  herbCap   *= herbCap;

  classCount = 0;
  for(int i=0; i<Classes; ++i) {
    // the share without the fading at the end of the range
    const uint32_t rank = i==0 ? 256u : rankAt(From[i], std::numeric_limits<float>::max(), thin);
    if(i>0 && (From[i]+Early>=range || rank>230))
      continue;
    auto& cl = classes[classCount++];
    cl       = Class();
    cl.from  = i==0 ? 0.f : From[i];
    cl.rank  = std::max(rank, 4u);
    cl.bloom = i==0 ? 256u : std::max(rankAt(From[i], std::numeric_limits<float>::max(), thin*BloomThin), cl.rank);
    auto room = [&](uint32_t cap, uint32_t r) { return std::min(cap, uint32_t((uint64_t(cap)*r+255)/256)+(cap>0 ? 1u : 0u)); };
    cl.grass  = room(grassCap,  cl.rank);
    cl.flower = room(flowerCap, cl.bloom);
    cl.herb   = room(herbCap,   cl.bloom);
    }

  size_t slots = 0, total = 0;
  for(int i=0; i<classCount; ++i) {
    auto& cl = classes[i];
    // tiles whose nearest edge lies between these two distances are of this class
    const float outer = i+1<classCount ? classes[i+1].from+Early+Tile*1.5f : range+PlantAhead+Tile;
    const float ro    = (outer+Tile*0.75f)/Tile;
    const float ri    = cl.from/Tile;
    cl.first = slots;
    cl.slots = size_t(std::ceil(float(M_PI)*(ro*ro-ri*ri)))+12;
    cl.at    = total;
    slots += cl.slots;
    total += cl.slots*cl.stride();
    }
  tiles .assign(slots, Patch());
  clumps.assign(total, Clump());
  for(int i=0; i<classCount; ++i)
    Log::i("Grass: class from ",int(classes[i].from/100)," m: ",classes[i].slots," tiles of ",classes[i].grass," clumps, ",
           classes[i].flower," flowers, ",classes[i].herb," herbs");
  Log::i("Grass: ",slots," tiles, ",total*sizeof(Clump)/1024," KB per buffer");
  }

size_t Grass::offset(size_t slot) const {
  int c = classCount-1;
  while(c>0 && slot<classes[c].first)
    --c;
  return classes[c].at + (slot-classes[c].first)*classes[c].stride();
  }

void Grass::schedule(const World& world, const Vec3& camera, double now) {
  Vec3 step = camera-lastCamera;
  step.y     = 0;
  lastCamera = camera;
  if(step.length()>1000.f)
    moving = Vec3(); // a jump, not a way
  else
    moving = moving*0.9f + step*0.1f;
  const float speed = moving.length();
  const Vec3  ahead = speed>1.f ? moving*(1.f/speed) : Vec3();

  // forget what fell behind
  for(auto& t:tiles)
    if(t.used && nearest(t.x,t.z,camera)>range+PlantAhead+Tile)
      t.used = false;

  // plant what is missing or of the wrong class, what would be missed first at the head
  struct Job {
    float  dist;
    float  slack; // cm the camera may still come closer before it shows
    float  order;
    int    x, z, cls;
    size_t old;   // slot it replaces, or none
    };
  static constexpr size_t None = size_t(-1);
  std::vector<Job> jobs;
  std::vector<std::pair<uint64_t,size_t>> have;
  auto key = [](int x, int z) { return (uint64_t(uint32_t(x))<<32) | uint32_t(z); };
  for(size_t i=0; i<tiles.size(); ++i)
    if(tiles[i].used)
      have.emplace_back(key(tiles[i].x,tiles[i].z), i);
  std::sort(have.begin(), have.end());
  const int cx = int(std::floor(camera.x/Tile)), cz = int(std::floor(camera.z/Tile));
  const int cr = int(std::ceil((range+PlantAhead)/Tile))+1;
  for(int z=cz-cr; z<=cz+cr; ++z)
    for(int x=cx-cr; x<=cx+cr; ++x) {
      const float d = nearest(x,z,camera);
      if(d>=range+PlantAhead)
        continue;
      int want = 0;
      while(want+1<classCount && d>=classes[want+1].from+Early)
        ++want;
      // what lies ahead comes first
      const Vec3  to   = Vec3((float(x)+0.5f)*Tile-camera.x, 0, (float(z)+0.5f)*Tile-camera.z);
      const float bias = -800.f*Vec3::dotProduct(Vec3::normalize(to), ahead);
      auto it = std::lower_bound(have.begin(), have.end(), std::make_pair(key(x,z),size_t(0)));
      if(it==have.end() || it->first!=key(x,z)) {
        const float slack = d-range;
        jobs.push_back(Job{d,slack,slack+bias,x,z,want,None});
        continue;
        }
      const int cur = tiles[it->second].cls;
      if(want<cur) {
        const float slack = d-classes[cur].from;
        jobs.push_back(Job{d,slack,slack+bias,x,z,want,it->second});
        }
      else if(want>cur && d>=classes[cur+1].from+Early+Tile) {
        // giving plants up shows nothing and has time
        jobs.push_back(Job{d,range,1e9f,x,z,want,it->second});
        }
      }
  if(jobs.empty())
    return;
  std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.order<b.order; });

  // more time the closer something is to being missed, and most when the land at the feet is bare
  double budget = 1.5; // ms
  for(auto& j:jobs) {
    if(j.old==None && j.dist<Tile)
      budget = std::max(budget, 12.0);
    else if(j.slack<0.f)
      budget = std::max(budget, 5.0);
    else if(j.slack<Early*0.5f)
      budget = std::max(budget, 3.0);
    }
  const auto begin = std::chrono::steady_clock::now();
  std::vector<Clump> buf;
  for(auto& j:jobs) {
    // a free slot of the class, or of a finer one
    size_t slot = None;
    int    cls  = j.cls;
    for(; cls>=0 && slot==None; --cls)
      for(size_t i=classes[cls].first; i<classes[cls].first+classes[cls].slots; ++i)
        if(!tiles[i].used) {
          slot = i;
          break;
          }
    if(slot==None)
      continue;
    ++cls;
    auto& t = tiles[slot];
    t.x        = j.x;
    t.z        = j.z;
    t.cls      = uint8_t(cls);
    t.limit    = 0;
    t.used     = true;
    t.born      = now;
    t.fromRank  = 0;
    t.fromBloom = 0;
    if(j.old!=None) {
      // only what the old one did not have grows in
      const auto& o = tiles[j.old];
      t.fromRank  = cls<o.cls ? classes[o.cls].rank  : 256u;
      t.fromBloom = cls<o.cls ? classes[o.cls].bloom : 256u;
      if(now-o.born<GrowTime) {
        t.born      = o.born;
        t.fromRank  = std::min(t.fromRank,  o.fromRank);
        t.fromBloom = std::min(t.fromBloom, o.fromBloom);
        }
      }
    buf.resize(classes[cls].stride());
    plant(world, t, classes[cls], buf);
    std::copy(buf.begin(), buf.end(), clumps.begin()+std::ptrdiff_t(offset(slot)));
    if(j.old!=None)
      tiles[j.old].used = false;
    for(auto& d:dirty)
      d.push_back(uint32_t(slot));
    if(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()>budget)
      break;
    }

  if(rays.size()>tiles.size()*2)
    std::erase_if(rays, [&](const auto& r) {
      const int x = int(int32_t(uint32_t(r.first>>32))), z = int(int32_t(uint32_t(r.first)));
      return nearest(x,z,camera)>range+PlantAhead+Tile*3.f;
      });
  }

void Grass::prepare(const World* world, const Vec3& camera, const Frustrum& frustrum, uint8_t fId) {
  draws.clear();
  const int   dg   = std::clamp(Gothic::settingsGetI("PATCHES","grassDensity"),  0, 200);
  const int   df   = std::clamp(Gothic::settingsGetI("PATCHES","flowerDensity"), 0, 200);
  const float dist = float(std::clamp(Gothic::settingsGetI("PATCHES","grassDistance"), 20, 100))*100.f;
  const float th   = float(std::clamp(Gothic::settingsGetI("PATCHES","grassThinning"), 0, 300))*0.01f;
  auto        next = (world!=nullptr && (dg>0 || df>0)) ? world->meadowMap() : nullptr;
  if(next==nullptr || next->isEmpty()) {
    if(map!=nullptr)
      clear();
    return;
    }

  if(next!=map || dg!=grassPercent || df!=flowerPercent || dist!=range || th!=thin) {
    clear();
    map           = std::move(next);
    grassPercent  = dg;
    flowerPercent = df;
    range         = dist;
    thin          = th;
    grounds.resize(map->textures.size());
    setup();
    }

  const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  schedule(*world, camera, now);

  auto upload = [&](uint32_t slot) {
    const auto&  t  = tiles[slot];
    const auto&  cl = classes[t.cls];
    const size_t at = offset(slot);
    auto part = [&](size_t from, uint32_t count) {
      if(count>0)
        gpu[fId].update(clumps.data()+at+from, (at+from)*sizeof(Clump), count*sizeof(Clump));
      };
    part(0,                  t.grass);
    part(cl.grass,           t.flower);
    part(cl.grass+cl.flower, t.herb);
    };
  if(gpu[fId].isEmpty()) {
    gpu[fId] = Resources::device().ssbo(BufferHeap::Device, Tempest::Uninitialized, clumps.size()*sizeof(Clump));
    for(size_t i=0; i<tiles.size(); ++i)
      if(tiles[i].used)
        upload(uint32_t(i));
    } else {
    auto& d = dirty[fId];
    std::sort(d.begin(), d.end());
    d.erase(std::unique(d.begin(), d.end()), d.end());
    for(uint32_t slot:d)
      if(tiles[slot].used)
        upload(slot);
    }
  dirty[fId].clear();

  for(size_t i=0; i<tiles.size(); ++i) {
    auto& t = tiles[i];
    if(!t.used || t.grass+t.flower+t.herb==0)
      continue;
    const float d = nearest(t.x,t.z,camera);
    if(d>=range)
      continue;
    const Vec3 min = Vec3(float(t.x)*Tile-60.f,   t.minY-20.f, float(t.z)*Tile-60.f);
    const Vec3 max = Vec3(float(t.x+1)*Tile+60.f, t.maxY+110.f, float(t.z+1)*Tile+60.f);
    if(frustrum.testBbox(min,max)==Frustrum::T_Invisible)
      continue;
    const uint32_t limit = rankAt(d,range,thin);
    const uint32_t bloom = rankAt(d,range,thin*BloomThin);
    const float    grow  = std::clamp(float((now-t.born)/GrowTime), 0.f, 1.f);
    const auto&    cl    = classes[t.cls];
    const size_t   at    = offset(i);
    // the plants of a part of the slot are sorted by rank
    auto part = [&](size_t from, uint32_t n, uint32_t below) {
      const auto* p = clumps.data()+at+from;
      return uint32_t(std::partition_point(p, p+n, [below](const Clump& c) { return ((c.info>>16)&0xFF)<below; })-p);
      };
    const size_t herbAt = size_t(cl.grass)+cl.flower;
    // grass, flowers, nettles, wort, dandelions
    const size_t from[5]  = {0, cl.grass, herbAt, herbAt+t.nettle, herbAt+t.nettle+t.wort};
    const uint32_t all[5] = {t.grass, t.flower, t.nettle, t.wort, t.herb-t.nettle-t.wort};
    auto blooms = [](int k) { return k==1 || k>=3; };
    if(limit!=t.limit || bloom!=t.bloom) {
      t.limit = limit;
      t.bloom = bloom;
      for(int k=0; k<5; ++k)
        t.shown[k] = all[k]>0 ? part(from[k], all[k], blooms(k) ? bloom : limit) : 0;
      }
    auto add = [&](int k, uint32_t vertices, uint32_t kind) {
      const uint32_t first = blooms(k) ? t.fromBloom : t.fromRank;
      if(t.shown[k]>0)
        draws.push_back(Draw{uint32_t(at+from[k]), t.shown[k], vertices, kind, d,
                             grow, grow<1.f ? float(first)/256.f : 1.f});
      };
    // whole flowers as far as some of the tile still are, specks from where the first become one
    const float dots  = speckStart(thin);
    const bool  whole = d<dots*1.35f+200.f;
    const bool  far   = d+Tile*1.5f>dots-200.f;
    const uint32_t heads = d<3600.f ? Heads : 1u;
    const uint32_t stems = d<3000.f ? Stems : 1u;
    add(0, (d<3600.f ? Blades : (d<6500.f ? 6u : 3u))*BladeVertices, 0);
    if(whole)
      add(1, heads*HeadVertices, 1);
    if(far)
      add(1, heads*6, 3);
    add(2, (d<3600.f ? Stems : 1u)*NettleVertices, 2);
    if(whole) {
      add(3, stems*StemVertices,  2);
      add(4, stems*DandyVertices, 2);
      }
    if(far) {
      add(3, stems*6, 4);
      add(4, stems*6, 4);
      }
    }
  // near to far: what is hidden is not shaded
  std::sort(draws.begin(), draws.end(), [](const Draw& a, const Draw& b) { return a.dist<b.dist; });
  }

void Grass::draw(Encoder<CommandBuffer>& cmd, const SceneGlobals& scene, uint8_t fId) {
  if(draws.empty())
    return;
  auto& shaders = Shaders::inst();
  struct Push {
    float    range  = 0;
    uint32_t kind   = 0;
    float    thin   = 1;
    float    grow   = 1;
    float    from   = 1;
    } push;
  push.range = range;
  push.thin  = thin;
  cmd.setDebugMarker("Grass");
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, gpu[fId]);
  cmd.setPipeline(shaders.grass);
  for(auto& d:draws) {
    push.kind = d.kind;
    push.grow = d.grow;
    push.from = d.from;
    cmd.setPushData(push);
    cmd.draw(nullptr, 0, d.vertices, d.firstInstance, d.count);
    }
  }
