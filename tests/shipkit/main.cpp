// The built-in ship parts (graphics/mesh/shipkit.h): faces turned the right way, a gate where the gangway comes
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "graphics/mesh/shipkit.h"

static void check(bool ok, const std::string& what) {
  if(ok)
    return;
  std::fprintf(stderr,"failed: %s\n",what.c_str());
  std::exit(1);
  }

// whether a plank covers the side of the hull at deck height, amidships
static bool closedAt(const zenkit::MultiResolutionMesh& m, float side) {
  for(auto& s:m.sub_meshes)
    for(auto& t:s.triangles) {
      float x=0, y=-1e9f, z=0;
      for(auto w:t.wedges) {
        auto& p = m.positions[s.wedges[w].index];
        x += p.x/3; z += p.z/3;
        y = std::max(y,p.y);
        }
      if(std::abs(x)<60 && z*side>0 && y>ShipKit::DeckY+20)
        return true;
      }
  return false;
  }

int main() {
  for(auto n:{"OG_SHIP_PLANKS_LOW","OG_SHIP_PLANKS_HIGH","OG_SHIP_PLANKS_HIGH_RIGHT","OG_SHIP_DECK","OG_SHIP_MAST",
              "OG_SHIP_SAIL","OG_SHIP_GANGWAY_300_-125","og_ship_gangway_-600_40.3ds",
              "OG_SHIP_SLIP_2560_60_1650_770"}) {
    const auto m = ShipKit::build(n);
    check(!m.sub_meshes.empty() && m.materials.size()==m.sub_meshes.size(), std::string(n)+" has geometry");
    check(m.positions.size()<65536, std::string(n)+" fits the indices");
    for(auto& s:m.sub_meshes)
      for(auto& t:s.triangles) {
        zenkit::Vec3 p[3];
        for(int i=0; i<3; ++i)
          p[i] = m.positions[s.wedges[t.wedges[i]].index];
        const auto  no = s.wedges[t.wedges[0]].normal;
        const float ux=p[1].x-p[0].x, uy=p[1].y-p[0].y, uz=p[1].z-p[0].z;
        const float vx=p[2].x-p[0].x, vy=p[2].y-p[0].y, vz=p[2].z-p[0].z;
        // as the meshes of the game: cross(b-a,c-a) points away from the side that is seen
        check((uy*vz-uz*vy)*no.x+(uz*vx-ux*vz)*no.y+(ux*vy-uy*vx)*no.z<0, std::string(n)+" winding");
        }
    }
  const auto left = ShipKit::build("OG_SHIP_PLANKS_HIGH"), right = ShipKit::build("OG_SHIP_PLANKS_HIGH_RIGHT");
  check(!closedAt(left,1) && closedAt(left,-1), "the gate is on the left (+z)");
  check(!closedAt(right,-1) && closedAt(right,1), "or on the right");
  check(ShipKit::build("OG_SHIP_NOPE").sub_meshes.empty() && ShipKit::build("OG_SHIP_GANGWAY_").sub_meshes.empty(), "unknown names are empty");
  check(ShipKit::build("OG_SHIP_SLIP_100_0").sub_meshes.empty(), "a slip needs four numbers");
  check(!ShipKit::isPart("NW_CITY_SHIP_01.3DS"), "game meshes are not ours");
  return 0;
  }
