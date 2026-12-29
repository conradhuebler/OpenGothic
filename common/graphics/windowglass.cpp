#include "windowglass.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include <algorithm>
#include <cmath>

#include "graphics/sceneglobals.h"
#include "graphics/shaders.h"
#include "graphics/worldview.h"
#include "physics/dynamicworld.h"
#include "world/world.h"

using namespace Tempest;

static const float  GlassDist   = 14000; // cm; painted windows: [PATCHES] windowRange
static const float  GlowDist    = 50000; // lit windows beyond the range of the rooms
static const float  HoldDist    = 4000;  // nearer than this a window seen in the dark stays lit or dark
static const float  PeopleDist  = 800;   // behind a window
static const float  FigureDist  = 3000;  // from the eye to a window that shows people, and from there to them outside
static const size_t MaxVertices = 65536;
static const int    Looks       = 8;     // panes looked at anew per frame
// windows on inner faces
static const float  FrameWidth  = 9;     // cm around the glass
static const float  WallClear   = 45;    // nothing within this of the face
static const float  MaxWall     = 80;

static bool blocked(World& world, const Vec3& from, const Vec3& to) {
  return world.physic()->ray(from,to).hasCol;
  }

// How much of the open sky is seen from before a pane: rays slanting up and outwards, past the eaves. The sectors of the
// level do not tell, in the city they cover both sides of the walls
static int skyRays(World& world, const WindowData::Pane& p) {
  const Vec3 n     = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z));
  const Vec3 side  = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), n));
  const Vec3 front = p.center + n*60.f;
  int ret = 0;
  for(float up:{0.6f, 1.2f})
    for(float turn:{-0.8f, 0.f, 0.8f})
      ret += blocked(world, front, front + Vec3::normalize(n + side*turn + Vec3(0,up,0))*3000.f) ? 0 : 1;
  return ret;
  }

// a picture of a window that the level paints on a wall, not a frame hung on it
static bool isFacadePicture(const WindowData& data, const WindowData::Pane& p) {
  return p.side==WindowData::Outside && data.textures[p.texture].find("WINDOWSTONE")==std::string::npos;
  }

WindowGlass::Kind WindowGlass::classify(World& world, const WindowData::Pane& p) const {
  const Vec3 front = p.center + p.normal*60.f;
  if(p.glass) {
    // rays see one face of a wall only, hence both ways
    const Vec3 a = p.center - p.normal*3.f;
    const Vec3 b = p.center - p.normal*2000.f;
    if(blocked(world,a,b) || blocked(world,b,a))
      return Real;
    // any roof will do, the halls with church windows are high
    return !world.roomAt(front).empty() || blocked(world, front, front+Vec3(0,8000,0)) ? Backlit : Ignore;
    }
  if(isFacadePicture(*data,p) && skyRays(world,p)==0)
    return Ignore; // the picture of a facade on a wall between two rooms: no window, as the level has it
  if(p.side!=WindowData::Unknown)
    return p.side==WindowData::Inside ? Room : Street;
  if(!world.roomAt(front).empty())
    return Room;
  // a hall without a sector. An eave over a facade is not a room: a roof and walls on most sides
  if(!blocked(world, front, front+Vec3(0,1500,0)))
    return Street;
  int walls = 0;
  for(auto& d:{Vec3(1,0,0), Vec3(-1,0,0), Vec3(0,0,1), Vec3(0,0,-1)})
    walls += blocked(world, front, front+d*1500.f) ? 1 : 0;
  return walls>=3 ? Room : Street;
  }

void WindowGlass::look(World& world, size_t i) {
  auto& s = state[i];
  auto& p = data->panes[i];
  s.kind = int8_t(classify(world, p));
  // how far below the pane the floor is, on the side one looks at
  const Vec3 from = p.center + p.normal*150.f;
  const auto down = world.physic()->ray(from, from-Vec3(0,3000,0));
  s.height = down.hasCol ? std::max(from.y-down.v.y, 0.f) : 400.f;
  }

// A frame on the other side of the wall belongs to the same window: the frames of the game say which side is inside
static bool hasCounterFrame(const WindowData& data, const WindowData::Pane& p) {
  if(p.side==WindowData::Unknown)
    return false;
  const Vec3 into = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z))*(-1.f);
  for(auto& q:data.panes) {
    if(q.glass || q.side==WindowData::Unknown || q.side==p.side || Vec3::dotProduct(p.normal,q.normal)>-0.9f)
      continue;
    const Vec3  d     = q.center - p.center;
    const float depth = Vec3::dotProduct(d,into);
    // the two frames of a window are not quite in line
    if(depth>2.f && depth<150.f && std::abs(d.y)<60.f && (d - into*depth).quadLength()<100.f*100.f)
      return true;
    }
  return false;
  }

// Whether the level has a room behind the wall of a painted window, or, for a window seen from a room, the open.
// Rays of the physics see faces from their front only. The sectors of the level do not end exactly at the walls of a
// house, so where the window has a frame on both sides (paired) they are not asked
bool WindowGlass::findRoom(World& world, const WindowData::Pane& p, Kind kind, bool paired, Behind& out, float thickest) {
  Vec3 n(p.normal.x, 0, p.normal.z);
  if(n.length()<0.8f)
    return false;
  n = Vec3::normalize(n);
  const Vec3 into = n*(-1.f);
  auto&      phys = *world.physic();
  const bool room = (kind==Street);

  // the far face of the wall: seen from behind it, close to the pane
  float wall = -1;
  for(float d:{70.f, 130.f, 200.f, 300.f}) {
    const Vec3 q = p.center + into*d;
    if(!paired && world.roomAt(q).empty()==room)
      continue;
    const auto hit = phys.ray(q, p.center);
    if(!hit.hasCol)
      continue;
    const float t = Vec3::dotProduct(hit.v-p.center, into);
    if(t>2.f && t<thickest) {
      wall = t;
      break;
      }
    }
  if(wall<0)
    return false;

  const Vec3 s = p.center + into*(wall+40.f);
  if(!paired && world.roomAt(s).empty()==room)
    return false;
  out.wall = wall;
  out.out  = s;
  const auto down = phys.ray(s, s-Vec3(0, room ? 500.f : 2000.f, 0));
  if(!down.hasCol)
    return false;
  if(!room)
    return true;

  const auto up = phys.ray(s, s+Vec3(0,700,0));
  if(!up.hasCol)
    return false;
  float floor = down.v.y - p.center.y;
  float ceil  = up.v.y   - p.center.y;
  // the window has to be a window of this room
  if(floor>-10.f || floor<-420.f || ceil<-10.f || ceil-floor<180.f)
    return false;

  const Vec3 eye = Vec3(s.x, p.center.y + std::clamp(0.f, floor+60.f, ceil-20.f), s.z);
  auto reach = [&phys](const Vec3& from, const Vec3& dir, float max) {
    const auto hit = phys.ray(from, from+dir*max);
    return hit.hasCol ? (hit.v-from).length() : max;
    };
  const float depth = Vec3::dotProduct(eye-p.center, into) + reach(eye, into, 800.f);
  if(depth-wall<100.f)
    return false;

  // the room may be wider or higher farther in
  const Vec3  side  = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), n));
  const Vec3  mid   = eye + into*(0.5f*(depth-wall-40.f));
  const float left  = std::max(reach(eye, side*(-1.f), 600.f), reach(mid, side*(-1.f), 600.f));
  const float right = std::max(reach(eye, side,        600.f), reach(mid, side,        600.f));
  floor = std::min(floor, mid.y - reach(mid, Vec3(0,-1,0), 450.f) - p.center.y);
  ceil  = std::max(ceil,  mid.y + reach(mid, Vec3(0, 1,0), 450.f) - p.center.y);

  out.lo = Vec3(-left -30.f, floor-25.f, wall);
  out.hi = Vec3( right+30.f, ceil +25.f, depth+30.f);
  return true;
  }

