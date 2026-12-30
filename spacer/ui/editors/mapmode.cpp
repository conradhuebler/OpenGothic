// The map of the editor: the level, the far lands and the neighbours seen from above; land is chosen and neighbours
// are pulled about in it (docs/welteditor.md, "Karte"). Part of WorldEditor.
#include "worldeditor.h"

#include <Tempest/Application>
#include <Tempest/Brush>
#include <Tempest/Log>
#include <Tempest/Painter>
#include <Tempest/Pixmap>

#include <zenkit/World.hh>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "graphics/backdrop.h"
#include "objects/worldedit.h"
#include "assets.h"
#include "resources.h"
#include "restart.h"

using namespace Tempest;

namespace {
bool insideOf(const std::vector<float>& polygon, float x, float z) {
  bool         in = false;
  const size_t n  = polygon.size()/2;
  for(size_t i=0, j=n-1; i<n; j=i++) {
    const float xi = polygon[i*2], zi = polygon[i*2+1], xj = polygon[j*2], zj = polygon[j*2+1];
    if((zi>z)!=(zj>z) && x<(xj-xi)*(z-zi)/(zj-zi)+xi)
      in = !in;
    }
  return in;
  }

Point pixelOf(const LandMap::View& v, float x, float z) {
  float px = 0, py = 0;
  v.toPixel(x, z, px, py);
  return Point(int(px), int(py));
  }
}

void WorldEditor::mapShow(bool on) {
  if(level==nullptr || on==map.on)
    return;
  map.on = on;
  if(on) {
    map.landWasOn = land.on;
    land.on       = true;
    selectVob(nullptr);
    map.landSerial  = uint32_t(-1);
    map.builds      = uint32_t(-1);
    map.chosenDirty = true;
    map.dirty       = true;
    // the ways as they are now: points may have been moved in the view
    auto& d = map.data;
    d.ways.clear();
    d.points.clear();
    if(auto* net = level->wayNet()) {
      for(size_t i=0; i<net->size(); ++i) {
        const auto p = (*net)[i].position();
        d.points.push_back(p.x);
        d.points.push_back(p.z);
        }
      for(auto& [a,b]:level->ways()) {
        if(!level->isValidVob(a) || !level->isValidVob(b))
          continue;
        const auto pa = a->position(), pb = b->position();
        d.ways.insert(d.ways.end(), {pa.x, pa.z, pb.x, pb.z});
        }
      }
    } else {
    land.on = map.landWasOn;
    if(land.tool==LandTool::Lasso || land.tool==LandTool::Place)
      land.tool = LandTool::Click;
    map.drag  = MapState::Drag::None;
    map3.drag = Map3d::Drag::None;
    map.lasso.clear();
    Resources::recycle(std::move(map.image));
    map.image = Texture2d();
    }
  landOutlines();
  setStatus("");
  update();
  }

// The neighbours as the map lays them out
void WorldEditor::mapNeighbours() {
  auto& list = level->neighbours();
  auto& out  = map.data.around;
  out.resize(list.size());
  for(size_t i=0; i<list.size(); ++i) {
    out[i].zen   = list[i].zen;
    out[i].place = list[i].place;
    out[i].grid  = nullptr;
    out[i].hidden = std::find(worlds.hidden.begin(), worlds.hidden.end(), list[i].zen)!=worlds.hidden.end();
    if(auto at = map.read.find(list[i].zen); at!=map.read.end()) {
      out[i].grid      = at->second.grid;
      out[i].centre[0] = at->second.centre[0];
      out[i].centre[1] = at->second.centre[1];
      }
    }
  map.shared = -1;
  map.dirty  = true;
  }

