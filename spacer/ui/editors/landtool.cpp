// Land of the level and of the far lands around it, removed and put back by hand, and the places of the neighbours
// (docs/welteditor.md). Part of WorldEditor.
#include "worldeditor.h"

#include <Tempest/Application>
#include <Tempest/Log>
#include <Tempest/Painter>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <unordered_map>
#include <unordered_set>

#include "graphics/backdrop.h"
#include "objects/rayquery.h"
#include "objects/worldedit.h"
#include "assets.h"
#include "resources.h"
#include "utils/fileext.h"

using namespace Tempest;

namespace {
Vec3 vertexOf(const zenkit::Mesh& m, size_t triangle, size_t corner) {
  const auto& v = m.vertices[m.polygons.vertex_indices[triangle*3+corner]];
  return Vec3(v.x, v.y, v.z);
  }

Vec3 centreOf(const zenkit::Mesh& m, size_t triangle) {
  return (vertexOf(m,triangle,0)+vertexOf(m,triangle,1)+vertexOf(m,triangle,2))*(1.f/3.f);
  }

Vec3 centreOf(const Backdrop::FarTriangle& t) {
  return Vec3(t.pos[0][0]+t.pos[1][0]+t.pos[2][0], t.pos[0][1]+t.pos[1][1]+t.pos[2][1], t.pos[0][2]+t.pos[1][2]+t.pos[2][2])*(1.f/3.f);
  }

bool hitTriangle(Vec3 s, Vec3 d, Vec3 a, Vec3 b, Vec3 c, float& t) {
  const Vec3  e1  = b-a, e2 = c-a;
  const Vec3  p   = Vec3::crossProduct(d,e2);
  const float det = Vec3::dotProduct(e1,p);
  if(std::fabs(det)<1e-9f)
    return false;
  const float inv = 1.f/det;
  const Vec3  tv  = s-a;
  const float u   = Vec3::dotProduct(tv,p)*inv;
  if(u<0.f || u>1.f)
    return false;
  const Vec3  q   = Vec3::crossProduct(tv,e1);
  const float v   = Vec3::dotProduct(d,q)*inv;
  if(v<0.f || u+v>1.f)
    return false;
  const float at = Vec3::dotProduct(e2,q)*inv;
  if(at<=0.f || at>=t)
    return false;
  t = at;
  return true;
  }

bool onScreen(const Matrix4x4& vp, Vec3 pos, Size size, Point& out) {
  const Vec4 p = vp * Vec4(pos.x, pos.y, pos.z, 1.f);
  if(p.w<=1.f)
    return false;
  out.x = int((p.x/p.w*0.5f+0.5f)*float(size.w));
  out.y = int((p.y/p.w*0.5f+0.5f)*float(size.h));
  return true;
  }

template<class T>
bool isIn(const std::vector<T>& sorted, T v) {
  return std::binary_search(sorted.begin(), sorted.end(), v);
  }

template<class T>
void unite(std::vector<T>& sorted, std::vector<T> add) {
  std::sort(add.begin(), add.end());
  std::vector<T> ret;
  std::set_union(sorted.begin(), sorted.end(), add.begin(), add.end(), std::back_inserter(ret));
  ret.erase(std::unique(ret.begin(), ret.end()), ret.end());
  sorted = std::move(ret);
  }

void collectLevels(const zenkit::VfsNode& node, std::vector<std::string>& out) {
  for(auto& i:node.children()) {
    if(i.type()==zenkit::VfsNodeType::DIRECTORY)
      collectLevels(i, out);
    else if(FileExt::hasExt(i.name(),"ZEN"))
      out.push_back(i.name());
    }
  }
}

auto WorldEditor::landPick(Point mpos) -> LandHit {
  RayQuery q(camera.view(), camera.viewProj(), mpos, size());
  return landPick(q.from(), q.to());
  }

// What is chosen from: the land that is there, or with "show removed" the land that was removed
auto WorldEditor::landPick(Vec3 from, Vec3 to) -> LandHit {
  LandHit ret;
  if(level==nullptr || (to-from).quadLength()<1.f)
    return ret;
  const Vec3 dir = Vec3::normalize(to-from);
  // the far lands are drawn beyond the far plane of the camera
  float      t   = 2.0e7f;
  if(land.layer!=LandLayer::Far && map.data.showOwn) {
    auto&        mesh = level->mesh();
    auto&        edit = level->land();
    const size_t tris = mesh.polygons.material_indices.size();
    for(size_t i=0; i<tris; ++i) {
      // land that is not to be chosen does not hide what is
      if(edit.isOwnRemoved(uint32_t(i))!=land.showRemoved)
        continue;
      if(!hitTriangle(from, dir, vertexOf(mesh,i,0), vertexOf(mesh,i,1), vertexOf(mesh,i,2), t))
        continue;
      ret.hit      = true;
      ret.own      = true;
      ret.triangle = uint32_t(i);
      }
    }
  if(land.layer!=LandLayer::Own) {
    if(auto* far = level->backdrop()) {
      // removed ones are passed over by pick unless asked for; with "show removed" those that are there must not count
      const float s[3] = {from.x, from.y, from.z}, d[3] = {dir.x, dir.y, dir.z};
      Backdrop::FarTriangle tri;
      auto&                 edit = level->land();
      float                 best = t;
      bool                  got  = false;
      if(!land.showRemoved && !isLayerHidden()) {
        got = far->pick(s, d, false, best, tri);
        } else {
        // hidden land does not stand in the way of what is behind it
        far->eachFar([&](const Backdrop::FarTriangle& f) {
          if(edit.isFarRemoved(f.cell)!=land.showRemoved || !isFarCellShown(f.cell))
            return;
          const Vec3 a(f.pos[0][0],f.pos[0][1],f.pos[0][2]), b(f.pos[1][0],f.pos[1][1],f.pos[1][2]), c(f.pos[2][0],f.pos[2][1],f.pos[2][2]);
          if(hitTriangle(from, dir, a, b, c, best)) {
            tri = f;
            got = true;
            }
          });
        }
      if(got) {
        t        = best;
        ret.hit  = true;
        ret.own  = false;
        ret.cell = tri.cell;
        }
      }
    }
  if(ret.hit)
    ret.pos = from + dir*t;
  return ret;
  }