// A black hole painted in a frame has no glass. Without something real behind its wall there is nothing it could show:
// a made up room with a lamp in an arrow slit of a chimney or a tower reads as a mistake
bool WindowGlass::isBareHole(size_t i) const {
  return i<data->panes.size() && data->panes[i].style==WindowData::Opening && (!roomsUsed || state[i].behind<0);
  }

const WindowData::Pane& WindowGlass::pane(size_t i) const {
  return i<data->panes.size() ? data->panes[i] : inner[i-data->panes.size()];
  }

const Vec3* WindowGlass::paneVertices(const WindowData::Pane& p, size_t i) const {
  return (i<data->panes.size() ? data->vertices.data() : innerVert.data()) + p.firstVertex;
  }

namespace {
struct FacadeWindow {
  Vec3   center, normal, side;  // of the glass on the outer face; normal horizontal
  float  halfW = 0, halfH = 0;
  float  wall  = 0;
  size_t source = 0;
  };

FacadeWindow facadeWindow(const WindowData::Pane& p, float wall, size_t source) {
  const Vec3 n    = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z));
  const Vec3 side = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), n));
  return {p.center, n, side, std::abs(Vec3::dotProduct(p.u,side)) + std::abs(Vec3::dotProduct(p.v,side)),
          std::abs(p.u.y) + std::abs(p.v.y), wall, source};
  }

// the two halves of a window make one
void addHalf(std::vector<FacadeWindow>& windows, FacadeWindow w) {
  for(size_t r=0; r<windows.size(); ) {
    auto&       o = windows[r];
    const Vec3  d = o.center - w.center;
    const float x = Vec3::dotProduct(d,w.side);
    if(Vec3::dotProduct(o.normal,w.normal)<0.98f || std::abs(Vec3::dotProduct(d,w.normal))>12.f ||
       std::abs(d.y)>25.f || std::abs(x)>o.halfW+w.halfW+45.f) {
      ++r;
      continue;
      }
    const float x0 = std::min(-w.halfW, x-o.halfW), x1 = std::max(w.halfW, x+o.halfW);
    const float y0 = std::min(-w.halfH, d.y-o.halfH), y1 = std::max(w.halfH, d.y+o.halfH);
    w.center += w.side*(0.5f*(x0+x1)) + Vec3(0, 0.5f*(y0+y1), 0);
    w.halfW   = 0.5f*(x1-x0);
    w.halfH   = 0.5f*(y1-y0);
    w.wall    = std::max(w.wall, o.wall);
    windows.erase(windows.begin()+ptrdiff_t(r));
    }
  windows.push_back(w);
  }
}

// the side of the wall one looks at is out of doors, not another room; outer frames are known by their names
static bool isOutdoors(World& world, const WindowData& data, const WindowData::Pane& p) {
  return !isFacadePicture(data,p) || skyRays(world,p)>=2;
  }

// an object of the level stands or hangs in the box before the given face; x along it, y up, z away from it
static bool isOccupied(const WindowData& data, const Vec3& face, const Vec3& side, const Vec3& into,
                       float halfW, float halfH, float from, float to) {
  const float reach = halfW + halfH + std::max(std::abs(from), std::abs(to));
  for(auto& o:data.objects) {
    // far off: farther than the slab reaches plus the size of the box
    const Vec3 off = (o.lo+o.hi)*0.5f - face;
    const float far = reach + (o.hi-o.lo).length();
    if(off.quadLength()>far*far)
      continue;
    Vec3 lo(1e9f,1e9f,1e9f), hi(-1e9f,-1e9f,-1e9f);
    for(int c=0; c<8; ++c) {
      const Vec3 corner((c&1) ? o.hi.x : o.lo.x, (c&2) ? o.hi.y : o.lo.y, (c&4) ? o.hi.z : o.lo.z);
      const Vec3 d = corner - face;
      const Vec3 at(Vec3::dotProduct(d,side), d.y, Vec3::dotProduct(d,into));
      lo = Vec3(std::min(lo.x,at.x), std::min(lo.y,at.y), std::min(lo.z,at.z));
      hi = Vec3(std::max(hi.x,at.x), std::max(hi.y,at.y), std::max(hi.z,at.z));
      }
    if(hi.x>-halfW && lo.x<halfW && hi.y>-halfH && lo.y<halfH && hi.z>from && lo.z<to)
      return true;
    }
  return false;
  }