// `draw`: false while the view is shown and only the tools need to know what is hidden
void WorldEditor::mapTick(bool draw) {
  if(level==nullptr || w()<=0 || h()<=0)
    return;
  auto& d = map.data;
  auto* b = level->backdrop();

  if(map.landSerial!=level->landSerial() || d.own==nullptr) {
    const auto& edit = level->land();
    if(d.own==nullptr || edit.own!=d.edit.own) {
      float lowest = 1e30f;
      if(auto* net = level->wayNet())
        for(size_t i=0; i<net->size(); ++i)
          lowest = std::min(lowest, (*net)[i].position().y);
      d.own     = std::make_shared<LandMap::Grid>(LandMap::ofMesh(level->mesh(), Backdrop::colorOf, &edit, false, lowest));
      d.removed = edit.own.empty() ? nullptr
                                   : std::make_shared<LandMap::Grid>(LandMap::ofMesh(level->mesh(), Backdrop::colorOf, &edit, true));
      }
    // neighbours laid elsewhere: what is drawn of them is built anew, until then it is not shown at the old place
    bool same = d.around.size()==level->neighbours().size() && map.landSerial!=uint32_t(-1);
    for(size_t i=0; same && i<d.around.size(); ++i) {
      auto& a = d.around[i].place;
      auto& n = level->neighbours()[i];
      same = d.around[i].zen==n.zen && std::memcmp(a.offset, n.place.offset, sizeof(a.offset))==0 && a.yaw==n.place.yaw;
      }
    if(!same && map.landSerial!=uint32_t(-1) && b!=nullptr) {
      d.far.reset();
      d.near.reset();
      d.wall.clear();
      map.builds = b->builds();
      }
    d.edit = edit;
    mapNeighbours();
    map.landSerial = level->landSerial();
    }

  if(b!=nullptr && !b->isBuilding() && b->builds()!=map.builds) {
    d.far.reset();
    d.near.reset();
    d.wall.clear();
    const float sea = d.own!=nullptr ? d.own->sea : b->seaLevel();
    if(auto* far = b->builtFar())
      d.far = std::make_shared<LandMap::Grid>(LandMap::ofFar(*far, sea));
    if(auto* near = b->builtNear()) {
      if(!near->land.polygons.material_indices.empty()) {
        auto grid = std::make_shared<LandMap::Grid>(LandMap::ofMesh(near->land, Backdrop::colorOf));
        grid->sea        = sea;
        grid->floorBelow = sea+BackdropMesh::SeaMargin*0.5f;
        grid->close();
        d.near    = grid;
        }
      d.wall = near->line;
      }
    map.builds = b->builds();
    map.dirty  = true;
    }

  // the neighbours themselves are read one after the other beside the drawing
  if(map.work.valid() && map.work.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
    map.read[map.reading] = map.work.get();
    map.reading.clear();
    mapNeighbours();
    }
  if(!map.work.valid()) {
    for(auto& n:level->neighbours()) {
      if(map.read.find(n.zen)!=map.read.end())
        continue;
      map.reading = n.zen;
      map.work    = std::async(std::launch::async, [zen = n.zen]() {
        MapState::Read ret;
        try {
          auto* node = Resources::vdfsIndex().find(zen);
          if(node==nullptr)
            return ret;
          auto          read = node->open_read();
          zenkit::World world;
          world.load(read.get(), zenkit::GameVersion::GOTHIC_2);
          float lowest = 1e30f;
          if(world.way_net!=nullptr)
            for(auto& p:world.way_net->points)
              lowest = std::min(lowest, p->position.y);
          auto grid = std::make_shared<LandMap::Grid>(LandMap::ofMesh(world.world_mesh, Backdrop::colorOf, nullptr, false, lowest));
          // the middle of its land: what it is turned about
          if(grid->land[0]<grid->land[2]) {
            ret.centre[0] = (grid->land[0]+grid->land[2])*0.5f;
            ret.centre[1] = (grid->land[1]+grid->land[3])*0.5f;
            }
          ret.grid = grid;
          }
        catch(const std::exception& e) {
          Log::e("map: unable to read ", zen, ": ", e.what());
          }
        return ret;
        });
      break;
      }
    }

  if(!draw)
    return;
  if(d.stacked && !worlds.spaced && d.own!=nullptr && d.own->land[1]<d.own->land[3]) {
    // at first the plates stand half the depth of the level apart
    d.spacing       = std::clamp(std::round((d.own->land[3]-d.own->land[1])*0.5f/5000.f)*5000.f, 20000.f, 400000.f);
    worlds.spaced   = true;
    map3.linesDirty = true;
    }
  if(map.chosenDirty && d.own!=nullptr) {
    d.chosen    = land.selOwn.empty() ? nullptr : std::make_shared<LandMap::Grid>(LandMap::ofTriangles(level->mesh(), land.selOwn, *d.own));
    d.chosenFar = land.selFar;
    map.chosenDirty = false;
    map.dirty       = true;
    }

  if(d.stacked) {
    // in space: the lands are drawn anew by map3dDraw, the camera follows what is read until it is set by hand
    if(map.dirty) {
      map3.meshDirty = true;
      map.dirty      = false;
      update();
      }
    if(!map3.fitted && d.own!=nullptr && map3.drag==Map3d::Drag::None)
      map3dFit();
    if(b!=nullptr && (b->isBuilding() || b->isStale() || b->builds()!=map.builds || map.work.valid())) {
      setStatus("");
      update();
      }
    return;
    }
  if(map.view.w!=w() || map.view.h!=h()) {
    map.view.w = w();
    map.view.h = h();
    map.dirty  = true;
    }
  // until the view is set by hand it shows all there is, also what is read later
  if(!map.fitted && d.own!=nullptr && map.drag==MapState::Drag::None)
    mapFit();
  if(map.dirty)
    mapRender();
  if(b!=nullptr && (b->isBuilding() || b->isStale() || b->builds()!=map.builds || map.work.valid())) {
    setStatus("");
    update(); // the far lands are built from the drawing of the view
    }
  }

void WorldEditor::mapRender() {
  // while something is pulled a quarter of the pixels is enough
  const int     div = map.drag==MapState::Drag::None ? 1 : 2;
  LandMap::View v   = map.view;
  v.w     = std::max(1, map.view.w/div);
  v.h     = std::max(1, map.view.h/div);
  v.scale = map.view.scale*float(div);
  map.data.active = land.neighbour;

  Pixmap pm(uint32_t(v.w), uint32_t(v.h), TextureFormat::RGBA8);
  map.data.render(v, reinterpret_cast<uint32_t*>(pm.data()));
  Resources::recycle(std::move(map.image));
  map.image     = Resources::device().texture(pm, false);
  map.imageView = map.view;
  map.dirty     = false;
  update();
  }

// the place of the ground a point of the widget shows; in the 3D view the place on the land that is seen there, and
// its plate (-1 on the sea, -2 towards the sky; on the flat map 0)
int WorldEditor::mapPlace(Point at, float& x, float& z) const {
  if(map.data.stacked) {
    Vec3      hit;
    const int plate = map3dPick(at, hit);
    x = hit.x;
    z = hit.z;
    return plate;
    }
  map.data.toGround(map.view, float(at.x), float(at.y), x, z);
  return 0;
  }

