// The way net of a large level: the searches by place against a plain pass over every point, changes while the game
// runs, and saving them. No game assets or graphics device are needed.
//
//   WayNetTests [file.zen]   with a level, its way net is measured too
#include "game/serialize.h"
#include "world/waymatrix.h"

#include <Tempest/MemReader>
#include <Tempest/MemWriter>
#include <zenkit/Stream.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <random>
#include <string>

using Tempest::Vec3;

static void check(bool value, const char* message) {
  if(!value) {
    std::fprintf(stderr, "FAILED: %s\n", message);
    std::exit(1);
    }
  }

static double now() {
  using namespace std::chrono;
  return duration<double, std::micro>(steady_clock::now().time_since_epoch()).count();
  }

struct Ref {
  Vec3        pos;
  std::string name;
  bool        way = false;
  };

static zenkit::WayNet randomNet(size_t count, float size, std::mt19937& rnd, std::vector<Ref>& ref) {
  zenkit::WayNet                        net;
  std::uniform_real_distribution<float> at(-size/2, size/2), high(-2000, 2000);
  for(size_t i = 0; i<count; ++i) {
    auto p       = std::make_shared<zenkit::WayPoint>();
    p->name      = "WP_"+std::to_string(i);
    p->position  = {at(rnd), high(rnd), at(rnd)};
    p->direction = {0, 0, 1};
    // some at the very place of another: of equally near points the first of the level is found
    if(i%17==5)
      p->position = net.points[i-3]->position;
    p->under_water = false;
    p->water_depth = 0;
    net.points.push_back(p);
    ref.push_back({Vec3(p->position.x, p->position.y, p->position.z), p->name, true});
    }
  // a ring through all, and ways across
  for(size_t i = 0; i<count; ++i) {
    net.edges.emplace_back(net.points[i], net.points[(i+1)%count]);
    if(i%5==0)
      net.edges.emplace_back(net.points[i], net.points[rnd()%count]);
    }
  return net;
  }

// the names of the test hold the number of the point: way points whose number divides by skip are not taken
static bool taken(const std::string& name, size_t skip) {
  return skip==0 || name[0]!='W' || size_t(std::atoll(name.c_str()+3))%skip!=0;
  }

static const Ref* nearestWay(const std::vector<Ref>& ref, const Vec3& at, size_t skip) {
  const Ref* ret  = nullptr;
  float      dist = std::numeric_limits<float>::max();
  for(auto& r:ref) {
    if(!r.way)
      continue;
    const float l = (r.pos-at).quadLength();
    if(l>=dist || !taken(r.name, skip))
      continue;
    ret  = &r;
    dist = l;
    }
  return ret;
  }

static const Ref* nextPoint(const std::vector<Ref>& ref, const Vec3& at) {
  const Ref* ret  = nullptr;
  float      dist = 800.f*800.f;
  for(auto& r:ref) {
    const float l = (r.pos-at).quadLength();
    if(l<dist || (l==dist && ret!=nullptr && r.name<ret->name)) {
      ret  = &r;
      dist = l;
      }
    }
  return ret;
  }

static void compare(const WayMatrix& m, const std::vector<Ref>& ref, float size, std::mt19937& rnd, size_t queries, const char* what) {
  std::uniform_real_distribution<float> at(-size*0.7f, size*0.7f), high(-2500, 2500);
  for(size_t q = 0; q<queries; ++q) {
    Vec3 p(at(rnd), high(rnd), at(rnd));
    if(q%50==0)
      p = Vec3(size*40.f, 0, -size*25.f); // far outside
    if(q%7==0 && !ref.empty())
      p = ref[rnd()%ref.size()].pos;      // on a point
    const size_t skip = q%3==0 ? 0 : (q%3==1 ? 2 : 3);
    auto*        a    = m.findWayPoint(p, [skip](const WayPoint& w) { return taken(w.name, skip); });
    auto*        b    = nearestWay(ref, p, skip);
    if((a==nullptr)!=(b==nullptr) || (a!=nullptr && a->name!=b->name)) {
      std::fprintf(stderr, "%s: nearest way point at %.0f %.0f %.0f: %s, expected %s\n", what, p.x, p.y, p.z,
                   a ? a->name.c_str() : "none", b ? b->name.c_str() : "none");
      std::exit(1);
      }
    auto* c = m.findNextPoint(p);
    auto* d = nextPoint(ref, p);
    if((c==nullptr)!=(d==nullptr) || (c!=nullptr && c->name!=d->name)) {
      std::fprintf(stderr, "%s: next point at %.0f %.0f %.0f: %s, expected %s\n", what, p.x, p.y, p.z, c ? c->name.c_str() : "none",
                   d ? d->name.c_str() : "none");
      std::exit(1);
      }
    }
  }

