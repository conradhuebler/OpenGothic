#include "game/aimscatter.h"
#include "graphics/mesh/aimsolve.h"

#include <cstdio>
#include <cstdlib>

using Tempest::Vec3;

static void require(bool ok, const char* what) {
  if(!ok) {
    std::printf("FAILED: %s\n",what);
    std::exit(1);
    }
  }

static void testTalent() {
  require(AimScatter::circleDegrees(0.10f)==15.f, "circle at 10 %");
  require(AimScatter::circleDegrees(0.60f)==5.f,  "circle at 60 %");
  float prev = AimScatter::circleDegrees(0.f);
  for(int i=1; i<=100; ++i) {
    const float next = AimScatter::circleDegrees(float(i)/100.f);
    require(next<prev, "spread narrows with every point of talent");
    prev = next;
    }
  }

static void testScatter() {
  const float  sigma = 0.1f;
  const int    n     = 200000;
  std::minstd_rand rnd(12345);
  double sx=0, sy=0, xx=0, yy=0, xy=0, max=0;
  int    in1=0, inCircle=0, side1=0;
  for(int i=0; i<n; ++i) {
    const auto o = AimScatter::sample(sigma,rnd);
    const double r = std::sqrt(o.x*o.x+o.y*o.y)/sigma;
    sx += o.x; sy += o.y; xx += o.x*o.x; yy += o.y*o.y; xy += o.x*o.y;
    max = std::max(max,r);
    in1      += r<=1.0;
    inCircle += r<=AimScatter::CircleSigmas;
    side1    += std::abs(o.x)<=sigma;
    }
  require(std::abs(sx/n)<0.01*sigma && std::abs(sy/n)<0.01*sigma, "mean on the crosshair");
  require(std::abs(std::sqrt(xx/n)/sigma-1.0)<0.015, "sigma to the side");
  require(std::abs(std::sqrt(yy/n)/sigma-1.0)<0.015, "sigma in height");
  require(std::abs(xy/n)<0.01*sigma*sigma, "axes independent");
  require(std::abs(double(side1)/n-0.683)<0.008, "one axis is normal");
  require(std::abs(double(in1)/n-0.394)<0.008, "share inside one sigma");
  require(std::abs(double(inCircle)/n-0.866)<0.008, "share inside the drawn circle");
  require(max<=AimScatter::MaxSigmas+1e-4, "no outliers");
  require(AimScatter::sample(0.f,rnd).x==0.f, "no scatter without sigma");
  }

// a stand-in for the poses: 46 degrees to the side, 75 up and down, in either order
static void testSolve() {
  for(float flip : {1.f,-1.f}) {
    auto point = [flip](float u, float v) {
      const float az = u*flip*0.8f, el = v*flip*1.3f;
      return Vec3(std::sin(az)*std::cos(el), std::sin(el), std::cos(az)*std::cos(el));
      };
    for(int a=-40; a<=40; a+=20)
      for(int e=-70; e<=70; e+=10) {
        const float az = float(a)*0.01745329f, el = float(e)*0.01745329f;
        const Vec3  want(std::sin(az)*std::cos(el), std::sin(el), std::cos(az)*std::cos(el));
        float u = 0, v = 0;
        AimSolve::solve(point,want,u,v,8);
        require((Vec3::normalize(point(u,v))-want).length()<0.01f, "solver reaches the direction");
        }
    float u = 0, v = 0;
    AimSolve::solve(point,Vec3(1,0,-0.2f),u,v,8);
    require(u==flip && std::abs(v)<0.2f, "solver stops at the edge");
    }
  }

int main() {
  testTalent();
  testScatter();
  testSolve();
  std::printf("ok\n");
  return 0;
  }