// Some rooms have outer frames on both faces of their wall (the house of Lehmar): of such a pair, the one that sees no sky
// while the other does is the inside. Without this it counts as a window seen from the street
std::shared_ptr<const WindowData> WindowGlass::fixSides(World& world, std::shared_ptr<const WindowData> data) {
  if(data==nullptr)
    return data;
  std::vector<std::pair<size_t,WindowData::Side>> turn;
  for(size_t i=0; i<data->panes.size(); ++i) {
    auto& p = data->panes[i];
    if(p.glass || p.side==WindowData::Unknown || isFacadePicture(*data,p) ||
       data->textures[p.texture].find("WINDOWSTONE")==std::string::npos)
      continue;
    const Vec3 into = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z))*(-1.f);
    for(auto& q:data->panes) {
      if(q.glass || q.side!=p.side || Vec3::dotProduct(p.normal,q.normal)>-0.9f ||
         data->textures[q.texture].find("WINDOWSTONE")==std::string::npos)
        continue;
      const Vec3  d     = q.center - p.center;
      const float depth = Vec3::dotProduct(d,into);
      if(depth<=2.f || depth>=150.f || std::abs(d.y)>=60.f || (d - into*depth).quadLength()>=100.f*100.f)
        continue;
      const int own = skyRays(world,p), other = skyRays(world,q);
      if(p.side==WindowData::Outside && own==0 && other>0)
        turn.push_back({i, WindowData::Inside});
      if(p.side==WindowData::Inside && own>=2 && other==0)
        turn.push_back({i, WindowData::Outside});
      break;
      }
    }
  // a copy for this world in any case: the data of the level stays in the world cache for the next load, with openings
  // and sides that may differ then
  auto ret = std::make_shared<WindowData>(*data);
  ret->renew();
  for(auto& [i,side]:turn)
    ret->panes[i].side = side;
  if(!turn.empty())
    Log::i("windows: ",turn.size()," panes of frames with the same name on both faces of a wall were told apart by the sky");
  return ret;
  }

std::shared_ptr<const WindowHoles> WindowGlass::findHoles(World& world, const WindowData& data, const zenkit::Mesh& mesh) {
  const auto time = Application::tickCount();
  std::vector<FacadeWindow> windows;
  for(size_t i=0; i<data.panes.size(); ++i) {
    auto& p = data.panes[i];
    // facades and the frames of the street side; other panes keep the computed kind
    if(p.glass || p.style==WindowData::Stained || p.side!=WindowData::Outside)
      continue;
    Behind b;
    if(!findRoom(world, p, Street, hasCounterFrame(data,p), b) || !isOutdoors(world, data, p))
      continue;
    addHalf(windows, facadeWindow(p, b.wall, i));
    }

  auto ret = std::make_shared<WindowHoles>();
  size_t thick = 0, shape = 0, occupied = 0, askew = 0;
  for(auto& w:windows) {
    if(w.wall>MaxWall || w.halfW<8.f || w.halfW>100.f || w.halfH<8.f || w.halfH>110.f) {
      ++thick;
      continue;
      }
    bool overlap = false;
    for(auto& h:ret->holes)
      overlap = overlap || (h.center-w.center).length()<std::min(h.halfW,w.halfW)+10.f;
    WindowHole h;
    h.center = w.center;
    h.normal = w.normal;
    h.side   = w.side;
    h.halfW  = w.halfW;
    h.halfH  = w.halfH;
    h.source = uint32_t(w.source);
    h.innerW = w.halfW;
    h.innerH = w.halfH;
    const Vec3 into = w.normal*(-1.f);

    // where the level hangs a frame on the inner face, the opening there takes its place; if that is too far off, the
    // window stays a computed one
    std::vector<FacadeWindow> frames;
    for(size_t i=0; i<data.panes.size(); ++i) {
      auto&       p = data.panes[i];
      const Vec3  d = p.center - w.center;
      const float z = Vec3::dotProduct(d,into);
      if(p.glass || p.side!=WindowData::Inside || Vec3::dotProduct(p.normal,w.normal)>-0.8f || z<0.f || z>w.wall+40.f ||
         std::abs(Vec3::dotProduct(d,w.side))>w.halfW+120.f || std::abs(d.y)>w.halfH+120.f)
        continue;
      FacadeWindow f = facadeWindow(p, 0, i);
      f.side = w.side; // as seen from the street, so that the halves add up
      f.normal = w.normal;
      f.center = p.center - into*z;
      addHalf(frames, f);
      }
    if(!frames.empty()) {
      auto dist = [&w](const FacadeWindow& f) { return (f.center-w.center).quadLength(); };
      auto f = std::min_element(frames.begin(), frames.end(), [&](const FacadeWindow& a, const FacadeWindow& b) {
        return dist(a)<dist(b);
        });
      h.shiftX = Vec3::dotProduct(f->center-w.center, w.side);
      h.shiftY = f->center.y - w.center.y;
      h.innerW = f->halfW;
      h.innerH = f->halfH;
      if(std::abs(h.shiftX)>30.f || std::abs(h.shiftY)>30.f) {
        ++askew;
        continue;
        }
      }
    if(overlap || !WindowHoles::fits(mesh, h, w.wall)) {
      ++shape;
      continue;
      }
    if(isOccupied(data, w.center + into*h.inner + w.side*h.shiftX + Vec3(0,h.shiftY,0), w.side, into, h.innerW, h.innerH,
                  1.f, 25.f)) {
      ++occupied;
      continue;
      }
    ret->holes.push_back(h);
    }
  Log::i("windows: ",ret->holes.size()," of ",windows.size()," facade windows with a room are openings; computed instead: ",
         thick," too thick or of odd size, ",askew," the inner frame is elsewhere, ",shape," the wall is not two whole faces, ",occupied," something hangs before it, ",
         Application::tickCount()-time," ms");
  return ret;
  }

// The panes of the level at the openings are not drawn, glass is laid over the openings instead
void WindowGlass::addFilters(const WindowHoles& holes) {
  auto add = [this](const WindowHole& h, const Vec3& center, const Vec3& normal, float halfW, float halfH, float margin,
                    Kind kind) {
    WindowData::Pane p = data->panes[h.source];
    p.center      = center;
    p.normal      = normal;
    p.u           = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), normal))*halfW;
    p.v           = Vec3(0,-halfH,0);
    p.side        = kind==Street ? WindowData::Outside : WindowData::Inside;
    p.style       = WindowData::Inner;
    p.firstVertex = uint32_t(innerVert.size());
    p.vertexCount = 6;
    const Vec3 r = p.u*((halfW+margin)/halfW), d = p.v*((halfH+margin)/halfH);
    for(auto& v:{p.center-r-d, p.center+r-d, p.center+r+d, p.center-r-d, p.center+r+d, p.center-r+d})
      innerVert.push_back(v);
    State st;
    st.kind   = int8_t(kind);
    st.height = 150;
    state.push_back(st);
    inner.push_back(p);
    };

  for(auto& h:holes.holes) {
    const Vec3 into = h.normal*(-1.f);
    const Vec3 in   = h.center + h.side*h.shiftX + Vec3(0,h.shiftY,0) + into*h.inner;
    bool framed = false; // a frame of the level hangs on the inner face
    for(size_t i=0; i<data->panes.size(); ++i) {
      auto&       p = data->panes[i];
      const Vec3  d = p.center - h.center;
      const float z = Vec3::dotProduct(d,into);
      if(z<-15.f || z>h.inner+25.f || std::abs(Vec3::dotProduct(p.normal,h.normal))<0.8f)
        continue;
      const bool  street = Vec3::dotProduct(p.normal,h.normal)>0;
      const Vec3  o      = p.center - (street ? h.center : in);
      if(std::abs(Vec3::dotProduct(o,h.side))>(street ? h.halfW : h.innerW)+10.f ||
         std::abs(o.y)>(street ? h.halfH : h.innerH)+10.f)
        continue;
      state[i].kind = Ignore;
      framed = framed || (p.side==WindowData::Inside && !street);
      }
    add(h, h.center + h.normal*0.5f, h.normal, h.halfW, h.halfH, 0.f, Street);
    add(h, in + into*1.5f, into, h.innerW, h.innerH, framed ? 0.f : FrameWidth, Room);
    }
  filters = inner.size();
  }