void WorldEditor::landPress(Point mpos) {
  land.pressed = true;
  land.boxFrom = LandHit();
  const auto hit = landPick(mpos);
  if(!hit.hit) {
    setStatus("");
    return;
    }
  switch(land.tool) {
    case LandTool::Click:
      if(hit.own)
        landAdd({hit.triangle}, {}, true); else
        landAdd({}, {hit.cell}, true);
      break;
    case LandTool::Brush:
      landBrush(hit);
      break;
    case LandTool::Box:
      land.boxFrom = hit;
      break;
    case LandTool::Patch:
      landPatch(hit);
      break;
    case LandTool::Lasso:
    case LandTool::Place:
      break;
    }
  setStatus("");
  }

void WorldEditor::landDrag(Point mpos) {
  if(land.tool!=LandTool::Brush)
    return;
  const auto hit = landPick(mpos);
  if(hit.hit)
    landBrush(hit);
  setStatus("");
  }

void WorldEditor::landRelease(Point mpos) {
  land.pressed = false;
  if(land.tool==LandTool::Box && land.boxFrom.hit) {
    const auto hit = landPick(mpos);
    if(hit.hit)
      landBox(land.boxFrom.pos, hit.pos);
    }
  land.boxFrom = LandHit();
  setStatus("");
  }

// Everything of the kind that was hit whose centre lies within the radius around that spot
void WorldEditor::landBrush(const LandHit& at) {
  const float r2 = land.radius*land.radius;
  if(at.own) {
    std::vector<uint32_t> ids;
    auto&                 mesh = level->mesh();
    auto&                 edit = level->land();
    const size_t          tris = mesh.polygons.material_indices.size();
    for(size_t i=0; i<tris; ++i)
      if((centreOf(mesh,i)-at.pos).quadLength()<r2 && edit.isOwnRemoved(uint32_t(i))==land.showRemoved)
        ids.push_back(uint32_t(i));
    landAdd(std::move(ids), {});
    return;
    }
  std::vector<uint64_t> cells;
  if(auto* far = level->backdrop()) {
    auto& edit = level->land();
    far->eachFar([&](const Backdrop::FarTriangle& f) {
      if((centreOf(f)-at.pos).quadLength()<r2 && edit.isFarRemoved(f.cell)==land.showRemoved)
        cells.push_back(f.cell);
      });
    }
  landAdd({}, std::move(cells));
  }

// Own land: every triangle between the two spots seen from above, at any height. Far land likewise
void WorldEditor::landBox(Vec3 a, Vec3 b) {
  const float x0 = std::min(a.x,b.x), x1 = std::max(a.x,b.x), z0 = std::min(a.z,b.z), z1 = std::max(a.z,b.z);
  auto in = [&](Vec3 c) { return x0<=c.x && c.x<=x1 && z0<=c.z && c.z<=z1; };
  if(land.boxFrom.own || (!land.boxFrom.hit && land.layer==LandLayer::Own)) {
    std::vector<uint32_t> ids;
    auto&                 mesh = level->mesh();
    auto&                 edit = level->land();
    const size_t          tris = mesh.polygons.material_indices.size();
    for(size_t i=0; i<tris; ++i)
      if(in(centreOf(mesh,i)) && edit.isOwnRemoved(uint32_t(i))==land.showRemoved)
        ids.push_back(uint32_t(i));
    landAdd(std::move(ids), {});
    return;
    }
  std::vector<uint64_t> cells;
  if(auto* far = level->backdrop()) {
    auto& edit = level->land();
    far->eachFar([&](const Backdrop::FarTriangle& f) {
      if(in(centreOf(f)) && edit.isFarRemoved(f.cell)==land.showRemoved)
        cells.push_back(f.cell);
      });
    }
  landAdd({}, std::move(cells));
  }

