// The way of a hull down a slip (game/shiplaunch.h), with the measures of the yard of Khorinis
#include <cstdio>
#include <cstdlib>

#include "../../common/game/shiplaunch.h"

static void check(bool ok, const char* what) {
  if(ok)
    return;
  std::fprintf(stderr,"failed: %s\n",what);
  std::exit(1);
  }

int main() {
  ShipLaunch::Slip s;
  s.from = -1860; s.keel = -194; s.lip = -130; s.length = 1640; s.foot = -900; s.water = -702;
  float at = s.from, speed = 0, keel = s.keel, tilt = 0, lowest = 0, steps = 0;
  bool  afloat = false;
  for(int i=0; i<60*120 && !afloat; ++i) {
    speed = std::min(speed+ShipLaunch::pull(s,at)/60.f, 300.f);
    at   += speed/60.f;
    const auto p = ShipLaunch::pose(s,at);
    // no jumps from one picture to the next
    check(std::abs(p.keel-keel)<12.f && std::abs(p.tilt-tilt)<0.04f, "smooth");
    check(p.keel>=s.ground(at)-0.5f, "the keel does not sink into the slip");
    keel   = p.keel;
    tilt   = p.tilt;
    lowest = std::min(lowest,p.tilt);
    afloat = p.afloat;
    ++steps;
    }
  check(afloat, "it floats in the end");
  check(std::abs(keel-s.floating())<1.f && std::abs(tilt)<0.01f, "level, at its draft");
  check(lowest<-0.2f && lowest>-0.5f, "bow down on the way, not on its nose");
  check(steps<60*30, "within half a minute");
  return 0;
  }