// Painted windows on a facade with a room behind, but no window on the inner face of that wall, get one there. Better
// none than a wrong one: the outer side has to be in the open, the wall flat and thin where the window goes, nothing
// standing or hanging in front of it, and the window has to fit between floor and ceiling
void WindowGlass::addInner(World& world) {
  auto& phys = *world.physic();
  std::vector<FacadeWindow> windows;
  size_t counterpart = 0, notOutdoors = 0, thick = 0, uneven = 0, occupied = 0, misfit = 0;

  for(size_t i=0; i<data->panes.size(); ++i) {
    auto& p = data->panes[i];
    auto& s = state[i];
    if(p.glass || p.style==WindowData::Stained || s.kind!=Street || s.behind<0)
      continue;
    const Vec3  n    = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z));
    const Vec3  side = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), n));
    const float hw   = std::abs(Vec3::dotProduct(p.u,side)) + std::abs(Vec3::dotProduct(p.v,side));
    const float hh   = std::abs(p.u.y) + std::abs(p.v.y);
    const float wall = behind[size_t(s.behind)].wall;

    // the level has a window on the other face already
    bool other = false;
    for(auto& q:data->panes) {
      if(q.glass || Vec3::dotProduct(n,q.normal)>-0.8f)
        continue;
      const Vec3  d     = q.center - p.center;
      const float depth = -Vec3::dotProduct(d,n);
      if(depth>-5.f && depth<160.f && std::abs(Vec3::dotProduct(d,side))<hw+110.f && std::abs(d.y)<hh+70.f) {
        other = true;
        break;
        }
      }
    if(other) {
      ++counterpart;
      continue;
      }
    if(!isOutdoors(world, *data, p)) {
      ++notOutdoors;
      continue;
      }
    if(wall>MaxWall) {
      ++thick;
      continue;
      }

    addHalf(windows, facadeWindow(p, wall, i));
    }

  for(auto& w:windows) {
    if(w.halfW<8.f || w.halfW>100.f || w.halfH<8.f || w.halfH>110.f) {
      ++misfit;
      continue;
      }
    const Vec3  into  = w.normal*(-1.f);
    const Vec3  side  = w.side, up(0,1,0);
    const float fw    = w.halfW + FrameWidth, fh = w.halfH + FrameWidth;
    const Vec3  face  = w.center + into*w.wall;

    // one flat face all over the frame, with nothing solid close before it
    bool flat = true;
    for(int x=-2; flat && x<=2; ++x)
      for(int y=-2; flat && y<=2; ++y) {
        const Vec3 at  = face + side*(fw*float(x)*0.55f) + up*(fh*float(y)*0.55f);
        const Vec3 s   = at + into*WallClear;
        const auto hit = phys.ray(s, at - into*20.f);
        flat = hit.hasCol && std::abs(Vec3::dotProduct(s-hit.v, into)-WallClear)<3.f &&
               Vec3::dotProduct(hit.n, into)>0.95f;
        }
    // nor anything that ends beside it, as the side of a cupboard or a beam
    const Vec3 before = face + into*8.f;
    for(auto& d:{side*(fw+8.f), side*(-fw-8.f), up*(fh+5.f), up*(-fh-5.f)})
      flat = flat && !blocked(world, before, before+d);
    if(!flat) {
      ++uneven;
      continue;
      }

    // nothing of the level's objects in the slab before the frame: pictures and shelves have no collision
    if(isOccupied(*data, face, side, into, fw+5.f, fh+5.f, -3.f, WallClear)) {
      ++occupied;
      continue;
      }

    // at the height of a window of this room
    const Vec3 s    = face + into*WallClear;
    const auto down = phys.ray(s, s-Vec3(0,500,0));
    const auto top  = phys.ray(s, s+Vec3(0,700,0));
    if(world.roomAt(s).empty() || !down.hasCol || !top.hasCol || face.y-fh-down.v.y<40.f || face.y-down.v.y>250.f ||
       top.v.y-face.y-fh<8.f) {
      ++misfit;
      continue;
      }

    WindowData::Pane p = data->panes[w.source];
    p.center      = face + into*1.5f;
    p.normal      = into;
    p.u           = Vec3::normalize(Vec3::crossProduct(up, into))*w.halfW;
    p.v           = Vec3(0,-w.halfH,0);
    p.side        = WindowData::Inside;
    p.style       = WindowData::Inner;
    p.firstVertex = uint32_t(innerVert.size());
    p.vertexCount = 6;
    const Vec3 r = p.u*(fw/w.halfW), d = p.v*(fh/w.halfH);
    for(auto& v:{p.center-r-d, p.center+r-d, p.center+r+d, p.center-r-d, p.center+r+d, p.center-r+d})
      innerVert.push_back(v);

    Behind b;
    b.pane  = uint32_t(data->panes.size() + inner.size());
    b.found = true;
    b.wall  = w.wall + 12.f; // clear of the frame on the outside
    b.out   = w.center + w.normal*30.f;

    State st;
    st.kind   = Room;
    st.height = p.center.y - down.v.y;
    st.behind = int32_t(behind.size());
    behind.push_back(b);
    state.push_back(st);
    inner.push_back(p);
    }
  Log::i("windows: ",inner.size()-filters-shutters," of ",windows.size()," facade windows with a room get one on the inside; left out: ",
         counterpart," panes with a window there, ",notOutdoors," not from out of doors, ",thick," thick walls, ",
         uneven," uneven walls, ",occupied," with something in front, ",misfit," that do not fit");
  }