void WorldEditor::mapFit() {
  LandMap::View v;
  if(!map.data.fit(w(), h(), v))
    return;
  if(v.x==map.view.x && v.z==map.view.z && v.scale==map.view.scale && v.w==map.view.w && v.h==map.view.h)
    return;
  map.view  = v;
  map.dirty = true;
  }

// the place under the pointer stays under it
void WorldEditor::mapZoom(float factor, Point at) {
  if(map.data.stacked) {
    map3dZoom(factor, at);
    return;
    }
  float x = 0, z = 0;
  map.data.toGround(map.view, float(at.x), float(at.y), x, z);
  map.view.scale = std::clamp(map.view.scale*factor, 5.f, 20000.f);
  float nx = 0, nz = 0;
  map.data.toGround(map.view, float(at.x), float(at.y), nx, nz);
  map.view.x += x-nx;
  map.view.z += z-nz;
  map.fitted  = true;
  map.dirty   = true;
  setStatus("");
  }

void WorldEditor::mapJump(float x, float z) {
  const auto spot = map.data.what(x, z);
  const float y   = spot.y>LandMap::NoLand ? spot.y : (map.data.own!=nullptr ? map.data.own->sea : 0.f);
  cameraAnim = Anim();
  // above the place, a little south of it, looking down to the north
  camera.setPosition(Vec3(x, y+2500.f, z-2500.f));
  camera.setSpin(PointF(40.f, 0.f));
  camera.setAngles(camera.spin());
  mapShow(false);
  Log::i("map: camera at ", x, " ", y+2500.f, " ", z-2500.f);
  }

bool WorldEditor::mapExport(std::string_view file) {
  float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
  if(!map.data.bounds(x0, z0, x1, z1))
    return false;
  LandMap::View v;
  v.x     = (x0+x1)*0.5f;
  v.z     = (z0+z1)*0.5f;
  v.scale = std::max(100.f, std::max(x1-x0, z1-z0)/4096.f);
  v.w     = int((x1-x0)/v.scale)+1;
  v.h     = int((z1-z0)/v.scale)+1;
  std::string name(file);
  if(name.empty()) {
    name = "karte-" + level->farLandsFile();
    name.resize(name.rfind('.'));
    name += ".png";
    }
  try {
    Pixmap pm(uint32_t(v.w), uint32_t(v.h), TextureFormat::RGBA8);
    map.data.active = -1;
    map.data.render(v, reinterpret_cast<uint32_t*>(pm.data()));
    pm.save(name.c_str());
    }
  catch(const std::exception& e) {
    Log::e("map: not written: ", name, ": ", e.what());
    setStatus("map NOT written: " + name);
    return false;
    }
  char buf[64] = {};
  std::snprintf(buf, sizeof(buf), " (%d x %d, %.1f m per pixel)", v.w, v.h, double(v.scale/100.f));
  Log::i("map: written ", name, buf);
  setStatus("map written: " + name + buf);
  return true;
  }

// The neighbour that is placed has a grip a hand's breadth north of its middle: pulling it turns the land
bool WorldEditor::mapHandle(Point& centre, Point& grip) const {
  auto& around = map.data.around;
  if(land.neighbour<0 || size_t(land.neighbour)>=around.size())
    return false;
  auto& n = around[size_t(land.neighbour)];
  float x = 0, z = 0;
  n.toLevel(n.centre[0], n.centre[1], x, z);
  centre = pixelOf(map.view, x, z);
  const float a = n.place.yaw*3.14159265f/180.f;
  grip = Point(centre.x - int(90.f*std::sin(a)), centre.y - int(90.f*std::cos(a)));
  return true;
  }

void WorldEditor::mapPress(MouseEvent& e) {
  if(map.data.stacked) {
    map3dPress(e);
    return;
    }
  map.press   = e.pos();
  map.pointer = e.pos();
  map.moved   = false;
  mapPlace(e.pos(), map.pressAt[0], map.pressAt[1]);
  const float x = map.pressAt[0], z = map.pressAt[1];
  if(e.button==Event::ButtonRight) {
    map.drag      = MapState::Drag::Pan;
    map.fitted    = true;
    map.viewAt[0] = map.view.x;
    map.viewAt[1] = map.view.z;
    return;
    }
  if(e.button==Event::ButtonMid) {
    // pulled, it turns the map in space (map3d.cpp); it no longer jumps into the level: that is Space
    map3.drag  = Map3d::Drag::Wait;
    map3.press = e.pos();
    return;
    }
  if(e.button!=Event::ButtonLeft)
    return;

  Point centre, grip;
  if(mapHandle(centre, grip) && std::abs(e.x-grip.x)+std::abs(e.y-grip.y)<20) {
    auto& n = map.data.around[size_t(land.neighbour)];
    n.toLevel(n.centre[0], n.centre[1], map.pivot[0], map.pivot[1]);
    map.angle0 = std::atan2(z-map.pivot[1], x-map.pivot[0]);
    map.before = level->neighbours();
    map.drag   = MapState::Drag::Turn;
    return;
    }
  if(land.tool==LandTool::Place) {
    const auto spot = map.data.what(x, z);
    if(spot.neighbour>=0)
      land.neighbour = spot.neighbour;
    if(land.neighbour>=0 && size_t(land.neighbour)<level->neighbours().size() && spot.neighbour==land.neighbour) {
      map.before = level->neighbours();
      map.drag   = MapState::Drag::Move;
      }
    map.dirty = true;
    setStatus("");
    return;
    }

  map.drag = MapState::Drag::Tool;
  switch(land.tool) {
    case LandTool::Click:
    case LandTool::Patch: {
      const auto hit = landPick(Vec3(x, 200000.f, z), Vec3(x, -200000.f, z));
      if(!hit.hit)
        break;
      if(land.tool==LandTool::Patch)
        landPatch(hit);
      else if(hit.own)
        landAdd({hit.triangle}, {}, true);
      else
        landAdd({}, {hit.cell}, true);
      break;
      }
    case LandTool::Brush: {
      const float r = land.radius;
      landRegion(x-r, z-r, x+r, z+r, [x,z,r](float px, float pz) { return (px-x)*(px-x)+(pz-z)*(pz-z)<r*r; });
      break;
      }
    case LandTool::Lasso:
      map.lasso = {x, z};
      break;
    case LandTool::Box:
    case LandTool::Place:
      break;
    }
  setStatus("");
  }

