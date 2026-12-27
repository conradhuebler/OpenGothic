// The light of the sky (common/graphics/skyvis.h) against cases with a known answer
#include "graphics/skyvis.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>

using Tempest::Vec3;

static void check(bool value, const char* message) {
  if(!value) {
    std::cerr << "FAILED: " << message << '\n';
    std::exit(1);
    }
  }

static bool near(double a, double b, double tolerance) {
  return std::abs(a-b)<=tolerance;
  }

// a rectangle seen from its front; the corners go counter-clockwise there
static void quad(SkyVis::Geometry& g, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
  const uint32_t i = uint32_t(g.vert.size());
  g.vert.insert(g.vert.end(), {a, b, c, d});
  g.idx.insert(g.idx.end(), {i, i+1, i+2, i, i+2, i+3});
  }

// where the shaft stands: off the grid of the probes, as the walls of a level are
static const Vec3 Off(37, 0, 71);

// Level land with a square shaft in it, w wide and h deep, open to the sky. The far land is the virtual one of the
// tracer
static SkyVis::Geometry shaft(float w, float h, bool lid) {
  SkyVis::Geometry g;
  const float x0 = Off.x-w*0.5f, x1 = Off.x+w*0.5f, z0 = Off.z-w*0.5f, z1 = Off.z+w*0.5f, R = 20000;
  // floor of the shaft, facing up
  quad(g, {x0, -h, z0}, {x0, -h, z1}, {x1, -h, z1}, {x1, -h, z0});
  // walls, facing inwards
  quad(g, {x0, -h, z0}, {x0, 0, z0}, {x0, 0, z1}, {x0, -h, z1});
  quad(g, {x1, -h, z1}, {x1, 0, z1}, {x1, 0, z0}, {x1, -h, z0});
  quad(g, {x1, -h, z0}, {x1, 0, z0}, {x0, 0, z0}, {x0, -h, z0});
  quad(g, {x0, -h, z1}, {x0, 0, z1}, {x1, 0, z1}, {x1, -h, z1});
  // the land around it, facing up
  quad(g, {-R, 0, -R}, {-R, 0, R}, {x0, 0, R}, {x0, 0, -R});
  quad(g, {x1, 0, -R}, {x1, 0, R}, {R, 0, R}, {R, 0, -R});
  quad(g, {x0, 0, -R}, {x0, 0, z0}, {x1, 0, z0}, {x1, 0, -R});
  quad(g, {x0, 0, z1}, {x0, 0, R}, {x1, 0, R}, {x1, 0, z1});
  if(lid) {
    // facing down into the shaft, and up to the sky
    quad(g, {x0, 0, z0}, {x1, 0, z0}, {x1, 0, z1}, {x0, 0, z1});
    quad(g, {x0, 1, z0}, {x0, 1, z1}, {x1, 1, z1}, {x1, 1, z0});
    }
  g.levelTriangles = g.idx.size()/3;
  return g;
  }