// Houses whose inner frames meet painted shutters outside (the hotel): there the shutters are a window too, over the
// whole field, with the room behind, so that both faces of the wall agree. Where the level put the shutters is not where
// it put the inner windows; neither is moved
void WindowGlass::addShutters(World& world) {
  auto isFrame = [this](const WindowData::Pane& p) {
    return !p.glass && data->textures[p.texture].find("WINDOWSTONE")!=std::string::npos;
    };
  // whether b lies behind the wall of a, facing the other way, and how far along and up
  auto behindOf = [](const WindowData::Pane& a, const WindowData::Pane& b, float depth, float along, float up) {
    const Vec3 n = Vec3::normalize(Vec3(a.normal.x, 0, a.normal.z));
    if(Vec3::dotProduct(n,b.normal)>-0.9f)
      return false;
    const Vec3  d = b.center - a.center;
    const float z = -Vec3::dotProduct(d,n);
    return z>2.f && z<depth && std::abs(Vec3::dotProduct(d, Vec3::crossProduct(Vec3(0,1,0),n)))<along && std::abs(d.y)<up;
    };
  // inner frames with no window on the other side of their wall
  std::vector<const WindowData::Pane*> lone;
  for(auto& a:data->panes) {
    if(!isFrame(a) || a.side!=WindowData::Inside)
      continue;
    bool other = false;
    for(auto& q:data->panes)
      other = other || behindOf(a, q, 170.f, 120.f, 70.f);
    if(!other)
      lone.push_back(&a);
    }

  size_t unfit = 0;
  for(auto& p:data->shutters) {
    bool matched = false;
    for(auto* a:lone)
      matched = matched || behindOf(p, *a, 170.f, 250.f, 80.f);
    if(!matched)
      continue;
    Behind b;
    // the window of the room proves it, whatever the sectors say
    if(!findRoom(world, p, Street, true, b, 170.f)) {
      ++unfit;
      continue;
      }
    // on the triangles of the wall itself: old facades lean, an upright rectangle would dip into them
    const Vec3 n = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z));
    WindowData::Pane w = p;
    w.center      = p.center + p.normal*0.8f;
    w.style       = WindowData::Inner;
    w.firstVertex = uint32_t(innerVert.size());
    for(uint32_t v=0; v<p.vertexCount; ++v)
      innerVert.push_back(data->vertices[p.firstVertex+v] + p.normal*0.8f);
    b.pane = uint32_t(data->panes.size() + inner.size());

    State st;
    st.kind   = Street;
    const auto down = world.physic()->ray(w.center+n*150.f, w.center+n*150.f-Vec3(0,3000,0));
    st.height = down.hasCol ? std::max(w.center.y-down.v.y, 0.f) : 400.f;
    st.behind = int32_t(behind.size());
    behind.push_back(b);
    state.push_back(st);
    inner.push_back(w);
    ++shutters;
    }
  Log::i("windows: ",shutters," closed shutters are windows, as the room behind has one; ",unfit," more where no room fits");
  }

// All windows of the level at once, when it is first looked at
void WindowGlass::findRooms(World& world) {
  const auto time = Application::tickCount();
  roomsKnown = true;
  size_t painted = 0, street = 0, streetReal = 0, fromRoom = 0, innerReal = 0;
  for(size_t i=0; i<data->panes.size(); ++i) {
    auto& p = data->panes[i];
    if(p.glass || p.style==WindowData::Stained)
      continue; // real glass shows what is behind it, painted stained glass keeps its picture
    auto& s = state[i];
    if(s.kind<0)
      look(world, i);
    const Kind kind = Kind(s.kind);
    if(kind==Ignore)
      continue; // an opening, or the picture of a window between two rooms
    ++painted;
    Behind     b;
    b.pane  = uint32_t(i);
    b.found = findRoom(world, p, kind, hasCounterFrame(*data,p), b);
    (kind==Street ? street : fromRoom)++;
    if(!b.found)
      continue;
    (kind==Street ? streetReal : innerReal)++;
    s.behind = int32_t(behind.size());
    behind.push_back(b);
    }
  // The halves of one window: where the rays of one half fail, it shows what the other half has
  const size_t probed = behind.size();
  for(size_t i=0; i<data->panes.size(); ++i) {
    auto& p = data->panes[i];
    auto& s = state[i];
    if(p.glass || p.style==WindowData::Stained || s.behind>=0 || s.kind==Ignore)
      continue;
    const Kind kind = Kind(s.kind);
    for(size_t r=0; r<probed; ++r) {
      auto&      q = data->panes[behind[r].pane];
      const Vec3 d = p.center - q.center;
      if(state[behind[r].pane].kind!=s.kind || d.quadLength()>120.f*120.f || std::abs(d.y)>60.f ||
         Vec3::dotProduct(p.normal,q.normal)<0.95f || std::abs(Vec3::dotProduct(d,q.normal))>15.f)
        continue;
      const Vec3  n     = Vec3::normalize(Vec3(q.normal.x, 0, q.normal.z));
      const Vec3  side  = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), n));
      const float depth = Vec3::dotProduct(d,n);
      const Vec3  shift = Vec3(-Vec3::dotProduct(d,side), -d.y, depth);
      Behind b = behind[r];
      b.pane  = uint32_t(i);
      b.wall += depth;
      b.lo   += shift;
      b.hi   += shift;
      s.behind = int32_t(behind.size());
      behind.push_back(b);
      (kind==Street ? streetReal : innerReal)++;
      break;
      }
    }
  // A window seen from a room shows what the level has behind its wall, also where the probe could not tell the open from
  // a room, as with the sectors of a house that reach out under its eaves. Without this, windows side by side showed
  // the street and a made up sky and ground. The faces of the wall are seen from behind from here and let the ray pass,
  // so it only has to start beyond the inner one
  size_t traced = 0;
  for(size_t i=0; i<data->panes.size(); ++i) {
    auto& p = data->panes[i];
    auto& s = state[i];
    if(p.glass || p.style==WindowData::Stained || s.kind!=Room || s.behind>=0)
      continue;
    Vec3 n(p.normal.x, 0, p.normal.z);
    if(n.length()<0.8f)
      continue;
    const Vec3 into = Vec3::normalize(n)*(-1.f);
    Behind b;
    b.pane  = uint32_t(i);
    b.found = true;
    const auto hit = world.physic()->ray(p.center + into*150.f, p.center);
    b.wall  = hit.hasCol ? std::clamp(Vec3::dotProduct(hit.v-p.center, into), 10.f, 80.f) : 40.f;
    b.out   = p.center + into*(b.wall+40.f);
    s.behind = int32_t(behind.size());
    behind.push_back(b);
    ++traced;
    }
  Log::i("windows: ",traced," more panes seen from a room show what is behind their wall");
  size_t holes = 0, bare = 0;
  for(size_t i=0; i<data->panes.size(); ++i) {
    if(data->panes[i].style!=WindowData::Opening || state[i].kind==Ignore)
      continue;
    ++holes;
    bare += state[i].behind<0 ? 1 : 0;
    }
  if(holes>0)
    Log::i("windows: ",bare," of ",holes," painted bare holes have nothing behind them and stay as the level has them");
  Log::i("windows: ",painted," painted panes: a real room behind ",streetReal," of ",street," seen from outside, the real ",
         "outside behind ",innerReal," of ",fromRoom," seen from a room, ",Application::tickCount()-time," ms");
  addShutters(world);
  addInner(world);
  }