void WorldEditor::landRegion(float x0, float z0, float x1, float z1, const std::function<bool(float,float)>& in) {
  std::vector<uint32_t> ids;
  std::vector<uint64_t> cells;
  auto&                 edit = level->land();
  auto within = [&](Vec3 c) { return x0<=c.x && c.x<=x1 && z0<=c.z && c.z<=z1 && in(c.x,c.z); };
  if(land.layer!=LandLayer::Far) {
    auto&        mesh = level->mesh();
    const size_t tris = mesh.polygons.material_indices.size();
    for(size_t i=0; i<tris; ++i)
      if(within(centreOf(mesh,i)) && edit.isOwnRemoved(uint32_t(i))==land.showRemoved)
        ids.push_back(uint32_t(i));
    }
  if(auto* far = level->backdrop(); far!=nullptr && land.layer!=LandLayer::Own) {
    far->eachFar([&](const Backdrop::FarTriangle& f) {
      if(within(centreOf(f)) && edit.isFarRemoved(f.cell)==land.showRemoved)
        cells.push_back(f.cell);
      });
    }
  landAdd(std::move(ids), std::move(cells));
  }

// Own land: what hangs together with the triangle over shared corners and has its material. Far land: the cells that
// hang together
void WorldEditor::landPatch(const LandHit& at) {
  auto& edit = level->land();
  if(at.own) {
    auto&        mesh = level->mesh();
    const size_t tris = mesh.polygons.material_indices.size();
    // which triangles meet at a corner
    std::vector<uint32_t> first(mesh.vertices.size()+1, 0), list(tris*3);
    for(size_t i=0; i<tris*3; ++i)
      ++first[mesh.polygons.vertex_indices[i]+1];
    for(size_t i=1; i<first.size(); ++i)
      first[i] += first[i-1];
    {
    auto fill = first;
    for(size_t i=0; i<tris*3; ++i)
      list[fill[mesh.polygons.vertex_indices[i]]++] = uint32_t(i/3);
    }
    const auto            material = mesh.polygons.material_indices[at.triangle];
    std::vector<uint8_t>  seen(tris, 0);
    std::vector<uint32_t> ids, todo = {at.triangle};
    seen[at.triangle] = 1;
    while(!todo.empty()) {
      const auto t = todo.back();
      todo.pop_back();
      ids.push_back(t);
      for(size_t k=0; k<3; ++k) {
        const auto v = mesh.polygons.vertex_indices[size_t(t)*3+k];
        for(uint32_t i=first[v]; i<first[v+1]; ++i) {
          const auto n = list[i];
          if(seen[n]!=0 || mesh.polygons.material_indices[n]!=material || edit.isOwnRemoved(n)!=land.showRemoved)
            continue;
          seen[n] = 1;
          todo.push_back(n);
          }
        }
      }
    landAdd(std::move(ids), {});
    return;
    }
  auto* far = level->backdrop();
  if(far==nullptr)
    return;
  std::unordered_set<uint64_t> there;
  far->eachFar([&](const Backdrop::FarTriangle& f) {
    if(edit.isFarRemoved(f.cell)==land.showRemoved)
      there.insert(f.cell);
    });
  std::vector<uint64_t>        cells;
  std::deque<uint64_t>         todo = {at.cell};
  std::unordered_set<uint64_t> seen = {at.cell};
  while(!todo.empty()) {
    const auto c = todo.front();
    todo.pop_front();
    cells.push_back(c);
    // the coarse field has a point every second cell
    for(int dz=-2; dz<=2; ++dz)
      for(int dx=-2; dx<=2; ++dx) {
        const auto n = LandEdit::key(LandEdit::keyX(c)+dx, LandEdit::keyZ(c)+dz);
        if(there.count(n)!=0 && seen.insert(n).second)
          todo.push_back(n);
        }
    }
  landAdd({}, std::move(cells));
  }

void WorldEditor::landAdd(std::vector<uint32_t> own, std::vector<uint64_t> far, bool toggle) {
  land.overlap = false; // chosen by hand from here on
  // what is hidden is not chosen, whatever tool asks
  if(!map.data.showOwn)
    own.clear();
  if(isLayerHidden())
    std::erase_if(far, [this](uint64_t c) { return !isFarCellShown(c); });
  if(toggle && own.size()+far.size()==1) {
    // a second click lets a piece go
    if(own.size()==1 && isIn(land.selOwn, own[0])) {
      std::erase(land.selOwn, own[0]);
      landOutlines();
      return;
      }
    if(far.size()==1 && isIn(land.selFar, far[0])) {
      std::erase(land.selFar, far[0]);
      landOutlines();
      return;
      }
    }
  const size_t before = land.selOwn.size()+land.selFar.size();
  unite(land.selOwn, std::move(own));
  unite(land.selFar, std::move(far));
  if(land.selOwn.size()+land.selFar.size()!=before)
    landOutlines();
  }

void WorldEditor::landClear() {
  land.selOwn.clear();
  land.selFar.clear();
  land.overlap = false;
  landOutlines();
  }

