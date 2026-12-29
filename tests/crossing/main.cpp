// Where can one walk or swim across the border into a neighbour land? Floods the walkable ground of each world from
// its way points, takes the water one can swim in from its shores, and applies the rule of Crossing::tick to every
// place reached (docs/crossing.md). With CROSSING_AT="x z ..." it fails (exit 1) unless the hero is taken across at
// each of these places and none lies behind the wall of the barrier (docs/distant-lands.md).
//
//   g++ -std=gnu++20 -O2 -DZKNO_REM=1 -D_ZK_WITH_MMAP=1 -Icommon -Ilib/ZenKit/include tests/crossing/main.cpp
//     common/game/crossingmap.cpp common/graphics/backdropmesh.cpp common/graphics/barriermesh.cpp common/graphics/farlands.cpp -I build/farlands build/lib/ZenKit/libzenkit.a
//     build/lib/ZenKit/vendor/libsquish/libsquish.a <libminiz.a>
//   ./a.out NEWWORLD <worlds.vdf>...
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "game/crossingmap.h"
#include "graphics/backdropmesh.h"
#include "graphics/barriermesh.h"

static constexpr float Grid = 200;

struct Level {
  zenkit::World world;
  CrossingMap   map;
  };

static std::unique_ptr<Level> load(zenkit::Vfs& vfs, const std::string& name) {
  auto* node = vfs.find(name);
  if(node==nullptr)
    return nullptr;
  auto ret = std::make_unique<Level>();
  auto rd  = node->open_read();
  ret->world.load(rd.get(),zenkit::GameVersion::GOTHIC_2);
  ret->map.build(ret->world);
  return ret;
  }