// The lamps that stand in the room, or in front of the window of a room, nearest first
void WindowGlass::chooseLamps(const WorldView& view, const WindowData::Pane& p, Kind kind, Behind& b) const {
  const Vec3 n    = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z));
  const Vec3 side = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0), n));
  const Vec3 at   = kind==Street ? p.center - n*(0.5f*(b.lo.z+b.hi.z)) : b.out;

  std::vector<LightGroup::Near> near;
  view.lights().lightsNear(at, 900.f, near);
  if(kind==Street) {
    std::erase_if(near, [&](const LightGroup::Near& l) {
      const Vec3 rel = l.pos - p.center;
      const Vec3 at(Vec3::dotProduct(rel,side), rel.y, -Vec3::dotProduct(rel,n));
      return at.x<b.lo.x-20.f || at.x>b.hi.x+20.f || at.y<b.lo.y-20.f || at.y>b.hi.y+20.f ||
             at.z<b.lo.z-20.f || at.z>b.hi.z+20.f;
      });
    }
  // burning ones before those that are out
  std::sort(near.begin(), near.end(), [&at](const LightGroup::Near& a, const LightGroup::Near& b) {
    if(a.lit!=b.lit)
      return a.lit;
    return (a.pos-at).quadLength() < (b.pos-at).quadLength();
    });
  // a torch carried past does not make a lit room
  b.lit = std::any_of(near.begin(), near.begin()+ptrdiff_t(std::min<size_t>(near.size(),4)),
                      [](const LightGroup::Near& l) { return l.lit && !l.carried; });
  for(size_t i=0; i<4; ++i)
    b.lamps[i] = i<near.size() ? float(near[i].id) + (near[i].flame ? 0.5f : 0.f) : -1.f;
  }

