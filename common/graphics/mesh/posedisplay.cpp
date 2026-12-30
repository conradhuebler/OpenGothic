#include "posedisplay.h"

#include <algorithm>
#include <cmath>

#include "animmath.h"
#include "physics/dynamicworld.h"
#include "pose.h"
#include "skeleton.h"

using namespace Tempest;

// the least time a change of animation takes on screen, where the data has none or less
static const uint64_t blendMin    = 150;
// blows, parries and flinches stay close to the pose the hit detection works with
static const uint64_t blendMinHit = 90;
static const uint64_t blendMax    = 300;

static Vec3 origin(const Matrix4x4& m) {
  return Vec3(m.at(3,0),m.at(3,1),m.at(3,2));
  }

// Rodrigues' rotation formula, axis of length one
static Vec3 rotate(const Vec3& v, const Vec3& axis, float s, float c) {
  return v*c + Vec3::crossProduct(axis,v)*s + axis*(Vec3::dotProduct(axis,v)*(1.f-c));
  }

// rotates a bone matrix about the pivot, in world space
static void rotate(Matrix4x4& m, const Vec3& pivot, const Vec3& axis, float s, float c) {
  for(int i=0; i<3; ++i) {
    const Vec3 v = rotate(Vec3(m.at(i,0),m.at(i,1),m.at(i,2)),axis,s,c);
    m.set(i,0,v.x);
    m.set(i,1,v.y);
    m.set(i,2,v.z);
    }
  const Vec3 p = pivot + rotate(origin(m)-pivot,axis,s,c);
  m.set(3,0,p.x);
  m.set(3,1,p.y);
  m.set(3,2,p.z);
  }

static float ease(float dt, float tau) {
  return 1.f - std::exp(-dt/tau);
  }

static zenkit::Quat mul(const zenkit::Quat& a, const zenkit::Quat& b) {
  return zenkit::Quat(a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z,
                      a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y,
                      a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
                      a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w);
  }

void PoseDisplay::reset() {
  valid    = false;
  tLen     = 0;
  ikWeight = 0;
  pelvis   = 0;
  for(auto& i:feet)
    i = Foot();
  leanVel    = Vec3();
  leanAcc    = Vec3();
  leanTilt   = Vec3();
  hasLeanPos = false;
  lookYaw    = 0;
  lookPitch  = 0;
  hasHeadPos = false;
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
    hasLegs  = true;
    static const char* names[2][3] = {{"BIP01 L THIGH","BIP01 L CALF","BIP01 L FOOT"},
                                      {"BIP01 R THIGH","BIP01 R CALF","BIP01 R FOOT"}};
    for(int i=0; i<2; ++i)
      for(int r=0; r<3; ++r) {
        legs[i][r] = skeleton->findNode(names[i][r]);
        hasLegs   &= legs[i][r]<skeleton->nodes.size();
        }
    spine[0] = skeleton->findNode("BIP01 SPINE1");
    spine[1] = skeleton->findNode("BIP01 SPINE2");
    neck     = skeleton->findNode("BIP01 NECK");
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
    auto         root = pose.hasSamples[id] ? pose.localMatrix(id,local[id]) : nodes[id].tr;
    const float  dy   = (pose.flag&Pose::NoTranslation) ? root.at(3,1) : 0.f;
    mt.translate(-root.at(3,0),-dy,-root.at(3,2));
  }

  aim(p);
  for(size_t i=0; i<nodes.size(); ++i) {
    const size_t parent = nodes[i].parent;
    auto         mat    = pose.hasSamples[i] ? pose.localMatrix(i,local[i]) : nodes[i].tr;
    tr[i] = (parent<Resources::MAX_NUM_SKELETAL_NODES) ? tr[parent]*mat : mt*mat;

    if(i==skeleton->BIP01_HEAD && (pose.headRotX!=0 || pose.headRotY!=0)) {
      tr[i].rotateOY(pose.headRotY);
      tr[i].rotateOX(pose.headRotX);
      }
    // before the bones below are placed, which follow
    if(lookYaw!=0 || lookPitch!=0)
      lookTurn(i,p);
    if(i==skeleton->BIP01_HEAD) {
      headPos    = origin(tr[i]);
      hasHeadPos = true;
      }
    }
  leanBody(obj,p);
  if(hasLegs)
    placeFeet(obj,p);
  return tr;
  }

