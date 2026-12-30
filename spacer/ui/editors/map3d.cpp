// The map of the editor in space: the level, the near land of the barrier and every neighbour as land with its
// relief, each lifted above the one before, turned about freely with the mouse (docs/welteditor.md, "3D-Ansicht").
// Drawn from the grids of the map by a small pipeline of its own. View only. Part of WorldEditor.
#include "worldeditor.h"

#include <Tempest/Application>
#include <Tempest/Brush>
#include <Tempest/Log>
#include <Tempest/Painter>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "objects/worldedit.h"
#include "assets.h"
#include "resources.h"
#include "restart.h"

using namespace Tempest;

namespace {
const float Pi       = 3.14159265f;
const float Fov      = 40.f; // upright, degrees
const float MinPitch = 4.f, MaxPitch = 90.f;
const float MinDist  = 800.f, MaxDist = 2.0e7f;

float dot(const Vec3& a, const Vec3& b) {
  return a.x*b.x + a.y*b.y + a.z*b.z;
  }
}

struct WorldEditor::Map3dCamera {
  Vec3  eye, right, up, fwd;
  float g = 1, aspect = 1, zNear = 100, zFar = 1.e6f;
  int   w = 1, h = 1;

  // of a point of the widget: `from + dir*t`, t counts cm along the line of sight
  Vec3 ray(float px, float py) const {
    const float nx = px/float(w)*2.f-1.f, ny = py/float(h)*2.f-1.f;
    return fwd + right*(nx*aspect/g) - up*(ny/g);
    }

  bool project(const Vec3& at, float& px, float& py) const {
    const Vec3  d = at-eye;
    const float z = dot(d, fwd);
    if(z<zNear)
      return false;
    px = (dot(d, right)*g/aspect/z*0.5f+0.5f)*float(w);
    py = (-dot(d, up)*g/z*0.5f+0.5f)*float(h);
    return true;
    }

  // for the shader, with a land turned by `yaw` degrees and laid at `offset`; columns first
  void matrix(const float offset[3], float yaw, float out[16]) const {
    const float k = zFar/(zFar-zNear);
    const float view[4][4] = {
      { right.x*g/aspect, right.y*g/aspect, right.z*g/aspect, -dot(right, eye)*g/aspect},
      {-up.x*g,           -up.y*g,          -up.z*g,           dot(up, eye)*g},
      { fwd.x*k,           fwd.y*k,          fwd.z*k,         (-dot(fwd, eye)-zNear)*k},
      { fwd.x,             fwd.y,            fwd.z,            -dot(fwd, eye)},
      };
    const float a = yaw*Pi/180.f, c = std::cos(a), s = std::sin(a);
    const float model[4][4] = {
      {c, 0, -s, offset[0]},
      {0, 1,  0, offset[1]},
      {s, 0,  c, offset[2]},
      {0, 0,  0, 1},
      };
    for(int row=0; row<4; ++row)
      for(int col=0; col<4; ++col) {
        float v = 0;
        for(int i=0; i<4; ++i)
          v += view[row][i]*model[i][col];
        out[col*4+row] = v;
        }
    }
  };

auto WorldEditor::map3dCamera() const -> Map3dCamera {
  Map3dCamera c;
  const float yaw = map3.yaw*Pi/180.f, pitch = map3.pitch*Pi/180.f;
  c.fwd    = Vec3(std::sin(yaw)*std::cos(pitch), -std::sin(pitch), std::cos(yaw)*std::cos(pitch));
  c.right  = Vec3(std::cos(yaw), 0.f, -std::sin(yaw));
  c.up     = Vec3(std::sin(yaw)*std::sin(pitch), std::cos(pitch), std::cos(yaw)*std::sin(pitch));
  c.eye    = Vec3(map3.target[0], map3.target[1], map3.target[2]) - c.fwd*map3.dist;
  c.w      = std::max(1, w());
  c.h      = std::max(1, h());
  c.aspect = float(c.w)/float(c.h);
  c.g      = 1.f/std::tan(Fov*Pi/360.f);
  c.zNear  = std::max(50.f, map3.dist*0.02f);
  c.zFar   = map3.dist*6.f + 3.0e6f;
  return c;
  }

