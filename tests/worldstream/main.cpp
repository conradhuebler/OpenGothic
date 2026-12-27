// World streaming (docs/seamless-world.md): which objects of a large level exist around the viewer. The rules of
// the grid are checked against a plain pass over every object, and a walk and a ride through a level are played to
// see how far the work falls behind. No game assets or graphics device are needed.
//
//   WorldStreamTests [file.zen]   with a level, its own objects are used for the walk as well
#include "world/streamgrid.h"
#include "world/worldstream.h"

#include <zenkit/Stream.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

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

// what the level does with the grid, with a count instead of objects
struct Level {
  StreamGrid           grid;
  std::vector<Vec3>    pos;
  std::vector<uint8_t> live;
  size_t               made = 0, removed = 0;

  void build(const std::vector<Vec3>& at, float tile) {
    pos = at;
    live.assign(at.size(), 0);
    for(size_t i = 0; i<at.size(); ++i)
      grid.add(at[i], uint32_t(i));
    grid.build(tile);
    }

  void make(uint32_t id) {
    check(id<live.size() && live[id]==0, "an object is made that exists already");
    live[id] = 1;
    ++made;
    }

  void remove(uint32_t id) {
    check(id<live.size() && live[id]==1, "an object is removed that does not exist");
    live[id] = 0;
    ++removed;
    }

  // everything the plan asks for, or at most `budget` objects besides the urgent ones
  size_t step(const StreamGrid::View& v, size_t budget) {
    grid.plan(v);
    uint32_t id   = 0;
    size_t   done = 0;
    while(grid.nextMake(id, true)) {
      make(id);
      ++done;
      }
    for(bool more = true; more && done<budget;) {
      more = false;
      for(int i = 0; i<4 && done<budget && grid.nextRemove(id); ++i, ++done) {
        remove(id);
        more = true;
        }
      for(int i = 0; i<4 && done<budget && grid.nextMake(id, false); ++i, ++done) {
        make(id);
        more = true;
        }
      }
    return done;
    }

  size_t count() const {
    return size_t(std::count(live.begin(), live.end(), uint8_t(1)));
    }
  };

static std::vector<Vec3> forest(size_t count, float width, float depth, std::mt19937& rnd) {
  std::uniform_real_distribution<float> x(-width/2, width/2), z(-depth/2, depth/2), y(0, 5000);
  std::vector<Vec3>                     ret;
  // woods and open land: a tree stands only where a coarse pattern says wood
  while(ret.size()<count) {
    const Vec3 p(x(rnd), y(rnd), z(rnd));
    if(std::sin(p.x/90000.f)*std::cos(p.z/70000.f)>-0.2f)
      ret.push_back(p);
    }
  return ret;
  }

static StreamGrid::View viewAt(const Vec3& at, float radius, float tile) {
  StreamGrid::View v;
  v.eye        = at;
  v.hero       = at;
  v.radius     = radius;
  v.hysteresis = std::max(radius*0.1f, tile*1.5f);
  v.nearRadius = std::min(15000.f, radius);
  return v;
  }

static float flat(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.z-b.z)*(a.z-b.z));
  }