static size_t wayLength(const WayMatrix& m, std::string_view from, std::string_view to) {
  auto* a = m.findWayPoint(from);
  auto* b = m.findWayPoint(to);
  if(a==nullptr || b==nullptr)
    return 0;
  return m.wayTo(&a, 1, a->position(), *b).size();
  }

static void measure(const WayMatrix& m, const std::vector<Ref>& ref, float size, const char* what) {
  std::mt19937                          rnd(7);
  std::uniform_real_distribution<float> at(-size/2, size/2);
  std::vector<Vec3>                     places;
  // where characters are: within 30 m of a point; every tenth place anywhere
  std::uniform_real_distribution<float> off(-3000, 3000);
  for(size_t i = 0; i<20000; ++i) {
    if(i%10==0 || ref.empty())
      places.emplace_back(at(rnd), 0.f, at(rnd));
    else
      places.push_back(ref[rnd()%ref.size()].pos+Vec3(off(rnd), 0, off(rnd)));
    }
  size_t n = 0;
  double t = now();
  for(auto& p:places)
    n += m.findWayPoint(p, [](const WayPoint&) { return true; })!=nullptr ? 1 : 0;
  const double grid = (now()-t)/double(places.size());
  t = now();
  for(auto& p:places)
    n += nearestWay(ref, p, 0)!=nullptr ? 1 : 0;
  const double plain = (now()-t)/double(places.size());
  t = now();
  for(auto& p:places)
    n += m.findNextPoint(p)!=nullptr ? 1 : 0;
  const double next = (now()-t)/double(places.size());
  t = now();
  for(auto& p:places)
    n += nextPoint(ref, p)!=nullptr ? 1 : 0;
  const double nextPlain = (now()-t)/double(places.size());
  std::printf("%s, %zu points: nearest way point %.2f us (every point: %.2f us), next point %.2f us (every point: %.2f us), %zu found\n",
              what, ref.size(), grid, plain, next, nextPlain, n);
  }

static std::vector<uint8_t> saved(const WayMatrix* m) {
  std::vector<uint8_t> archive;
  Tempest::MemWriter   out(archive);
  Serialize            fout(out);
  if(m!=nullptr)
    m->save(fout, "TEST.ZEN");
  return archive;
  }

