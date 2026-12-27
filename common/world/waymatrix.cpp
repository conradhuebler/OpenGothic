#include "waymatrix.h"

#include <Tempest/Log>
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

#include "game/serialize.h"

#include "utils/dbgpainter.h"
#include "world/objects/interactive.h"
#include "world.h"

using namespace Tempest;

static std::string upperCase(std::string_view src) {
  std::string ret(src);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

WayMatrix::WayMatrix(World* world, const zenkit::WayNet& dat)
  :world(world) {
  std::unordered_map<const zenkit::WayPoint*,size_t> id;
  id.reserve(dat.points.size());
  wayPoints.resize(dat.points.size());
  for(size_t i=0; i<wayPoints.size(); ++i){
    wayPoints[i] = WayPoint(*dat.points[i]);
    id.emplace(dat.points[i].get(),i);
    }

  auto find = [&](const zenkit::WayPoint* p) {
    auto it = id.find(p);
    return it==id.end() ? dat.points.size() : it->second;
    };
  edges.resize(dat.edges.size());
  for(size_t i=0; i<edges.size(); ++i){
    WayEdge e = {};
    e.a = find(dat.edges[i].first .get());
    e.b = find(dat.edges[i].second.get());
    edges[i] = e;
    }

  heap.reserve(256);
  }

void WayMatrix::Grid::build(const std::vector<Vec3>& at) {
  first.clear();
  item.clear();
  w = h = 0;
  if(at.empty())
    return;
  float x1 = at[0].x, z1 = at[0].z;
  x0 = x1;
  z0 = z1;
  for(auto& p:at) {
    x0 = std::min(x0,p.x); x1 = std::max(x1,p.x);
    z0 = std::min(z0,p.z); z1 = std::max(z1,p.z);
    }
  if(!std::isfinite(x0) || !std::isfinite(x1) || !std::isfinite(z0) || !std::isfinite(z1))
    return; // the searches then look at every point
  // about a point a cell, so that a search from an empty stretch of the level does not walk more cells than points
  cell = std::max(1000.f, float(std::sqrt(double(x1-x0)*double(z1-z0)/double(at.size()))));
  w = int((x1-x0)/cell)+1;
  h = int((z1-z0)/cell)+1;

  auto cellOf = [this](const Vec3& p) {
    const int x = std::clamp(cellX(p.x),0,w-1), z = std::clamp(cellZ(p.z),0,h-1);
    return size_t(z)*size_t(w)+size_t(x);
    };
  first.assign(size_t(w)*size_t(h)+1,0);
  for(auto& p:at)
    ++first[cellOf(p)+1];
  for(size_t i=1; i<first.size(); ++i)
    first[i] += first[i-1];
  item.resize(at.size());
  auto next = first;
  for(size_t i=0; i<at.size(); ++i)
    item[next[cellOf(at[i])]++] = uint32_t(i);
  }

int WayMatrix::Grid::cellX(float x) const {
  return int(std::floor(std::clamp((x-x0)/cell,-4.e6f,4.e6f)));
  }

int WayMatrix::Grid::cellZ(float z) const {
  return int(std::floor(std::clamp((z-z0)/cell,-4.e6f,4.e6f)));
  }

void WayMatrix::buildGrids() {
  // a removed way point keeps its number; it is put where no search comes by, see findWayPoint
  std::vector<Vec3> at;
  at.reserve(wayPoints.size());
  Vec3 any;
  for(auto& w:wayPoints)
    if(!w.removed) {
      any = w.pos;
      break;
      }
  for(auto& w:wayPoints)
    at.push_back(w.removed ? any : w.pos);
  wayGrid.build(at);

  at.clear();
  for(auto* w:indexPoints)
    at.push_back(w->pos);
  allGrid.build(at);
  }

void WayMatrix::buildIndex() {
  indexPoints.clear();
  adjustWaypoints(wayPoints);
  adjustWaypoints(freePoints);
  adjustWaypoints(startPoints);
  std::sort(indexPoints.begin(),indexPoints.end(),[](const WayPoint* a,const WayPoint* b){
    return a->name<b->name;
    });

  for(auto& i:edges) {
    if(i.a<wayPoints.size() && i.b<wayPoints.size()) {
      auto& a = wayPoints[i.a];
      auto& b = wayPoints[i.b];

      a.connect(b);
      b.connect(a);
      }
    }

  if(world!=nullptr)
    calculateLadderPoints();
  indexed = true;
  buildGrids();
  }

// The nearest way point the filter takes; of several equally near, the first of the level. The cells are searched in
// rings around the place, until no ring further out can hold a nearer point.
const WayPoint *WayMatrix::findWayPoint(const Vec3& at, const std::function<bool(const WayPoint&)>& filter) const {
  const WayPoint* ret  = nullptr;
  float           dist = std::numeric_limits<float>::max();
  uint32_t        best = 0;
  auto& g = wayGrid;
  if(g.w==0 || !std::isfinite(at.x) || !std::isfinite(at.z)) {
    for(auto& w:wayPoints) {
      const float l = (w.pos - at).quadLength();
      if(l>=dist || w.removed)
        continue;
      if(!filter(w))
        continue;
      ret  = &w;
      dist = l;
      }
    return ret;
    }

  auto visit = [&](int x, int z) {
    const size_t c = size_t(z)*size_t(g.w)+size_t(x);
    for(uint32_t i=g.first[c]; i<g.first[c+1]; ++i) {
      const uint32_t id = g.item[i];
      auto&          w  = wayPoints[id];
      const float    l  = (w.pos - at).quadLength();
      if(l>dist || (l==dist && (ret==nullptr || id>best)) || w.removed)
        continue;
      if(!filter(w))
        continue;
      ret  = &w;
      dist = l;
      best = id;
      }
    };
  const int cx = g.cellX(at.x), cz = g.cellZ(at.z);
  const int r0 = std::max({0, -cx, cx-(g.w-1), -cz, cz-(g.h-1)});
  const int r1 = std::max({cx, g.w-1-cx, cz, g.h-1-cz});
  for(int r=r0; r<=r1; ++r) {
    for(int z=std::max(cz-r,0); z<=std::min(cz+r,g.h-1); ++z) {
      if(z==cz-r || z==cz+r) {
        for(int x=std::max(cx-r,0); x<=std::min(cx+r,g.w-1); ++x)
          visit(x,z);
        continue;
        }
      if(cx-r>=0)
        visit(cx-r,z);
      if(cx+r<g.w && r>0)
        visit(cx+r,z);
      }
    // what lies further out is at least r cells away; one cm for the rounding of the cells
    const float reach = float(r)*g.cell-1.f;
    if(ret!=nullptr && reach>0 && dist<reach*reach)
      break;
    }
  return ret;
  }

const WayPoint *WayMatrix::findFreePoint(const Vec3& at, std::string_view name, const std::function<bool(const WayPoint&)>& filter) const {
  auto&  index = findFpIndex(name);
  return findFreePoint(at,index,filter);
  }

const WayPoint *WayMatrix::findNextPoint(const Vec3& at) const {
  const WayPoint* ret   = nullptr;
  float           dist  = distanceThreshold;

  dist*=dist;
  auto& g = allGrid;
  if(g.w==0 || !std::isfinite(at.x) || !std::isfinite(at.z)) {
    for(auto pw:indexPoints){
      auto& w  = *pw;
      auto  dp = w.position()-at;
      float l  = dp.quadLength();

      if(l<dist && !w.isLocked()) {
        ret  = &w;
        dist = l;
        }
      }
    return ret;
    }
  // of several equally near the first by name, as the points are sorted
  uint32_t best = 0;
  const int x0 = std::max(g.cellX(at.x-distanceThreshold),0), x1 = std::min(g.cellX(at.x+distanceThreshold),g.w-1);
  const int z0 = std::max(g.cellZ(at.z-distanceThreshold),0), z1 = std::min(g.cellZ(at.z+distanceThreshold),g.h-1);
  for(int z=z0; z<=z1; ++z)
    for(int x=x0; x<=x1; ++x) {
      const size_t c = size_t(z)*size_t(g.w)+size_t(x);
      for(uint32_t i=g.first[c]; i<g.first[c+1]; ++i) {
        const uint32_t id = g.item[i];
        auto&          w  = *indexPoints[id];
        const float    l  = (w.position()-at).quadLength();
        if((l<dist || (l==dist && ret!=nullptr && id<best)) && !w.isLocked()) {
          ret  = &w;
          dist = l;
          best = id;
          }
        }
      }
  return ret;
  }

void WayMatrix::setOnGround(WayPoint& w) {
  w.groundPos = w.pos; // some way-point are underground
  if(world==nullptr)
    return;
  auto ray = world->physic()->landRay(w.position());
  //NOTE: what about water?
  if(ray.hasCol)
    w.groundPos = ray.v;
  }

void WayMatrix::insertIndex(WayPoint& w) {
  auto it = std::upper_bound(indexPoints.begin(),indexPoints.end(),&w,[](const WayPoint* a,const WayPoint* b){
    return a->name<b->name;
    });
  indexPoints.insert(it,&w);
  fpIndex.clear();
  buildGrids();
  }

void WayMatrix::addFreePoint(const Vec3& pos, const Vec3& dir, std::string_view name) {
  auto& w = freePoints.emplace_back(pos,dir,name,true);
  if(indexed) {
    // an object the scripts insert after the level is loaded
    setOnGround(w);
    insertIndex(w);
    }
  }

WayPoint* WayMatrix::findExact(std::string_view name) {
  auto it = std::lower_bound(indexPoints.begin(),indexPoints.end(),name,[](const WayPoint* a, std::string_view b){
    return a->name<b;
    });
  WayPoint* ret = nullptr;
  for(; it!=indexPoints.end() && name==(*it)->name; ++it) {
    if(!(*it)->isFreePoint())
      return *it;
    if(ret==nullptr)
      ret = *it;
    }
  return ret;
  }

const WayPoint* WayMatrix::implAdd(const Vec3& pos, const Vec3& dir, std::string_view name, bool spot) {
  if(name.empty() || !indexed || findExact(name)!=nullptr)
    return nullptr;
  auto& w = spot ? freePoints.emplace_back(pos,dir,name,true) : wayPoints.emplace_back(pos,dir,name,false);
  setOnGround(w);
  insertIndex(w);
  return &w;
  }

bool WayMatrix::implRemove(std::string_view name) {
  auto* w = findExact(name);
  if(w==nullptr)
    return false;
  for(auto& c:w->connections())
    c.point->disconnect(*w);
  w->clearConn();
  w->removed = true;
  indexPoints.erase(std::find(indexPoints.begin(),indexPoints.end(),w));
  fpIndex.clear();
  buildGrids();
  return true;
  }

bool WayMatrix::implConnect(std::string_view na, std::string_view nb, bool on) {
  auto* a = findExact(na);
  auto* b = findExact(nb);
  if(a==nullptr || b==nullptr || a==b || a->isFreePoint() || b->isFreePoint() || a->hasConn(*b)==on)
    return false;
  if(on) {
    a->connect(*b);
    b->connect(*a);
    return a->hasConn(*b); // not if they are at the same place
    }
  a->disconnect(*b);
  b->disconnect(*a);
  return true;
  }

static std::pair<std::string,std::string> linkOf(std::string_view a, std::string_view b) {
  auto l = std::make_pair(upperCase(a),upperCase(b));
  if(l.second<l.first)
    std::swap(l.first,l.second);
  return l;
  }

const WayPoint* WayMatrix::addWayPoint(const Vec3& pos, const Vec3& dir, std::string_view name) {
  const auto n   = upperCase(name);
  auto*      ret = implAdd(pos,dir,n,false);
  if(ret!=nullptr)
    added.push_back({n,pos,dir,false});
  return ret;
  }

const WayPoint* WayMatrix::addSpot(const Vec3& pos, const Vec3& dir, std::string_view name) {
  const auto n   = upperCase(name);
  auto*      ret = implAdd(pos,dir,n,true);
  if(ret!=nullptr)
    added.push_back({n,pos,dir,true});
  return ret;
  }

bool WayMatrix::removePoint(std::string_view name) {
  const auto n = upperCase(name);
  if(!implRemove(n))
    return false;
  // a point of the scripts is forgotten, one of the level is noted as gone
  if(std::erase_if(added, [&n](const Added& a) { return a.name==n; })==0)
    removed.push_back(n);
  auto with = [&n](const Link& l) { return l.first==n || l.second==n; };
  std::erase_if(linked,  with);
  std::erase_if(unlinked,with);
  return true;
  }

bool WayMatrix::connect(std::string_view a, std::string_view b) {
  const auto l = linkOf(a,b);
  if(!implConnect(l.first,l.second,true))
    return false;
  if(std::erase(unlinked,l)==0)
    linked.push_back(l);
  return true;
  }

bool WayMatrix::disconnect(std::string_view a, std::string_view b) {
  const auto l = linkOf(a,b);
  if(!implConnect(l.first,l.second,false))
    return false;
  if(std::erase(linked,l)==0)
    unlinked.push_back(l);
  return true;
  }

bool WayMatrix::hasChanges() const {
  return !added.empty() || !removed.empty() || !linked.empty() || !unlinked.empty();
  }

void WayMatrix::save(Serialize& fout, std::string_view world) const {
  if(!hasChanges())
    return;
  fout.setEntry("worlds/",world,"/wayNet");
  fout.write(uint32_t(1));
  fout.write(uint32_t(removed.size()));
  for(auto& n:removed)
    fout.write(n);
  fout.write(uint32_t(added.size()));
  for(auto& a:added)
    fout.write(a.name,a.pos,a.dir,uint8_t(a.spot));
  for(auto* list:{&linked,&unlinked}) {
    fout.write(uint32_t(list->size()));
    for(auto& l:*list)
      fout.write(l.first,l.second);
    }
  }

void WayMatrix::load(Serialize& fin, std::string_view world) {
  if(hasChanges() || !fin.setEntry("worlds/",world,"/wayNet"))
    return;
  uint32_t version = 0, sz = 0;
  fin.read(version);
  if(version!=1)
    return;
  fin.read(sz);
  for(uint32_t i=0; i<sz; ++i) {
    std::string n;
    fin.read(n);
    if(implRemove(n))
      removed.push_back(std::move(n));
    }
  fin.read(sz);
  for(uint32_t i=0; i<sz; ++i) {
    Added   a;
    uint8_t spot = 0;
    fin.read(a.name,a.pos,a.dir,spot);
    a.spot = spot!=0;
    if(implAdd(a.pos,a.dir,a.name,a.spot)!=nullptr)
      added.push_back(std::move(a));
    }
  for(auto* list:{&linked,&unlinked}) {
    fin.read(sz);
    for(uint32_t i=0; i<sz; ++i) {
      Link l;
      fin.read(l.first,l.second);
      if(implConnect(l.first,l.second,list==&linked))
        list->push_back(std::move(l));
      }
    }
  }

void WayMatrix::addStartPoint(const Vec3& pos, const Vec3& dir, std::string_view name) {
  startPoints.emplace_back(pos,dir,name,true);
  }

void WayMatrix::forEachPoint(const std::function<void(const WayPoint&)>& f) const {
  for(auto* list:{&wayPoints,&freePoints,&startPoints})
    for(auto& p:*list)
      if(!p.removed)
        f(p);
  }

const WayPoint &WayMatrix::startPoint() const {
  if(startPoints.size()>0)
    return startPoints[0];

  for(auto& i:freePoints)
    if(i.name=="START_GOTHIC2")
      return i;

  for(auto& i:freePoints)
    if(i.name=="START")
      return i;

  static WayPoint p(Vec3(),"START");
  return p;
  }

static const WayPoint& noDeadPoint() {
  static WayPoint p(Vec3(-1000,-1000,-1000),"TOT");
  return p;
  }

const WayPoint& WayMatrix::deadPoint() const {
  auto it = std::lower_bound(indexPoints.begin(),indexPoints.end(),"TOT",[](const WayPoint* a, std::string_view b){
    return a->name<b;
    });
  if(it!=indexPoints.end() && (*it)->name=="TOT")
    return **it;
  return noDeadPoint();
  }

bool WayMatrix::hasDeadPoint() const {
  return &deadPoint()!=&noDeadPoint();
  }

const WayPoint* WayMatrix::findWayPoint(std::string_view name) const {
  auto it = std::lower_bound(indexPoints.begin(),indexPoints.end(),name,[](const WayPoint* a, std::string_view b){
    return a->name<b;
    });
  // a way point can share its name with a free point or with a start point (CoM: START_KM): the index is not stable between them
  for(; it!=indexPoints.end() && name==(*it)->name; ++it)
    if(!(*it)->isFreePoint())
      return *it;
  return nullptr;
  }

const WayPoint* WayMatrix::findPoint(std::string_view name, bool inexact) const {
  if(name.empty())
    return nullptr;
  for(size_t i=0; i<startPoints.size(); ++i) {
    auto& sp = startPoints[startPoints.size()-1-i];
    if(name==sp.name)
      return &sp;
    }
  auto it = std::lower_bound(indexPoints.begin(),indexPoints.end(),name,[](const WayPoint* a, std::string_view b){
    return a->name<b;
    });
  if(it!=indexPoints.end() && name==(*it)->name)
    return *it;
  if(!inexact)
    return nullptr;
  // a way point before a free point: Velaya's AI_Teleport(Rukhar,"TAVERNE") must not take him to FP_ITEM_NW_TAVERNE_01, on top of the furniture
  const WayPoint* fp = nullptr;
  for(auto i:indexPoints) {
    if(!i->checkName(name))
      continue;
    if(!i->isFreePoint())
      return i;
    if(fp==nullptr)
      fp = i;
    }
  return fp;
  }

void WayMatrix::marchPoints(DbgPainter &p) const {
  static bool ddraw=false;
  if(!ddraw)
    return;
  static bool fp = true;
  static bool sp = false;
  auto *ppoints = &wayPoints;
  if (fp)
    ppoints = &freePoints;
  if (sp)
    ppoints = &startPoints;

  auto &points = *ppoints;
  int id = 0;
  for(auto& i:points) {
    float x = i.pos.x, y = i.pos.y, z = i.pos.z;
    p.mvp.project(x,y,z);
    if(z<0.f || z>1.f)
      continue;

    x = (0.5f*x+0.5f)*float(p.w);
    y = (0.5f*y+0.5f)*float(p.h);

    p.setBrush(Tempest::Color(1,0,0,1));
    p.painter.drawRect(int(x),int(y),4,4);

    p.drawText(int(x),int(y),(i.name+" #"+std::to_string(id)).c_str());
    ++id;
    }
  }

void WayMatrix::adjustWaypoints(std::deque<WayPoint> &wp) {
  for(auto& w:wp) {
    setOnGround(w);
    indexPoints.push_back(&w);
    }
  }

void WayMatrix::calculateLadderPoints() {
  static const float dist = 100.f;
  for(uint32_t i=0;;++i) {
    auto inter = world->mobsiById(i);
    if(inter==nullptr)
      break;
    if(!inter->isLadder())
      continue;
    auto box = inter->bBox();
    for(auto& e:edges) {
      if(e.a>=wayPoints.size() || e.b>=wayPoints.size() || e.a==e.b)
        continue;
      auto& a     = wayPoints[e.a], b    = wayPoints[e.b];
      Vec3  posA  = a.position(),   posB = b.position();
      Vec3  dTopA = box[1] - posA;
      Vec3  dBotA = box[0] - posA;
      Vec3  dBA   = posB - posA;
      if(dBA.x<0)
        std::swap(dTopA.x,dBotA.x);
      if(dBA.y<0)
        std::swap(dTopA.y,dBotA.y);
      if(dBA.z<0)
        std::swap(dTopA.z,dBotA.z);
      float max = std::min({dTopA.x/dBA.x,dTopA.y/dBA.y,dTopA.z/dBA.z});
      float min = std::max({dBotA.x/dBA.x,dBotA.y/dBA.y,dBotA.z/dBA.z});
      if(max<min || max<0.f || min>1.f)
        continue;
      float dy = 0.5f * std::abs(box[0].y+box[1].y-posA.y-posB.y);
      if(dy<dist) {
        wayPoints[e.a].ladder = inter;
        wayPoints[e.b].ladder = inter;
        break;
        }
      }
    }
  }

const WayMatrix::FpIndex &WayMatrix::findFpIndex(std::string_view name) const {
  auto it = std::lower_bound(fpIndex.begin(),fpIndex.end(),name,[](FpIndex& l, std::string_view r){
    return l.key<r;
    });
  if(it!=fpIndex.end() && it->key==name){
    return *it;
    }

  FpIndex id;
  id.key = name;
  for(auto& w:freePoints){
    if(w.removed || !w.checkName(name))
      continue;
    id.index.push_back(&w);
    }
  // TODO: good index, not sort by 'x' :)
  std::sort(id.index.begin(),id.index.end(),[](const WayPoint* a,const WayPoint* b){
    return a->pos.x < b->pos.x;
    });

  it = fpIndex.insert(it,std::move(id));
  return *it;
  }

const WayPoint *WayMatrix::findFreePoint(const Vec3& at, const FpIndex& ind,
                                         const std::function<bool(const WayPoint&)>& filter) const {
  float R = distanceThreshold;
  auto b = std::lower_bound(ind.index.begin(),ind.index.end(), at.x-R ,[](const WayPoint *a, float b){
    return a->pos.x < b;
    });
  auto e = std::upper_bound(ind.index.begin(),ind.index.end(), at.x+R ,[](float a,const WayPoint *b){
    return a < b->pos.x;
    });

  const WayPoint* ret=nullptr;
  auto  count = std::distance(b,e);(void) count;
  float dist  = R*R;
  for(auto i=b;i!=e;++i){
    auto& w  = **i;
    if(!w.isFreePoint())
      continue;
    float l = (w.pos - at).quadLength();
    if(l>=dist)
      continue;
    if(!filter(w))
      continue;
    ret  = &w;
    dist = l;
    }
  return ret;
  }

int32_t WayMatrix::wayLength(const WayPoint& a, const WayPoint& b, int32_t len) const {
  // long enough that every other way is taken, short enough that a way through stays if there is none
  static const int32_t detour = 1000000;
  for(auto& [at,r]:blocks) {
    const float dx = b.pos.x-a.pos.x, dz = b.pos.z-a.pos.z;
    const float l2 = dx*dx+dz*dz;
    const float t  = l2>0 ? std::clamp(((at.x-a.pos.x)*dx+(at.z-a.pos.z)*dz)/l2, 0.f, 1.f) : 0.f;
    const float x  = a.pos.x+dx*t-at.x, z = a.pos.z+dz*t-at.z;
    if(x*x+z*z<r*r && std::abs(a.pos.y+(b.pos.y-a.pos.y)*t-at.y)<200.f)
      return len+detour;
    }
  return len;
  }

WayPath WayMatrix::wayTo(const WayPoint** begin, size_t beginSz, const Tempest::Vec3 exactBegin, const WayPoint& end) const {
  if(beginSz==0)
    return WayPath();

  if(end.isFreePoint()) {
    if(!end.isConnected()) {
      // free-point
      WayPath ret;
      ret.add(end);
      return ret;
      }
    return WayPath();
    }

  pathGen++;
  if(pathGen==0){
    // new cycle
    for(auto& i:wayPoints)
      i.pathGen=0;
    pathGen = 1;
    }

  // Shortest way from the goal to every point the walker may begin with. E. W. Dijkstra, "A note on two problems in
  // connexion with graphs", Numerische Mathematik 1 (1959) 269-271, https://doi.org/10.1007/BF01386390
  // A point is final when it leaves the heap; a label alone is not: a way over more, but shorter edges can follow.
  auto longer = [](const std::pair<int32_t,const WayPoint*>& a, const std::pair<int32_t,const WayPoint*>& b) {
    return a>b;
    };
  end.pathLen = 0;
  end.pathGen = pathGen;
  heap.clear();
  heap.emplace_back(0,&end);

  size_t open = beginSz;
  while(!heap.empty() && open>0) {
    std::pop_heap(heap.begin(),heap.end(),longer);
    const auto [l0,wp] = heap.back();
    heap.pop_back();
    if(l0>wp->pathLen)
      continue; // outdated entry, the point was reached on a shorter way meanwhile

    for(size_t i=0; i<beginSz; ++i)
      if(begin[i]==wp)
        --open;

    for(auto i:wp->connections()){
      auto&   w  = *i.point;
      int32_t l1 = l0+wayLength(*wp,w,i.len);
      if(w.pathGen!=pathGen || w.pathLen>l1){
        w.pathLen = l1;
        w.pathGen = pathGen;
        heap.emplace_back(l1,&w);
        std::push_heap(heap.begin(),heap.end(),longer);
        }
      }
    }

  const WayPoint* first = nullptr;
  int32_t         fLen  = 0;
  for(size_t i=0; i<beginSz; ++i) {
    if(begin[i]->pathGen!=pathGen)
      continue; // not connected with the goal
    int32_t iLen = begin[i]->pathLen + int((exactBegin - begin[i]->position()).length());
    if(first==nullptr || iLen<fLen) {
      first = begin[i];
      fLen  = iLen;
      }
    }
  if(first==nullptr)
    return WayPath();

  WayPath ret;
  ret.add(*first);
  const WayPoint* current = first;
  while(current!=&end) {
    int32_t l0 = current->pathLen, l1=l0;

    const WayPoint* next=nullptr;
    for(auto i:current->connections()){
      if(i.point->pathGen==pathGen && i.point->pathLen+wayLength(*current,*i.point,i.len)<=l0 && i.point->pathLen<l1){
        next = i.point;
        l1   = i.point->pathLen;
        }
      }
    if(next==nullptr)
      return WayPath();
    ret.add(*next);
    current=next;
    }

  ret.reverse();
  return ret;
  }