// Chooses the far land (stand-in and near land of the barrier) that lies where the level itself has land, or within
// `land.overlapMargin` of it: what one would see twice. Only chosen, as a preview; Del removes it like any choice,
// from what is drawn only. Land of the level is never chosen here
void WorldEditor::landOverlap() {
  static const float Most = 50000.f; // cm, the widest margin
  auto* far = level->backdrop();
  if(far==nullptr) {
    setStatus("overlap: this level has no far lands");
    return;
    }
  if(map.data.own==nullptr)
    mapTick(false); // the land of the level as the map sees it
  auto own = map.data.own;
  if(own==nullptr || own->isEmpty()) {
    setStatus("overlap: the land of the level is not read yet");
    return;
    }
  auto& n = land.near;
  if(n.of!=own) {
    // how far each cell is from land of the level
    const float cell = LandEdit::Cell;
    const int   pad  = int(Most/cell)+2;
    n.x0 = int(std::floor(own->land[0]/cell))-pad;
    n.z0 = int(std::floor(own->land[1]/cell))-pad;
    n.w  = std::max(0, int(std::floor(own->land[2]/cell))+pad+1-n.x0);
    n.h  = std::max(0, int(std::floor(own->land[3]/cell))+pad+1-n.z0);
    n.dist.assign(size_t(n.w)*size_t(n.h), 1e9f);
    for(int iz=0; iz<own->h; ++iz)
      for(int ix=0; ix<own->w; ++ix) {
        if(!own->isLand(long(ix)+long(iz)*long(own->w)))
          continue;
        const int cx = int(std::floor((own->x0+(float(ix)+0.5f)*own->cell)/cell))-n.x0;
        const int cz = int(std::floor((own->z0+(float(iz)+0.5f)*own->cell)/cell))-n.z0;
        if(cx>=0 && cz>=0 && cx<n.w && cz<n.h)
          n.dist[size_t(cx)+size_t(cz)*size_t(n.w)] = 0;
        }
    // forth and back: straight and across steps
    const float straight = cell, across = cell*1.41421356f;
    auto at = [&n](int x, int z) -> float& { return n.dist[size_t(x)+size_t(z)*size_t(n.w)]; };
    for(int z=0; z<n.h; ++z)
      for(int x=0; x<n.w; ++x) {
        float& d = at(x,z);
        if(x>0)             d = std::min(d, at(x-1,z)+straight);
        if(z>0)             d = std::min(d, at(x,z-1)+straight);
        if(x>0 && z>0)      d = std::min(d, at(x-1,z-1)+across);
        if(x+1<n.w && z>0)  d = std::min(d, at(x+1,z-1)+across);
        }
    for(int z=n.h-1; z>=0; --z)
      for(int x=n.w-1; x>=0; --x) {
        float& d = at(x,z);
        if(x+1<n.w)             d = std::min(d, at(x+1,z)+straight);
        if(z+1<n.h)             d = std::min(d, at(x,z+1)+straight);
        if(x+1<n.w && z+1<n.h)  d = std::min(d, at(x+1,z+1)+across);
        if(x>0 && z+1<n.h)      d = std::min(d, at(x-1,z+1)+across);
        }
    n.of = own;
    }
  land.overlapMargin = std::clamp(land.overlapMargin, 0.f, Most);
  land.showRemoved   = false;

  auto&                 edit = level->land();
  std::vector<uint64_t> cells;
  far->eachFar([&](const Backdrop::FarTriangle& f) {
    const int x = LandEdit::keyX(f.cell)-n.x0, z = LandEdit::keyZ(f.cell)-n.z0;
    if(x<0 || z<0 || x>=n.w || z>=n.h || edit.isFarRemoved(f.cell))
      return;
    if(n.dist[size_t(x)+size_t(z)*size_t(n.w)]<=land.overlapMargin)
      cells.push_back(f.cell);
    });
  land.selOwn.clear();
  land.selFar.clear();
  landAdd({}, std::move(cells));
  land.overlap = true;
  landOutlines();

  // how many of them are land of the barrier, how many lie on land of the level itself
  size_t barrier = 0, onLand = 0;
  for(auto c:land.selFar) {
    const float x = (float(LandEdit::keyX(c))+0.5f)*LandEdit::Cell, z = (float(LandEdit::keyZ(c))+0.5f)*LandEdit::Cell;
    if(map.data.near!=nullptr && map.data.near->has(map.data.near->at(x,z)))
      ++barrier;
    if(n.dist[size_t(LandEdit::keyX(c)-n.x0)+size_t(LandEdit::keyZ(c)-n.z0)*size_t(n.w)]<=0.f)
      ++onLand;
    }
  char buf[320] = {};
  std::snprintf(buf, sizeof(buf), "overlap: %zu cells of far land within %.1f m of land of the level CHOSEN, nothing removed yet "
                "(%zu on its land, %zu of the barrier land; %.2f ha) | Del cuts them from what is drawn, I wider, J narrower, Esc lets go",
                land.selFar.size(), double(land.overlapMargin/100.f), onLand, barrier,
                double(land.selFar.size())*double(LandEdit::Cell)*double(LandEdit::Cell)/1.0e8);
  Log::i("land: ", buf);
  land.overlapText = buf;
  setStatus("");
  }

