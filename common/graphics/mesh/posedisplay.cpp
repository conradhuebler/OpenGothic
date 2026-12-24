#include "posedisplay.h"

#include <algorithm>
#include <cmath>

#include "animmath.h"
#include "pose.h"
#include "skeleton.h"

using namespace Tempest;

// the least time a change of animation takes on screen, where the data has none or less
static const uint64_t blendMin    = 150;
// blows, parries and flinches stay close to the pose the hit detection works with
static const uint64_t blendMinHit = 90;
static const uint64_t blendMax    = 300;

static zenkit::Quat mul(const zenkit::Quat& a, const zenkit::Quat& b) {
  return zenkit::Quat(a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z,
                      a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y,
                      a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
                      a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w);
  }

void PoseDisplay::reset() {
  valid = false;
  tLen  = 0;
  }

uint64_t PoseDisplay::layerKey(const Pose& pose) const {
  uint64_t ret = 0xcbf29ce484222325ull;
  for(auto& i:pose.lay) {
    for(uint64_t v : {uint64_t(uintptr_t(i.seq)), i.sAnim, uint64_t(i.comb)})
      ret = (ret^v)*0x100000001b3ull;
    }
  return ret;
  }

uint64_t PoseDisplay::blendTime(const Pose& pose) const {
  uint64_t ret = 0;
  bool     hit = false;
  for(auto& i:pose.lay) {
    ret  = std::max(ret,std::max(i.seq->blendIn,i.seq->blendOut));
    hit |= i.seq->isAttackAnim() || i.bs==BS_HIT || i.bs==BS_PARADE || i.bs==BS_STUMBLE;
    }
  return std::clamp(ret, hit ? blendMinHit : blendMin, blendMax);
  }

// Local samples to draw. A change of animation keeps the difference between the pose on screen and the new target and
// fades it out, so the new animation runs at full pace from its first frame (the idea of "inertialization":
// D. Bollo, "Inertialization: High-Performance Animation Transitions in 'Gears of War'", GDC 2018; without the
// velocity term of the talk)
void PoseDisplay::sample(const Pose& pose, const Params& p) {
  auto&          nodes = skeleton->nodes;
  const uint64_t k     = layerKey(pose);
  const bool     start = valid && p.smooth && k!=key;
  key = k;

  if(start) {
    tLen   = blendTime(pose);
    tStart = p.now - std::min<uint64_t>(p.now, uint64_t(p.dt*1000.f));
    for(size_t i=0; i<nodes.size(); ++i) {
      if(!pose.hasSamples[i])
        continue;
      auto& to = pose.raw[i];
      auto  q  = mul(local[i].rotation, zenkit::Quat(to.rotation.w,-to.rotation.x,-to.rotation.y,-to.rotation.z));
      if(q.w<0)
        q = zenkit::Quat(-q.w,-q.x,-q.y,-q.z);
      // the whole body turned around in one step: nothing to fade, a fade would spin it
      if(nodes[i].parent>=nodes.size() && q.w<0.5f) {
        tLen = 0;
        break;
        }
      offRot[i] = q;
      offPos[i] = Vec3(local[i].position.x - to.position.x,
                       local[i].position.y - to.position.y,
                       local[i].position.z - to.position.z);
      // the ground track of the root is the movement itself, taken out again when the skeleton is built
      if(nodes[i].parent>=nodes.size()) {
        offPos[i].x = 0;
        offPos[i].z = 0;
        }
      }
    }

  float w = 0;
  if(tLen>0 && p.now<tStart+tLen) {
    const float x = float(p.now-tStart)/float(tLen);
    w = 1.f - x*x*x*(x*(x*6.f-15.f)+10.f);
    } else {
    tLen = 0;
    }

  for(size_t i=0; i<nodes.size(); ++i) {
    if(!pose.hasSamples[i])
      continue;
    if(!p.smooth) {
      local[i] = pose.base[i];
      continue;
      }
    auto s = pose.raw[i];
    if(w>0) {
      s.rotation    = mul(slerp(zenkit::Quat(1,0,0,0),offRot[i],w), s.rotation);
      s.position.x += offPos[i].x*w;
      s.position.y += offPos[i].y*w;
      s.position.z += offPos[i].z*w;
      }
    local[i] = s;
    }
  }

const Matrix4x4* PoseDisplay::update(const Pose& pose, const Matrix4x4& obj, const Params& p) {
  if(pose.skeleton==nullptr || !pose.skeleton->ordered) {
    reset();
    return nullptr;
    }
  if(skeleton!=pose.skeleton || p.now<lastTime || p.now>lastTime+250) {
    skeleton = pose.skeleton;
    reset();
    }
  lastTime = p.now;
  if(!p.smooth) {
    tLen = 0;
    }
  sample(pose,p);
  valid = true;

  auto&     nodes = skeleton->nodes;
  Matrix4x4 mt    = obj;
  {
    // as Pose::mkBaseTranslation
    const size_t id   = skeleton->rootNodes.empty() ? 0 : skeleton->rootNodes[0];
    auto         root = pose.hasSamples[id] ? mkMatrix(local[id]) : nodes[id].tr;
    const float  dy   = (pose.flag&Pose::NoTranslation) ? root.at(3,1) : 0.f;
    mt.translate(-root.at(3,0),-dy,-root.at(3,2));
  }

  for(size_t i=0; i<nodes.size(); ++i) {
    const size_t parent = nodes[i].parent;
    auto         mat    = pose.hasSamples[i] ? mkMatrix(local[i]) : nodes[i].tr;
    tr[i] = (parent<Resources::MAX_NUM_SKELETAL_NODES) ? tr[parent]*mat : mt*mat;

    if(i==skeleton->BIP01_HEAD && (pose.headRotX!=0 || pose.headRotY!=0)) {
      tr[i].rotateOY(pose.headRotY);
      tr[i].rotateOX(pose.headRotX);
      }
    }
  return tr;
  }