// The angles from the direction of the body to the one looked at, approached at a human pace. The turn the game gives
// the head itself (AI_LookAtNpc) is part of the pose already, see lookTurn.
void PoseDisplay::aim(const Params& p) {
  float yaw = 0, pitch = 0;
  if(p.look && hasHeadPos) {
    const Vec3  d    = p.lookAt-headPos;
    const float flat = std::sqrt(d.x*d.x+d.z*d.z);
    if(flat>30.f) {
      yaw   = std::atan2(Vec3::crossProduct(p.facing,d).y, Vec3::dotProduct(p.facing,d));
      pitch = std::atan2(d.y,flat);
      }
    // behind the back: nobody turns his head that far, and it must not snap from one shoulder to the other
    if(std::abs(yaw)>1.9f) {
      yaw   = 0;
      pitch = 0;
      }
    yaw   = std::clamp(yaw,  -1.15f,1.15f);
    pitch = std::clamp(pitch,-0.4f, 0.4f);
    }
  const float a    = ease(p.dt,0.22f), most = 3.f*p.dt;
  lookYaw   += std::clamp((yaw  -lookYaw  )*a, -most, most);
  lookPitch += std::clamp((pitch-lookPitch)*a, -most, most);
  if(std::abs(lookYaw)<0.002f && yaw==0)
    lookYaw = 0;
  if(std::abs(lookPitch)<0.002f && pitch==0)
    lookPitch = 0;
  }

// The upper body takes 30 percent of the turn, neck and head the rest
void PoseDisplay::lookTurn(size_t bone, const Params& p) {
  float yaw = 0, pitch = 0;
  if(bone==spine[0] || bone==spine[1]) {
    yaw = 0.15f*lookYaw;
    }
  else if(bone==neck) {
    yaw   = 0.25f*lookYaw;
    pitch = 0.3f*lookPitch;
    }
  else if(bone==skeleton->BIP01_HEAD) {
    yaw   = 0.45f*lookYaw;
    pitch = 0.7f*lookPitch;
    // the game has turned the head already: only take back what the shoulders added, so the eyes stay on the target
    if(p.gameLook) {
      yaw   = -0.3f*lookYaw - (neck<skeleton->nodes.size() ? 0.25f*lookYaw : 0.f);
      pitch = -0.3f*lookPitch;
      }
    }
  if(yaw==0 && pitch==0)
    return;
  const Vec3 pivot = origin(tr[bone]);
  if(yaw!=0)
    rotate(tr[bone],pivot,Vec3(0,1,0),std::sin(yaw),std::cos(yaw));
  if(pitch!=0) {
    const Vec3 dir  = rotate(p.facing,Vec3(0,1,0),std::sin(lookYaw),std::cos(lookYaw));
    const Vec3 side = Vec3::normalize(Vec3::crossProduct(dir,Vec3(0,1,0)));
    rotate(tr[bone],pivot,side,std::sin(pitch),std::cos(pitch));
    }
  }