void WindowGlass::update(World& world, const WorldView& view, const Vec3& camera, float strength, bool painted, bool rooms,
                         bool innerWindows, float range) {
  paneGpu.clear();
  vert.clear();
  draws.clear();
  apertures.clear();
  figures.clear();
  uploaded = false;

  const WindowData* d = world.windowData();
  if(d==nullptr || d->serial!=serial) {
    data   = d;
    serial = d!=nullptr ? d->serial : 0;
    state.assign(d!=nullptr ? d->panes.size() : 0, State());
    behind.clear();
    inner.clear();
    innerVert.clear();
    filters    = 0;
    shutters   = 0;
    if(d!=nullptr && world.windowHoles()!=nullptr)
      addFilters(*world.windowHoles());
    roomsKnown = false;
    textures.clear();
    if(d!=nullptr)
      for(auto& i:d->textures)
        textures.push_back(Resources::loadTexture(i));
    }
  if(data==nullptr || (strength<=0 && !painted))
    return;

  roomsUsed = painted && rooms;
  if(roomsUsed && !roomsKnown)
    findRooms(world);

  const uint64_t now = Application::tickCount();
  const float    dt  = lastTick==0 ? 0.f : std::min(float(now-lastTick)*0.001f, 0.1f);
  lastTick = now;
  ++frame;

  struct Item {
    uint32_t id;
    float    dist;
    float    fade; // of the pane as it is near by
    float    glow; // of the plain glow that takes its place far off
    };
  // by day no window glows, see night in window_pane.frag
  const bool  dark    = view.sky().sunLight().dir().y<0.16f;
  const float farGlow = std::max(GlowDist, 1.5f*range);
  std::vector<Item> items;
  const size_t count = !painted ? data->panes.size() :
                       (roomsUsed && innerWindows ? paneCount() : data->panes.size()+filters+(roomsUsed ? shutters : 0));
  for(size_t i=0; i<count; ++i) {
    auto& p = pane(i);
    if(p.glass ? strength<=0 : !painted)
      continue;
    const float max  = p.glass ? GlassDist : range;
    const float dist = (p.center-camera).length();
    const float fade = std::clamp((max-dist)/(0.25f*max), 0.f, 1.f);
    // the glass laid over an opening has the real lit room behind it
    const bool  filter = i>=data->panes.size() && i<data->panes.size()+filters;
    float       glow   = 0;
    if(!p.glass && !filter && dark && state[i].kind!=Room)
      glow = (1.f-fade)*std::clamp((farGlow-dist)/(0.25f*farGlow), 0.f, 1.f);
    if(fade>0 || glow>0)
      items.push_back({uint32_t(i), dist, fade, glow});
    }
  // nearest first: what does not fit is left out from far away
  std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.dist<b.dist; });

  int looks = Looks;
  for(auto& i:items) {
    auto& s = state[i.id];
    if(s.kind<0 && looks>0) {
      look(world, i.id);
      --looks;
      }
    }
  std::erase_if(items, [this](const Item& i) {
    return state[i.id].kind<0 || state[i.id].kind==Ignore || isBareHole(i.id) ||
           (i.fade<=0 && state[i.id].kind!=Street);
    });

  const Vec3 toSun    = view.mainLight().dir();
  int        rays     = Looks;
  size_t     vertices = 0, used = 0;
  for(auto& it:items) {
    auto& p    = pane(it.id);
    auto& s    = state[it.id];
    auto  kind = Kind(s.kind);
    if(used>=MaxPanes)
      break;

    // the sun on the pane: through it into the room one looks at, or mirrored in it
    const bool  through = (kind==Real || kind==Room);
    const float facing  = Vec3::dotProduct(toSun, p.normal)*(through ? -1.f : 1.f);
    if(kind!=Backlit && it.fade>0 && ((s.sun<0 && rays>0) || (frame+it.id)%64==0)) {
      // the wall of a house is about that thick
      const Vec3 from = p.center + p.normal*(through ? -100.f : 8.f);
      const bool lit  = facing>0.05f && toSun.y>0 && !blocked(world, from, from+toSun*20000.f);
      if(s.sun<0)
        --rays;
      s.sun = lit ? 1.f : 0.f;
      }
    Behind* real = roomsUsed && s.behind>=0 ? &behind[size_t(s.behind)] : nullptr;
    if(real!=nullptr && (real->lampsAt==0 || (frame+it.id)%64==32)) {
      chooseLamps(view, p, kind, *real);
      real->lampsAt = frame;
      }
    // A real room is lit by its own lamps, a made up one while somebody keeps a fire behind the window. People walk about:
    // a made up room that is watched in the dark stays as it was first seen
    const bool watched = s.seen!=0 && s.seen+1==frame;
    if(real!=nullptr && kind==Street)
      s.inhabited = real->lit;
    else if(kind!=Backlit && kind!=Real && (!watched || ((!dark || it.dist>HoldDist) && (frame+it.id)%32==0)))
      s.inhabited = world.fires().isInhabited(p.center, p.normal, PeopleDist);
    const float to = s.inhabited ? 1.f : 0.f;
    if(!watched)
      s.lamp = to; // nobody has seen it go on
    else
      s.lamp += std::clamp(to-s.lamp, -dt*0.7f, dt*0.7f);
    s.seen = frame;

    // far off only what is lit is drawn
    if(it.fade<=0 && s.lamp<=0)
      continue;
    if(vertices+p.vertexCount>MaxVertices)
      break;
    vertices += p.vertexCount;
    items[used++] = it;
    }
  items.resize(used);
  std::sort(items.begin(), items.end(), [this](const Item& a, const Item& b) {
    return pane(a.id).texture < pane(b.id).texture;
    });

  for(auto& it:items) {
    auto&   p       = pane(it.id);
    auto&   s       = state[it.id];
    auto    kind    = Kind(s.kind);
    Behind* real    = roomsUsed && s.behind>=0 ? &behind[size_t(s.behind)] : nullptr;
    const bool  through = (kind==Real || kind==Room);
    const float facing  = Vec3::dotProduct(toSun, p.normal)*(through ? -1.f : 1.f);

    // light that falls out of the pane towards the side one looks at
    Vec3  dir;
    float mode = 0;
    if(kind==Backlit) {
      dir  = p.normal - Vec3(0,0.9f,0);
      mode = 1;
      }
    else if(through && s.sun>0 && facing>0.1f) {
      dir  = toSun*(-1.f);
      mode = 2;
      }
    else if(kind==Street && s.lamp>0) {
      dir  = p.normal - Vec3(0,1.f,0);
      mode = 3;
      }
    // the sun and the lamps come through an opening by themselves
    const bool filter = it.id>=data->panes.size() && it.id<data->panes.size()+filters;
    if(filter || it.fade<=0)
      mode = 0;
    dir = dir.length()>0 ? Vec3::normalize(dir) : Vec3(0,-1,0);
    // the light is followed down to the floor
    // The shader draws the pane along the light without fading it with the distance. A lamp behind a window does not
    // reach far: else a high window threw a round spot on a house across the square
    const float reach = std::clamp(s.height/std::max(-dir.y, 0.2f) + 300.f, 500.f, mode==3 ? 650.f : 3000.f);

    const float seed = std::fmod(std::abs(p.center.x*0.0137f + p.center.y*0.0291f + p.center.z*0.0173f), 1.f);
    const float amp  = it.fade*(p.glass ? strength : 1.f);

    Gpu g;
    g.center = Vec4(p.center.x, p.center.y, p.center.z, float(kind));
    g.u      = Vec4(p.u.x, p.u.y, p.u.z, float(p.style));
    g.v      = Vec4(p.v.x, p.v.y, p.v.z, std::max(s.sun,0.f));
    g.normal = Vec4(p.normal.x, p.normal.y, p.normal.z, s.lamp);
    g.uv     = Vec4(p.uv.x, p.uv.y, p.uvU.x, p.uvU.y);
    g.uvV    = Vec4(p.uvV.x, p.uvV.y, seed, amp);
    g.light  = Vec4(dir.x, dir.y, dir.z, mode);
    g.more   = Vec4(reach, 0, it.glow, 0);
    g.boxLo  = Vec4();
    g.boxHi  = Vec4();
    g.lamps  = Vec4(-1,-1,-1,-1);
    if(real!=nullptr) {
      g.boxLo = Vec4(real->lo.x, real->lo.y, real->lo.z, real->wall);
      g.boxHi = Vec4(real->hi.x, real->hi.y, real->hi.z, 1);
      g.lamps = Vec4(real->lamps[0], real->lamps[1], real->lamps[2], real->lamps[3]);
      }

    if(draws.empty() || draws.back().texture!=p.texture)
      draws.push_back({p.texture, uint32_t(paneGpu.size()), 0, uint32_t(vert.size()), 0});
    const float id = float(paneGpu.size());
    const Vec3* at = paneVertices(p, it.id);
    for(uint32_t i=0; i<p.vertexCount; ++i) {
      const Vec3& v = at[i];
      vert.emplace_back(v.x, v.y, v.z, id);
      }
    // somebody can be seen in a room from outside, or outside from a room, if the pane faces the eye and is near
    const Vec3 toEye = camera - p.center;
    if(real!=nullptr && it.dist<FigureDist && Vec3::dotProduct(toEye, p.normal)>0 &&
       (kind==Street || kind==Room) && p.style!=WindowData::Stained) {
      Aperture a;
      a.center = p.center;
      a.into   = Vec3::normalize(Vec3(p.normal.x, 0, p.normal.z))*(-1.f);
      a.side   = Vec3::normalize(Vec3::crossProduct(a.into, Vec3(0,1,0)));
      a.radius = p.u.length() + p.v.length();
      if(kind==Street) {
        a.lo = real->lo;
        a.hi = real->hi;
        } else {
        a.lo = Vec3(-FigureDist, -FigureDist, real->wall);
        a.hi = Vec3( FigureDist,  FigureDist, FigureDist);
        }
      apertures.push_back(a);
      }
    paneGpu.push_back(g);
    draws.back().paneCount++;
    draws.back().vertexCount += p.vertexCount;
    }

  findFigures(view, camera);
  if(!figures.empty())
    for(auto& i:paneGpu)
      i.more.y = 1;
  }