void WorldEditor::landChanged() {
  // after undo and redo: what is chosen may be gone or back
  auto& edit = level->land();
  std::erase_if(land.selOwn, [&](uint32_t i) { return edit.isOwnRemoved(i)!=land.showRemoved; });
  std::erase_if(land.selFar, [&](uint64_t c) { return edit.isFarRemoved(c)!=land.showRemoved; });
  landOutlines();
  }

void WorldEditor::landOutlines() {
  static const size_t limit = 200000*3;
  map.chosenDirty = true;
  land.selLines.clear();
  land.removedLines.clear();
  if(level==nullptr)
    return;
  auto& mesh = level->mesh();
  auto& edit = level->land();
  for(auto i:land.selOwn)
    for(size_t k=0; k<3 && land.selLines.size()<limit; ++k)
      land.selLines.push_back(vertexOf(mesh,i,k));
  if(land.showRemoved)
    for(auto i:edit.own)
      for(size_t k=0; k<3 && land.removedLines.size()<limit; ++k)
        land.removedLines.push_back(vertexOf(mesh,i,k));
  auto* far = level->backdrop();
  if(far!=nullptr && (!land.selFar.empty() || (land.showRemoved && !edit.far.empty()))) {
    far->eachFar([&](const Backdrop::FarTriangle& f) {
      auto* to = isIn(land.selFar, f.cell) ? &land.selLines : nullptr;
      if(to==nullptr && land.showRemoved && edit.isFarRemoved(f.cell))
        to = &land.removedLines;
      if(to==nullptr || to->size()>=limit)
        return;
      for(size_t k=0; k<3; ++k)
        to->push_back(Vec3(f.pos[k][0], f.pos[k][1], f.pos[k][2]));
      });
    }
  update();
  }

void WorldEditor::landApply(bool removed) {
  layersPrune();
  land.overlap = false;
  if(level==nullptr || (land.selOwn.empty() && land.selFar.empty())) {
    setStatus("land: nothing chosen");
    return;
    }
  const auto before = level->land();
  auto       after  = before;
  after.setOwn(land.selOwn, removed);
  after.setFar(land.selFar, removed);
  if(after.own==before.own && after.far==before.far) {
    setStatus(removed ? "land: what is chosen is removed already (H shows removed land)" : "land: what is chosen is not removed");
    return;
    }
  // Way points over removed land stay where they are: said, not changed
  size_t points = 0;
  if(removed && !land.selOwn.empty() && level->wayNet()!=nullptr) {
    auto& mesh = level->mesh();
    std::unordered_map<uint64_t,std::vector<Vec3>> grid;
    for(size_t i=0; i<level->wayNet()->size(); ++i) {
      const auto p = (*level->wayNet())[i].position();
      grid[LandEdit::key(int32_t(std::floor(p.x/1000.f)), int32_t(std::floor(p.z/1000.f)))].push_back(p);
      }
    std::unordered_set<const Vec3*> found;
    for(auto t:land.selOwn) {
      const Vec3 a = vertexOf(mesh,t,0), b = vertexOf(mesh,t,1), c = vertexOf(mesh,t,2);
      const int  x0 = int(std::floor(std::min({a.x,b.x,c.x})/1000.f)), x1 = int(std::floor(std::max({a.x,b.x,c.x})/1000.f));
      const int  z0 = int(std::floor(std::min({a.z,b.z,c.z})/1000.f)), z1 = int(std::floor(std::max({a.z,b.z,c.z})/1000.f));
      if((x1-x0+1)*(z1-z0+1)>400)
        continue;
      for(int z=z0; z<=z1; ++z)
        for(int x=x0; x<=x1; ++x) {
          auto at = grid.find(LandEdit::key(x,z));
          if(at==grid.end())
            continue;
          for(auto& p:at->second) {
            float t2 = 400.f;
            if(hitTriangle(p+Vec3(0,200,0), Vec3(0,-1,0), a, b, c, t2))
              found.insert(&p);
            }
          }
      }
    points = found.size();
    }
  const size_t own = land.selOwn.size(), far = land.selFar.size();
  timeline.push(*level, new CmdLand(before, std::move(after)));
  invalidateTab();
  land.selOwn.clear();
  land.selFar.clear();
  landOutlines();
  std::string text = std::string("land: ") + (removed ? "removed " : "put back ") + std::to_string(own) + " triangles of the level, " +
                     std::to_string(far) + " cells of the far lands";
  if(points>0)
    text += "; " + std::to_string(points) + " way points stand on removed land";
  Log::i(text);
  setStatus(text);
  }