// The flat map tilts into space: what it showed stays in the middle
void WorldEditor::map3dEnter() {
  auto& d = map.data;
  if(d.stacked)
    return;
  d.stacked = true;
  map.drag  = MapState::Drag::None;
  map.lasso.clear();
  map3.drag      = Map3d::Drag::None;
  map3.meshDirty = true;
  if(map.fitted && map.view.w>0 && map.view.h>0 && d.own!=nullptr) {
    map3.target[0] = map.view.x;
    map3.target[1] = d.own->sea;
    map3.target[2] = map.view.z;
    map3.yaw       = 0;
    map3.pitch     = 38;
    map3.dist      = std::clamp(map.view.scale*float(map.view.h)*0.5f/std::tan(Fov*Pi/360.f), MinDist, MaxDist);
    map3.fitted    = true;
    } else {
    map3.yaw    = 0;
    map3.pitch  = 38;
    map3.fitted = false;
    }
  setStatus("");
  update();
  }

// and back: the flat map shows what the camera looked at
void WorldEditor::map3dLeave() {
  auto& d = map.data;
  if(!d.stacked)
    return;
  d.stacked = false;
  map3.drag = Map3d::Drag::None;
  if(map3.fitted && h()>0) {
    map.view.x     = map3.target[0];
    map.view.z     = map3.target[2];
    map.view.scale = std::clamp(map3.dist*2.f*std::tan(Fov*Pi/360.f)/float(h()), 5.f, 20000.f);
    map.fitted     = true;
    } else {
    map.fitted = false;
    }
  map.dirty = true;
  setStatus("");
  update();
  }

// all there is, from where the camera stands now
void WorldEditor::map3dFit() {
  auto& d = map.data;
  float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
  if(d.own==nullptr || !d.bounds(x0, z0, x1, z1) || w()<=0 || h()<=0)
    return;
  int top = 0;
  for(int i=1; i<d.plates(); ++i)
    if(d.plateGrid(i)!=nullptr)
      top = i;
  const float y0 = d.own->sea, y1 = d.own->sea+float(top)*d.spacing+8000.f;
  const float dx = x1-x0, dy = y1-y0, dz = z1-z0;
  const float r  = 0.5f*std::sqrt(dx*dx+dy*dy+dz*dz);
  const float half = Fov*Pi/360.f;
  const float halfAcross = std::atan(std::tan(half)*float(w())/float(h()));
  map3.target[0] = (x0+x1)*0.5f;
  map3.target[1] = (y0+y1)*0.5f;
  map3.target[2] = (z0+z1)*0.5f;
  map3.dist      = std::clamp(r/std::sin(std::min(half, halfAcross))*0.8f, MinDist, MaxDist);
  update();
  }

void WorldEditor::map3dLook(float yaw, float pitch) {
  map3.yaw   = std::fmod(yaw, 360.f);
  if(map3.yaw<0)
    map3.yaw += 360.f;
  map3.pitch = std::clamp(pitch, MinPitch, MaxPitch);
  update();
  }

bool WorldEditor::map3dProject(const Vec3& at, Point& px) const {
  float x = 0, y = 0;
  if(!map3dCamera().project(at, x, y))
    return false;
  px = Point(int(x), int(y));
  return true;
  }

