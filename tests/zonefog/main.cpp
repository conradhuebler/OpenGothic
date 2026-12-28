#include "world/zonefog.h"

#include <cmath>
#include <cstdio>

using Tempest::Vec3;

static int failed = 0;
#define CHECK(x) do { if(!(x)) { std::printf("line %d: %s\n", __LINE__, #x); ++failed; } } while(false)

static zenkit::VZoneFog zone(Vec3 center, Vec3 size, float range, float inner, zenkit::Color c, bool sky, bool colored) {
  zenkit::VZoneFog z;
  z.type = zenkit::VirtualObjectType::zCZoneZFog;
  z.bbox.min = {center.x-size.x*0.5f, center.y-size.y*0.5f, center.z-size.z*0.5f};
  z.bbox.max = {center.x+size.x*0.5f, center.y+size.y*0.5f, center.z+size.z*0.5f};
  z.range_center = range;
  z.inner_range_percentage = inner;
  z.color = c;
  z.fade_out_sky = sky;
  z.override_color = colored;
  return z;
  }

static zenkit::VZoneFog defaultZone(float range, zenkit::Color c, bool sky, bool colored) {
  auto z = zone({}, {}, range, 0.7f, c, sky, colored);
  z.type = zenkit::VirtualObjectType::zCZoneZFogDefault;
  return z;
  }

static float left(const ZoneFog::Fog& f, float dist) {
  return std::exp(-f.density2*dist*dist);
  }

int main() {
  const zenkit::Color grey(120,120,120,255), swamp(50,50,25,255);

  // A level with the default zone alone looks as before
  for(float range : {3000.f, 10000.f, 11000.f, 20000.f, 250000.f}) {
    ZoneFog f;
    f.add(defaultZone(range,grey,false,false));
    CHECK(f.at(Vec3(0,0,0)).isEmpty());
    }

  // The swamp of Khorinis
  const Vec3 at(26665,372,-15959);
  ZoneFog f;
  f.add(defaultZone(20000,grey,false,false));
  f.add(zone(at,{14360,4009,14480},4500,0.5f,swamp,true,true));
  const auto in = f.at(at);
  CHECK(std::abs(left(in,4500)-std::exp(-3.f))<0.01f);
  CHECK(left(in,500)>0.95f);
  CHECK(in.sky==1.f);
  CHECK(in.color.x<0.2f && std::abs(in.color.x-in.color.y)<1e-5f && in.color.z<in.color.x*0.5f);
  CHECK(f.at(at+Vec3(8000,0,0)).isEmpty());

  // No step on the way in
  float prev = 0;
  for(float x=8000; x>=0; x-=10) {
    const float d = f.at(at+Vec3(x,0,0)).density2;
    CHECK(d>=prev && d-prev<in.density2*0.01f);
    prev = d;
    }

  // Grey and thinner than the haze of the level: nothing. Overlapping zones do not add up
  ZoneFog g;
  g.add(defaultZone(20000,grey,false,false));
  g.add(zone(at,{20000,20000,20000},20000,0.5f,grey,false,false));
  CHECK(g.at(at).isEmpty());
  g.add(zone(at,{14360,4009,14480},4500,0.5f,swamp,true,true));
  g.add(zone(at,{14360,4009,14480},4500,0.5f,swamp,true,true));
  CHECK(g.at(at).density2<=in.density2*1.001f);
  CHECK(g.at(at).sky<=1.f);

  // The colored default zone gives way to a place in it
  ZoneFog d;
  d.add(defaultZone(15000,zenkit::Color(190,110,60,255),true,true));
  CHECK(!d.at(Vec3(0,0,0)).isEmpty());
  CHECK(d.at(Vec3(0,0,0)).color.x>d.at(Vec3(0,0,0)).color.z);
  d.add(zone(at,{14360,4009,14480},4500,0.5f,swamp,true,true));
  CHECK(std::abs(d.at(at).color.x-in.color.x)<1e-5f);

  // Boxes without a size do not divide by zero, inside out ones work
  ZoneFog e;
  e.add(zone(at,{0,0,0},2000,0.7f,grey,false,true));
  CHECK(e.at(at).isEmpty());
  e.add(zone(at,{-13551,8570,14484},2000,0.7f,grey,false,true));
  CHECK(e.at(at).density2>0);

  // localFog: the boxes, the nearest first, relative to the camera
  std::vector<ZoneFog::Box> box;
  CHECK(f.everywhere().isEmpty());
  CHECK(!d.everywhere().isEmpty());
  f.boxes(at+Vec3(100000,0,0),16,box);
  CHECK(box.size()==1 && box[0].center.x==-100000.f && box[0].weight==1.f && box[0].skyDensity2>0);
  // a zone without fog of its own counts only where it overlaps one with fog
  ZoneFog n;
  n.add(defaultZone(20000,grey,false,false));
  n.add(zone(at,{14360,4009,14480},4500,0.5f,swamp,true,true));
  n.add(zone(at,{20000,20000,20000},30000,0.5f,grey,false,false));
  n.add(zone(at+Vec3(900000,0,0),{2000,2000,2000},30000,0.5f,grey,false,false));
  n.boxes(at,16,box);
  CHECK(box.size()==2);
  // more zones than room: the farthest kept one fades in
  ZoneFog m;
  for(int i=0; i<4; ++i)
    m.add(zone(Vec3(float(i)*10000.f,0,0),{2000,2000,2000},2000,0.5f,swamp,true,true));
  m.boxes(Vec3(0,0,0),2,box);
  CHECK(box.size()==2 && box[0].weight==1.f && box[1].center.x==10000.f && box[1].weight==1.f);
  m.boxes(Vec3(4900,0,0),1,box);
  CHECK(box.size()==1 && box[0].weight<0.1f);

  std::printf(failed==0 ? "ok\n" : "%d failed\n", failed);
  return failed==0 ? 0 : 1;
  }