// The body tilts towards its acceleration, seen from the position alone: into a turn, forwards when setting off,
// back when stopping. Pivot is the ground below the character.
void PoseDisplay::leanBody(const Matrix4x4& obj, const Params& p) {
  const Vec3 at = origin(obj);
  if(p.dt<=0)
    return;
  Vec3 step = hasLeanPos ? at-leanPos : Vec3();
  step.y = 0;
  leanPos    = at;
  hasLeanPos = true;
  if(step.quadLength()>150.f*150.f) { // teleported
    step    = Vec3();
    leanVel = Vec3();
    leanAcc = Vec3();
    }

  const Vec3 prev = leanVel;
  leanVel += (step/p.dt - leanVel)*ease(p.dt,0.12f);
  leanAcc += ((leanVel-prev)/p.dt - leanAcc)*ease(p.dt,0.15f);

  Vec3 goal;
  Vec3 acc = leanAcc;
  if(p.leanSide<1.f && leanVel.quadLength()>100.f) {
    const Vec3 dir  = Vec3::normalize(leanVel);
    const Vec3 fore = dir*Vec3::dotProduct(acc,dir);
    acc = fore + (acc-fore)*p.leanSide;
    }
  // below 0.8 m/s^2 is the unevenness of the steps of a run; a quarter of the angle of balance, 8 degrees at most
  const float a = acc.length()-80.f;
  if(p.lean && a>0) {
    const float angle = std::min(0.25f*std::atan(a/981.f), 0.14f);
    goal = Vec3::normalize(Vec3::crossProduct(Vec3(0,1,0),acc))*angle;
    }
  leanTilt += (goal-leanTilt)*ease(p.dt,0.1f);

  const float angle = leanTilt.length();
  if(angle<0.002f)
    return;
  const Vec3  axis = leanTilt/angle;
  const float s    = std::sin(angle), c = std::cos(angle);
  for(size_t i=0; i<skeleton->nodes.size(); ++i)
    rotate(tr[i],at,axis,s,c);
  }

// rotates a bone and everything below it about the joint of the bone
void PoseDisplay::turn(size_t bone, const Vec3& axis, float angle) {
  auto&       nodes = skeleton->nodes;
  const Vec3  at    = origin(tr[bone]);
  const float s     = std::sin(angle), c = std::cos(angle);
  bool        below[Resources::MAX_NUM_SKELETAL_NODES] = {};
  for(size_t i=bone; i<nodes.size(); ++i) {
    const size_t parent = nodes[i].parent;
    below[i] = (i==bone) || (parent<nodes.size() && below[parent]);
    if(below[i])
      rotate(tr[i],at,axis,s,c);
    }
  }

// Analytic solution for a leg of two bones: the knee angle follows from the distance between hip and ankle (law of
// cosines), then the thigh turns the whole leg onto the target. The approach to leg IK for foot plants of
// L. Kovar, J. Schreiner, M. Gleicher, "Footskate cleanup for motion capture editing", SCA 2002,
// doi:10.1145/545261.545277; here without the stretching of bones of that paper.
void PoseDisplay::bendLeg(size_t thigh, size_t calf, size_t foot, const Vec3& target) {
  const Vec3  hip  = origin(tr[thigh]), knee = origin(tr[calf]), ankle = origin(tr[foot]);
  const float a    = (knee-hip).length(), b = (ankle-knee).length();
  const float goal = std::clamp((target-hip).length(), std::abs(a-b)+1.f, a+b-0.5f);
  if(a<1.f || b<1.f)
    return;
  auto kneeAngle = [a,b](float c) { return std::acos(std::clamp((a*a+b*b-c*c)/(2.f*a*b),-1.f,1.f)); };

  Vec3 axis = Vec3::crossProduct(knee-hip,ankle-knee);
  if(axis.quadLength()<1.f)
    axis = Vec3(tr[calf].at(2,0),tr[calf].at(2,1),tr[calf].at(2,2)); // straight leg
  axis = Vec3::normalize(axis);
  turn(calf, axis, kneeAngle((ankle-hip).length()) - kneeAngle(goal));

  const Vec3 from = Vec3::normalize(origin(tr[foot])-hip);
  const Vec3 to   = Vec3::normalize(target-hip);
  const Vec3 n    = Vec3::crossProduct(from,to);
  const float sn  = n.length();
  if(sn>1e-4f)
    turn(thigh, n/sn, std::atan2(sn,Vec3::dotProduct(from,to)));
  }