int WorldEditor::map3dPick(Point at, Vec3& hit) const {
  auto& d = map.data;
  hit = Vec3(map3.target[0], map3.target[1], map3.target[2]);
  if(d.own==nullptr)
    return -2;
  const auto  cam   = map3dCamera();
  const Vec3  dir   = cam.ray(float(at.x), float(at.y));
  const int   count = d.plates();
  struct Last {
    bool  land = false;
    float over = 0;
    };
  std::vector<Last> last = std::vector<Last>(size_t(count));
  std::vector<bool> on = std::vector<bool>(size_t(count));
  for(int k=0; k<count; ++k)
    on[size_t(k)] = d.plateGrid(k)!=nullptr;

  auto over = [&](int k, const Vec3& p, bool& land) {
    const float y = d.plateHeight(k, p.x, p.z);
    land = y>LandMap::NoLand;
    return p.y-(y+float(k)*d.spacing);
    };
  float before = cam.zNear;
  for(float t=cam.zNear; t<cam.zFar;) {
    const Vec3  p    = cam.eye+dir*t;
    const float step = std::max(120.f, t*0.004f);
    for(int k=count-1; k>=0; --k) {
      if(!on[size_t(k)])
        continue;
      bool        land = false;
      const float o    = over(k, p, land);
      auto&       l    = last[size_t(k)];
      // through the land from above; under its edge from the side there is nothing to hit
      const bool  into = land && o<=0.f && (l.land ? l.over>0.f : o>-(2.f*std::fabs(dir.y)*step+250.f));
      l.land = land;
      l.over = o;
      if(!into)
        continue;
      float a = before, b = t;
      for(int i=0; i<10; ++i) {
        const float m = (a+b)*0.5f;
        bool        has = false;
        if(over(k, cam.eye+dir*m, has)<=0.f && has)
          b = m; else
          a = m;
        }
      hit = cam.eye+dir*b;
      return k;
      }
    before = t;
    t += step;
    }
  // the ground of the level: its sea
  if(dir.y<-0.0005f) {
    const float t = (d.own->sea-cam.eye.y)/dir.y;
    if(t>0.f && t<cam.zFar*4.f) {
      hit = cam.eye+dir*t;
      return -1;
      }
    }
  return -2;
  }

// the place under the pointer stays under it
void WorldEditor::map3dZoom(float factor, Point at) {
  Vec3 p;
  if(map3dPick(at, p)<-1)
    p = Vec3(map3.target[0], map3.target[1], map3.target[2]);
  const float dist = std::clamp(map3.dist*factor, MinDist, MaxDist);
  const float k    = dist/map3.dist;
  map3.target[0] = p.x+(map3.target[0]-p.x)*k;
  map3.target[1] = p.y+(map3.target[1]-p.y)*k;
  map3.target[2] = p.z+(map3.target[2]-p.z)*k;
  map3.dist      = dist;
  map3.fitted    = true;
  setStatus("");
  update();
  }

void WorldEditor::map3dPress(MouseEvent& e) {
  map.pointer = e.pos();
  map3.press  = e.pos();
  map3.yaw0   = map3.yaw;
  map3.pitch0 = map3.pitch;
  std::memcpy(map3.target0, map3.target, sizeof(map3.target));
  const bool shift = map.shift || (e.modifier&Event::M_Shift)!=0;
  if(e.button==Event::ButtonRight || (e.button==Event::ButtonMid && shift)) {
    Vec3 p;
    if(map3dPick(e.pos(), p)<-1)
      p = Vec3(map3.target[0], map3.target[1], map3.target[2]);
    map3.grab[0] = p.x;
    map3.grab[1] = p.y;
    map3.grab[2] = p.z;
    map3.drag    = Map3d::Drag::Pan;
    }
  else if(e.button==Event::ButtonMid || e.button==Event::ButtonLeft) {
    map3.drag    = Map3d::Drag::Orbit;
    map3.fromTop = map3.pitch>=MaxPitch-0.5f;
    }
  setStatus("");
  }