int main(int argc, char** argv) {
  std::mt19937 rnd(3);
  const float  size = 300000;

  std::vector<Ref> ref;
  const auto       net  = randomNet(4000, size, rnd, ref);
  auto             make = [&](std::vector<Ref>* out) {
    auto                                  m = std::make_unique<WayMatrix>(nullptr, net);
    std::mt19937                          r2(11);
    std::uniform_real_distribution<float> at(-size/2, size/2);
    for(size_t i = 0; i<1500; ++i) {
      const Vec3 p(at(r2), 0, at(r2));
      const auto name = "FP_ROAM_"+std::to_string(i);
      m->addFreePoint(p, Vec3(0, 0, 1), name);
      if(out!=nullptr)
        out->push_back({p, name, false});
      }
    m->buildIndex();
    return m;
    };
  auto m = make(&ref);
  compare(*m, ref, size, rnd, 4000, "level as loaded");
  check(wayLength(*m, "WP_0", "WP_2000")>1, "there is a way along the ring");

  // a point where none was, and ways to it
  const Vec3 far(size*0.9f, 0, size*0.9f);
  check(m->addWayPoint(far, Vec3(0, 0, 1), "wp_new_house")!=nullptr, "a way point is added");
  check(m->addWayPoint(far, Vec3(0, 0, 1), "WP_NEW_HOUSE")==nullptr, "a name is taken once");
  check(m->addWayPoint(far, Vec3(0, 0, 1), "WP_7")==nullptr, "a name of the level is taken");
  ref.push_back({far, "WP_NEW_HOUSE", true});
  check(m->findWayPoint(far, [](const WayPoint&) { return true; })->name=="WP_NEW_HOUSE", "the new point is found by place");
  check(wayLength(*m, "WP_0", "WP_NEW_HOUSE")==0, "no way to a point without ways");
  check(m->connect("WP_NEW_HOUSE", "wp_10"), "a way is added");
  check(!m->connect("WP_10", "WP_NEW_HOUSE"), "a way is there once");
  check(!m->connect("WP_10", "FP_ROAM_3"), "no way to a spot");
  check(wayLength(*m, "WP_0", "WP_NEW_HOUSE")>1, "the new point is reached");
  check(m->addSpot(far+Vec3(100, 0, 0), Vec3(1, 0, 0), "FP_STAND_NEW_HOUSE")!=nullptr, "a spot is added");
  ref.push_back({far+Vec3(100, 0, 0), "FP_STAND_NEW_HOUSE", false});
  check(m->findFreePoint(far, "STAND", [](const WayPoint&) { return true; })!=nullptr, "the new spot is found by a part of its name");
  compare(*m, ref, size, rnd, 2000, "after adding");

  // a point of the level goes, with its ways; who holds it keeps a valid point
  const auto* held = m->findWayPoint("WP_1");
  check(wayLength(*m, "WP_0", "WP_2")==3, "the ring leads over the second point");
  check(m->removePoint("WP_1"), "a point of the level is removed");
  check(!m->removePoint("WP_1"), "a point is removed once");
  check(m->findWayPoint("WP_1")==nullptr && m->findPoint("WP_1", false)==nullptr, "a removed point has no name");
  check(held->removed && !held->isConnected() && held->name=="WP_1", "a removed point stays in memory");
  check(wayLength(*m, "WP_0", "WP_2")!=3, "no way leads over a removed point");
  std::erase_if(ref, [](const Ref& r) { return r.name=="WP_1"; });
  check(m->disconnect("WP_2", "WP_3") && !m->disconnect("WP_2", "WP_3"), "a way of the level is cut");
  compare(*m, ref, size, rnd, 2000, "after removing");

  // a name of the level, used again by a script
  check(m->addWayPoint(far+Vec3(0, 0, 500), Vec3(0, 0, 1), "WP_1")!=nullptr, "the name of a removed point is free");
  ref.push_back({far+Vec3(0, 0, 500), "WP_1", true});
  check(m->connect("WP_1", "WP_NEW_HOUSE"), "the point that took the name gets a way");
  // what a script added and took away again leaves no trace
  check(m->addWayPoint(far, Vec3(0, 0, 1), "WP_SHORT")!=nullptr && m->connect("WP_SHORT", "WP_20") && m->removePoint("WP_SHORT"),
        "a point of a script is added and removed");
  check(m->findWayPoint("WP_20")->isConnected(), "the neighbours of a removed point keep their other ways");

  // what was changed comes back from a save, on a level loaded anew
  const auto archive = saved(m.get());
  auto       fresh   = make(nullptr);
  {
    Tempest::MemReader in(archive);
    Serialize          fin(in);
    fresh->load(fin, "TEST.ZEN");
  }
  check(fresh->hasChanges(), "the changes are read");
  compare(*fresh, ref, size, rnd, 2000, "after loading");
  for(auto* to:{"WP_NEW_HOUSE", "WP_1", "WP_2", "WP_3", "WP_3999", "WP_SHORT"})
    check(wayLength(*fresh, "WP_0", to)==wayLength(*m, "WP_0", to), "the ways are the same after loading");
  check(fresh->findFreePoint(far, "STAND", [](const WayPoint&) { return true; })!=nullptr, "the spot is there after loading");
  check(saved(fresh.get())==archive, "a loaded way net saves what it has read");
  check(saved(make(nullptr).get())==saved(nullptr), "an unchanged way net is not saved");

  measure(*m, ref, size, "random net");
  {
    std::vector<Ref> big;
    std::mt19937     r3(5);
    const auto       net2 = randomNet(50000, 900000, r3, big);
    WayMatrix        m2(nullptr, net2);
    const double     t = now();
    m2.buildIndex();
    std::printf("index of 50000 points: %.1f ms\n", (now()-t)/1000.0);
    compare(m2, big, 900000, r3, 300, "large net");
    measure(m2, big, 900000, "large net");
  }

  if(argc>1) {
    zenkit::World world;
    auto          rd = zenkit::Read::from(std::filesystem::path(argv[1]));
    world.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
    std::vector<Ref> lv;
    float            ext = 1;
    for(auto& p:world.way_net->points) {
      lv.push_back({Vec3(p->position.x, p->position.y, p->position.z), p->name, true});
      ext = std::max({ext, std::abs(p->position.x), std::abs(p->position.z)});
      }
    const double t = now();
    WayMatrix    m3(nullptr, *world.way_net);
    m3.buildIndex();
    std::printf("%s: way net built in %.1f ms\n", argv[1], (now()-t)/1000.0);
    measure(m3, lv, ext*2, "level");
    }
  std::printf("Way net tests passed\n");
  return 0;
  }