// A neighbour follows the pointer: shown at once from its own grid, the far lands are built when it is let go
void WorldEditor::mapPull(Point at) {
  float x = 0, z = 0;
  map.view.toLevel(float(at.x), float(at.y), x, z);
  auto& around = map.data.around;
  if(land.neighbour<0 || size_t(land.neighbour)>=around.size() || size_t(land.neighbour)>=map.before.size())
    return;
  const auto& from = map.before[size_t(land.neighbour)].place;
  auto&       to   = around[size_t(land.neighbour)].place;
  if(map.drag==MapState::Drag::Move) {
    to.offset[0] = from.offset[0] + (x-map.pressAt[0]);
    to.offset[2] = from.offset[2] + (z-map.pressAt[1]);
    } else {
    // about the middle of its land, to the next tenth of a degree
    float turn = (std::atan2(z-map.pivot[1], x-map.pivot[0])-map.angle0)*180.f/3.14159265f;
    turn = std::round(turn*10.f)/10.f;
    const float a  = turn*3.14159265f/180.f;
    const float c  = std::cos(a), s = std::sin(a);
    const float dx = from.offset[0]-map.pivot[0], dz = from.offset[2]-map.pivot[1];
    to.offset[0] = map.pivot[0] + dx*c - dz*s;
    to.offset[2] = map.pivot[1] + dx*s + dz*c;
    to.yaw       = from.yaw + turn;
    }
  map.moved  = true;
  map.fitted = true; // the picture stays as it is while and after a land is pulled
  map.shared = -1;
  map.dirty  = true;
  }

void WorldEditor::mapDrag(MouseEvent& e) {
  if(map.data.stacked || map3.drag!=Map3d::Drag::None) {
    map3dDrag(e);
    return;
    }
  map.pointer = e.pos();
  float x = 0, z = 0;
  map.view.toLevel(float(e.x), float(e.y), x, z);
  switch(map.drag) {
    case MapState::Drag::None:
      break;
    case MapState::Drag::Pan: {
      // the ground under the pointer stays under it, in either view
      float ax = 0, az = 0, bx = 0, bz = 0;
      map.view.x = map.viewAt[0];
      map.view.z = map.viewAt[1];
      map.data.toGround(map.view, float(map.press.x), float(map.press.y), ax, az);
      map.data.toGround(map.view, float(e.x), float(e.y), bx, bz);
      map.view.x = map.viewAt[0] - (bx-ax);
      map.view.z = map.viewAt[1] - (bz-az);
      map.dirty  = true;
      break;
      }
    case MapState::Drag::Move:
    case MapState::Drag::Turn:
      mapPull(e.pos());
      break;
    case MapState::Drag::Tool:
      if(land.tool==LandTool::Brush) {
        const float r = land.radius;
        landRegion(x-r, z-r, x+r, z+r, [x,z,r](float px, float pz) { return (px-x)*(px-x)+(pz-z)*(pz-z)<r*r; });
        }
      else if(land.tool==LandTool::Lasso && !map.lasso.empty()) {
        const size_t n  = map.lasso.size();
        const float  dx = (x-map.lasso[n-2])/map.view.scale, dz = (z-map.lasso[n-1])/map.view.scale;
        if(dx*dx+dz*dz>=9.f) {
          map.lasso.push_back(x);
          map.lasso.push_back(z);
          }
        }
      break;
    }
  setStatus("");
  update();
  }

void WorldEditor::mapRelease(MouseEvent& e) {
  if(map.data.stacked || map3.drag!=Map3d::Drag::None) {
    map3dRelease(e);
    return;
    }
  map.pointer = e.pos();
  float x = 0, z = 0;
  map.view.toLevel(float(e.x), float(e.y), x, z);
  const auto drag = map.drag;
  map.drag = MapState::Drag::None;
  if(drag==MapState::Drag::Tool && land.tool==LandTool::Box) {
    const float x0 = std::min(x, map.pressAt[0]), x1 = std::max(x, map.pressAt[0]);
    const float z0 = std::min(z, map.pressAt[1]), z1 = std::max(z, map.pressAt[1]);
    if(x1-x0>map.view.scale && z1-z0>map.view.scale)
      landRegion(x0, z0, x1, z1, [](float, float) { return true; });
    }
  if(drag==MapState::Drag::Tool && land.tool==LandTool::Lasso && map.lasso.size()>=6) {
    float x0 = 1e30f, z0 = 1e30f, x1 = -1e30f, z1 = -1e30f;
    for(size_t i=0; i+1<map.lasso.size(); i+=2) {
      x0 = std::min(x0, map.lasso[i]);
      x1 = std::max(x1, map.lasso[i]);
      z0 = std::min(z0, map.lasso[i+1]);
      z1 = std::max(z1, map.lasso[i+1]);
      }
    const auto polygon = map.lasso;
    landRegion(x0, z0, x1, z1, [&polygon](float px, float pz) { return insideOf(polygon, px, pz); });
    }
  map.lasso.clear();
  if((drag==MapState::Drag::Move || drag==MapState::Drag::Turn) && map.moved) {
    auto list = map.before;
    if(size_t(land.neighbour)<list.size() && size_t(land.neighbour)<map.data.around.size())
      list[size_t(land.neighbour)].place = map.data.around[size_t(land.neighbour)].place;
    timeline.push(*level, new CmdPlace(map.before, std::move(list)));
    invalidateTab();
    }
  map.dirty = true; // in full again
  setStatus("");
  update();
  }