void WorldEditor::map3dDrag(MouseEvent& e) {
  map.pointer = e.pos();
  const Point by = e.pos()-map3.press;
  if(map3.drag==Map3d::Drag::Wait) {
    // the middle button on the flat map: once it is pulled the map tilts into space, seen from above at first
    if(std::abs(by.x)+std::abs(by.y)<4)
      return;
    if(!map.fitted)
      mapFit();
    map.fitted = true;
    map3dEnter();
    map3.pitch   = MaxPitch;
    map3.yaw0    = map3.yaw;
    map3.pitch0  = map3.pitch;
    map3.fromTop = true;
    map3.drag    = Map3d::Drag::Orbit;
    }
  if(map3.drag==Map3d::Drag::Orbit) {
    // from straight above either way tilts
    const float dy = map3.fromTop ? -std::fabs(float(by.y)) : float(by.y);
    map3dLook(map3.yaw0+float(by.x)*0.3f, map3.pitch0+dy*0.25f);
    map3.fitted = true;
    }
  else if(map3.drag==Map3d::Drag::Pan) {
    // the place that was grabbed stays under the pointer, at its height
    std::memcpy(map3.target, map3.target0, sizeof(map3.target));
    const auto cam = map3dCamera();
    const Vec3 dir = cam.ray(float(e.x), float(e.y));
    const Vec3 was = cam.ray(float(map3.press.x), float(map3.press.y));
    if(dir.y<-0.02f && was.y<-0.02f) {
      const float t = (map3.grab[1]-cam.eye.y)/dir.y;
      const Vec3  p = cam.eye+dir*t;
      map3.target[0] = map3.target0[0]-(p.x-map3.grab[0]);
      map3.target[2] = map3.target0[2]-(p.z-map3.grab[2]);
      } else {
      // towards the horizon: across the picture
      const float k = map3.dist/cam.g*2.f/float(cam.h);
      const Vec3  m = cam.right*(-float(by.x)*k) + cam.up*(float(by.y)*k);
      map3.target[0] = map3.target0[0]+m.x;
      map3.target[1] = map3.target0[1]+m.y;
      map3.target[2] = map3.target0[2]+m.z;
      }
    map3.fitted = true;
    }
  setStatus("");
  update();
  }

void WorldEditor::map3dRelease(MouseEvent& e) {
  map.pointer = e.pos();
  if(map3.drag==Map3d::Drag::Wait)
    setStatus("middle button: PULL it to turn the map in 3D. Space puts the fly camera over the place under the pointer");
  else
    setStatus("");
  map3.drag = Map3d::Drag::None;
  update();
  }

bool WorldEditor::map3dKey(KeyEvent& e) {
  const bool shift = map.shift || (e.modifier&Event::M_Shift)!=0;
  auto pan = [this](float across, float along) {
    // over the ground, by a sixth of what is seen
    const float yaw  = map3.yaw*Pi/180.f;
    const float step = map3.dist*0.25f;
    map3.target[0] += (std::cos(yaw)*across + std::sin(yaw)*along)*step;
    map3.target[2] += (-std::sin(yaw)*across + std::cos(yaw)*along)*step;
    map3.fitted = true;
    };
  switch(e.key) {
    case KeyEvent::K_Left:
      if(shift)
        pan(-1, 0); else
        map3dLook(map3.yaw+15.f, map3.pitch);
      break;
    case KeyEvent::K_Right:
      if(shift)
        pan(1, 0); else
        map3dLook(map3.yaw-15.f, map3.pitch);
      break;
    case KeyEvent::K_Up:
      if(shift)
        pan(0, 1); else
        map3dLook(map3.yaw, map3.pitch+7.5f);
      break;
    case KeyEvent::K_Down:
      if(shift)
        pan(0, -1); else
        map3dLook(map3.yaw, map3.pitch-7.5f);
      break;
    case KeyEvent::K_PageUp:
      map3dZoom(1.f/1.25f, Point(w()/2, h()/2));
      break;
    case KeyEvent::K_PageDown:
      map3dZoom(1.25f, Point(w()/2, h()/2));
      break;
    case KeyEvent::K_7: map3dLook(0, 90);    break; // from above, north is up
    case KeyEvent::K_8: map3dLook(0, 12);    break; // from the south
    case KeyEvent::K_9: map3dLook(270, 12);  break; // from the east
    case KeyEvent::K_0:
      map3dLook(0, 38);
      map3.fitted = false;
      map3dFit();
      break;
    case KeyEvent::K_F:
      map3.fitted = false;
      map3dFit();
      break;
    case KeyEvent::K_Space: {
      Vec3 p;
      if(map3dPick(map.pointer, p)>=-1)
        mapJump(p.x, p.z);
      break;
      }
    default:
      break;
    }
  // view only: the keys of the tools do nothing here
  setStatus("");
  update();
  return true;
  }