int main() {
  const Vec3 up(0, 1, 0);
  {
    // Open land: the six values are known. 1 from above, the albedo from below, half of each from the side
    SkyVis::Geometry g;
    quad(g, {-1e5f, 0, -1e5f}, {-1e5f, 0, 1e5f}, {1e5f, 0, 1e5f}, {1e5f, 0, -1e5f});
    SkyVis::Tracer  t(g);
    SkyVis::Quality q;
    q.rays    = 65536;
    q.bounces = 4;
    q.albedo  = 0.25f;
    float total[6], direct[6], back = 0;
    t.gather(Vec3(0, 100, 0), 1, q, total, direct, back);
    check(near(total[2], 1.0, 0.01) && near(direct[2], 1.0, 0.01), "open land: all of the sky from above");
    check(near(total[3], 0.25, 0.01) && near(direct[3], 0.0, 1e-6), "open land: from below the land throws back its albedo");
    check(near(total[0], 0.625, 0.01) && near(direct[0], 0.5, 0.01), "open land: half sky, half land from the side");
    check(back==0.f, "open land: no far sides");
    for(int k=0; k<6; ++k) {
      const Vec3 n(k==0 ? 1.f : (k==1 ? -1.f : 0.f), k==2 ? 1.f : (k==3 ? -1.f : 0.f), k==4 ? 1.f : (k==5 ? -1.f : 0.f));
      check(near(SkyVis::irradiance(total, n), SkyVis::openIrradiance(n, 0.25f), 0.01), "open land matches openIrradiance");
      }
  }
  {
    // The floor in the middle of a square shaft sees the sky through the opening. The share of the irradiance is
    // the configuration factor of a surface element to a parallel rectangle one of whose corners lies on its
    // normal, four times for the four quarters of the opening (Howell, "A Catalog of Radiation Heat Transfer Configuration Factors", B-3, thermalradiation.net):
    //   F = 1/(2 pi) * ( A/sqrt(1+A^2) * atan(B/sqrt(1+A^2)) + B/sqrt(1+B^2) * atan(A/sqrt(1+B^2)) ),  A = a/h, B = b/h
    const float  w = 400, h = 570;
    const double A = double(w)*0.5/double(h), s = std::sqrt(1.0+A*A);
    const double exact = 4.0*(1.0/(2.0*M_PI))*2.0*(A/s)*std::atan(A/s);
    SkyVis::Tracer t(shaft(w, h, false));
    const auto ref = t.irradiance(Vec3(0, -h, 0)+Off, up, 1<<20, 0, 0.25f, 3);
    check(near(ref.direct, exact, 0.002) && near(ref.total, exact, 0.002), "shaft: the floor sees the opening as the configuration factor says");
    // light thrown back by the walls adds to it, and less with each further time
    const auto one = t.irradiance(Vec3(0, -h, 0)+Off, up, 1<<18, 1, 0.25f, 3);
    const auto two = t.irradiance(Vec3(0, -h, 0)+Off, up, 1<<18, 2, 0.25f, 3);
    check(one.total>exact*1.02 && two.total>one.total && two.total-one.total<one.total-exact, "shaft: bounces add less each time");

    // the grid finds that value on the floor and the open land beside the shaft
    SkyVis::Quality q = SkyVis::fine();
    q.voxel   = 100;
    q.rays    = 1024;
    q.bounces = 0;
    q.threads = 2;
    auto g = shaft(w, h, false);
    const auto vis = SkyVis::bake(g, t, q);
    check(!vis.isEmpty() && !vis.bricks.empty(), "shaft: the grid keeps bricks where the light changes");
    float v[6];
    vis.sample(Vec3(0, -h, 0)+Off, up, v);
    check(near(SkyVis::irradiance(v, up), exact, 0.03), "shaft: the grid has the light of the floor");
    vis.sample(Vec3(3000, 0, 3000)+Off, up, v);
    check(near(SkyVis::irradiance(v, up), 1.0, 0.05), "shaft: the grid has the open land");

    const auto file = std::filesystem::temp_directory_path() / "opengothic-skyvis-test.bin";
    check(vis.save(file), "the grid is written");
    SkyVis read;
    check(read.load(file, g.hash()), "the grid is read again");
    check(read.bricks.size()==vis.bricks.size() && read.sees==vis.sees && read.index==vis.index, "what is read is what was written");
    check(!read.load(file, g.hash()+1), "a grid of other geometry is refused");
    std::filesystem::remove(file);
  }
  {
    // with a lid on the shaft nothing arrives, and the grid does not let the light of the land above through
    SkyVis::Tracer t(shaft(400, 570, true));
    const auto ref = t.irradiance(Vec3(0, -570, 0)+Off, up, 1<<16, 4, 0.25f, 5);
    check(ref.total==0.0, "closed shaft: dark");
    SkyVis::Quality q = SkyVis::fine();
    q.rays    = 256;
    q.threads = 2;
    const auto vis = SkyVis::bake(shaft(400, 570, true), t, q);
    float v[6];
    vis.sample(Vec3(0, -570, 0)+Off, up, v);
    check(SkyVis::irradiance(v, up)<0.01f, "closed shaft: dark in the grid, on the floor");
    // under the lid, a hand below the land that lies in full light
    vis.sample(Vec3(50, 0, 50)+Off, Vec3(0, -1, 0), v);
    check(SkyVis::irradiance(v, Vec3(0, -1, 0))<0.02f, "closed shaft: the lid lets nothing through in the grid");
  }
  std::cout << "sky light tests passed\n";
  return 0;
  }