int main(int argc, char** argv) {
  if(argc<3)
    return 2;
  zenkit::Vfs vfs;
  for(int i=2; i<argc; ++i)
    vfs.mount_disk(std::string(argv[i]),zenkit::VfsOverwriteBehavior::ALL);
  const std::string stem = argv[1];
  auto own = load(vfs,stem+".ZEN");
  if(own==nullptr) {
    std::printf("%s is not there\n",stem.c_str());
    return 1;
    }
  const float (*island)[2] = nullptr;
  BackdropMesh::Bay bay;
  auto list = BackdropMesh::ofGame(stem,island,bay,&own->world.world_mesh);

  // flood from the way points
  std::map<std::pair<int,int>,float> seen;
  std::deque<std::pair<int,int>>     open;
  for(auto* w:own->map.wayPositions()) {
    const int x = int(std::lround(w[0]/Grid)), z = int(std::lround(w[2]/Grid));
    float y = 0;
    if(own->map.ground(float(x)*Grid,float(z)*Grid,w[1],300,y) && seen.emplace(std::make_pair(x,z),y).second)
      open.push_back({x,z});
    }
  while(!open.empty()) {
    auto [x,z] = open.front();
    open.pop_front();
    const float y = seen[{x,z}];
    const int   d[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for(auto& o:d) {
      const std::pair<int,int> n{x+o[0],z+o[1]};
      if(seen.count(n))
        continue;
      float ny = 0;
      if(!own->map.ground(float(n.first)*Grid,float(n.second)*Grid,y,160,ny))
        continue;
      const float a[3] = {float(x)*Grid,y,float(z)*Grid}, b[3] = {float(n.first)*Grid,ny,float(n.second)*Grid};
      if(!own->map.walk(a,b))
        continue;
      seen[n] = ny;
      open.push_back(n);
      }
    }
  std::printf("%s: %.1f ha walkable from the ways\n",stem.c_str(),double(seen.size())*Grid*Grid*1e-8);

  // and by water: where one can swim to from a shore with a way
  const float SeaGrid = CrossingMap::Cell;
  std::map<std::pair<int,int>,float> sea;
  for(auto& p:own->map.swimPlaces())
    sea[{int(std::lround(p[0]/SeaGrid)),int(std::lround(p[2]/SeaGrid))}] = p[1];
  std::printf("%s: %.1f ha of water one can swim in and get out of by a way\n",stem.c_str(),double(sea.size())*SeaGrid*SeaGrid*1e-8);

  // near land as a barrier ([PATCHES] distantLandsBarrier): its wall, as the engine builds it (tests/barrier)
  std::vector<float> wall;
  if(bay.keepOff>0.f && !list.empty()) {
    std::vector<float> walked;
    if(own->world.way_net!=nullptr) {
      for(auto& p:own->world.way_net->points) {
        walked.push_back(p->position.x);
        walked.push_back(p->position.z);
        }
      for(auto& e:own->world.way_net->edges) {
        const auto a = e.first->position, b = e.second->position;
        const int  n = int(std::hypot(b.x-a.x, b.z-a.z)/500.f);
        for(int i=1; i<=n; ++i) {
          walked.push_back(a.x + (b.x-a.x)*float(i)/float(n+1));
          walked.push_back(a.z + (b.z-a.z)*float(i)/float(n+1));
          }
        }
      }
    auto open = bay;
    for(int i=open.open; i<3; ++i)
      open.at[i].radius = 0;
    auto print = BackdropMesh::footprint(own->world.world_mesh, BarrierMesh::Cell, nullptr);
    print.bay    = open;
    print.walked = walked;
    BarrierMesh barrier(print,&own->world.world_mesh);
    for(auto& n:list)
      if(auto other = load(vfs,n.zen))
        barrier.add(other->world.world_mesh, n.place, nullptr);
    wall = barrier.finish().line;
    }
  // inside of the wall: a ray to the east crosses an odd number of its pieces
  auto behind = [&wall](float x, float z) {
    int cross = 0;
    for(size_t i=0; i+3<wall.size(); i+=4) {
      const float* s = &wall[i];
      if((s[1]>z)!=(s[3]>z) && s[0]+(z-s[1])/(s[3]-s[1])*(s[2]-s[0])>x)
        ++cross;
      }
    return cross%2!=0;
    };

  struct Hit {
    CrossingMap::Spot spot;
    std::string       zen;
    bool              swim = false, walled = false, rim = false; // rim: where the sea of the level ends
    };
  std::map<std::pair<int,int>,Hit> allLand, allSea;
  for(auto& n:list) {
    auto other = load(vfs,n.zen);
    if(other==nullptr)
      continue;
    const float yaw = n.place.yaw*3.14159265f/180.f, c = std::cos(yaw), s = std::sin(yaw);
    // the rule of Crossing::tick at one place; `swims`: the hero is in the water there
    auto rule = [&](float x, float y, float z, bool swims, Hit& out) {
      const float d = own->map.wayDist(x,z);
      if(d<=CrossingMap::LeftWay)
        return false;
      const float dx = x-n.place.offset[0], dz = z-n.place.offset[2];
      const float px = dx*c+dz*s, py = y-n.place.offset[1], pz = -dx*s+dz*c;
      const bool nearer = other->map.wayDist(px,pz)<d;
      out.swim = nearer && swims && other->map.swimSpot(px,py,pz,out.spot);
      if(!out.swim && !(nearer && other->map.spot(px,py,pz,out.spot))) {
        if(!swims || !own->map.atRim(x,y,z))
          return false;
        auto both = [&](const float q[3]) {
          float sy = 0;
          return own->map.sea(q[0]*c-q[2]*s+n.place.offset[0], q[0]*s+q[2]*c+n.place.offset[2], q[1]+n.place.offset[1], 50, sy);
          };
        if(!other->map.swimSpot(px,py,pz,out.spot) && !other->map.nearSwim(px,py,pz,CrossingMap::Strait,both,out.spot))
          return false;
        out.swim = true;
        out.rim  = true;
        }
      out.zen    = n.zen;
      out.walled = behind(x,z);
      return true;
      };
    auto report = [&](const char* how, std::map<std::pair<int,int>,Hit>& hit, const std::map<std::pair<int,int>,float>& from, float grid) {
      size_t walled = 0;
      for(auto& i:hit)
        walled += i.second.walled ? 1 : 0;
      std::printf("  to %s %s: %zu places (%.2f ha)",n.zen.c_str(),how,hit.size(),double(hit.size())*grid*grid*1e-8);
      if(!wall.empty())
        std::printf(", %zu of them behind the wall of the barrier",walled);
      std::printf("\n");
      std::set<std::pair<int,int>> done;
      for(auto& [start,first]:hit) {
        if(done.count(start))
          continue;
        std::deque<std::pair<int,int>> q{start};
        done.insert(start);
        double sx = 0, sz = 0, sy = 0;
        size_t count = 0, inWater = 0, atRim = 0;
        while(!q.empty()) {
          auto p = q.front();
          q.pop_front();
          sx += p.first; sz += p.second; sy += from.at(p);
          inWater += hit[p].swim ? 1 : 0;
          atRim   += hit[p].rim  ? 1 : 0;
          ++count;
          for(int i=-2; i<=2; ++i)
            for(int k=-2; k<=2; ++k) {
              std::pair<int,int> m{p.first+i,p.second+k};
              if(hit.count(m) && done.insert(m).second)
                q.push_back(m);
              }
          }
        if(count<4)
          continue;
        std::printf("    area of %zu places about %.0f %.0f %.0f, %zu into water, %zu at the end of the own sea (first %.0f %.0f -> %s %.0f %.0f %.0f by %s)\n",count,
                    sx/double(count)*grid, sy/double(count), sz/double(count)*grid, inWater, atRim,
                    double(start.first)*grid, double(start.second)*grid, n.zen.c_str(),
                    first.spot.pos[0],first.spot.pos[1],first.spot.pos[2],first.spot.way.c_str());
        }
      };
    std::map<std::pair<int,int>,Hit> hit;
    for(auto& [at,y]:seen) {
      Hit h;
      if(rule(float(at.first)*Grid,y,float(at.second)*Grid,false,h))
        hit.emplace(at,h);
      }
    report("on foot",hit,seen,Grid);
    allLand.insert(hit.begin(),hit.end());
    hit.clear();
    for(auto& [at,y]:sea) {
      Hit h;
      if(rule(float(at.first)*SeaGrid,y,float(at.second)*SeaGrid,true,h))
        hit.emplace(at,h);
      }
    report("swimming",hit,sea,SeaGrid);
    allSea.insert(hit.begin(),hit.end());
    }

  // CROSSING_AT="x z x z ...": places of the level where the hero must be taken across, and not behind the wall
  int failed = 0;
  if(const char* at = std::getenv("CROSSING_AT")) {
    float px = 0, pz = 0;
    int   used = 0;
    while(std::sscanf(at,"%f %f%n",&px,&pz,&used)==2) {
      at += used;
      const Hit* h = nullptr;
      auto s = allSea.find({int(std::lround(px/SeaGrid)),int(std::lround(pz/SeaGrid))});
      auto l = allLand.find({int(std::lround(px/Grid)),int(std::lround(pz/Grid))});
      if(s!=allSea.end())
        h = &s->second;
      else if(l!=allLand.end())
        h = &l->second;
      if(h==nullptr) {
        std::printf("  at %.0f %.0f: FAILED, nobody is taken across\n",px,pz);
        failed = 1;
        continue;
        }
      std::printf("  at %.0f %.0f: %s to %s at %.0f %.0f %.0f, %s by %s%s\n",px,pz,s!=allSea.end() ? "swimming" : "on foot",h->zen.c_str(),
                  h->spot.pos[0],h->spot.pos[1],h->spot.pos[2],h->swim ? "in its water, out of it" : "on its ground",
                  h->spot.way.c_str(),h->walled ? ": FAILED, behind the wall of the barrier" : "");
      failed |= h->walled ? 1 : 0;
      }
    }
  return failed;
  }