void WorldEditor::map3dBuild() {
  auto& d = map.data;
  {
  // what was drawn until now is kept until no frame uses it any more
  Map3d::Old old;
  if(map3.meshDirty)
    old.plates = std::move(map3.plates);
  old.lines = std::move(map3.lines);
  map3.old.push_back(std::move(old));
  if(map3.meshDirty)
    map3.plates.clear();
  map3.lines = VertexBuffer<Map3d::Vertex>();
  }
  std::vector<Map3d::Vertex> vbo;
  std::vector<uint32_t>      ibo;
  if(map3.meshDirty) {
    for(int i=0; i<d.plates(); ++i) {
      d.mesh(i, vbo, ibo);
      if(ibo.empty())
        continue;
      Map3d::Plate p;
      p.plate = i;
      p.vbo   = Resources::vbo(vbo.data(), vbo.size());
      p.ibo   = Resources::ibo(ibo.data(), ibo.size());
      map3.plates.push_back(std::move(p));
      }
    }

  // each land above the level in a frame: its outline on the ground, at its own height, and plumb lines between
  vbo.clear();
  auto line = [&vbo](const Vec3& a, const Vec3& b, uint32_t color) {
    Map3d::Vertex v;
    v.color  = color;
    v.pos[0] = a.x; v.pos[1] = a.y; v.pos[2] = a.z;
    vbo.push_back(v);
    v.pos[0] = b.x; v.pos[1] = b.y; v.pos[2] = b.z;
    vbo.push_back(v);
    };
  const float ground = d.own!=nullptr ? d.own->sea : 0.f;
  for(int plate=1; plate<d.plates() && d.spacing>0.f; ++plate) {
    const auto* g = d.plateGrid(plate);
    if(g==nullptr || g->land[0]>=g->land[2])
      continue;
    const float top = d.plateSea(plate)+float(plate)*d.spacing;
    Vec3 lo[4], hi[4];
    for(int i=0; i<4; ++i) {
      // around the land
      const int corner = i==2 ? 3 : (i==3 ? 2 : i);
      float x = g->land[(corner&1)!=0 ? 2 : 0], z = g->land[(corner&2)!=0 ? 3 : 1];
      if(plate>=2)
        d.around[size_t(plate-2)].toLevel(x, z, x, z);
      lo[i] = Vec3(x, ground, z);
      hi[i] = Vec3(x, top, z);
      }
    for(int i=0; i<4; ++i) {
      line(hi[i], hi[(i+1)%4], 0x00E0E0E0u);
      line(lo[i], lo[(i+1)%4], 0x00909090u);
      line(hi[i], lo[i],       0x00B8B8B8u);
      }
    }
  // the fly camera of the view: a white pole
  {
  auto inverse = camera.view();
  inverse.inverse();
  Vec3 from(0.f);
  inverse.project(from);
  line(Vec3(from.x, ground, from.z), Vec3(from.x, std::max(from.y, ground)+6000.f, from.z), 0x00FFFFFFu);
  }
  if(!vbo.empty())
    map3.lines = Resources::vbo(vbo.data(), vbo.size());
  map3.meshDirty  = false;
  map3.linesDirty = false;
  }

