// Where can one walk across the border into a neighbour land? Floods the walkable ground of each world from its way
// points and applies the rule of Crossing::tick to every place reached (docs/crossing.md).
//
//   g++ -std=gnu++20 -O2 -DZKNO_REM=1 -D_ZK_WITH_MMAP=1 -Icommon -Ilib/ZenKit/include tests/crossing/main.cpp
//     common/game/crossingmap.cpp common/graphics/backdropmesh.cpp build/lib/ZenKit/libzenkit.a
//     build/lib/ZenKit/vendor/libsquish/libsquish.a <libminiz.a>
//   ./a.out NEWWORLD <worlds.vdf>...
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <set>

#include "game/crossingmap.h"
#include "graphics/backdropmesh.h"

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

  for(auto& n:list) {
    auto other = load(vfs,n.zen);
    if(other==nullptr)
      continue;
    const float yaw = n.place.yaw*3.14159265f/180.f, c = std::cos(yaw), s = std::sin(yaw);
    std::map<std::pair<int,int>,CrossingMap::Spot> hit;
    for(auto& [at,y]:seen) {
      const float x = float(at.first)*Grid, z = float(at.second)*Grid;
      const float d = own->map.wayDist(x,z);
      if(d<=CrossingMap::LeftWay)
        continue;
      const float dx = x-n.place.offset[0], dz = z-n.place.offset[2];
      const float px = dx*c+dz*s, py = y-n.place.offset[1], pz = -dx*s+dz*c;
      if(other->map.wayDist(px,pz)>=d)
        continue;
      CrossingMap::Spot spot;
      if(other->map.spot(px,py,pz,spot))
        hit.emplace(at,spot);
      }
    std::printf("  to %s: %zu places (%.2f ha)\n",n.zen.c_str(),hit.size(),double(hit.size())*Grid*Grid*1e-8);
    std::set<std::pair<int,int>> done;
    for(auto& [start,spot]:hit) {
      if(done.count(start))
        continue;
      std::deque<std::pair<int,int>> q{start};
      done.insert(start);
      double sx = 0, sz = 0, sy = 0;
      size_t count = 0;
      while(!q.empty()) {
        auto p = q.front();
        q.pop_front();
        sx += p.first; sz += p.second; sy += seen[p];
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
      std::printf("    area of %zu places about %.0f %.0f %.0f (first %.0f %.0f -> %s %.0f %.0f %.0f by %s)\n",count,
                  sx/double(count)*Grid, sy/double(count), sz/double(count)*Grid,
                  double(start.first)*Grid, double(start.second)*Grid, n.zen.c_str(),
                  spot.pos[0],spot.pos[1],spot.pos[2],spot.way.c_str());
      }
    }
  return 0;
  }