static void testRules() {
  std::mt19937 rnd(7);
  const float  tile = 12800.f, radius = 100000.f;
  const auto   at   = forest(60000, 600000, 400000, rnd);

  Level l;
  l.build(at, tile);
  check(l.grid.size()==at.size() && l.grid.live()==0, "the grid holds every object, none exists yet");

  auto v = viewAt(Vec3(10000, 0, -20000), radius, tile);
  l.step(v, size_t(-1));
  check(l.grid.backlog()==0 && l.grid.live()==l.count(), "a full step meets the plan");
  // A tile is as wide as its objects lie: within the radius everything is there, far beyond it nothing
  const float diag = tile*1.42f;
  for(size_t i = 0; i<at.size(); ++i) {
    const float d = flat(at[i], v.eye);
    if(d<radius)
      check(l.live[i]==1, "an object within the radius is missing");
    if(d>radius+diag)
      check(l.live[i]==0, "an object far beyond the radius exists");
    }

  // walking back and forth across a border of tiles changes nothing
  const size_t before = l.made+l.removed;
  for(int i = 0; i<200; ++i) {
    auto w  = v;
    w.eye.x += (i%2==0 ? 1.f : -1.f)*v.hysteresis*0.45f;
    w.hero  = w.eye;
    l.step(w, size_t(-1));
    }
  // the first of these steps may add what the shifted view asks for; after that it is still
  const size_t afterTwo = l.made+l.removed;
  for(int i = 0; i<200; ++i) {
    auto w  = v;
    w.eye.x += (i%2==0 ? 1.f : -1.f)*v.hysteresis*0.45f;
    w.hero  = w.eye;
    l.step(w, size_t(-1));
    }
  check(l.made+l.removed==afterTwo, "walking back and forth makes and removes objects");
  check(afterTwo-before<at.size()/20, "the first steps across a border change much");

  // the nearest first, and what is around the viewer before all else
  Level o;
  o.build(at, tile);
  auto w = viewAt(Vec3(at[0].x, 0, at[0].z), radius, tile); // in a wood
  o.grid.plan(w);
  uint32_t id   = 0;
  float    last = 0;
  size_t   n    = 0;
  check(o.grid.urgent()>0, "there are objects around the viewer");
  while(o.grid.nextMake(id, true)) {
    check(flat(at[id], w.eye)<w.nearRadius+diag, "an object far away is called urgent");
    ++n;
    }
  check(o.grid.urgent()==0 && n>0, "the urgent objects are used up");
  while(o.grid.nextMake(id, false)) {
    const float d = flat(at[id], w.eye);
    check(d+diag>=last, "a farther object is made before a nearer one");
    last = std::max(last, d);
    }
  check(o.grid.backlog()==0, "all are made");

  // a limit of objects: the radius shrinks, the near ones stay
  Level c;
  c.build(at, tile);
  auto lim    = viewAt(Vec3(0, 0, 0), 250000.f, tile);
  lim.maxLive = 5000;
  c.step(lim, size_t(-1));
  check(c.grid.radius()<lim.radius, "the radius does not shrink to hold the limit");
  check(c.grid.live()<=lim.maxLive+2000, "the limit of objects is passed by more than a few tiles");
  for(size_t i = 0; i<at.size(); ++i)
    if(flat(at[i], lim.eye)<c.grid.radius())
      check(c.live[i]==1, "with a limit, a near object is missing");

  // objects that are taken out never come back, the rest goes on
  std::vector<StreamGrid::Taken> taken;
  const Vec3                     lo(-20000, -1e9f, -20000), hi(20000, 1e9f, 20000);
  const size_t                   liveBefore = l.grid.live();
  l.grid.take(lo, hi, taken);
  size_t wasLive = 0;
  for(auto& t:taken) {
    const auto& p = at[t.id];
    check(p.x>=lo.x && p.x<=hi.x && p.z>=lo.z && p.z<=hi.z, "an object outside the box is taken");
    check(t.live==(l.live[t.id]==1), "the grid is wrong about a taken object");
    wasLive     += t.live ? 1 : 0;
    l.live[t.id] = 2; // not the grid's any more
    }
  size_t inBox = 0;
  for(auto& p:at)
    inBox += (p.x>=lo.x && p.x<=hi.x && p.z>=lo.z && p.z<=hi.z) ? 1 : 0;
  check(taken.size()==inBox && inBox>0, "not every object in the box is taken");
  check(l.grid.live()==liveBefore-wasLive && l.grid.size()==at.size()-inBox, "the counts after taking are wrong");
  l.step(viewAt(Vec3(300000, 0, 0), radius, tile), size_t(-1));
  l.step(v, size_t(-1));
  check(l.grid.live()==l.count(), "after taking, the grid and the level disagree");

  // a long random way with jumps: Level::make and remove check that no object is made twice or removed twice
  Level r;
  r.build(at, tile);
  std::uniform_real_distribution<float> px(-300000, 300000), pz(-200000, 200000), stepLen(-900, 900);
  Vec3                                  p(0, 0, 0);
  for(int i = 0; i<4000; ++i) {
    if(i%500==499)
      p = Vec3(px(rnd), 0, pz(rnd));
    p.x += stepLen(rnd);
    p.z += stepLen(rnd);
    r.step(viewAt(p, radius, tile), 60);
    check(r.grid.live()==r.count(), "on the random way, the grid and the level disagree");
    check(r.grid.nearestMissing()>=std::min(15000.f, radius)-1.f, "something is missing around the viewer");
    }
  std::printf("rules: ok (%zu objects, %zu tiles)\n", at.size(), l.grid.tiles());
  }

