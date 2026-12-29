// Near land of the neighbours as a barrier (BarrierMesh), without the game: builds it for a world and checks that its
// wall blocks nothing one can walk or swim. Original data is read from the player's own installation, nothing is kept.
//   barrier <WORLD.ZEN> <archive or folder of archives>...
// Fails (exit 1) if a way point or a piece of a way lies nearer to the wall than 30 m or behind it, or if land of the
// level does (land near the ways; a cliff of the level farther than 60 m from them may be joined by the barrier). With BARRIER_MAP=<file.ppm> a top view is written, 2.5 m a pixel, north up: land of the level grey, its
// ways yellow, the barrier green (brighter with height), the wall red. With BARRIER_RAW=<file> all triangles, for a picture without the game.
// Build (ZenKit as built by the engine):
//   g++ -std=c++20 -O2 -DZKNO_REM=1 -D_ZKEXPORT=1 -D_ZK_WITH_MMAP=1 -I lib/ZenKit/include -I common/graphics \
//     tests/barrier/main.cpp common/graphics/backdropmesh.cpp common/graphics/barriermesh.cpp common/graphics/farlands.cpp -I build/farlands \
//     build/lib/ZenKit/libzenkit.a build/lib/ZenKit/vendor/libsquish/libsquish.a -o build/barrier -pthread
#include "backdropmesh.h"
#include "barriermesh.h"

#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

static float toPiece(float px, float pz, const float* s) {
  const float dx = s[2]-s[0], dz = s[3]-s[1];
  const float l  = dx*dx+dz*dz;
  const float t  = l>0.f ? std::clamp(((px-s[0])*dx + (pz-s[1])*dz)/l, 0.f, 1.f) : 0.f;
  return std::hypot(px-(s[0]+dx*t), pz-(s[1]+dz*t));
  }