void WorldEditor::landPlace(float dx, float dy, float dz, float dyaw) {
  auto list = level->neighbours();
  if(land.neighbour<0 || size_t(land.neighbour)>=list.size())
    return;
  const auto before = list;
  auto&      p      = list[size_t(land.neighbour)].place;
  p.offset[0] += dx;
  p.offset[1] += dy;
  p.offset[2] += dz;
  if(auto at = map.read.find(list[size_t(land.neighbour)].zen); dyaw!=0.f && at!=map.read.end() && at->second.grid!=nullptr) {
    // about the middle of its land, as the grip on the map does. Known once the map has read the neighbour; before
    // that it turns about the origin of its level
    float pivot[3] = {at->second.centre[0], 0, at->second.centre[1]};
    p.apply(pivot);
    const float a = dyaw*3.14159265f/180.f;
    const float c = std::cos(a), s = std::sin(a);
    const float x = p.offset[0]-pivot[0], z = p.offset[2]-pivot[2];
    p.offset[0] = pivot[0] + x*c - z*s;
    p.offset[2] = pivot[2] + x*s + z*c;
    }
  p.yaw       += dyaw;
  timeline.push(*level, new CmdPlace(before, std::move(list)), false);
  invalidateTab();
  }

void WorldEditor::landAddNeighbour(std::string_view zen) {
  auto       list   = level->neighbours();
  const auto before = list;
  std::string name(zen);
  if(name.empty()) {
    // the next level of the game or mod that is not around yet
    std::vector<std::string> all;
    collectLevels(Resources::vdfsIndex().root(), all);
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    for(auto& i:all) {
      std::string upper = i;
      for(auto& c:upper)
        c = char(std::toupper(static_cast<unsigned char>(c)));
      const auto own  = level->farLandsFile();
      bool       used = upper==own.substr(0, own.find('.'))+".ZEN";
      for(auto& n:list)
        used = used || n.zen==i;
      if(!used) {
        name = i;
        break;
        }
      }
    }
  if(name.empty()) {
    setStatus("land: no further level to put around this one");
    return;
    }
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  BackdropMesh::Neighbour n;
  n.zen = name;
  list.push_back(n);
  land.neighbour = int(list.size())-1;
  timeline.push(*level, new CmdPlace(before, std::move(list)));
  invalidateTab();
  }

void WorldEditor::landDropNeighbour() {
  auto list = level->neighbours();
  if(land.neighbour<0 || size_t(land.neighbour)>=list.size())
    return;
  const auto before = list;
  list.erase(list.begin()+land.neighbour);
  land.neighbour = -1;
  timeline.push(*level, new CmdPlace(before, std::move(list)));
  invalidateTab();
  }

bool WorldEditor::landKey(KeyEvent& e) {
  if(e.key==KeyEvent::K_T) {
    land.on = !land.on;
    if(land.on)
      selectVob(nullptr);
    landOutlines();
    return true;
    }
  if(!land.on)
    return false;
  const bool placing = land.neighbour>=0 && size_t(land.neighbour)<level->neighbours().size();
  // with Shift a tenth of the step
  const float fine   = map.shift || (e.modifier&Event::M_Shift)!=0 ? 0.1f : 1.f;
  switch(e.key) {
    case KeyEvent::K_1: land.tool = LandTool::Click; return true;
    case KeyEvent::K_2: land.tool = LandTool::Brush; return true;
    case KeyEvent::K_3: land.tool = LandTool::Box;   return true;
    case KeyEvent::K_4: land.tool = LandTool::Patch; return true;
    case KeyEvent::K_L:
      land.layer = LandLayer((int(land.layer)+1)%3);
      return true;
    case KeyEvent::K_H:
      land.showRemoved = !land.showRemoved;
      land.selOwn.clear();
      land.selFar.clear();
      landOutlines();
      return true;
    case KeyEvent::K_R:
      landApply(false);
      return true;
    case KeyEvent::K_ESCAPE:
      landClear();
      return true;
    case KeyEvent::K_U:
      landOverlap();
      return true;
    case KeyEvent::K_I:
    case KeyEvent::K_J:
      // wider or narrower, by a cell of the far lands; with Shift by four
      if(land.overlap) {
        land.overlapMargin += (e.key==KeyEvent::K_I ? 1.f : -1.f)*LandEdit::Cell*(fine<1.f ? 4.f : 1.f);
        landOverlap();
        }
      return true;
    case KeyEvent::K_N: {
      const int n = int(level->neighbours().size());
      land.neighbour = land.neighbour+1>=n ? -1 : land.neighbour+1;
      return true;
      }
    case KeyEvent::K_Insert:
      landAddNeighbour();
      return true;
    case KeyEvent::K_Back:
      landDropNeighbour();
      return true;
    case KeyEvent::K_PageUp:
      if(placing)
        landPlace(0,100*fine,0,0); else
        land.radius = std::min(land.radius*1.25f, 20000.f);
      return true;
    case KeyEvent::K_PageDown:
      if(placing)
        landPlace(0,-100*fine,0,0); else
        land.radius = std::max(land.radius/1.25f, 100.f);
      return true;
    case KeyEvent::K_Left:  if(placing) landPlace(-1000*fine,0,0,0); return placing;
    case KeyEvent::K_Right: if(placing) landPlace( 1000*fine,0,0,0); return placing;
    case KeyEvent::K_Up:    if(placing) landPlace(0,0, 1000*fine,0); return placing;
    case KeyEvent::K_Down:  if(placing) landPlace(0,0,-1000*fine,0); return placing;
    case KeyEvent::K_Home:  if(placing) landPlace(0,0,0, fine);    return placing;
    case KeyEvent::K_End:   if(placing) landPlace(0,0,0,-fine);    return placing;
    default:
      return false;
    }
  }

