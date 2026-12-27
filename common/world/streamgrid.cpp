#include "streamgrid.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace Tempest;

void StreamGrid::add(const Vec3& pos, uint32_t id) {
  pending.push_back({pos,id});
  }

void StreamGrid::build(float tileSize) {
  tileSize = std::max(tileSize,100.f);
  std::map<std::pair<int32_t,int32_t>,uint32_t> index;
  tile.clear();
  dropQueues();
  for(auto& o:pending) {
    const auto key = std::make_pair(int32_t(std::floor(o.pos.x/tileSize)), int32_t(std::floor(o.pos.z/tileSize)));
    auto       it  = index.find(key);
    if(it==index.end()) {
      it = index.emplace(key,uint32_t(tile.size())).first;
      tile.emplace_back();
      tile.back().lo = Vec2(o.pos.x,o.pos.z);
      tile.back().hi = Vec2(o.pos.x,o.pos.z);
      }
    auto& t = tile[it->second];
    t.lo.x = std::min(t.lo.x,o.pos.x);
    t.lo.y = std::min(t.lo.y,o.pos.z);
    t.hi.x = std::max(t.hi.x,o.pos.x);
    t.hi.y = std::max(t.hi.y,o.pos.z);
    t.obj.push_back(o);
    }
  objCount  = pending.size();
  liveCount = 0;
  pending.clear();
  pending.shrink_to_fit();
  }

float StreamGrid::distance(const Tile& t, const Vec3& at) {
  const float dx = std::max(std::max(t.lo.x-at.x, at.x-t.hi.x), 0.f);
  const float dz = std::max(std::max(t.lo.y-at.z, at.z-t.hi.y), 0.f);
  return std::sqrt(dx*dx+dz*dz);
  }

float StreamGrid::nearestMissing() const {
  float ret = 1e30f;
  for(auto& t:tile)
    if(t.want && t.live<t.obj.size())
      ret = std::min(ret,t.dist);
  return ret;
  }

void StreamGrid::dropQueues() {
  makeQueue.clear();
  removeQueue.clear();
  toMake       = 0;
  toMakeUrgent = 0;
  toRemove     = 0;
  }

void StreamGrid::plan(const View& v) {
  dropQueues();
  for(auto& t:tile) {
    t.dist   = distance(t,v.eye);
    t.urgent = t.dist<v.nearRadius || distance(t,v.hero)<v.nearRadius;
    }

  // the radius that holds the limit: the tiles by distance, until the objects are used up
  float radius = v.radius;
  if(v.maxLive>0) {
    order.clear();
    size_t inside = 0;
    for(size_t i=0; i<tile.size(); ++i) {
      if(tile[i].dist<v.radius) {
        order.push_back(uint32_t(i));
        inside += tile[i].obj.size();
        }
      }
    if(inside>v.maxLive) {
      std::sort(order.begin(),order.end(),[this](uint32_t a, uint32_t b) { return tile[a].dist<tile[b].dist; });
      size_t sum = 0;
      for(auto i:order) {
        sum += tile[i].obj.size();
        if(sum>v.maxLive && !tile[i].urgent) {
          radius = tile[i].dist;
          break;
          }
        }
      }
    }
  usedRadius = radius;

  for(size_t i=0; i<tile.size(); ++i) {
    auto& t = tile[i];
    if(t.dist<radius || t.urgent)
      t.want = true;
    else if(t.dist>radius+v.hysteresis)
      t.want = false;

    if(t.want && t.live<t.obj.size()) {
      makeQueue.push_back(uint32_t(i));
      toMake += t.obj.size()-t.live;
      if(t.urgent)
        toMakeUrgent += t.obj.size()-t.live;
      }
    else if(!t.want && t.live>0) {
      removeQueue.push_back(uint32_t(i));
      toRemove += t.live;
      }
    }
  // the next one is taken from the back: what must be there at once, then the nearest; the farthest leaves first
  std::sort(makeQueue.begin(),makeQueue.end(),[this](uint32_t a, uint32_t b) {
    if(tile[a].urgent!=tile[b].urgent)
      return tile[b].urgent;
    return tile[a].dist>tile[b].dist;
    });
  std::sort(removeQueue.begin(),removeQueue.end(),[this](uint32_t a, uint32_t b) { return tile[a].dist<tile[b].dist; });
  }

bool StreamGrid::nextRemove(uint32_t& id) {
  while(!removeQueue.empty()) {
    auto& t = tile[removeQueue.back()];
    if(t.live==0 || t.want) {
      removeQueue.pop_back();
      continue;
      }
    --t.live;
    --liveCount;
    --toRemove;
    id = t.obj[t.live].id;
    return true;
    }
  return false;
  }

bool StreamGrid::nextMake(uint32_t& id, bool onlyUrgent) {
  while(!makeQueue.empty()) {
    auto& t = tile[makeQueue.back()];
    if(t.live>=t.obj.size() || !t.want) {
      makeQueue.pop_back();
      continue;
      }
    if(onlyUrgent && !t.urgent)
      return false;
    id = t.obj[t.live].id;
    ++t.live;
    ++liveCount;
    --toMake;
    if(t.urgent)
      --toMakeUrgent;
    return true;
    }
  return false;
  }

void StreamGrid::take(const Vec3& lo, const Vec3& hi, std::vector<Taken>& out) {
  for(auto& t:tile) {
    if(t.hi.x<lo.x || t.hi.y<lo.z || t.lo.x>hi.x || t.lo.y>hi.z)
      continue;
    size_t   keep = 0;
    uint32_t live = t.live;
    for(size_t i=0; i<t.obj.size(); ++i) {
      const auto& p      = t.obj[i].pos;
      const bool  inside = p.x>=lo.x && p.y>=lo.y && p.z>=lo.z && p.x<=hi.x && p.y<=hi.y && p.z<=hi.z;
      if(!inside) {
        t.obj[keep++] = t.obj[i];
        continue;
        }
      const bool wasLive = i<t.live;
      out.push_back({t.obj[i].id,wasLive});
      if(wasLive) {
        --live;
        --liveCount;
        }
      --objCount;
      }
    t.obj.resize(keep);
    t.live = live;
    }
  // the counts of the queues are stale now; the next plan sets them right
  dropQueues();
  }