void WindowGlass::findFigures(const WorldView& view, const Vec3& camera) {
  if(apertures.empty() || Shaders::inst().windowPaneRq.isEmpty())
    return;
  // no window shows anybody farther off than twice FigureDist, give or take the size of a figure
  view.findFigures(figures, camera, 2.f*FigureDist+500.f, [this, &camera](const Vec3& pos, float r) {
    const Vec3  toFig = pos - camera;
    const float far   = toFig.length();
    for(auto& a:apertures) {
      const Vec3 rel = pos - a.center;
      const Vec3 at(Vec3::dotProduct(rel,a.side), rel.y, Vec3::dotProduct(rel,a.into));
      if(at.x<a.lo.x-r || at.x>a.hi.x+r || at.y<a.lo.y-r || at.y>a.hi.y+r || at.z<a.lo.z-r || at.z>a.hi.z+r)
        continue;
      // and it has to lie behind the pane as seen from the eye
      const Vec3  toPane = a.center - camera;
      const float near   = toPane.length();
      if(far<=r || near<=a.radius)
        return true;
      const float open  = std::asin(a.radius/near) + std::asin(r/far);
      const float angle = std::acos(std::clamp(Vec3::dotProduct(toPane,toFig)/(near*far), -1.f, 1.f));
      if(angle<=open)
        return true;
      }
    return false;
    });
  }

void WindowGlass::drawFigures(Encoder<CommandBuffer>& cmd, WorldView& view, FigureLayer& layer) {
  if(figures.empty())
    return;
  cmd.setDebugMarker("Window figures");
  cmd.setFramebuffer({{layer.albedo,   Vec4(), Tempest::Preserve},
                      {layer.normal,   Vec4(), Tempest::Preserve},
                      {layer.distance, Vec4(), Tempest::Preserve}},
                     {layer.depth, 1.f, Tempest::Discard});
  view.drawFigures(cmd, figures);
  }

void WindowGlass::upload(uint8_t fId) {
  if(uploaded)
    return;
  uploaded = true;
  auto& device = Resources::device();
  if(paneSsbo[fId].isEmpty()) {
    paneSsbo[fId] = device.ssbo(BufferHeap::Upload, Tempest::Uninitialized, MaxPanes*sizeof(Gpu));
    vertSsbo[fId] = device.ssbo(BufferHeap::Upload, Tempest::Uninitialized, MaxVertices*sizeof(Vec4));
    }
  paneSsbo[fId].update(paneGpu.data(), 0, paneGpu.size()*sizeof(Gpu));
  vertSsbo[fId].update(vert.data(),    0, vert.size()*sizeof(Vec4));
  }

void WindowGlass::drawLight(Encoder<CommandBuffer>& cmd, uint8_t fId, const LightInput& in) {
  if(isEmpty())
    return;
  upload(fId);
  auto& shaders = Shaders::inst();

  cmd.setDebugMarker("Window light");
  cmd.setPushData(&in.originLwc, sizeof(in.originLwc));
  cmd.setBinding(0, in.scene);
  cmd.setBinding(1, paneSsbo[fId]);
  cmd.setBinding(3, in.diffuse, Sampler::nearest());
  cmd.setBinding(4, in.normal,  Sampler::nearest());
  cmd.setBinding(5, in.depth,   Sampler::nearest());
  const bool shadows = in.tlas!=nullptr && !in.tlas->isEmpty() && in.capsules!=nullptr && !shaders.windowLightRq.isEmpty();
  if(shadows) {
    cmd.setBinding(6,  *in.tlas);
    cmd.setBinding(12, *in.capsules);
    }
  for(auto& i:draws) {
    if(textures[i.texture]==nullptr)
      continue;
    cmd.setBinding(2, *textures[i.texture], Sampler::trillinear());
    cmd.setPipeline(shadows ? shaders.windowLightRq : shaders.windowLight);
    cmd.draw(nullptr, 0, 36, i.firstPane, i.paneCount);
    }
  }

void WindowGlass::drawPanes(Encoder<CommandBuffer>& cmd, uint8_t fId, const SceneGlobals& scene, const Attachment& skyLut,
                            const StorageImage& irradiance, const FigureLayer& figureLayer,
                            const StorageBuffer* flames, const StorageImage* fireNoise, Attachment& color,
                            ZBuffer& depth) {
  if(isEmpty())
    return;
  upload(fId);
  auto& shaders = Shaders::inst();

  // the traced scene is built a frame after it is first asked for
  const bool traced = roomsUsed && !shaders.windowPaneRq.isEmpty() && !scene.rtScene.tlas.isEmpty() && scene.lights!=nullptr &&
                      flames!=nullptr && fireNoise!=nullptr;

  cmd.setDebugMarker("Window panes");
  cmd.setFramebuffer({{color, Tempest::Preserve, Tempest::Preserve}}, {depth, Tempest::Preserve, Tempest::Preserve});
  cmd.setBinding(0, scene.uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, paneSsbo[fId]);
  cmd.setBinding(3, vertSsbo[fId]);
  cmd.setBinding(4, skyLut, Sampler::bilinear(ClampMode::ClampToEdge));
  if(traced) {
    cmd.setBinding(5,  *scene.lights);
    cmd.setBinding(6,  scene.rtScene.tlas);
    cmd.setBinding(7,  Sampler::bilinear());
    cmd.setBinding(8,  scene.rtScene.tex);
    cmd.setBinding(9,  scene.rtScene.vbo);
    cmd.setBinding(10, scene.rtScene.ibo);
    cmd.setBinding(11, scene.rtScene.rtDesc);
    cmd.setBinding(12, irradiance);
    if(!figures.empty()) {
      cmd.setBinding(13, figureLayer.albedo,   Sampler::nearest());
      cmd.setBinding(14, figureLayer.normal,   Sampler::nearest());
      cmd.setBinding(15, figureLayer.distance, Sampler::nearest());
      } else {
      cmd.setBinding(13, Resources::fallbackBlack());
      cmd.setBinding(14, Resources::fallbackImage());
      cmd.setBinding(15, Resources::fallbackBlack());
      }
    cmd.setBinding(16, *flames);
    cmd.setBinding(17, *fireNoise, Sampler::bilinear());
    }
  for(auto& i:draws) {
    if(textures[i.texture]==nullptr)
      continue;
    cmd.setBinding(2, *textures[i.texture], Sampler::trillinear());
    cmd.setPipeline(traced ? shaders.windowPaneRq : shaders.windowPane);
    cmd.draw(nullptr, i.firstVert, i.vertexCount);
    }
  }