auto WorldEditor::landStatus() const -> std::string {
  static const char* tools[]  = {"click", "brush", "box", "patch", "lasso", "place"};
  static const char* layers[] = {"level+far", "level", "far lands"};
  auto& edit = level->land();
  char  buf[512] = {};
  std::snprintf(buf, sizeof(buf), "LAND %s%s | %s | chosen %zu+%zu | removed %zu triangles, %zu far cells | "
                "1 click 2 brush %.0f m (PgUp/PgDn) 3 box 4 patch | U far land on land of the level | Del remove, R put back, H removed, L what, Esc, T leave, K map",
                tools[int(land.tool)], land.showRemoved ? " (removed land)" : "", layers[int(land.layer)],
                land.selOwn.size(), land.selFar.size(), edit.own.size(), edit.far.size(), double(land.radius/100.f));
  std::string ret = buf;
  if(land.overlap)
    ret = land.overlapText + " || " + ret;
  auto& around = level->neighbours();
  if(land.neighbour>=0 && size_t(land.neighbour)<around.size()) {
    auto& n = around[size_t(land.neighbour)];
    std::snprintf(buf, sizeof(buf), " | N: %s at %.0f %.0f %.0f, %.0f deg (arrows 10 m, PgUp/PgDn 1 m, Home/End 1 deg, Backspace drops)",
                  n.zen.c_str(), double(n.place.offset[0]), double(n.place.offset[1]), double(n.place.offset[2]), double(n.place.yaw));
    ret += buf;
    } else {
    ret += " | N neighbours (" + std::to_string(around.size()) + "), Ins adds";
    }
  return ret;
  }

void WorldEditor::drawLand(Painter& p) {
  if(level==nullptr || (land.selLines.empty() && land.removedLines.empty()))
    return;
  const auto vp  = camera.viewProj();
  const auto cam = camera.originLwc();
  auto draw = [&](const std::vector<Vec3>& lines, Color cl) {
    p.setPen(Pen(cl, PaintDevice::Alpha, 1.f));
    size_t drawn = 0;
    // many triangles: every n-th, so the frame stays quick
    const size_t step = std::max<size_t>(1, lines.size()/3/20000);
    for(size_t i=0; i+2<lines.size() && drawn<20000; i+=3*step) {
      Point a, b, c;
      if(!onScreen(vp, lines[i], size(), a) || !onScreen(vp, lines[i+1], size(), b) || !onScreen(vp, lines[i+2], size(), c))
        continue;
      if(std::max({a.x,b.x,c.x})<0 || std::max({a.y,b.y,c.y})<0 || std::min({a.x,b.x,c.x})>w() || std::min({a.y,b.y,c.y})>h())
        continue;
      p.drawLine(a, b);
      p.drawLine(b, c);
      p.drawLine(c, a);
      ++drawn;
      }
    };
  (void)cam;
  if(land.showRemoved)
    draw(land.removedLines, Color(1.f, 0.25f, 0.2f, 0.9f));
  if(land.on)
    draw(land.selLines, Color(1.f, 0.9f, 0.1f, 1.f));
  }