bool WorldEditor::mapKey(KeyEvent& e) {
  if(map.data.stacked)
    return map3dKey(e);
  const bool placing = land.neighbour>=0 && size_t(land.neighbour)<level->neighbours().size();
  const float step   = 0.15f*map.view.scale*float(std::min(w(), h()));
  switch(e.key) {
    case KeyEvent::K_T:
      return true; // the map has the land tools on
    case KeyEvent::K_5: land.tool = LandTool::Lasso; return true;
    case KeyEvent::K_6: land.tool = LandTool::Place; return true;
    case KeyEvent::K_F:
      map.fitted = false;
      mapFit();
      return true;
    case KeyEvent::K_O:
      map.data.showAround = !map.data.showAround;
      map.dirty = true;
      return true;
    case KeyEvent::K_W:
      map.data.showWays = !map.data.showWays;
      map.dirty = true;
      return true;
    case KeyEvent::K_E:
      mapExport("");
      return true;
    case KeyEvent::K_Space: {
      float x = 0, z = 0;
      mapPlace(map.pointer, x, z);
      mapJump(x, z);
      return true;
      }
    case KeyEvent::K_N:
      // which one is placed shows in the picture
      map.dirty = true;
      return false;
    case KeyEvent::K_Left:  if(!placing) { map.view.x -= step; map.fitted = true; map.dirty = true; } return !placing;
    case KeyEvent::K_Right: if(!placing) { map.view.x += step; map.fitted = true; map.dirty = true; } return !placing;
    case KeyEvent::K_Up:    if(!placing) { map.view.z += step; map.fitted = true; map.dirty = true; } return !placing;
    case KeyEvent::K_Down:  if(!placing) { map.view.z -= step; map.fitted = true; map.dirty = true; } return !placing;
    default:
      return false;
    }
  }

auto WorldEditor::mapStatus() const -> std::string {
  static const char* tools[]  = {"click", "brush", "box", "patch", "lasso", "place neighbours"};
  static const char* layers[] = {"level+far", "level", "far lands"};
  auto& edit = level->land();
  float x = 0, z = 0;
  if(map.data.stacked)
    return map3dStatus();
  mapPlace(map.pointer, x, z);
  const auto  spot  = map.data.what(x, z);
  std::string here;
  if(spot.own)
    here += " level";
  if(spot.near)
    here += " barrier";
  else if(spot.far)
    here += " far";
  if(spot.neighbour>=0 && size_t(spot.neighbour)<map.data.around.size())
    here += " [" + map.data.around[size_t(spot.neighbour)].zen + "]";
  if(spot.lands>1)
    here += " TWO LANDS";
  if(spot.farRemoved || spot.ownRemoved)
    here += " removed";
  if(here.empty())
    here = spot.water ? " water" : " sea";
  char buf[512] = {};
  std::snprintf(buf, sizeof(buf), "MAP %.1f m/px | %s%s | %s | chosen %zu+%zu | removed %zu triangles, %zu far cells | %.0f %.0f:%s",
                double(map.view.scale/100.f), tools[int(land.tool)], land.showRemoved ? " (removed land)" : "", layers[int(land.layer)],
                land.selOwn.size(), land.selFar.size(), edit.own.size(), edit.far.size(), double(x), double(z), here.c_str());
  std::string ret = buf;
  if(land.overlap)
    ret = land.overlapText + " || " + ret;
  auto& around = map.data.around;
  if(land.neighbour>=0 && size_t(land.neighbour)<around.size()) {
    auto& n = around[size_t(land.neighbour)];
    std::snprintf(buf, sizeof(buf), " | N: %s at %.0f %.0f %.0f, %.1f deg", n.zen.c_str(), double(n.place.offset[0]),
                  double(n.place.offset[1]), double(n.place.offset[2]), double(n.place.yaw));
    ret += buf;
    }
  auto* b = level->backdrop();
  if(map.work.valid())
    ret += " | reading " + map.reading;
  if(b!=nullptr && (b->isBuilding() || b->builds()!=map.builds))
    ret += " | far lands are being built";
  return ret;
  }