void WorldEditor::map3dDraw(Encoder<CommandBuffer>& cmd) {
  auto& d      = map.data;
  auto& device = Resources::device();
  if(map3.image.size()!=size()) {
    Resources::recycle(std::move(map3.image));
    Resources::recycle(std::move(map3.depth));
    static const TextureFormat formats[] = {TextureFormat::Depth32F, TextureFormat::Depth24x8, TextureFormat::Depth16};
    TextureFormat frm = TextureFormat::Depth16;
    for(auto i:formats)
      if(device.properties().hasDepthFormat(i)) {
        frm = i;
        break;
        }
    map3.image = device.attachment(TextureFormat::RGBA8, size());
    map3.depth = device.zbuffer(frm, size());
    update();
    }
  for(auto& i:map3.old)
    ++i.frames;
  std::erase_if(map3.old, [](const Map3d::Old& o) { return o.frames>int(Resources::MaxFramesInFlight)+2; });
  if(!map3.old.empty())
    update();
  if((map3.meshDirty || map3.linesDirty) && d.own!=nullptr)
    map3dBuild();

  struct Push {
    float mvp[16];
    float param[4];
    } push;
  const auto  cam    = map3dCamera();
  const float ground = d.own!=nullptr ? d.own->sea : 0.f;
  auto&       assets = Assets::inst();

  cmd.setDebugMarker("Map3d");
  cmd.setFramebuffer({{map3.image, Vec4(0.07f, 0.08f, 0.11f, 1.f), Tempest::Preserve}}, {map3.depth, 1.f, Tempest::Discard});
  cmd.setViewport(0, 0, int(map3.image.w()), int(map3.image.h()));
  for(auto& p:map3.plates) {
    float offset[3] = {0, float(p.plate)*d.spacing, 0};
    float yaw       = 0;
    if(p.plate>=2 && size_t(p.plate-2)<d.around.size()) {
      auto& place = d.around[size_t(p.plate-2)].place;
      offset[0]  = place.offset[0];
      offset[1] += place.offset[1];
      offset[2]  = place.offset[2];
      yaw        = place.yaw;
      }
    cam.matrix(offset, yaw, push.mvp);
    push.param[0] = 0;
    push.param[1] = 0;
    push.param[2] = 1;
    push.param[3] = 1;
    cmd.setPipeline(assets.map3d);
    cmd.setPushData(push);
    cmd.draw(p.vbo, p.ibo);
    if(p.plate>=1 && d.spacing>0.f) {
      // its shadow straight below, a little under the water of the level: seen where the level has nothing
      push.param[0] = ground-80.f-offset[1];
      push.param[1] = 1;
      push.param[2] = 0.3f;
      push.param[3] = 0;
      cmd.setPushData(push);
      cmd.draw(p.vbo, p.ibo);
      }
    }
  if(!map3.lines.isEmpty()) {
    const float none[3] = {};
    cam.matrix(none, 0, push.mvp);
    push.param[0] = 0;
    push.param[1] = 0;
    push.param[2] = 1;
    push.param[3] = 0;
    cmd.setPipeline(assets.map3dLines);
    cmd.setPushData(push);
    cmd.draw(map3.lines);
    }
  }

auto WorldEditor::map3dStatus() const -> std::string {
  auto& d = map.data;
  Vec3  p;
  const int   plate = map3dPick(map.pointer, p);
  std::string on    = "sky";
  if(plate==-1)
    on = "sea";
  else if(plate==0)
    on = "level";
  else if(plate==1)
    on = "barrier";
  else if(plate>=2 && size_t(plate-2)<d.around.size())
    on = d.around[size_t(plate-2)].zen;
  std::string two;
  if(plate>=0) {
    int lands = 0;
    for(int k=0; k<d.plates(); ++k)
      if(k!=1 && d.plateHas(k, p.x, p.z))
        ++lands;
    if(lands>1 || (plate==1 && d.plateHas(0, p.x, p.z)))
      two = ", TWO LANDS";
    }
  char spacing[64] = {};
  if(d.spacing>0.f)
    std::snprintf(spacing, sizeof(spacing), "lands %.0f m apart", double(d.spacing/100.f)); else
    std::snprintf(spacing, sizeof(spacing), "lands at their real height");
  char buf[512] = {};
  std::snprintf(buf, sizeof(buf), "3D VIEW, view only | looking %.0f deg (0 north, 90 east), %.0f deg down, %.1f km away | %s (V more, B less) | "
                "%.0f %.0f on %s%s", double(map3.yaw), double(map3.pitch), double(map3.dist/100000.f), spacing, double(p.x), double(p.z),
                on.c_str(), two.c_str());
  std::string ret = buf;
  auto* b = level->backdrop();
  if(map.work.valid())
    ret += " | reading " + map.reading;
  if(b!=nullptr && (b->isBuilding() || b->builds()!=map.builds))
    ret += " | far lands are being built";
  return ret;
  }