int main(int argc, char** argv) {
  if(argc<3) {
    std::fprintf(stderr,"usage: barrier <WORLD.ZEN> <archive or folder>...\n");
    return 2;
    }
  zenkit::Vfs vfs;
  for(int i=2; i<argc; ++i) {
    std::filesystem::path p(argv[i]);
    if(std::filesystem::is_directory(p)) {
      for(auto& e:std::filesystem::directory_iterator(p)) {
        auto ext = e.path().extension().string();
        for(auto& c:ext)
          c = char(std::tolower(uint8_t(c)));
        if(ext==".vdf" || ext==".mod")
          vfs.mount_disk(e.path(), zenkit::VfsOverwriteBehavior::NEWER);
        }
      } else {
      vfs.mount_disk(p, zenkit::VfsOverwriteBehavior::NEWER);
      }
    }
  std::string stem = argv[1];
  stem = stem.substr(0,stem.find('.'));
  for(auto& c:stem)
    c = char(std::toupper(uint8_t(c)));

  auto* node = vfs.find(argv[1]);
  if(node==nullptr) {
    std::fprintf(stderr,"not found: %s\n",argv[1]);
    return 1;
    }
  zenkit::World world;
  {
    auto rd = node->open_read();
    world.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
  }
  // the ways: their points and every 5 m of their edges
  std::vector<float> points, walked;
  if(world.way_net!=nullptr) {
    for(auto& p:world.way_net->points) {
      points.push_back(p->position.x);
      points.push_back(p->position.z);
      }
    walked = points;
    for(auto& e:world.way_net->edges) {
      const auto a = e.first->position, b = e.second->position;
      const int  n = int(std::hypot(b.x-a.x, b.z-a.z)/500.f);
      for(int i=1; i<=n; ++i) {
        walked.push_back(a.x + (b.x-a.x)*float(i)/float(n+1));
        walked.push_back(a.z + (b.z-a.z)*float(i)/float(n+1));
        }
      }
    }
  const auto&       level = world.world_mesh;
  const float     (*island)[2] = nullptr;
  BackdropMesh::Bay bay;
  const char*       edition = nullptr;
  auto list = BackdropMesh::ofGame(stem,island,bay,&level,&edition);
  std::printf("%s: %s, keeps neighbours off its ways: %s\n", stem.c_str(), edition!=nullptr ? edition : "the game's places",
              bay.keepOff>0.f ? "yes" : "no (no barrier)");
  if(bay.keepOff<=0.f || list.empty())
    return 0;
  for(int i=bay.open; i<3; ++i)
    bay.at[i].radius = 0;
  auto own = BackdropMesh::footprint(level, BarrierMesh::Cell, nullptr);
  own.bay    = bay;
  own.walked = walked;
  BarrierMesh barrier(own,&level);
  if(auto* rock = BarrierMesh::rockOf(level,barrier.clearance().get()))
    std::printf("  rock of the level where it faces the barrier: %s\n", rock->texture.c_str());
  for(auto& n:list) {
    auto* file = vfs.find(n.zen);
    if(file==nullptr) {
      std::printf("  %s: file missing\n", n.zen.c_str());
      continue;
      }
    zenkit::World w;
    auto          rd = file->open_read();
    w.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
    barrier.add(w.world_mesh, n.place, &w.world_vobs);
    // BARRIER_STATS: what of the neighbour lies in reach and is not shown, by texture, in m2
    if(std::getenv("BARRIER_STATS")!=nullptr) {
      const auto clear = barrier.clearance();
      std::vector<double> area(w.world_mesh.materials.size(),0.0);
      auto& m = w.world_mesh;
      for(size_t i=0; i<m.polygons.material_indices.size(); ++i) {
        float p[3][3];
        bool  in = true;
        for(int k=0; k<3; ++k) {
          const auto& v = m.vertices[m.polygons.vertex_indices[i*3+size_t(k)]];
          p[k][0] = v.x; p[k][1] = v.y; p[k][2] = v.z;
          n.place.apply(p[k]);
          const float e = clear->at(p[k][0],p[k][2]);
          in = in && e>0.f && e<BarrierMesh::Reach && p[k][1]>own.seaLevel;
          }
        if(!in)
          continue;
        const float a[3] = {p[1][0]-p[0][0],p[1][1]-p[0][1],p[1][2]-p[0][2]}, b[3] = {p[2][0]-p[0][0],p[2][1]-p[0][1],p[2][2]-p[0][2]};
        area[m.polygons.material_indices[i]] += 0.5*std::hypot(a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])*1e-4;
        }
      std::vector<std::pair<double,size_t>> order;
      for(size_t i=0; i<area.size(); ++i)
        order.push_back({-area[i],i});
      std::sort(order.begin(), order.end());
      const char* names[] = {"land","water","foliage","built","hidden"};
      for(size_t i=0; i<order.size() && i<25; ++i)
        std::printf("    %8.0f m2 %-8s %s\n", -order[i].first, names[int(BackdropMesh::kindOf(m.materials[order[i].second]))],
                    m.materials[order[i].second].texture.c_str());
      }
    }
  const auto clear = barrier.clearance();
  const auto r     = barrier.finish();
  std::printf("  land: %.1f ha above the sea, %zu triangles of the neighbours, %zu of the body, %zu materials, %zu trees\n",
              r.area*1e-4f, r.real, r.body, r.land.materials.size(), r.objects.size());
  std::printf("  wall: %zu pieces, %.0f m long, from %.0f to %.0f (sea %.0f)\n", r.line.size()/4, [&] {
    double l = 0;
    for(size_t i=0; i+3<r.line.size(); i+=4)
      l += std::hypot(r.line[i+2]-r.line[i], r.line[i+3]-r.line[i+1]);
    return l/100.0; }(), r.wallLow, r.wallHigh, own.seaLevel);

  int failed = 0;
  // every piece of the wall has two neighbours: no gap one could slip through
  {
    std::vector<std::pair<long,long>> ends;
    for(size_t i=0; i+1<r.line.size(); i+=2)
      ends.push_back({std::lround(r.line[i]), std::lround(r.line[i+1])});
    std::sort(ends.begin(), ends.end());
    size_t open = 0;
    for(size_t i=0; i<ends.size(); ) {
      size_t n = i;
      while(n<ends.size() && ends[n]==ends[i])
        ++n;
      if((n-i)%2!=0)
        ++open;
      i = n;
      }
    std::printf("  wall: open ends %zu\n", open);
    if(open!=0)
      failed = 1;
  }
  float nearWay = 1e9f, nearLand = 1e9f;
  size_t behind = 0;
  for(size_t k=0; k+1<walked.size(); k+=2) {
    float best = 1e9f;
    int   cross = 0;
    for(size_t i=0; i+3<r.line.size(); i+=4) {
      const float* s = &r.line[i];
      best = std::min(best, toPiece(walked[k],walked[k+1],s));
      // a ray to the east: an odd number of pieces crossed means behind the wall
      if((s[1]>walked[k+1])!=(s[3]>walked[k+1]) && s[0]+(walked[k+1]-s[1])/(s[3]-s[1])*(s[2]-s[0])>walked[k])
        ++cross;
      }
    nearWay = std::min(nearWay,best);
    if(cross%2!=0)
      ++behind;
    }
  // the way points one sees the barrier best from
  if(world.way_net!=nullptr) {
    std::vector<std::pair<float,std::string>> seen;
    for(auto& p:world.way_net->points) {
      float best = 1e9f, bx = 0, bz = 0;
      for(size_t i=0; i+3<r.line.size(); i+=4)
        if(const float d = toPiece(p->position.x,p->position.z,&r.line[i]); d<best) {
          best = d;
          bx   = r.line[i];
          bz   = r.line[i+1];
          }
      char text[256];
      std::snprintf(text,sizeof(text),"%s at %.0f %.0f %.0f, wall at %.0f %.0f", p->name.c_str(), p->position.x, p->position.y,
                    p->position.z, bx, bz);
      seen.push_back({best,text});
      }
    std::sort(seen.begin(), seen.end());
    for(size_t i=0; i<seen.size() && i<size_t(std::atoi(std::getenv("BARRIER_NEAR")!=nullptr ? std::getenv("BARRIER_NEAR") : "5")); ++i)
      std::printf("    %.0f m: %s\n", seen[i].first/100.f, seen[i].second.c_str());
    }
  // land of the level, on its own points
  size_t landBehind = 0;
  for(int z=0; z<own.h; z+=2)
    for(int x=0; x<own.w; x+=2) {
      if(!own.mask[size_t(x+z*own.w)] || own.height[size_t(x+z*own.w)]<=-1e8f)
        continue;
      const float px = float(x+own.x0)*own.cell, pz = float(z+own.z0)*own.cell;
      if(clear->at(px,pz)>BarrierMesh::Reach)
        continue; // far from any wall
      // land far from every way is the back of the mountains around the level, and so is a cliff 90 m from them:
      // the barrier may close in on it
      if(!barrier.standsOff(px,pz))
        continue;
      float best  = 1e9f;
      int   cross = 0;
      for(size_t i=0; i+3<r.line.size(); i+=4) {
        const float* s = &r.line[i];
        best = std::min(best, toPiece(px,pz,s));
        if((s[1]>pz)!=(s[3]>pz) && s[0]+(pz-s[1])/(s[3]-s[1])*(s[2]-s[0])>px)
          ++cross;
        }
      nearLand = std::min(nearLand,best);
      if(cross%2!=0)
        ++landBehind;
      }
  // BARRIER_AT="x z x z ...": how far behind the foot of the barrier these places lie; less than 0 is open water
  if(const char* at = std::getenv("BARRIER_AT")) {
    float px = 0, pz = 0;
    int   used = 0;
    while(std::sscanf(at,"%f %f%n",&px,&pz,&used)==2) {
      at += used;
      float way = 1e9f;
      for(size_t i=0; i+1<walked.size(); i+=2)
        way = std::min(way, std::hypot(px-walked[i], pz-walked[i+1]));
      std::printf("  at %.0f %.0f: %.0f m behind the foot of the barrier, %.0f m from the nearest way\n", px, pz, clear->at(px,pz)/100.f, way/100.f);
      }
    }
  std::printf("  %zu way points and %zu places along the ways: the wall is %.0f m from the nearest, %zu behind it\n",
              points.size()/2, walked.size()/2-points.size()/2, nearWay/100.f, behind);
  std::printf("  land of the level: the wall is %.0f m from the nearest, %zu places behind it\n", nearLand/100.f, landBehind);
  if(nearWay<3000.f || behind!=0) {
    std::printf("  FAILED: the wall is in a way\n");
    failed = 1;
    }
  if(nearLand<2000.f || landBehind!=0) {
    std::printf("  FAILED: the wall is on land of the level\n");
    failed = 1;
    }
  // the land to draw: nothing of it nearer to the ways than the wall
  {
    float low = 1e9f;
    for(auto& v:r.land.vertices)
      if(v.y>own.seaLevel)
        low = std::min(low, clear->at(v.x,v.z));
    std::printf("  land above the sea begins %.1f m behind the foot of the cliff\n", low/100.f);
  }

  if(const char* file = std::getenv("BARRIER_MAP")) {
    const auto& c = *clear;
    std::vector<uint8_t> img(size_t(c.w)*size_t(c.h)*3, 0);
    auto px = [&](float x, float z) -> uint8_t* {
      const int ix = int(std::lround(x/c.cell))-c.x0, iz = c.h-1-(int(std::lround(z/c.cell))-c.z0);
      static uint8_t none[3];
      return (ix<0 || iz<0 || ix>=c.w || iz>=c.h) ? none : &img[(size_t(ix)+size_t(iz)*size_t(c.w))*3];
      };
    for(int z=0; z<c.h; ++z)
      for(int x=0; x<c.w; ++x) {
        const float wx = float(x+c.x0)*c.cell, wz = float(z+c.z0)*c.cell;
        auto*       p  = px(wx,wz);
        p[0] = 20; p[1] = 40; p[2] = c.dist[size_t(x+z*c.w)]<=0.f ? 90 : 70;
        if(own.covers(wx,wz))
          p[0] = p[1] = p[2] = 110;
        }
    for(size_t i=0; i<r.land.polygons.vertex_indices.size(); i+=3) {
      // filled coarsely: the corners and points between them
      zenkit::Vec3 v[3];
      for(int k=0; k<3; ++k)
        v[k] = r.land.vertices[r.land.polygons.vertex_indices[i+size_t(k)]];
      for(int a=0; a<=6; ++a)
        for(int b=0; a+b<=6; ++b) {
          const float u = float(a)/6.f, w = float(b)/6.f;
          const float x = v[0].x+(v[1].x-v[0].x)*u+(v[2].x-v[0].x)*w, y = v[0].y+(v[1].y-v[0].y)*u+(v[2].y-v[0].y)*w,
                      z = v[0].z+(v[1].z-v[0].z)*u+(v[2].z-v[0].z)*w;
          if(y<own.seaLevel)
            continue;
          const float t = std::min(1.f,(y-own.seaLevel)/12000.f);
          auto*       p = px(x,z);
          p[0] = uint8_t(40.f+150.f*t); p[1] = uint8_t(110.f+140.f*t); p[2] = uint8_t(40.f+100.f*t);
          }
      }
    for(size_t k=0; k+1<walked.size(); k+=2) {
      auto* p = px(walked[k],walked[k+1]);
      p[0] = 255; p[1] = 230; p[2] = 0;
      }
    for(size_t i=0; i+3<r.line.size(); i+=4)
      for(int t=0; t<=4; ++t) {
        auto* p = px(r.line[i]+(r.line[i+2]-r.line[i])*float(t)/4.f, r.line[i+1]+(r.line[i+3]-r.line[i+1])*float(t)/4.f);
        p[0] = 255; p[1] = 30; p[2] = 30;
        }
    std::ofstream out(file, std::ios::binary);
    out << "P6\n" << c.w << " " << c.h << "\n255\n";
    out.write(reinterpret_cast<const char*>(img.data()), std::streamsize(img.size()));
    std::printf("  map %s: %d x %d, west edge x %.0f, north edge z %.0f\n", file, c.w, c.h, float(c.x0)*c.cell, float(c.z0+c.h-1)*c.cell);
    }
  // BARRIER_RAW=<file>: triangles as 9 floats and a kind (0 neighbour, 1 body, 2 cliff, 3 the level, 4 its water)
  if(const char* file = std::getenv("BARRIER_RAW")) {
    std::ofstream out(file, std::ios::binary);
    auto put = [&](const zenkit::Mesh& m, size_t tri, float kind) {
      float v[10];
      for(int k=0; k<3; ++k) {
        const auto& p = m.vertices[m.polygons.vertex_indices[tri*3+size_t(k)]];
        v[k*3] = p.x; v[k*3+1] = p.y; v[k*3+2] = p.z;
        }
      v[9] = kind;
      out.write(reinterpret_cast<const char*>(v), sizeof(v));
      };
    for(size_t i=0; i<r.land.polygons.material_indices.size(); ++i)
      put(r.land, i, float(r.part[i]));
    for(size_t i=0; i<level.polygons.material_indices.size(); ++i) {
      const auto kind = BackdropMesh::kindOf(level.materials[level.polygons.material_indices[i]]);
      if(kind==BackdropMesh::Kind::Hidden || level.polygons.flags[i].is_portal)
        continue;
      put(level, i, kind==BackdropMesh::Kind::Water ? 4.f : 3.f);
      }
    }
  return failed;
  }