// The animation assumes flat ground at the height of the character. The difference to the ground under each foot moves
// the foot, and the hips go down as far as the lower foot needs.
void PoseDisplay::placeFeet(const Matrix4x4& obj, const Params& p) {
  const bool  on   = p.ground!=nullptr && p.feetDown;
  const float base = obj.at(3,1);
  ikWeight = std::clamp(ikWeight + (on ? p.dt : -p.dt)/0.2f, 0.f, 1.f);
  if(ikWeight<=0 || p.ground==nullptr) {
    pelvis = 0;
    for(auto& i:feet)
      i = Foot();
    ikWeight = 0;
    return;
    }

  const float a = ease(p.dt,0.07f);
  float       low = 0;
  for(int i=0; i<2; ++i) {
    float offset = 0;
    Vec3  normal = {0,1,0};
    if(on) {
      const Vec3 at  = origin(tr[legs[i][2]]);
      const auto hit = p.ground->ray(Vec3(at.x,base+50.f,at.z), Vec3(at.x,base-60.f,at.z));
      // no ground in reach is an edge: the foot stays where the animation has it
      if(hit.hasCol && hit.v.y-base<40.f) {
        offset = hit.v.y-base;
        if(hit.surfaceNormal.y>0.7f)
          normal = Vec3::normalize(hit.surfaceNormal);
        }
      }
    feet[i].offset += (offset-feet[i].offset)*a;
    feet[i].normal  = Vec3::normalize(feet[i].normal + (normal-feet[i].normal)*a);
    low = std::min(low,feet[i].offset);
    }
  pelvis += (low-pelvis)*a;

  auto&        nodes  = skeleton->nodes;
  const float  drop   = pelvis*ikWeight;
  float        lift[2] = {};
  Vec3         ankle[2];
  for(int i=0; i<2; ++i) {
    ankle[i] = origin(tr[legs[i][2]]);
    lift[i]  = ankle[i].y-base;
    }
  for(size_t i=0; i<nodes.size(); ++i)
    tr[i].set(3,1,tr[i].at(3,1)+drop);

  for(int i=0; i<2; ++i) {
    const size_t foot = legs[i][2];
    Matrix4x4    look = tr[foot]; // orientation of the animation
    const Vec3   goal = ankle[i] + Vec3(0,feet[i].offset*ikWeight,0);
    if((goal-origin(tr[foot])).quadLength()>0.25f)
      bendLeg(legs[i][0],legs[i][1],foot,goal);

    // back to the orientation of the animation, tilted with the ground as far as the foot is down
    const Vec3   at      = origin(tr[foot]);
    const float  planted = std::clamp(1.f-(lift[i]-15.f)/20.f, 0.f, 1.f);
    Vec3         axis    = Vec3::crossProduct(Vec3(0,1,0),feet[i].normal);
    const float  sn      = axis.length();
    const float  tilt    = std::min(std::atan2(sn,feet[i].normal.y), 0.55f)*planted*ikWeight;
    look.set(3,0,at.x);
    look.set(3,1,at.y);
    look.set(3,2,at.z);
    if(sn>1e-3f)
      rotate(look,at,axis/sn,std::sin(tilt),std::cos(tilt));

    // toes follow the foot
    Matrix4x4 delta = tr[foot];
    delta.inverse();
    bool below[Resources::MAX_NUM_SKELETAL_NODES] = {};
    below[foot] = true;
    Matrix4x4 change = look*delta;
    for(size_t r=foot+1; r<nodes.size(); ++r) {
      const size_t parent = nodes[r].parent;
      below[r] = parent<nodes.size() && below[parent];
      if(below[r])
        tr[r] = change*tr[r];
      }
    tr[foot] = look;
    }
  }