// How far the making falls behind while the viewer moves. `perStep` objects every `period` frames, as the engine
// does with a budget of time; a jump to another place fills at `perFrame` each frame.
static void travel(const char* what, const std::vector<Vec3>& at, const Vec3& from, const Vec3& to, float speed, float radius,
                   size_t perStep, float fps) {
  const float tile = 12800.f;
  Level       l;
  l.build(at, tile);
  auto v = viewAt(from, radius, tile);
  l.step(v, size_t(-1));
  const size_t atStart = l.grid.live();

  const float  length = flat(from, to);
  const size_t frames = size_t(length/speed*fps);
  const size_t period = std::max<size_t>(1, size_t(0.25f*fps));
  float        nearestGap = 1e30f;
  size_t       maxWork = 0, maxBacklog = 0, maxLive = 0, work = 0, steps = 0;
  double       planUs = 0;
  for(size_t i = 0; i<frames; ++i) {
    const float k = float(i)/float(frames);
    v.eye  = from+(to-from)*k;
    v.hero = v.eye;
    // what the engine does each frame: plan, the urgent ones, and a portion every quarter of a second
    const double t0   = now();
    const bool   turn = i%period==0;
    l.grid.plan(v);
    planUs += now()-t0;
    const size_t backlog = l.grid.backlog();
    const size_t done    = l.step(v, (turn || backlog>1500) ? (backlog>1500 ? perStep*2 : perStep) : 0);
    maxWork    = std::max(maxWork, done);
    maxBacklog = std::max(maxBacklog, l.grid.backlog());
    maxLive    = std::max(maxLive, l.grid.live());
    nearestGap = std::min(nearestGap, l.grid.nearestMissing());
    work      += done;
    steps     += done>0 ? 1 : 0;
    }
  std::printf("%-26s %4.0f m/s over %5.0f m: start %6zu, at most %6zu live; %7zu changes in %5zu frames of %zu, "
              "at most %4zu in one; backlog at most %5zu; nearest gap %5.0f m of %4.0f m; plan %.1f us\n",
              what, speed/100, length/100, atStart, maxLive, work, steps, frames, maxWork, maxBacklog,
              nearestGap>1e20f ? radius/100 : nearestGap/100, radius/100, planUs/double(std::max<size_t>(1, frames)));
  }

static std::vector<Vec3> ofLevel(const char* file, size_t& stay) {
  zenkit::World world;
  auto          rd = zenkit::Read::from(std::filesystem::path(file));
  world.load(rd.get(), zenkit::GameVersion::GOTHIC_2);
  std::vector<Vec3> ret;
  stay = 0;
  std::vector<std::shared_ptr<zenkit::VirtualObject>> all;
  for(auto& v:world.world_vobs) {
    all.push_back(v);
    if(v->type==zenkit::VirtualObjectType::zCVobLevelCompo)
      all.insert(all.end(), v->children.begin(), v->children.end());
    }
  for(auto& v:all) {
    if(WorldStream::isStreamable(*v))
      ret.emplace_back(v->position.x, v->position.y, v->position.z); else
      ++stay;
    }
  check(ret.size()==WorldStream::countStreamable(world), "the count of streamed objects is not that of the engine");
  return ret;
  }

int main(int argc, const char** argv) {
  check(WorldStream::isPlant("NW_NATURE_TANNE_100P.3DS") && WorldStream::isPlant("Nw_Nature_BigTree_356P.3ds") &&
        WorldStream::isPlant("NW_NATURE_FARN_SMALL_102P.3DS"), "a tree or a fern is not known as a plant");
  check(!WorldStream::isPlant("NW_NATURE_BAUMSTAMM_01_30P.3DS") && !WorldStream::isPlant("OW_TREEHOUSE_01.3DS") &&
        !WorldStream::isPlant("NW_HARBOUR_CRATE_01.3DS") && !WorldStream::isPlant("NW_NATURE_STONE_BIG.3DS"),
        "something to stand on is taken for a plant");
  testRules();

  // the budget of the engine is time; here 100 objects a portion stand for 1.5 ms at 15 us an object
  const size_t perStep = 100;
  std::mt19937 rnd(3);
  const auto   wood = forest(250000, 1100000, 600000, rnd);
  std::printf("a level of 11 x 6 km with %zu trees, view of 1250 m:\n", wood.size());
  travel("walk", wood, Vec3(-500000, 0, -100000), Vec3(500000, 0, 100000), 600, 137800, perStep, 60);
  travel("ride", wood, Vec3(-500000, 0, -100000), Vec3(500000, 0, 100000), 1500, 137800, perStep, 60);
  travel("flight of the free camera", wood, Vec3(-500000, 0, -100000), Vec3(500000, 0, 100000), 6000, 137800, perStep, 60);
  travel("ride at 30 frames", wood, Vec3(-500000, 0, -100000), Vec3(500000, 0, 100000), 1500, 137800, perStep, 30);
  travel("ride, view of 3750 m", wood, Vec3(-500000, 0, -100000), Vec3(500000, 0, 100000), 1500, 387800, perStep, 60);

  if(argc>1) {
    size_t     stay = 0;
    const auto at   = ofLevel(argv[1], stay);
    Vec3       lo(1e9f, 0, 1e9f), hi(-1e9f, 0, -1e9f);
    for(auto& p:at) {
      lo = Vec3(std::min(lo.x, p.x), 0, std::min(lo.z, p.z));
      hi = Vec3(std::max(hi.x, p.x), 0, std::max(hi.z, p.z));
      }
    std::printf("%s: %zu objects are streamed, %zu stay\n", argv[1], at.size(), stay);
    if(!at.empty()) {
      travel("walk", at, lo, hi, 600, 137800, perStep, 60);
      travel("ride", at, lo, hi, 1500, 137800, perStep, 60);
      travel("ride, view of 750 m", at, lo, hi, 1500, 87800, perStep, 60);
      }
    }
  std::printf("ok\n");
  return 0;
  }