void WorldEditor::drawMap(Painter& p) {
  if(map.data.stacked) {
    drawMap3d(p);
    return;
    }
  p.setBrush(Color(0.13f, 0.24f, 0.43f, 1.f));
  p.drawRect(0, 0, w(), h());
  if(!map.image.isEmpty()) {
    // where the picture lies in the view of now: it may be a frame behind
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    map.imageView.toLevel(0.f, 0.f, x0, z0);
    map.imageView.toLevel(float(map.imageView.w), float(map.imageView.h), x1, z1);
    const Point a = pixelOf(map.view, x0, z0), b = pixelOf(map.view, x1, z1);
    p.setBrush(Brush(map.image, PaintDevice::NoBlend, ClampMode::ClampToEdge));
    p.drawRect(a.x, a.y, b.x-a.x, b.y-a.y, 0, 0, map.image.w(), map.image.h());
    }
  auto font = Assets::inst().fntSmall;
  p.setFont(font);
  auto text = [&](int x, int y, std::string_view s, Color cl = Color(1,1,1,1)) {
    p.setBrush(Color(0, 0, 0, 1));
    p.drawText(x+1, y+1, s);
    p.setBrush(cl);
    p.drawText(x, y, s);
    };
  auto lines = [&](const std::vector<Point>& pt, Color cl, bool closed) {
    for(int pass=0; pass<2; ++pass) {
      p.setPen(Pen(pass==0 ? Color(0,0,0,1) : cl, PaintDevice::Alpha, pass==0 ? 3.f : 1.f));
      for(size_t i=0; i+1<pt.size(); ++i)
        p.drawLine(pt[i], pt[i+1]);
      if(closed && pt.size()>2)
        p.drawLine(pt.back(), pt.front());
      }
    };

  // the neighbours by name, the one that is placed with its grip
  auto& around = map.data.around;
  for(size_t i=0; i<around.size(); ++i) {
    auto& n = around[i];
    float x = 0, z = 0;
    n.toLevel(n.centre[0], n.centre[1], x, z);
    const Point at  = pixelOf(map.view, x, z);
    if(n.hidden)
      continue;
    const bool  sel = int(i)==land.neighbour;
    std::string name = n.zen;
    if(n.grid==nullptr)
      name += map.reading==n.zen ? " (reading)" : " (not read)";
    text(at.x+10, at.y+18, name, sel ? Color(1.f, 0.9f, 0.2f, 1.f) : Color(1,1,1,1));
    }
  Point centre, grip;
  if(mapHandle(centre, grip)) {
    const Color cl(1.f, 0.9f, 0.2f, 1.f);
    lines({centre, grip}, cl, false);
    lines({Point(centre.x-6, centre.y), Point(centre.x+6, centre.y)}, cl, false);
    lines({Point(centre.x, centre.y-6), Point(centre.x, centre.y+6)}, cl, false);
    p.setBrush(Color(0, 0, 0, 1));
    p.drawRect(grip.x-7, grip.y-7, 14, 14);
    p.setBrush(cl);
    p.drawRect(grip.x-5, grip.y-5, 10, 10);
    }

  // the camera of the view and where it looks
  {
  auto inverse = camera.view();
  inverse.inverse();
  Vec3 from(0.f), ahead(0.f, 0.f, 1.f);
  inverse.project(from);
  inverse.project(ahead);
  ahead = ahead-from;
  const float len = std::sqrt(ahead.x*ahead.x+ahead.z*ahead.z);
  const Point at  = pixelOf(map.view, from.x, from.z);
  const Color cl(1.f, 1.f, 1.f, 1.f);
  if(len>0.001f) {
    const float dx = ahead.x/len, dy = -ahead.z/len;
    const Point tip(at.x+int(dx*22.f), at.y+int(dy*22.f));
    lines({Point(at.x-int(dy*7.f), at.y+int(dx*7.f)), tip, Point(at.x+int(dy*7.f), at.y-int(dx*7.f))}, cl, true);
    } else {
    lines({Point(at.x-6, at.y-6), Point(at.x+6, at.y-6), Point(at.x+6, at.y+6), Point(at.x-6, at.y+6)}, cl, true);
    }
  }

  // what the tool in hand would take
  if(map.drag==MapState::Drag::Tool && land.tool==LandTool::Box) {
    const Point a = map.press, b = map.pointer;
    lines({a, Point(b.x, a.y), b, Point(a.x, b.y)}, Color(1.f, 0.9f, 0.1f, 1.f), true);
    }
  if(map.drag==MapState::Drag::Tool && land.tool==LandTool::Lasso && map.lasso.size()>=4) {
    std::vector<Point> pt;
    for(size_t i=0; i+1<map.lasso.size(); i+=2)
      pt.push_back(pixelOf(map.view, map.lasso[i], map.lasso[i+1]));
    lines(pt, Color(1.f, 0.9f, 0.1f, 1.f), true);
    }
  if(land.tool==LandTool::Brush && map.drag!=MapState::Drag::Pan) {
    std::vector<Point> pt;
    const float        r = land.radius/map.view.scale;
    for(int i=0; i<40; ++i) {
      const float a = float(i)*2.f*3.14159265f/40.f;
      pt.push_back(Point(map.pointer.x+int(r*std::cos(a)), map.pointer.y+int(r*std::sin(a))));
      }
    lines(pt, Color(1.f, 0.9f, 0.1f, 1.f), true);
    }

  // legend
  {
  struct Entry {
    Color       cl;
    const char* name;
    };
  const Entry entries[] = {
    {Color(0.36f, 0.62f, 0.28f, 1.f), "level"},
    {Color(0.91f, 0.56f, 0.17f, 1.f), "near land of the barrier"},
    {Color(0.59f, 0.42f, 0.77f, 1.f), "far lands as drawn"},
    {Color(0.35f, 0.40f, 0.50f, 1.f), "neighbour, not drawn there (O)"},
    {Color(0.92f, 0.16f, 0.16f, 1.f), "striped: two lands on one spot"},
    {Color(0.75f, 0.20f, 0.20f, 1.f), "dotted: removed"},
    {Color(1.00f, 0.90f, 0.16f, 1.f), "chosen"},
    {Color(0.94f, 0.06f, 0.06f, 1.f), "line: wall of the barrier"},
    {Color(0.70f, 0.90f, 1.00f, 1.f), "lines: ways (W)"},
    };
  const int rows = int(std::size(entries));
  p.setBrush(Color(0, 0, 0, 0.55f));
  p.drawRect(6, 6, 250, rows*18+10);
  for(int i=0; i<rows; ++i) {
    p.setBrush(entries[i].cl);
    p.drawRect(12, 12+i*18, 12, 12);
    text(30, 23+i*18, entries[i].name);
    }
  }

  // scale: a round length of about a hundred pixels
  {
  const float want = 120.f*map.view.scale/100.f; // m
  float       len  = 1.f;
  for(float c:{1.f, 2.f, 5.f, 10.f, 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f})
    if(c<=want)
      len = c;
  const int px = int(len*100.f/map.view.scale), y = h()-64;
  lines({Point(12, y-5), Point(12, y), Point(12+px, y), Point(12+px, y-5)}, Color(1,1,1,1), false);
  char buf[48] = {};
  if(len>=1000.f)
    std::snprintf(buf, sizeof(buf), "%.0f km, north is up", double(len/1000.f)); else
    std::snprintf(buf, sizeof(buf), "%.0f m, north is up", double(len));
  text(12, y-10, buf);
  if(map.shared<0.f)
    map.shared = map.data.shared();
  std::snprintf(buf, sizeof(buf), "land of two lands: %.1f ha", double(map.shared));
  text(200, y-10, buf, map.shared>0.05f ? Color(1.f, 0.5f, 0.45f, 1.f) : Color(1,1,1,1));
  }

  static const char* help = "wheel zoom | RMB pan | pull MMB: turn it in 3D | Space: fly camera there | 1 click 2 brush 3 box 4 patch 5 lasso 6 place: pull a "
                            "neighbour, its grip turns it | N next, arrows 10 m, Home/End 1 deg, Shift fine | Del remove, R put "
                            "back, H removed, L what, U far land on land of the level (I wider, J narrower) | F all, O neighbours, W ways, E picture | G worlds and layers, "
                            "double click on a neighbour opens it, X 3D view | K view";
  const int th = font.textSize(status).h;
  p.setBrush(Color(0, 0, 0, 0.6f));
  p.drawRect(0, h()-2*th-18, w(), 2*th+18);
  p.setBrush(Color(0.8f, 0.8f, 0.8f, 1));
  p.drawText(8, h()-th-12, help);
  p.setBrush(Color(1, 1, 1, 1));
  p.drawText(8, h()-6, status);
  }