bool WorldEditor::landScript(const std::vector<std::string>& arg) {
  auto num = [&arg](size_t i) { return i<arg.size() ? float(std::atof(arg[i].c_str())) : 0.f; };
  const auto& cmd = arg[0];
  auto down = [&](Vec3 at) { return landPick(at+Vec3(0,100000,0), at-Vec3(0,100000,0)); };
  if(cmd=="land") {
    const bool on = arg.size()<2 || arg[1]!="off";
    if(on!=land.on) {
      KeyEvent up(Event::K_T, Event::M_NoModifier, Event::KeyUp);
      keyUpEvent(up);
      }
    }
  else if(cmd=="landkey" && arg.size()>1) {
    // the keys of the land tool, through the handler of the keyboard
    static const std::pair<const char*,Event::KeyType> keys[] = {
      {"T", Event::K_T}, {"1", Event::K_1}, {"2", Event::K_2}, {"3", Event::K_3}, {"4", Event::K_4}, {"L", Event::K_L},
      {"H", Event::K_H}, {"R", Event::K_R}, {"Esc", Event::K_ESCAPE}, {"N", Event::K_N}, {"Ins", Event::K_Insert},
      {"Back", Event::K_Back}, {"PgUp", Event::K_PageUp}, {"PgDn", Event::K_PageDown}, {"Left", Event::K_Left},
      {"Right", Event::K_Right}, {"Up", Event::K_Up}, {"Down", Event::K_Down}, {"Home", Event::K_Home}, {"End", Event::K_End},
      {"U", Event::K_U}, {"I", Event::K_I}, {"J", Event::K_J},
      };
    for(auto& [name,key]:keys)
      if(arg[1]==name) {
        KeyEvent up(key, Event::M_NoModifier, Event::KeyUp);
        keyUpEvent(up);
        }
    }
  else if(cmd=="landtool" && arg.size()>1) {
    static const char* names[] = {"click", "brush", "box", "patch", "lasso", "place"};
    for(size_t i=0; i<std::size(names); ++i)
      if(arg[1]==names[i] && (map.on || i<4))
        land.tool = LandTool(i);
    }
  else if(cmd=="landlayer" && arg.size()>1) {
    land.layer = arg[1]=="own" ? LandLayer::Own : (arg[1]=="far" ? LandLayer::Far : LandLayer::Both);
    }
  else if(cmd=="landradius") {
    land.radius = std::clamp(num(1), 100.f, 20000.f);
    }
  else if(cmd=="landshow") {
    if((num(1)!=0.f)!=land.showRemoved) {
      land.showRemoved = !land.showRemoved;
      landClear();
      }
    }
  else if(cmd=="landclick" || cmd=="landdrag") {
    // press, pull and let go at places of the view, through the handlers of the mouse
    const Point a(int(num(1)), int(num(2))), b = cmd=="landdrag" ? Point(int(num(3)), int(num(4))) : a;
    MouseEvent press(a.x, a.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDownEvent(press);
    for(int i=1; i<=8 && cmd=="landdrag"; ++i) {
      MouseEvent drag(a.x+(b.x-a.x)*i/8, a.y+(b.y-a.y)*i/8, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDrag);
      mouseDragEvent(drag);
      }
    MouseEvent up(b.x, b.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
    mouseUpEvent(up);
    }
  else if(cmd=="landat") {
    // the tool at a place of the level, from above; with a second place the box between them
    const auto a = down(Vec3(num(1), num(2), num(3)));
    if(!a.hit) {
      Log::e("script: no land there");
      }
    else if(arg.size()>=7) {
      const auto b = down(Vec3(num(4), num(5), num(6)));
      land.boxFrom = a;
      if(b.hit)
        landBox(a.pos, b.pos); else
        Log::e("script: no land at the second place");
      land.boxFrom = LandHit();
      }
    else if(land.tool==LandTool::Brush)
      landBrush(a);
    else if(land.tool==LandTool::Patch)
      landPatch(a);
    else if(a.own)
      landAdd({a.triangle}, {}, true);
    else
      landAdd({}, {a.cell}, true);
    }
  else if(cmd=="landpick") {
    // what lies under a point of the view, or with three numbers under a place of the level
    const auto a = arg.size()>=4 ? down(Vec3(num(1), num(2), num(3))) : landPick(Point(int(num(1)), int(num(2))));
    if(!a.hit)
      Log::i("script: landpick nothing");
    else if(a.own)
      Log::i("script: landpick level triangle ", a.triangle, " at ", a.pos.x, " ", a.pos.y, " ", a.pos.z);
    else
      Log::i("script: landpick far cell ", LandEdit::keyX(a.cell), " ", LandEdit::keyZ(a.cell), " at ", a.pos.x, " ", a.pos.y, " ", a.pos.z);
    }
  else if(cmd=="landremove") {
    landApply(true);
    }
  else if(cmd=="landrestore") {
    landApply(false);
    }
  else if(cmd=="landclear") {
    landClear();
    }
  else if(cmd=="landinfo") {
    auto&  edit = level->land();
    auto*  far  = level->backdrop();
    size_t all  = 0, gone = 0;
    if(far!=nullptr)
      far->eachFar([&](const Backdrop::FarTriangle& f) {
        ++all;
        if(edit.isFarRemoved(f.cell))
          ++gone;
        });
    Log::i("script: landinfo chosen=", land.selOwn.size(), "+", land.selFar.size(), " removed=", edit.own.size(), "+", edit.far.size(),
           " of ", level->mesh().polygons.material_indices.size(), " triangles; far triangles=", all, " removed=", gone,
           " building=", far!=nullptr && far->isBuilding() ? 1 : 0, " neighbours=", level->neighbours().size(),
           " unsaved=", hasUnsavedChanges() ? 1 : 0);
    for(auto& n:level->neighbours())
      Log::i("script:   neighbour ", n.zen, " at ", n.place.offset[0], " ", n.place.offset[1], " ", n.place.offset[2], ", ", n.place.yaw, " degrees");
    }
  else if(cmd=="farplace") {
    land.neighbour = int(num(1));
    landPlace(num(2), num(3), num(4), num(5));
    }
  else if(cmd=="faradd" && arg.size()>1) {
    landAddNeighbour(arg[1]);
    landPlace(num(2), num(3), num(4), num(5));
    }
  else if(cmd=="fardel") {
    land.neighbour = int(num(1));
    landDropNeighbour();
    }
  else if(cmd=="farwait") {
    // until the far lands are built, so the next command finds them
    auto* far = level->backdrop();
    if(far!=nullptr && far->isBuilding() && scriptPos>0) {
      --scriptPos;
      scriptWait = Application::tickCount()+200;
      }
    }
  else {
    return false;
    }
  return true;
  }
