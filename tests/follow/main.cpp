// The trail a follower walks ([PATCHES] followDirect, common/game/followtrail.h), without a world.
//
//   g++ -std=gnu++20 -Wall -Icommon -Ilib/Tempest/Engine/include tests/follow/main.cpp && ./a.out
#include <cstdio>
#include <cstdlib>

#include "game/followtrail.h"

using Tempest::Vec3;

static int failed = 0;
#define CHECK(x) do { if(!(x)) { std::printf("FAIL line %d: %s\n",__LINE__,#x); ++failed; } } while(false)

int main() {
  const int world = 0, other = 0;

  // the hero walked 20 m along x and then 20 m along z, around a corner
  FollowTrail t;
  for(int i=0; i<=200; ++i)
    t.add(&world, Vec3(float(i)*10.f,0,0));
  for(int i=1; i<=200; ++i)
    t.add(&world, Vec3(2000,0,float(i)*10.f));
  CHECK(t.size()==41);

  // behind the corner only the points of the first leg are free: the follower gets the newest of them that is tried
  Vec3 out, at(0,0,0);
  int  tries = 0;
  auto firstLeg = [&](const Vec3& p) { ++tries; return p.z<50.f; };
  CHECK(t.pick(&world,at,firstLeg,out));
  CHECK(out.z<50.f && out.x>=1500.f);
  CHECK(tries<=16);

  // everything free: the newest point
  CHECK(t.pick(&world,at,[](const Vec3&){ return true; },out));
  CHECK((out-Vec3(2000,0,2000)).length()<1.f);

  // never a point behind him: he stands on the second leg
  at = Vec3(2000,0,1000);
  tries = 0;
  auto behind = [&](const Vec3& p) { ++tries; return p.z<50.f; };
  CHECK(!t.pick(&world,at,behind,out));

  // nothing free, another world, a teleport
  CHECK(!t.pick(&world,at,[](const Vec3&){ return false; },out));
  CHECK(!t.pick(&other+1,at,[](const Vec3&){ return true; },out));
  t.add(&world,Vec3(9000,0,9000));
  CHECK(t.size()==1);

  // bounded
  for(int i=0; i<2000; ++i)
    t.add(&world,Vec3(9000+float(i)*100.f,0,9000));
  CHECK(t.size()<=FollowTrail::Capacity);

  std::printf(failed==0 ? "ok\n" : "%d failed\n",failed);
  return failed==0 ? EXIT_SUCCESS : EXIT_FAILURE;
  }