bool WorldEditor::mapScript(const std::vector<std::string>& arg) {
  auto num = [&arg](size_t i) { return i<arg.size() ? float(std::atof(arg[i].c_str())) : 0.f; };
  const auto& cmd = arg[0];
  if(cmd=="map") {
    mapShow(arg.size()<2 || arg[1]!="off");
    return true;
    }
  if(cmd.rfind("map",0)!=0)
    return false;
  if(map3dScript(arg))
    return true;
  if(!map.on) {
    Log::e("script: the map is not open: ", cmd);
    return true;
    }
  auto press = [&](Point a, Point b, Event::MouseButton button, int steps) {
    MouseEvent down(a.x, a.y, button, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDownEvent(down);
    for(int i=1; i<=steps; ++i) {
      MouseEvent drag(a.x+(b.x-a.x)*i/steps, a.y+(b.y-a.y)*i/steps, button, Event::M_NoModifier, 0, 0, Event::MouseDrag);
      mouseDragEvent(drag);
      }
    MouseEvent up(b.x, b.y, button, Event::M_NoModifier, 0, 0, Event::MouseUp);
    mouseUpEvent(up);
    };
  auto button = [&](size_t i) {
    if(i<arg.size() && arg[i]=="right")
      return Event::ButtonRight;
    if(i<arg.size() && arg[i]=="mid")
      return Event::ButtonMid;
    return Event::ButtonLeft;
    };
  if(cmd=="mapdblclickat") {
    // two clicks at a place of the level, the second one as the double click the window sends
    const Point a = pixelOf(map.view, num(1), num(2));
    press(a, a, Event::ButtonLeft, 0);
    MouseEvent again(a.x, a.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDoubleClickEvent(again);
    MouseEvent up(a.x, a.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
    if(!Restart::isPending())
      mouseUpEvent(up);
    }
  else if(cmd=="mapview") {
    map.view.x     = num(1);
    map.view.z     = num(2);
    map.view.scale = std::clamp(num(3), 5.f, 20000.f);
    map.fitted     = true;
    map.dirty      = true;
    }
  else if(cmd=="mapfit") {
    map.fitted = false;
    mapFit();
    }
  else if(cmd=="mapclick") {
    // pixels of the view, through the handlers of the mouse
    press(Point(int(num(1)), int(num(2))), Point(int(num(1)), int(num(2))), button(3), 0);
    }
  else if(cmd=="mapdrag") {
    press(Point(int(num(1)), int(num(2))), Point(int(num(3)), int(num(4))), button(5), 12);
    }
  else if(cmd=="mapclickat") {
    // places of the level, through the same handlers
    const Point a = pixelOf(map.view, num(1), num(2));
    press(a, a, button(3), 0);
    }
  else if(cmd=="mapdragat") {
    press(pixelOf(map.view, num(1), num(2)), pixelOf(map.view, num(3), num(4)), button(5), 12);
    }
  else if(cmd=="maplasso") {
    // a closed line through places of the level: x z x z ...
    if(arg.size()>=7) {
      const Point first = pixelOf(map.view, num(1), num(2));
      MouseEvent down(first.x, first.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
      mouseDownEvent(down);
      Point at = first;
      for(size_t i=3; i+1<arg.size(); i+=2) {
        at = pixelOf(map.view, num(i), num(i+1));
        MouseEvent drag(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDrag);
        mouseDragEvent(drag);
        }
      MouseEvent up(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
      mouseUpEvent(up);
      }
    }
  else if(cmd=="mapgrip") {
    // pulls the grip of the neighbour that is placed so far around its middle: degrees, counter clockwise
    Point centre, grip;
    if(!mapHandle(centre, grip)) {
      Log::e("script: no neighbour is placed");
      return true;
      }
    const float a  = num(1)*3.14159265f/180.f;
    const float dx = float(grip.x-centre.x), dy = float(grip.y-centre.y);
    // on the screen y runs down: counter clockwise there is clockwise in numbers
    const Point to(centre.x+int(std::lround(dx*std::cos(a)+dy*std::sin(a))), centre.y+int(std::lround(-dx*std::sin(a)+dy*std::cos(a))));
    press(grip, to, Event::ButtonLeft, 12);
    }
  else if(cmd=="mapwheel") {
    MouseEvent wheel(int(num(1)), int(num(2)), Event::ButtonNone, Event::M_NoModifier, int(num(3)), 0, Event::MouseWheel);
    mouseWheelEvent(wheel);
    }
  else if(cmd=="mapmouse") {
    MouseEvent move(int(num(1)), int(num(2)));
    mouseMoveEvent(move);
    }
  else if(cmd=="mapkey" && arg.size()>1) {
    static const std::pair<const char*,Event::KeyType> keys[] = {
      {"K", Event::K_K}, {"5", Event::K_5}, {"6", Event::K_6}, {"F", Event::K_F}, {"O", Event::K_O}, {"W", Event::K_W},
      {"E", Event::K_E}, {"Space", Event::K_Space}, {"Left", Event::K_Left}, {"Right", Event::K_Right}, {"Up", Event::K_Up},
      {"Down", Event::K_Down}, {"Shift", Event::K_LShift}, {"7", Event::K_7}, {"8", Event::K_8}, {"9", Event::K_9},
      {"0", Event::K_0}, {"PgUp", Event::K_PageUp}, {"PgDn", Event::K_PageDown},
      };
    for(auto& [name,key]:keys)
      if(arg[1]==name) {
        // "mapkey Shift down" holds it for the keys that follow
        if(arg.size()<3 || arg[2]=="down") {
          KeyEvent down(key, Event::M_NoModifier, Event::KeyDown);
          keyDownEvent(down);
          }
        if(arg.size()<3 || arg[2]=="up") {
          KeyEvent up(key, Event::M_NoModifier, Event::KeyUp);
          keyUpEvent(up);
          }
        }
    }
  else if(cmd=="mapexport") {
    mapExport(arg.size()>1 ? arg[1] : "");
    }
  else if(cmd=="mapwhat") {
    const auto s = map.data.what(num(1), num(2));
    Log::i("script: mapwhat ", num(1), " ", num(2), ": level=", s.own ? 1 : 0, " water=", s.water ? 1 : 0, " far=", s.far ? 1 : 0,
           " barrier=", s.near ? 1 : 0, " neighbour=", s.neighbour, " lands=", s.lands, " removed=", s.farRemoved || s.ownRemoved ? 1 : 0,
           " height=", s.y>LandMap::NoLand ? s.y : 0.f);
    }
  else if(cmd=="mapinfo") {
    auto& d   = map.data;
    auto size = [](const std::shared_ptr<const LandMap::Grid>& g) {
      return g==nullptr ? std::string("-") : std::to_string(g->w)+"x"+std::to_string(g->h)+"@"+std::to_string(int(g->cell));
      };
    const auto cam = camera.originLwc();
    Log::i("script: mapinfo view ", map.view.x, " ", map.view.z, " scale ", map.view.scale, " size ", map.view.w, "x", map.view.h,
           " level=", size(d.own), " removed=", size(d.removed), " chosen=", size(d.chosen), " far=", size(d.far), " barrier=", size(d.near),
           " wall=", d.wall.size()/4, " ways=", d.ways.size()/4, " shared=", d.shared(), " ha tool=", int(land.tool),
           " placed=", land.neighbour, " camera=", cam.x, " ", cam.y, " ", cam.z);
    for(auto& n:d.around)
      Log::i("script:   map neighbour ", n.zen, " ", size(n.grid), " at ", n.place.offset[0], " ", n.place.offset[1], " ",
             n.place.offset[2], ", ", n.place.yaw, " degrees, middle ", n.centre[0], " ", n.centre[1]);
    }
  else if(cmd=="mapwait") {
    // until the neighbours are read and the far lands are built and drawn
    auto* b = level->backdrop();
    bool  busy = map.work.valid() || map.dirty || map.data.own==nullptr;
    busy = busy || (map.data.stacked && (map3.meshDirty || map3.linesDirty));
    for(auto& n:level->neighbours())
      busy = busy || map.read.find(n.zen)==map.read.end();
    if(b!=nullptr)
      busy = busy || b->isBuilding() || b->isStale() || b->builds()!=map.builds;
    if(busy && scriptPos>0) {
      --scriptPos;
      scriptWait = Application::tickCount()+200;
      }
    }
  else {
    return false;
    }
  return true;
  }