void WorldEditor::drawMap3d(Painter& p) {
  auto& d = map.data;
  if(!map3.image.isEmpty() && map3.image.size()==size()) {
    p.setBrush(Brush(textureCast<Texture2d&>(map3.image), PaintDevice::NoBlend, ClampMode::ClampToEdge));
    p.drawRect(0, 0, w(), h(), 0, 0, map3.image.w(), map3.image.h());
    } else {
    p.setBrush(Color(0.07f, 0.08f, 0.11f, 1.f));
    p.drawRect(0, 0, w(), h());
    }
  auto font = Assets::inst().fntSmall;
  p.setFont(font);
  auto text = [&](int x, int y, std::string_view s, Color cl = Color(1,1,1,1)) {
    p.setBrush(Color(0, 0, 0, 1));
    p.drawText(x+1, y+1, s);
    p.setBrush(cl);
    p.drawText(x, y, s);
    };
  auto line = [&](Point a, Point b, Color cl) {
    p.setPen(Pen(Color(0,0,0,1), PaintDevice::Alpha, 3.f));
    p.drawLine(a, b);
    p.setPen(Pen(cl, PaintDevice::Alpha, 1.f));
    p.drawLine(a, b);
    };

  // the lands by name, over the middle of each
  if(d.own!=nullptr) {
    auto name = [&](int plate, float x, float z, std::string_view s, Color cl) {
      float y = d.plateHeight(plate, x, z);
      if(y<=LandMap::NoLand)
        y = d.plateSea(plate);
      Point at;
      if(map3dProject(Vec3(x, y+float(plate)*d.spacing, z), at))
        text(at.x+8, at.y-6, s, cl);
      };
    if(d.showOwn && d.own->land[0]<d.own->land[2])
      name(0, (d.own->land[0]+d.own->land[2])*0.5f, (d.own->land[1]+d.own->land[3])*0.5f, std::string(level->name()) + " (open)",
           Color(0.7f, 1.f, 0.6f, 1.f));
    if(d.showNear && d.near!=nullptr && d.near->land[0]<d.near->land[2])
      name(1, (d.near->land[0]+d.near->land[2])*0.5f, (d.near->land[1]+d.near->land[3])*0.5f, "near land of the barrier",
           Color(1.f, 0.75f, 0.4f, 1.f));
    for(size_t i=0; i<d.around.size(); ++i) {
      auto& n = d.around[i];
      if(n.hidden)
        continue;
      float x = 0, z = 0;
      n.toLevel(n.centre[0], n.centre[1], x, z);
      std::string s = n.zen;
      if(n.grid==nullptr)
        s += map.reading==n.zen ? " (reading)" : " (not read)";
      name(int(i)+2, x, z, s, Color(1,1,1,1));
      }
    Vec3 from(0.f);
    auto inverse = camera.view();
    inverse.inverse();
    inverse.project(from);
    Point at;
    if(map3dProject(Vec3(from.x, std::max(from.y, d.own->sea)+6000.f, from.z), at))
      text(at.x+6, at.y, "fly camera");
    }

  // where north is: the compass lies on the ground and turns with it
  {
  const auto  cam = map3dCamera();
  const Point c(56, h()-120);
  auto to = [&](float x, float z, float len) {
    // of a direction over the ground, as the camera sees it
    const Vec3 v(x, 0.f, z);
    return Point(c.x+int(dot(v, cam.right)*len), c.y-int(dot(v, cam.up)*len));
    };
  p.setBrush(Color(0, 0, 0, 0.55f));
  p.drawRect(c.x-46, c.y-46, 92, 92);
  line(to(0, -1, 30), to(0, 1, 36), Color(1.f, 0.35f, 0.3f, 1.f));
  line(to(-1, 0, 30), to(1, 0, 30), Color(0.8f, 0.8f, 0.8f, 1.f));
  const Point n = to(0, 1, 36), e = to(1, 0, 30);
  text(n.x-4, n.y+2, "N", Color(1.f, 0.5f, 0.45f, 1.f));
  text(e.x-4, e.y+2, "E");
  }

  // legend
  {
  struct Entry {
    Color       cl;
    const char* name;
    };
  const Entry entries[] = {
    {Color(0.36f, 0.62f, 0.28f, 1.f), "level (lowest)"},
    {Color(0.91f, 0.56f, 0.17f, 1.f), "near land of the barrier"},
    {Color(0.50f, 0.52f, 0.55f, 1.f), "neighbours, one above the other"},
    {Color(0.92f, 0.16f, 0.16f, 1.f), "striped: two lands on one spot"},
    {Color(0.78f, 0.78f, 0.78f, 1.f), "frames: outline and plumb lines"},
    {Color(0.04f, 0.07f, 0.12f, 1.f), "dark on the ground: shadow of a land"},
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

  static const char* help = "3D VIEW | pull with MIDDLE or LEFT button: turn | RIGHT button or Shift+middle: move | wheel: zoom to the "
                            "pointer | arrows turn, Shift+arrows move, PgUp/PgDn zoom | 7 from above, 8 from south, 9 from east, "
                            "0 reset, F all | V/B lands apart | G worlds and layers | double click on a neighbour opens it | "
                            "Space: fly camera there | X flat map (tools) | K view";
  const int th = font.textSize(status).h;
  p.setBrush(Color(0, 0, 0, 0.6f));
  p.drawRect(0, h()-2*th-18, w(), 2*th+18);
  p.setBrush(Color(0.8f, 0.8f, 0.8f, 1));
  p.drawText(8, h()-th-12, help);
  p.setBrush(Color(1, 1, 1, 1));
  p.drawText(8, h()-6, status);
  }

bool WorldEditor::map3dScript(const std::vector<std::string>& arg) {
  auto num = [&arg](size_t i) { return i<arg.size() ? float(std::atof(arg[i].c_str())) : 0.f; };
  const auto& cmd = arg[0];
  if(cmd=="map3dinfo") {
    Log::i("script: map3dinfo on=", map.on && map.data.stacked ? 1 : 0, " yaw=", map3.yaw, " pitch=", map3.pitch, " dist=", map3.dist,
           " target=", map3.target[0], " ", map3.target[1], " ", map3.target[2], " spacing=", map.data.spacing, " plates=",
           map3.plates.size(), " fitted=", map3.fitted ? 1 : 0, " flat view ", map.view.x, " ", map.view.z, " scale ", map.view.scale);
    for(auto& p:map3.plates)
      Log::i("script:   plate ", p.plate, ": ", p.vbo.size(), " points, ", p.ibo.size()/3, " triangles");
    }
  else if(cmd=="map3dpick") {
    // what lies under a point of the widget
    Vec3      p;
    const int plate = map3dPick(Point(int(num(1)), int(num(2))), p);
    Log::i("script: map3dpick ", int(num(1)), " ", int(num(2)), ": plate=", plate, " at ", p.x, " ", p.y, " ", p.z);
    }
  else if(cmd=="map3dwhere") {
    // where a place of a plate is drawn: plate x z
    const int plate = int(num(1));
    float     y     = map.data.plateHeight(plate, num(2), num(3));
    if(y<=LandMap::NoLand)
      y = map.data.plateSea(plate);
    Point at;
    const bool ok = map3dProject(Vec3(num(2), y+float(plate)*map.data.spacing, num(3)), at);
    Log::i("script: map3dwhere plate=", plate, " ", num(2), " ", num(3), ": ", ok ? 1 : 0, " pixel ", at.x, " ", at.y);
    }
  else if(cmd=="map3ddblclick") {
    // a double click on a place of a plate, through the handlers of the mouse: plate x z
    const int plate = int(num(1));
    float     y     = map.data.plateHeight(plate, num(2), num(3));
    if(y<=LandMap::NoLand)
      y = map.data.plateSea(plate);
    Point at;
    if(!map3dProject(Vec3(num(2), y+float(plate)*map.data.spacing, num(3)), at)) {
      Log::e("script: that place is behind the camera");
      return true;
      }
    Vec3 seen;
    Log::i("script: map3ddblclick at pixel ", at.x, " ", at.y, ", on top there: plate ", map3dPick(at, seen));
    MouseEvent down(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDownEvent(down);
    MouseEvent up(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
    mouseUpEvent(up);
    MouseEvent again(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDoubleClickEvent(again);
    if(!Restart::isPending())
      mouseUpEvent(up);
    }
  else {
    return false;
    }
  return true;
  }
