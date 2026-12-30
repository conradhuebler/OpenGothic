#include "movealgo.h"

#include <Tempest/Log>

#include "utils/versioninfo.h"
#include "world/objects/npc.h"
#include "world/objects/interactive.h"
#include "world/world.h"
#include "graphics/worldview.h"
#include "gamesession.h"
#include "serialize.h"
#include "gothic.h"
#include "resources.h"
#include "graphics/mesh/skeleton.h"

const float   MoveAlgo::closeToPointThreshold = 40;
const float   MoveAlgo::climbMove             = 55;
const float   MoveAlgo::gravity               = DynamicWorld::gravity;
const float   MoveAlgo::eps                   = 2.f;   // 2-santimeters
const int32_t MoveAlgo::flyOverWaterHint      = 999999;
const float   MoveAlgo::waterPadd             = 15;

void MoveAlgo::VelocityEstimate::add(const Tempest::Vec3& dp, float dt) {
  if(dt <= 0.f)
    return;
  speed += dp;
  count += dt;
  }

void MoveAlgo::VelocityEstimate::set(const Tempest::Vec3& dp) {
  speed = dp;
  count = 0;
  }

Tempest::Vec3 MoveAlgo::VelocityEstimate::resolve() {
  if(0.f<count) {
    speed/=count;
    count = 0.f;
    }
  return speed;
  }

MoveAlgo::MoveAlgo(Npc& unit)
  :npc(unit) {
  }

void MoveAlgo::load(Serialize &fin) {
  fin.read(reinterpret_cast<uint32_t&>(flags));
  fin.read(mulSpeed,fall.speed,fall.count,climbStart,climbPos0,climbHeight);
  fin.read(reinterpret_cast<uint8_t&>(jmp));
  // Older saves could keep a fall speed on a standing hero; his next fall then started fast enough to pass the ground
  if(flags==Run || flags==InWater)
    fall = VelocityEstimate();

  std::string str;
  fin.read(str);
  portal       = npc.world().physic()->validateSectorName(str);
  fin.read(str);
  formerPortal = npc.world().physic()->validateSectorName(str);

  fin.read(diveStart);
  }

void MoveAlgo::save(Serialize &fout) const {
  fout.write(uint32_t(flags));
  fout.write(mulSpeed,fall.speed,fall.count,climbStart,climbPos0,climbHeight);
  fout.write(uint8_t(jmp));

  fout.write(portal,formerPortal);
  fout.write(diveStart);
  }

void MoveAlgo::tickMobsi(uint64_t dt) {
  if(npc.interactive()->isStaticState())
    return;

  auto dp = npc.animMoveSpeed(dt);
  if(npc.interactive()->isLadder()) {
    auto mat = npc.interactive()->transform();
    mat.project(dp);
    dp -= npc.interactive()->position();
    } else {
    Tempest::Vec3 ret;
    applyRotation(ret,dp);
    dp = Tempest::Vec3(ret.x, 0, ret.z);
    }

  if(npc.interactive()->isTrueDoor(npc)) {
    // some tight-door require collision-detection
    npc.tryMove(dp);
    } else {
    // but chair/bed do not :)
    auto pos = npc.position();
    npc.setPosition(pos+dp);
    }
  setState(Run);
  }

bool MoveAlgo::tryMove(float x, float y, float z) {
  DynamicWorld::CollisionTest out;
  return tryMove(x,y,z,out);
  }

bool MoveAlgo::tryMove(float x,float y,float z, DynamicWorld::CollisionTest& out) {
  return npc.tryMove({x,y,z},out);
  }

bool MoveAlgo::tryMove(const Tempest::Vec3& dp, DynamicWorld::CollisionTest& out) {
  return npc.tryMove(dp,out);
  }

void MoveAlgo::tickJumpup(uint64_t dt) {
  auto pos   = npc.position();
  auto climb = npc.tryJump();

  if(climb.anim==Npc::Anim::JumpHang)
    climbHeight = pos.y;

  if(pos.y<climbHeight) {
    pos.y       += fall.speed.y*float(dt);
    fall.speed.y -= gravity*float(dt);

    pos.y = std::min(pos.y,climbHeight);
    if(!npc.tryTranslate(pos))
      climbHeight = pos.y;
    return;
    }

  Tempest::Vec3 p={}, v={0,0,climbMove};
  applyRotation(p,v);
  p = climbPos0;
  p.y = climbHeight;
  npc.tryTranslate(p);

  if(climb.anim==Npc::Anim::JumpHang) {
    startClimb(climb);
    } else {
    setState(InAir);
    fall = VelocityEstimate();
    }
  }

void MoveAlgo::tickClimb(uint64_t dt) {
  if(npc.bodyStateMasked()!=BS_CLIMB) {
    //NOTE: climb allows npc to violate collision detection, need to readjust
    npc.owner.script().fixNpcPosition(npc, 0, 0, npc.isPlayer());
    setState(Run);

    Tempest::Vec3 p={}, v={0,0,climbMove};
    applyRotation(p,v);
    p += climbPos0;
    p.y = climbHeight;
    if(!npc.tryTranslate(p)) {
      // npc.setPosition(Tempest::Vec3(climbPos0.x,climbHeight,climbPos0.z));
      npc.tryTranslate(Tempest::Vec3(climbPos0.x,climbHeight,climbPos0.z));
      npc.tryTranslate(p);
      }
    return;
    }

  auto dp  = animMoveSpeed(dt);
  auto pos = npc.position();

  if(pos.y<climbHeight) {
    pos.y += dp.y;
    pos.y = std::min(pos.y,climbHeight);
    // npc.tryTranslate(pos);
    npc.setPosition(pos);
    }

  pos.x += dp.x;
  pos.z += dp.z;
  if(climbReach>0) {
    const float step = std::min(climbReach, climbSpeed*float(dt));
    Tempest::Vec3 p={}, v={0,0,step};
    applyRotation(p,v);
    pos        += p;
    climbReach -= step;
    }
  // npc.tryTranslate(pos);
  npc.setPosition(pos);
  }

void MoveAlgo::tick(uint64_t dt, MvFlags moveFlg) {
  if(npc.isDown() && (flags==Swim || flags==Dive)) {
    // 'falling' to bottom of the lake
    setState(InAir);
    }

  if(header!=H_None && (npc.isDown() || npc.interactive()!=nullptr || (header==H_Air && flags!=InAir && flags!=Falling) ||
                        (header==H_Takeoff && flags!=Jump) ||
                        (header==H_Water && flags!=Dive)))
    endHeader();

  if(npc.interactive()!=nullptr) {
    tickMobsi(dt);
    return;
    }

  // PlayerControl moves a flying player directly, without gravity or collision.
  if(npc.isPlayer() && Gothic::inst().isFlyMode())
    return;

  const bool moved = implTick(dt,moveFlg);
  if(npc.isPlayer())
    guardVoid();
  if(!moved)
    return;

  if(cache.sector!=nullptr && portal!=cache.sector) {
    formerPortal = portal;
    portal       = cache.sector;
    if(npc.isPlayer() && npc.bodyStateMasked()!=BS_SNEAK) {
      auto& w = npc.world();
      w.sendImmediatePerc(npc,npc,npc,PERC_ASSESSENTERROOM);
      }
    }
  }

// Whatever let him through: a hero with no floor of the world below him goes back to where he stood last
void MoveAlgo::guardVoid() {
  static const uint64_t interval  = 200;
  static const uint64_t patience  = 2500; // of falling with nothing below
  static const uint64_t again     = 10000;
  static const float    spacing   = 150;

  auto&          world = npc.world();
  const uint64_t now   = world.tickCount();
  if(rescue.world!=&world) {
    rescue       = Rescue();
    rescue.world = &world;
    }
  if(now<rescue.next || npc.isDead())
    return;
  rescue.next = now+interval;

  auto&      dyn    = *world.physic();
  const auto pos    = npc.position();
  const auto ground = dyn.landRay(pos + Tempest::Vec3(0,npc.physic.groundOffset()+1.f,0), 0);
  if(ground.hasCol) {
    rescue.voidSince = 0;
    if(flags!=Run || std::fabs(pos.y-ground.v.y)>10.f)
      return;
    DynamicWorld::CollisionTest info;
    if(!npc.physic.isFree(pos,info))
      return;
    if(rescue.count>0 && (rescue.safe[rescue.count-1]-pos).length()<spacing)
      return;
    if(rescue.count==rescue.safe.size()) {
      std::move(rescue.safe.begin()+1, rescue.safe.end(), rescue.safe.begin());
      --rescue.count;
      }
    rescue.safe[rescue.count++] = pos;
    return;
    }

  // Nothing below. A fall says so by itself; in water under the world the ground is overhead and seen from beneath:
  // the face faces up, unlike the roof of a cave
  if(flags!=InAir && flags!=Falling) {
    const auto above = dyn.rayLand(pos+Tempest::Vec3(0,200,0), pos+Tempest::Vec3(0,100000,0));
    if(!above.hasCol || !dyn.ray(above.v+Tempest::Vec3(0,10,0), above.v-Tempest::Vec3(0,10,0)).hasCol) {
      rescue.voidSince = 0;
      return;
      }
    }
  if(rescue.voidSince==0)
    rescue.voidSince = now;
  if(now-rescue.voidSince<patience)
    return;

  // fallen again right away: that spot was no good, take the one before
  if(rescue.last!=0 && now-rescue.last<again && rescue.count>1)
    --rescue.count;
  Tempest::Vec3 to;
  if(rescue.count>0) {
    to = rescue.safe[rescue.count-1];
    }
  else if(auto wp = world.findWayPoint(pos)) {
    to = wp->groundPos;
    }
  else {
    return;
    }
  Tempest::Log::i("hero below the world at ",int(pos.x)," ",int(pos.y)," ",int(pos.z),
                  ", put back to ",int(to.x)," ",int(to.y)," ",int(to.z));
  rescue.voidSince = 0;
  rescue.last      = now;
  clearSpeed();
  if(flags==Dive)
    setState(InWater);
  setState(Run);
  clearSpeed();
  npc.setPosition(to);
  npc.setAnim(Npc::Anim::Idle);
  }

// [PATCHES] headerDive: a jump or a drop that ends in deep water goes head first, without the acrobatics talent. One
// motion from the take-off to the water, in the clips of the acrobatics set: the body tips over and stretches with the
// arms ahead (T_RUNL_2_JUMP), stays so (S_JUMP), tips further as the fall steepens and goes under like that. Where the
// hero travels is still the plain jump: its clip is read for the movement while the other one is shown
static const float headerPivot = 80.f; // the body turns about its hips
static const float headerLean  = 11.f; // degrees the stretched pose itself points down

static const Animation::Sequence* acrobatics(std::string_view name) {
  auto sk = Resources::loadSkeleton("HUMANS_ACROBATIC.MDS");
  return (sk!=nullptr && sk->animation()!=nullptr) ? sk->animation()->sequence(name) : nullptr;
  }

// The flight from here ends in water deep enough to dive into, with nothing in the way. With takeoff the first part of
// the path is what is left of that clip, from at on, and the fall follows as the jump computes it
bool MoveAlgo::willHitDeepWater(const Animation::Sequence* takeoff, uint64_t at) const {
  static const uint64_t step = 25; // ms

  auto&       dyn   = *npc.world().physic();
  const float chest = waterDepthChest();
  const float depth = chest+80.f;
  const auto  from  = npc.position();
  auto        deep  = [&](const Tempest::Vec3& pos, float surface) {
    const auto bed = dyn.landRay(Tempest::Vec3(pos.x,surface,pos.z),0);
    return !bed.hasCol || surface-bed.v.y>=depth;
    };
  // one stretch of the path: -1 no dive, 1 into deep water, 0 goes on
  auto        move  = [&](Tempest::Vec3& p, const Tempest::Vec3& q, const Tempest::Vec3& fwd, float low) {
    for(float h:{low,50.f,100.f,160.f})
      if(dyn.ray(p+Tempest::Vec3(0,h,0), q+Tempest::Vec3(0,h,0)).hasCol)
        return -1;
    p = q;
    const auto bed = dyn.landRay(p+Tempest::Vec3(0,100,0),0);
    if(!bed.hasCol)
      return -1;
    const auto water = dyn.waterRay(bed.v,stepHeight());
    if(!water.hasCol || p.y+chest>water.wdepth)
      return p.y<=bed.v.y && low<=0.f ? -1 : 0; // on the ground
    if(from.y-water.wdepth<30.f || water.wdepth-bed.v.y<depth)
      return -1;
    // and where the dive carries on
    const float surface = water.wdepth;
    const auto  under   = Tempest::Vec3(p.x,surface-60.f,p.z);
    return deep(p+fwd*150.f,surface) && deep(p+fwd*300.f,surface) && !dyn.ray(under,under+fwd*300.f).hasCol ? 1 : -1;
    };

  auto          p = from;
  Tempest::Vec3 v = {};
  if(takeoff!=nullptr) {
    const uint64_t total = uint64_t(takeoff->totalTime());
    Tempest::Vec3  sum   = {};
    uint64_t       time  = 0;
    for(uint64_t t=at; t<total; t+=step) {
      Tempest::Vec3 d;
      applyRotation(d,takeoff->speed(t,step));
      sum  += d;
      time += step;
      // the feet leave the ground of the take-off: look for walls a bit higher
      const float len = Tempest::Vec2(d.x,d.z).length();
      const int   r   = move(p, p+d, len>0.f ? Tempest::Vec3(d.x/len,0,d.z/len) : Tempest::Vec3(), 30.f);
      if(r!=0)
        return r>0;
      }
    if(time==0)
      return false;
    v = sum*(1.f/float(time));
    v.y = std::min(v.y,0.f);
    const float run = npc.visual.runSpeed();
    const float hor = Tempest::Vec2(v.x,v.z).length();
    if(run>0 && hor>run) {
      v.x *= run/hor;
      v.z *= run/hor;
      }
    }
  else {
    VelocityEstimate tmp = fall;
    v = tmp.resolve();
    }

  const float hor = Tempest::Vec2(v.x,v.z).length();
  if(hor<0.1f) // straight down goes feet first
    return false;
  const auto fwd = Tempest::Vec3(v.x/hor,0,v.z/hor);
  for(uint64_t t=0; t<3000; t+=step) {
    const auto q = p + v*float(step);
    v.y -= gravity*float(step);
    const int r = move(p,q,fwd,0.f);
    if(r!=0)
      return r>0;
    }
  return false;
  }

// The take-off clip of the acrobatics set; false if there is none
bool MoveAlgo::startHeaderPose(std::string_view name) {
  auto sq = acrobatics(name);
  if(sq==nullptr || acrobatics("S_JUMP")==nullptr || !npc.visual.startOverlayAnim(npc,sq,BS_JUMP))
    return false;
  npc.setAnimRotate(0);
  poseUntil = npc.world().tickCount() + uint64_t(std::max(0.f,sq->totalTime()-60.f)/npc.modelTimeScale());
  return true;
  }

// The clip would go on with the plain jump pose: take the stretched one of its own set just before it ends
void MoveAlgo::tickHeaderPose() {
  if(poseUntil==0 || npc.world().tickCount()<poseUntil)
    return;
  poseUntil = 0;
  npc.visual.startOverlayAnim(npc,acrobatics("S_JUMP"),BS_JUMP);
  }

void MoveAlgo::startHeaderTakeoff(uint64_t dt) {
  if(header!=H_None || !npc.isPlayer() || npc.isDead() || canFlyOverWater() || npc.owner.gameSession().version().game==1 ||
     Gothic::settingsGetI("PATCHES","headerDive")==0 || !npc.hasSwimAnimations())
    return;
  std::vector<Pose::LayerInfo> layers;
  npc.visual.pose().layerInfo(layers,npc.world().tickCount());
  for(auto& l:layers) {
    if(l.seq==nullptr || l.bs!=BS_JUMP || !l.seq->name.ends_with("_2_JUMP"))
      continue;
    if(!willHitDeepWater(l.seq,l.elapsed) || !startHeaderPose(l.seq->name))
      return;
    header      = H_Takeoff;
    takeoffSeq  = l.seq;
    takeoffTime = l.elapsed + uint64_t(float(dt)*npc.modelTimeScale()); // the step of this tick is already taken from it
    return;
    }
  }

void MoveAlgo::tickHeaderAir(uint64_t dt) {
  if(header==H_None) {
    // a drop off a ledge: the same motion, from where he is
    const auto bs  = npc.bodyStateMasked();
    const auto now = npc.world().tickCount();
    if(now<headerTime || (bs!=BS_JUMP && bs!=BS_FALL && bs!=BS_RUN && bs!=BS_SPRINT && bs!=BS_STAND))
      return;
    headerTime = now+100;
    if(Gothic::settingsGetI("PATCHES","headerDive")==0 || canFlyOverWater() || !npc.hasSwimAnimations() ||
       !willHitDeepWater(nullptr,0) || !startHeaderPose("T_RUNL_2_JUMP"))
      return;
    setState(InAir); // a dive, not a deep fall
    header = H_Air;
    }
  tickHeaderPose();

  // nose down as the fall gets steeper
  VelocityEstimate tmp  = fall;
  const auto       v    = tmp.resolve();
  const float      path = std::atan2(v.y, Tempest::Vec2(v.x,v.z).length())*180.f/float(M_PI);
  const float      want = std::clamp(path+headerLean, -45.f, 0.f);
  setHeaderPitch(headerPitch + std::clamp(want-headerPitch, -0.1f*float(dt), 0.1f*float(dt)));
  }

void MoveAlgo::startHeaderGlide(float water) {
  VelocityEstimate tmp = fall;
  auto             v   = tmp.resolve();
  v.y = 0;
  const float hor = v.length();
  headerDir   = hor>0.f ? v*(1.f/hor) : Tempest::Vec3(std::cos(npc.rotationRad()),0,std::sin(npc.rotationRad()));
  headerSpeed = std::clamp(hor,0.15f,0.45f);

  emitWaterSplash(water);
  npc.setDirection(std::atan2(headerDir.z,headerDir.x)*180.f/float(M_PI));
  setState(Swim); // puts weapon and torch away
  setState(Dive);
  // under water first as he flew in, arms ahead
  npc.visual.startOverlayAnim(npc,acrobatics("S_JUMP"),BS_DIVE);
  poseUntil  = 0;
  header     = H_Water;
  headerTime = npc.world().tickCount();
  headerFrom = npc.position().y;
  }

void MoveAlgo::tickHeader(uint64_t dt) {
  static const float duration = 1400.f;
  static const float dip      = 120.f;
  static const float stroke   = 0.35f; // of the glide: from here on he swims

  auto&       dyn   = *npc.world().physic();
  const auto  pos   = npc.position();
  const float k     = float(npc.world().tickCount()-headerTime)/duration;
  const auto  water = waterRay(pos);
  if(k>=1.f || !std::isfinite(water)) {
    endHeader();
    return;
    }

  const float chest = waterDepthChest();
  const float level = water-chest;
  auto        next  = pos + headerDir*(headerSpeed + (0.1f-headerSpeed)*k)*float(dt);
  // from the height of the splash down and up again to the surface
  next.y = level + (headerFrom-level)*std::max(0.f,1.f-4.f*k) - dip*std::sin(float(M_PI)*k);
  const auto bed = dyn.landRay(Tempest::Vec3(next.x,water,next.z),0);
  if(bed.hasCol)
    next.y = std::max(next.y, std::min(bed.v.y+20.f, level));

  DynamicWorld::CollisionTest info;
  if(!npc.tryTranslate(next,info)) {
    endHeader();
    return;
    }
  if(k>=stroke)
    npc.playAnimByName("S_DIVEF",BS_DIVE);
  // where the body points: down, up and level again
  const float body = k<0.6f ? -45.f+70.f*(k/0.6f) : 25.f*(1.f-(k-0.6f)/0.4f);
  const float want = k<stroke ? body+headerLean : body;
  setHeaderPitch(headerPitch + std::clamp(want-headerPitch, -0.15f*float(dt), 0.15f*float(dt)));
  }

void MoveAlgo::endHeader() {
  const bool inWater = (header==H_Water && flags==Dive);
  header     = H_None;
  headerTime = 0;
  setHeaderPitch(0);
  if(!inWater)
    return;
  npc.setDirectionY(0);
  setState(Swim);
  const auto  pos   = npc.position();
  const float water = waterRay(pos);
  if(std::isfinite(water))
    npc.tryTranslate(Tempest::Vec3(pos.x, water-waterDepthChest(), pos.z));
  npc.setAnim(Npc::Anim::Idle);
  }

void MoveAlgo::setHeaderPitch(float a) {
  if(a==headerPitch)
    return;
  headerPitch = a;
  npc.durtyTranform |= Npc::TR_Rot;
  }

bool MoveAlgo::headerTilt(float& pitch, float& pivot) const {
  if(header==H_None)
    return false;
  pitch = headerPitch;
  pivot = headerPivot;
  return true;
  }

bool MoveAlgo::implTick(uint64_t dt, MvFlags moveFlg) {
  if(header==H_Water) {
    tickHeader(dt);
    return true;
    }
  if(flags==ClimbUp) {
    tickClimb(dt);
    return true;
    }
  if(flags==JumpUp) {
    tickJumpup(dt);
    return true;
    }

  const auto state = flags;
  const bool dead  = npc.isDead();
  const bool swim  = (state==Swim);
  const bool dive  = (state==Dive);
  const bool grav  = (state==InAir || state==Falling || state==JumpUp);
  const auto bs    = npc.bodyStateMasked();
  const auto pos0  = npc.position();
  auto       dp    = (!grav && state!=Slide) ? npcMoveSpeed(dt,moveFlg) : npcFallSpeed(dt);
  if(header==H_Takeoff) {
    // the way of the plain jump, while the body shows the other one
    const uint64_t step = uint64_t(float(dt)*npc.modelTimeScale());
    applyRotation(dp,takeoffSeq->speed(takeoffTime,step));
    takeoffTime += step;
    }
  if(swim && npc.isPlayer())
    dp *= waveSwimFactor(dp);
  if(bs==BS_SIT && state==Run && !npc.isPlayer())
    dp = keepBackFree(dp);
  if(grav)
    fallTop = std::max(fallTop, pos0.y);
  // the walk mode does not let a character step into the void, but a jump has to go off the edge, whatever the walk mode is
  // (the scripts of the mods set NPC_WALK for the whole scene)
  const bool jumping = bs==BS_JUMP || npc.isJumpAnim() || npc.isFlyAnim() || npc.isCutsceneJump();
  const bool walk  = npc.walkOverride.value_or(bool(npc.wlkMode & WalkBit::WM_Walk)) && (state==Run) && !jumping;

  if(swim || dive) {
    // [ENGINE] waterCurrent: flowing water carries the swimmer, as far as nothing is in the way
    auto drift = npc.world().waterFlow(pos0)*(float(dt)*0.001f);
    // [ENGINE] waveSwim: the waves of the sea shove a swimmer along their way, most in the surf. Far below what he
    // swims, so he always gets away from a shore; under water they do not reach him
    if(swim && !dive && npc.isPlayer() && Gothic::settingsGetI("ENGINE","waveSwim")!=0) {
      if(const auto view = npc.world().view()) {
        const auto  wave  = view->waterWave(pos0);
        const float speed = 55.f*std::clamp(wave.push,0.f,1.f); // cm per second
        drift += Tempest::Vec3(wave.dir.x, 0, wave.dir.y)*(speed*float(dt)*0.001f);
        }
      }
    if(drift!=Tempest::Vec3()) {
      DynamicWorld::CollisionTest hit;
      tryMove(drift,hit);
      }
    }

  DynamicWorld::CollisionTest info;
  const auto                  input = dp;
  switch(rollAlong(dp,info)) {
    case R_None:
      break;
    case R_Moved:
      if(isForward(input))
        touchMob(info);
      break;
    case R_Blocked:
      // head on, or in a corner: he stops and keeps looking where he looks
      info.normal = Tempest::Vec3::normalize(dp)*-1.f;
      onMoveFailed(dp,info,dt);
      return false;
    }
  if(!tryMove(dp,info)) {
    info.preFall = false;
    if(state==Slide) {
      onGravityFailed(info,dt);
      setState(InAir);
      }
    else if(grav) {
      onGravityFailed(info,dt);
      }
    else if(swim) {
      // Khorinis port hack
      /*
      for(int i=0; i<=50; i+=10) {
        if(tryMove(Tempest::Vec3(dp.x,dp.y+float(i),dp.z), info))
          break;
        if(i==50) {
          onMoveFailed(dp,info,dt);
          return false;
          }
        }
      */
      onMoveFailed(dp,info,dt);
      return false;
      }
    else {
      onMoveFailed(dp,info,dt);
      return false;
      }
    }

  if(grav) {
    fall.speed.y -= gravity*float(dt);
    }

  //if(dp==Tempest::Vec3() && !grav && state!=Jump && state!=Slide)
  //  return false;

  auto        pos            = npc.position();
  const float stickThreshold = grav ? 0.f : stepHeight();
  const float chest          = waterDepthChest();
  const float knee           = waterDepthKnee();

  bool  gValid  = false;
  auto  ground  = dropRay  (pos, gValid);
  auto  normal  = normalRay(pos);
  auto  water   = waterRay (pos);
  float dY      = pos.y-ground;

  if(canFlyOverWater() && ground<water) {
    dY = pos.y - water;
    // onGound = false;
    //NOTE: should disable slide
    }
  else if(std::isfinite(water) && ground+chest<water && npc.hasSwimAnimations() && !dead) {
    dY = std::min((pos.y + chest) - water, stickThreshold);
    }

  if(dp==Tempest::Vec3() && pos.y==ground && state!=Jump && state!=Slide)
    return false;

  // jump animation (lift off)
  // A jump that ended against a steep slope keeps its animation while sliding down
  if(bs==BS_JUMP && (npc.isFlyAnim() || npc.isJumpAnim()) && state!=InAir && state!=Jump && state!=JumpUp && state!=Slide) {
    startHeaderTakeoff(dt);
    setState(Jump);
    return true;
    }

  // jump animation
  if(state==Jump) {
    if(gValid && dY<0 && npc.owner.gameSession().version().game==1) {
      // use this only for G1
      npc.tryMove(Tempest::Vec3(0,-dY,0));
      // Lifting onto ground too steep to stand on would carry the jump up the slope; slide down it instead
      DynamicWorld::CollisionTest slide;
      if(testSlide(npc.position(),normal,slide)) {
        clearSpeed();
        setState(Slide);
        return true;
        }
      setState(Run);
      }

    if(header==H_Takeoff) {
      tickHeaderPose();
      // a low bank: the water comes before the take-off is over
      if(ground+chest<water && pos.y+chest<=water && !dead) {
        fall.add(dp, float(dt));
        startHeaderGlide(water);
        return true;
        }
      }
    if(header==H_Takeoff ? takeoffTime<uint64_t(takeoffSeq->totalTime()) : npc.isJumpAnim()) {
      fall.add(dp, float(dt));
      }
    else if(!dead) {
      // The take-off ends with the body already on its way down: averaged over the arc the vertical speed is about zero,
      // and the body would hang in the air. Gothic 1's take-off also moves much faster than its run, launching the hero
      // off ledges; the flight keeps at most the running speed.
      auto speed = fall.resolve();
      speed.y = std::min(speed.y, 0.f);
      const float run = npc.visual.runSpeed();
      const float hor = Tempest::Vec2(speed.x,speed.z).length();
      if(run>0 && hor>run) {
        speed.x *= run/hor;
        speed.z *= run/hor;
        }
      fall.set(speed);
      setState(InAir);
      if(header==H_Takeoff)
        header = H_Air;
      }
    return true;
    }

  if(state==JumpUp) {
    const auto climb = npc.tryJump();
    if(climb.anim==Npc::Anim::JumpHang) {
      startClimb(climb);
      return true;
      }
    }

  if(npc.isPlayer() && !dead && (state==InAir || state==Falling))
    tickHeaderAir(dt);

  // blood-fly over water
  if(canFlyOverWater() && !dead && ground<water) {
    setState(Run);
    npc.tryTranslate(Tempest::Vec3(pos.x, water, pos.z));
    return true;
    }

  // water interaction
  if(!canFlyOverWater() && !dead && ground<water) {
    if(swim) {
      // note need to be carefull about non-planar water patches, near waterfalls
      const float wpos = std::max(water-chest, ground);
      npc.tryTranslate(Tempest::Vec3(pos.x, wpos, pos.z));
      }

    const float gpos = std::max(npc.position().y, ground);
    if(gpos + 3.f*chest <= water) {
      // underwater walk bug-like case: can switch to dive here
      // setState(Dive);
      }
    else if(gpos + chest <= water+0.01f && npc.hasSwimAnimations()) {
      if(header==H_Air) {
        startHeaderGlide(water);
        return true;
        }
      if(state!=Swim && state!=Dive) {
        const bool splash = grav || fall.speed.quadLength() >= 1.f;
        setState(Swim);
        if(splash)
          emitWaterSplash(water);
        // if(!npc.hasSwimAnimations())
        //   npc.takeDrownDamage();
        return true;
        }
      }
    else if(gpos + knee <= water && state!=InAir && state!=Slide && state!=Dive) {
      // swimming toward cliff-slide
      if(swim && testSlide(pos,normal,info)) {
        npc.setPosition(pos0);
        onMoveFailed(dp,info,dt);
        return false;
        }
      if(state==Swim) {
        setState(Run);
        }
      }
    else if(state==InWater || state==Swim) {
      setState(Run);
      }
    }

  if(swim) {
    if(dead || !std::isfinite(water)) {
      setState(Run);
      }
    return true;
    }

  if(dive) {
    if(pos.y+chest > water && std::isfinite(water)) {
      npc.tryTranslate(Tempest::Vec3(pos.x, water-chest, pos.z));
      if(npc.world().tickCount()-diveStart>2000) {
        setState(Swim);
        }
      }
    return true;
    }

  // above ground/void
  if(!gValid || (pos.y>ground && dY >= stickThreshold && state!=InWater)) {
    if(!gValid && swim) {
      // sea monster condition?
      }

    const bool lowHeight = (dY < falldownHeight()*0.75f);
    // a dead body has no walk mode and no animation to fall with: without this it stayed where its ground had been
    if(dead && gValid && !dive) {
      setState(InAir);
      return true;
      }
    if((walk || swim) && !dead && !(lowHeight && !npc.isPlayer())) {
      npc.setPosition(pos0);

      info.normal  = dp;
      info.preFall = true;
      onMoveFailed(dp,info,dt);
      return false;
      }
    if(!swim && !dive && !dead) {
      // fall animations
      const float h0 = falldownHeight();

      float fallTime = fall.speed.y/gravity;
      float height   = 0.5f*std::abs(gravity)*fallTime*fallTime;

      if(header==H_Air) {
        // the head first pose stays, deep water is below
        setState(InAir);
        }
      else if(height>h0) {
        npc.setAnim(AnimationSolver::FallDeep);
        npc.setAnimRotate(0);
        setState(Falling);
        }
      else if(fall.speed.y<-0.3f && bs!=BS_JUMP && bs!=BS_FALL) {
        npc.setAnim(AnimationSolver::Fall);
        npc.setAnimRotate(0);
        setState(InAir);
        }
      else if(state==InWater) {
        npc.setAnimRotate(0);
        setState(Swim);
        }
      else {
        npc.setAnimRotate(0);
        setState(InAir);
        }
      }
    return true;
    }

  if(state==Slide && !npc.isDown()) {
    const auto norm = normalRay(pos);
    if(!testSlide(pos,norm,info)) {
      setState(Run);
      return true;
      }
    const auto tangent = Tempest::Vec3::crossProduct(norm, Tempest::Vec3(0,1,0));
    const auto slide   = Tempest::Vec3::crossProduct(norm, tangent);

    fall.speed += slide*float(dt)*gravity;
    //fallCount  = 1;
    if(gValid && std::abs(dY)<stickThreshold) {
      // step up
      npc.tryMove(Tempest::Vec3(0,-dY,0));
      }

    npc.setAnimRotate(0);
    if(slideDir())
      npc.setAnim(AnimationSolver::SlideA); else
      npc.setAnim(AnimationSolver::SlideB);
    return true;
    }

  // no longer in air - ground code
  if(state==InAir || state==Falling) {
    // attach to ground
    if(!dead)
      npc.takeFallDamage(fall.speed, fallTop-npc.position().y);
    setState(Run);
    }

  if(ground+chest < water && !npc.hasSwimAnimations()) {
    // no swim animations
    npc.setPosition(pos0);
    DynamicWorld::CollisionTest info;
    info.preFall = true;
    onMoveFailed(dp,info,dt);
    return false;
    }

  // Objects give no normal to slide on, so the slope limit of the landscape never held on them: with small steps,
  // walking backwards most of all, the hero went up tree trunks and boulders
  if(npc.isPlayer() && gValid && !grav && !dead && isSteepObject(pos,dp)) {
    npc.setPosition(pos0);
    info.normal  = cache.surfaceNormal;
    info.preFall = false;
    onMoveFailed(dp,info,dt);
    return false;
    }

  if(!dead && testSlide(pos,normal,info)) {
    if(state==InWater || state==Swim) {
      npc.setPosition(pos0);
      return false;
      }

    if(state!=InAir && Tempest::Vec3::dotProduct(normal,dp)<0.45f) {
      // same as wall
      npc.setPosition(pos0);
      info.preFall = false;
      onMoveFailed(dp,info,dt);
      return false;
      }
    if(state==InAir && ground>=pos.y) {
      // rough landing
      npc.tryMove(Tempest::Vec3(0,-dY,0));
      //npc.setAnim(AnimationSolver::Idle);
      npc.setAnim(AnimationSolver::SlideA);
      }
    if(walk) {
      npc.setPosition(pos0);

      info.normal  = dp;
      info.preFall = true;
      onMoveFailed(dp,info,dt);
      return false;
      }
    setState(Slide);
    return true;
    }

  if(npc.isPlayer() && gValid && !grav && (dp.x!=0.f || dp.z!=0.f) && ground-pos.y>stepHeight()) {
    // The ground ray starts at chest height, so it can hit a grate or ledge overhead. That is no step to climb.
    // NPCs keep being lifted out of the ground, so one placed below it does not stay stuck
    npc.setPosition(pos0);
    info.preFall = false;
    onMoveFailed(dp,info,dt);
    return false;
    }

  if(gValid && dY <= stickThreshold && fall.speed.y<=0.f) {
    const float gpos = std::max(npc.position().y, ground);
    if(gpos + knee <= water) {
      setState(InWater);
      } else {
      setState(Run);
      }
    if(ground==pos.y)
      return true;
    if(ground<=pos.y) {
      // step up
      // npc.setPosition(adjPos);
      npc.tryMove(Tempest::Vec3(0,-dY,0));
      return true;
      }
    if(ground>=pos.y) {
      // inside ground
      if(!hasHeadroom(pos,-dY)) {
        npc.setPosition(pos0);
        info.preFall = false;
        onMoveFailed(dp,info,dt);
        return false;
        }
      // npc.setPosition(adjPos);
      npc.tryMove(Tempest::Vec3(0,-dY,0));
      return true;
      }
    }

  // something went wrong - back to origin then
  // npc.setPosition(pos0);
  return true;
  }

void MoveAlgo::clearSpeed() {
  fall = VelocityEstimate();
  }

bool MoveAlgo::stopFall() {
  if(flags!=InAir && flags!=Falling)
    return false;
  setState(Run);
  return true;
  }

float MoveAlgo::fallHeight() const {
  if(flags!=InAir && flags!=Falling)
    return 0;
  return fallTop-npc.position().y;
  }

bool MoveAlgo::accessDamFly(float dx, float dz, char hitType) {
  if(flags!=Run && flags!=Falling && flags!=InAir)
    return false;

  const auto bs  = npc.bodyStateMasked();
  if(bs==BS_LIE || npc.isDead())
    return false;

  if(!npc.setInteraction(nullptr,true))
    return false;

  if(!npc.setAnimAngGet(hitType=='A' ? Npc::Anim::FallDeepA : Npc::Anim::FallDeepB))
    return false;

  npc.setAnimRotate(0);

  float len = std::sqrt(dx*dx+dz*dz);
  auto  vec = Tempest::Vec3(dx,len*0.5f,dz);
  vec = Tempest::Vec3::normalize(vec);

  fall.set(vec*0.75f);
  setState(InAir);
  return true;
  }

void MoveAlgo::applyRotation(Tempest::Vec3& out, const Tempest::Vec3& dpos) const {
  float mul = mulSpeed;
  if(isDive()) {
    float rot = -npc.rotationYRad();
    float s   = std::sin(rot), c = std::cos(rot);

    out.y = -dpos.length()*s;
    mul   = c*mulSpeed;
    } else {
    out.y = dpos.y;
    }
  float rot = npc.rotationRad()+float(M_PI/2);
  applyRotation(out,dpos,rot);
  out.x *= -mul;
  out.z *= -mul;
  }

void MoveAlgo::applyRotation(Tempest::Vec3& out, const Tempest::Vec3& dpos, float rot) const {
  float s   = std::sin(rot), c = std::cos(rot);
  out.x = (dpos.x*c-dpos.z*s);
  out.z = (dpos.x*s+dpos.z*c);
  }

Tempest::Vec3 MoveAlgo::animMoveSpeed(uint64_t dt) const {
  auto dp = npc.animMoveSpeed(dt);
  Tempest::Vec3 ret;
  applyRotation(ret,dp);
  return ret;
  }

Tempest::Vec3 MoveAlgo::npcMoveSpeed(uint64_t dt, MvFlags moveFlg) {
  auto dp = animMoveSpeed(dt);
  if(moveFlg!=WaitMove) {
    if(npc.go2.npc)
      return go2NpcMoveSpeed(dp,*npc.go2.npc);

    if(npc.go2.wp)
      return go2WpMoveSpeed(dp,npc.go2.wp->position());

    if(npc.go2.flag!=Npc::GT_No)
      return go2WpMoveSpeed(dp,npc.go2.pos);
    }
  return dp;
  }

Tempest::Vec3 MoveAlgo::npcFallSpeed(uint64_t dt) {
  return fall.resolve()*float(dt);
  }

Tempest::Vec3 MoveAlgo::go2NpcMoveSpeed(const Tempest::Vec3& dp,const Npc& tg) {
  return go2WpMoveSpeed(dp,(npc.go2.via!=nullptr || npc.go2.hasCrumb) ? npc.go2.target() : tg.position());
  }

Tempest::Vec3 MoveAlgo::go2WpMoveSpeed(Tempest::Vec3 dp, const Tempest::Vec3& to) {
  auto  d    = to-npc.position();
  float qLen = (d.x*d.x+d.z*d.z);

  const float qSpeed = dp.x*dp.x+dp.z*dp.z;
  if(qSpeed>0.01f){
    float k = std::sqrt(std::min(qLen,qSpeed)/qSpeed);
    dp.x*=k;
    dp.z*=k;
    }
  return dp;
  }

bool MoveAlgo::testSlide(const Tempest::Vec3& pos, DynamicWorld::CollisionTest& out) const {
  // check ground
  const auto norm = normalRay(pos);
  return testSlide(pos, norm, out);
  }

bool MoveAlgo::testSlide(const Tempest::Vec3& pos, const Tempest::Vec3& norm, DynamicWorld::CollisionTest& out) const {
  const float slideBegin = std::min(slideAngle(), 1.f);
  const float slideEnd   = slideAngle2();

  out.normal = norm;

  if(!(slideEnd<norm.y && norm.y<slideBegin)) {
    return false;
    }

  const auto tangent = Tempest::Vec3::crossProduct(norm, Tempest::Vec3(0,1,0));
  const auto slide   = Tempest::Vec3::crossProduct(norm, tangent);

  if(!npc.testMove(pos+slide*gravity*0.15f))
    return false;
  return true;
  }

// The ground under pos rises on a vob that is steeper than the hero can walk, goes on rising ahead, and the vob is high.
// The second look keeps stairs walkable: behind the edge of a step comes the flat tread. The height keeps what lies in
// the ways walkable (stone piles, stepping stones, logs), while tree trunks and boulders stay shut
bool MoveAlgo::isSteepObject(const Tempest::Vec3& pos, const Tempest::Vec3& dp) const {
  static const float look   = 20;
  static const float reach  = 150;
  static const float height = 110; // of the vob above the feet, within reach

  rayMain(pos);
  // only the ground of the landscape has a normal
  if(!cache.hasCol || cache.n!=Tempest::Vec3() || cache.v.y<=pos.y+0.5f)
    return false;
  const float slideBegin = std::min(slideAngle(), 1.f);
  const float len        = std::sqrt(dp.x*dp.x + dp.z*dp.z);
  if(len<=0.f || std::fabs(cache.surfaceNormal.y)>=slideBegin)
    return false;
  const float threshold = npc.physic.groundOffset() + 1.f;
  const auto  from      = Tempest::Vec3(pos.x+dp.x*look/len, cache.v.y+threshold, pos.z+dp.z*look/len);
  const auto  ahead     = npc.world().physic()->landRay(from,threshold+100);
  if(!ahead.hasCol || ahead.v.y<=cache.v.y || std::fabs(ahead.surfaceNormal.y)>=slideBegin)
    return false;
  for(float d=10; d<=reach; d+=10) {
    const auto top = Tempest::Vec3(pos.x+dp.x*d/len, pos.y+300, pos.z+dp.z*d/len);
    const auto hit = npc.world().physic()->landRay(top,500);
    // only vobs, the landscape behind has its own slope limit
    if(hit.hasCol && hit.n==Tempest::Vec3() && hit.v.y-pos.y>height)
      return true;
    }
  return cache.v.y-pos.y>height;
  }

bool MoveAlgo::hasHeadroom(const Tempest::Vec3& pos, float lift) const {
  // The body shape ends below the head and is narrower than the shoulders, so it fits through a grate.
  // Check above it before the hero steps up
  if(!npc.isPlayer())
    return true;
  auto bbox = npc.bBox();
  auto col  = npc.bBoxCol();
  if(bbox==nullptr || col==nullptr)
    return true;
  const float r      = std::max(bbox[1].x-bbox[0].x, bbox[1].z-bbox[0].z)*0.5f;
  const float bottom = pos.y + (col[1].y-col[0].y);
  const float top    = pos.y + (bbox[1].y-bbox[0].y);
  if(top<=bottom)
    return true;
  // Only a step that pushes the head deeper into a mover blocks; a head that grazes one keeps walking
  const Tempest::Vec3 half   = {r, (top-bottom)*0.5f, r};
  const Tempest::Vec3 now    = {pos.x, (bottom+top)*0.5f, pos.z};
  auto&               physic = *npc.world().physic();
  const float         after  = physic.ceilingDepth(now+Tempest::Vec3(0,lift,0),half);
  return after<5.f || after<=physic.ceilingDepth(now,half);
  }

float MoveAlgo::stepHeight() const {
  auto gl = npc.guild();
  auto v  = float(npc.world().script().guildVal().step_height[gl]);
  if(v>0.f)
    return v;
  return 50;
  }

float MoveAlgo::slideAngle() const {
  auto  gl = npc.guild();
  float k  = float(M_PI)/180.f;
  return std::sin((90.f-float(npc.world().script().guildVal().slide_angle[gl]))*k);
  }

float MoveAlgo::slideAngle2() const {
  auto  gl = npc.guild();
  float k  = float(M_PI)/180.f;
  return std::sin(float(npc.world().script().guildVal().slide_angle2[gl])*k);
  }

float MoveAlgo::waterDepthKnee() const {
  auto gl = npc.guild();
  return float(npc.world().script().guildVal().water_depth_knee[gl]);
  }

float MoveAlgo::waterDepthChest() const {
  auto gl = npc.guild();
  return float(npc.world().script().guildVal().water_depth_chest[gl]);
  }

float MoveAlgo::falldownHeight() const {
  auto gl = npc.guild();
  return float(npc.world().script().guildVal().falldown_height[gl]);
  }

bool MoveAlgo::canFlyOverWater() const {
  auto  gl = npc.guild();
  auto& g  = npc.world().script().guildVal();
  return g.water_depth_chest[gl]==flyOverWaterHint &&
         g.water_depth_knee [gl]==flyOverWaterHint;
  }

bool MoveAlgo::canFallByGravity() const {
  return falldownHeight()!=9999;
  }

bool MoveAlgo::checkLastBounce() const {
  uint64_t ticks = npc.world().tickCount();
  return lastBounce<ticks;
  }

void MoveAlgo::emitWaterSplash(float y) {
  auto& world = npc.world();

  auto pos = npc.position();
  pos.y = y;

  Tempest::Matrix4x4 at;
  at.identity();
  at.translate(pos);

  Effect e(world.addPfxView("PFX_WATERSPLASH"),"");
  e.setObjMatrix(at);
  e.setActive(true);
  world.runEffect(std::move(e));

  npc.emitSoundEffect("CS_INTRO_WATERSPLASH.WAV",2500,false);
  }

int32_t MoveAlgo::diveTime() const {
  if(!isDive())
    return 0;
  return int32_t(npc.world().tickCount() - diveStart);
  }

bool MoveAlgo::isClose(const Npc& npc, const Npc& p, float dist) {
  float len = npc.qDistTo(p);
  return (len<dist*dist);
  }

bool MoveAlgo::isClose(const Npc& npc, const WayPoint& p) {
  float dist = closeToPointThreshold;
  if(p.useCounter()>1)
    dist += 100; // needed for some peasants on Onars farm
  return isClose(npc,p,dist);
  }

bool MoveAlgo::isClose(const Npc& npc, const WayPoint& p, float dist) {
  // groundPos is measured when the world is loaded. A floor that a mover brings in later (the buildings of the camps in
  // Battle of the Kings) lies above it, so anything between that ground and the way point counts as arrived.
  const auto  feet = npc.position();
  const float low  = std::min(p.groundPos.y, p.pos.y);
  const float high = std::max(p.groundPos.y, p.pos.y);
  auto        dp   = p.groundPos - feet;
  dp.y = feet.y<low ? low-feet.y : (feet.y>high ? feet.y-high : 0.f);
  // A swimmer hangs below a way point on the water, the pool of Velaya's bath has them 2.6 m above the feet
  if((npc.isSwim() || npc.isDive()) && feet.y<low && low-feet.y<500.f)
    dp.y = 0;
  return dp.quadLength()<dist*dist;
  }

bool MoveAlgo::isClose(const Npc& npc, const Tempest::Vec3& p, float dist) {
  auto  dp  = (p - npc.centerPosition());
  float len = dp.quadLength();
  // NOTE: extra check fo vertical only distances:
  //       some repair planks are too high (~5 meters) in the air
  return (len<dist*dist) || Tempest::Vec2(dp.x,dp.z).quadLength() < 1.f;
  }

bool MoveAlgo::startClimb(JumpStatus jump) {
  auto sq = npc.setAnimAngGet(jump.anim);
  if(sq==nullptr)
    return false;

  climbStart  = npc.world().tickCount();
  climbPos0   = npc.position();
  climbHeight = jump.height;
  climbReach  = 0;
  climbSpeed  = 0;

  const float dHeight = (jump.height - climbPos0.y);

  if(jump.anim==Npc::Anim::JumpUp && dHeight>0.f) {
    setState(JumpUp);
    float t = std::sqrt(2.f*dHeight/gravity);
    fall.set(Tempest::Vec3(0, gravity * t, 0));
    return true;
    }
  if(jump.anim==Npc::Anim::JumpUpMid || jump.anim==Npc::Anim::JumpUpLow ||
     (isJumpUp() && jump.anim==Npc::Anim::JumpHang)) {
    fall.set(Tempest::Vec3(0, dHeight / sq->totalTime(), 0));
    if(jump.reach>0) {
      Tempest::Vec3 p={}, v={0,0,jump.reach};
      applyRotation(p,v);
      climbPos0 += p;
      climbReach = jump.reach;
      climbSpeed = jump.reach / std::max(1.f,sq->totalTime());
      }
    setState(ClimbUp);
    return true;
    }
  // A failed climb leaves the speed alone: a standing character would keep it until its next fall
  return false;
  }

void MoveAlgo::startDive() {
  if(!isSwim())
    return;

  if(npc.world().tickCount()-diveStart>1000) {
    setState(Dive);

    auto  pos   = npc.position();
    float pY    = pos.y;
    float chest = canFlyOverWater() ? 0 : waterDepthChest();
    auto  water = waterRay(pos);
    tryMove(0,water-chest-pY,0);
    }
  }

bool MoveAlgo::isFalling() const {
  return flags==Falling;
  }

bool MoveAlgo::isSlide() const {
  return flags==Slide;
  }

bool MoveAlgo::isInAir() const {
  return flags==InAir;
  }

bool MoveAlgo::isJumpUp() const {
  return flags==JumpUp;
  }

bool MoveAlgo::isClimb() const {
  return flags==ClimbUp;
  }

bool MoveAlgo::isInWater() const {
  return flags==InWater;
  }

// [ENGINE] waveSwim: the waves carry the hero along or hold him back, by a tenth on the open sea and up to 30% in the surf
float MoveAlgo::waveSwimFactor(const Tempest::Vec3& dp) const {
  if(Gothic::settingsGetI("ENGINE","waveSwim")==0)
    return 1.f;
  const auto  view = npc.world().view();
  const float len  = std::sqrt(dp.x*dp.x + dp.z*dp.z);
  if(view==nullptr || len<=0.f)
    return 1.f;
  const auto  wave  = view->waterWave(npc.position());
  const float along = (dp.x*wave.dir.x + dp.z*wave.dir.y)/len;
  return std::clamp(1.f + 0.5f*wave.push*along, 0.5f, 1.5f);
  }

bool MoveAlgo::isSwim() const {
  return flags==Swim;
  }

bool MoveAlgo::isDive() const {
  return flags==Dive;
  }

void MoveAlgo::setState(State f) {
  if(f==flags)
    return;

#ifndef NDEBUG
  assertStateChange(f);
#endif

  auto isFlyLike = [](State f) {
    return f==InAir || f==Falling || f==Slide || f==Jump || f==JumpUp || f==ClimbUp;
    };

  if(isFlyLike(flags) && !isFlyLike(f)) {
    fall = VelocityEstimate();
    // down again from a jump or a fall, on the feet
    if(f==Run && (flags==InAir || flags==Falling || flags==Jump) && !npc.isDead())
      npc.emitSoundLanding();
    }

  // Fall damage counts the height actually fallen: speed keeps growing while the body is stuck on an edge
  auto isGrav = [](State f) { return f==InAir || f==Falling || f==JumpUp; };
  if(isGrav(f) && !isGrav(flags))
    fallTop = npc.position().y;

  if((f==Swim) && !(flags==Swim)) {
    auto ws = npc.weaponState();
    npc.setAnim(Npc::Anim::NoAnim);
    if(ws!=WeaponState::NoWeapon && ws!=WeaponState::Fist)
      npc.closeWeapon(true);
    npc.dropTorch(true);
    }

  if((f==Dive) && !(flags==Dive)) {
    npc.setDirectionY(-40);
    }
  if((f==Dive) != (flags==Dive)) {
    diveStart = npc.world().tickCount();
    }

  flags = f;
  }

void MoveAlgo::assertStateChange(State f) {
  const bool dead = npc.isDead();
  // release build quirks
  (void)f;
  (void)dead;
  // assert possible transitions
  switch(flags) {
    case Run:
      break;
    case InAir:
      assert(f==Run || f==Falling || f==InWater || f==Swim || f==Dive);
      break;
    case Falling:
      assert(f==Run || f==InAir || f==InWater || f==Swim || f==Dive);
      break;
    case Slide:
      break;
    case Jump:
      assert(f==Run || f==InAir || f==Falling || f==Slide || f==Swim || f==Dive);
      break;
    case JumpUp:
      assert(f==Run || f==InAir || f==ClimbUp);
      break;
    case ClimbUp:
      assert(f==Run);
      break;
    case InWater:
      assert(f==Run || f==Slide || f==Jump || f==JumpUp || f==ClimbUp || f==Swim || f==Dive);
      break;
    case Swim:
      assert(f==Run || f==InAir || f==InWater || f==Dive);
      break;
    case Dive:
      assert(f==InAir || f==Swim || f==InWater);
      break;
    }

  // should be alive to transition into those states
  switch(f) {
    case Slide:
    case Jump:
    case JumpUp:
    case Swim:
    case Dive:
    case ClimbUp:
    case Falling:
      assert(!dead);
      break;
    case Run:
    case InAir:
    case InWater:
      break;
    }
  }

bool MoveAlgo::slideDir() const {
  float a = std::atan2(fall.speed.x,fall.speed.z);
  float b = npc.rotationRad();

  auto s = std::sin(a-b);
  return s>0;
  }

bool MoveAlgo::testMoveDirection(const Tempest::Vec3& dp, const Tempest::Vec3& dir) const {
  Tempest::Vec3 tr, tr2;
  applyRotation(tr,dir);
  tr2 = Tempest::Vec3::normalize(dp);
  return Tempest::Vec3::dotProduct(tr,tr2)>0.8f;
  }

bool MoveAlgo::isForward(const Tempest::Vec3& dp) const {
  return testMoveDirection(dp,{0,0, 1});
  }

bool MoveAlgo::isBackward(const Tempest::Vec3& dp) const {
  return testMoveDirection(dp,{0,0,-1});
  }

// T_STAND_2_LEAN moves a character back until something stops him, and the collision shape is far thinner than
// the body: head and shoulders ended up inside the wall. Stop, or step forward, where the wall touches the head.
Tempest::Vec3 MoveAlgo::keepBackFree(const Tempest::Vec3& dp) const {
  static const float headSize = 12;
  static const float maxStep  = 5;

  const float rot = npc.rotationRad();
  const Tempest::Vec3 fwd(std::cos(rot),0,std::sin(rot));
  const float back = -Tempest::Vec3::dotProduct(dp,fwd);
  if(back<=0.f)
    return dp;

  const auto pos   = npc.position();
  const auto head  = npc.mapHeadBone()-pos;
  const float reach = headSize-Tempest::Vec3::dotProduct(head,fwd);
  const auto from  = pos + Tempest::Vec3(0,head.y,0) + fwd*30.f;
  const auto to    = pos + Tempest::Vec3(0,head.y,0) - fwd*(reach+back);
  const auto wall  = npc.world().physic()->ray(from,to);
  if(!wall.hasCol)
    return dp;
  const float free = Tempest::Vec3::dotProduct(from-wall.v,fwd) - 30.f - reach;
  return dp + fwd*(back-std::max(free,-maxStep));
  }

// The part of a step that the ground decides: the same limits as in implTick
bool MoveAlgo::canStepTo(const Tempest::Vec3& pos, const Tempest::Vec3& dp, bool rolling) const {
  bool        valid  = false;
  const float ground = dropRay(pos,valid);
  const auto  norm   = normalRay(pos);
  if(!valid)
    return !rolling;
  if(ground-pos.y>stepHeight())
    return false;
  if(pos.y-ground>=stepHeight()) {
    // rolling never takes the hero over a ledge; into deep water he may go
    const float water = waterRay(pos);
    return !rolling || ground+waterDepthChest()<water;
    }
  if(isSteepObject(pos,dp))
    return false;
  DynamicWorld::CollisionTest tmp;
  if(testSlide(pos,norm,tmp) && (rolling || Tempest::Vec3::dotProduct(norm,dp)<0.45f))
    return false;
  return ground<=pos.y || hasHeadroom(pos,ground-pos.y);
  }

// How much of the step is free, 0..1. The body moves on by less than its radius at a time, so nothing thin is skipped
float MoveAlgo::freePart(const Tempest::Vec3& from, const Tempest::Vec3& dp, bool rolling, DynamicWorld::CollisionTest& out,
                         float precision) const {
  const float len   = dp.length();
  const int   count = std::max(1, int(std::ceil(len/std::max(npc.physic.stepSize(),1.f))));
  auto isFree = [&](float k, DynamicWorld::CollisionTest& res) {
    const auto pos = from + dp*k;
    return npc.physic.isFree(pos,res) && canStepTo(pos,dp,rolling);
    };

  for(int i=1; i<=count; ++i) {
    float hit = float(i)/float(count);
    if(isFree(hit,out))
      continue;
    float ok = float(i-1)/float(count);
    while((hit-ok)*len>precision) {
      const float                 mid = (ok+hit)*0.5f;
      DynamicWorld::CollisionTest res;
      if(isFree(mid,res)) {
        ok  = mid;
        } else {
        hit = mid;
        out = res;
        }
      }
    return ok;
    }
  return 1.f;
  }

// [PATCHES] smoothCollision: the hero moves up to what he hits and spends the rest of the step along its surface. The
// direction comes from a probe wider than the body, like the solvent accessible surface of a molecule
// (Lee and Richards 1971, doi:10.1016/0022-2836(71)90324-X): it rolls over small ledges and corners. What counts as a hit stays the body itself, so every gap is as wide as before.
// A step that is free is left alone, and so is one that ends at a character
MoveAlgo::Roll MoveAlgo::rollAlong(Tempest::Vec3& dp, DynamicWorld::CollisionTest& info) const {
  static const float soft     = 12.f; // width of the probe beyond the body
  static const float minSlide = 0.1f; // of the step; less is running against a wall

  const auto bs = npc.bodyStateMasked();
  if(!npc.isPlayer() || (flags!=Run && flags!=InWater) || (dp.x==0.f && dp.z==0.f))
    return R_None;
  if(bs!=BS_RUN && bs!=BS_WALK && bs!=BS_SPRINT && bs!=BS_SNEAK)
    return R_None;
  if(npc.moveHint()!=Npc::GT_No || npc.isAttackAnim() || npc.isJumpAnim() || npc.isFlyAnim())
    return R_None;
  if(Gothic::settingsGetI("PATCHES","smoothCollision")==0)
    return R_None;

  // tryMove lets the view run ahead of the body by up to 2 cm
  const auto                  step = dp;
  DynamicWorld::CollisionTest hit;
  const auto                  view = npc.position();
  const auto                  pos0 = npc.physic.isFree(view,hit) ? view : npc.physic.position();
  if(!npc.physic.isFree(pos0,hit))
    return R_None;

  struct KeepCache {
    const MoveAlgo&  mv;
    const CacheLand  land;
    const CacheWater water;
    explicit KeepCache(const MoveAlgo& mv):mv(mv), land(mv.cache), water(mv.cacheW) {}
    ~KeepCache() { mv.cache = land; mv.cacheW = water; }
    } keep(*this);

  const float part = freePart(pos0,step,false,hit);
  if(part>=1.f || hit.npc!=nullptr || isNpcClose(step))
    return R_None;
  info = hit;

  const float len  = Tempest::Vec2(step.x,step.z).length();
  auto        pos  = pos0 + step*part;
  auto        rem  = Tempest::Vec3(step.x,0,step.z)*(1.f-part);
  auto        wall = Tempest::Vec3();
  for(int i=0; i<3 && rem.length()>0.05f; ++i) {
    // a character is no wall to roll along
    if(hit.npc!=nullptr)
      break;
    Tempest::Vec3 normal[2];
    if(!npc.physic.rollNormal(pos,soft,hit.landCol ? 0.f : stepHeight(),normal[0],normal[1]))
      break;

    Tempest::Vec3               move, moveN;
    DynamicWorld::CollisionTest moveHit;
    float                       movePart = 0;
    for(auto& n:normal) {
      const float into = Tempest::Vec3::dotProduct(rem,n);
      if(into>=0.f)
        continue;
      auto dir = rem - n*(into*1.02f); // a trace outwards, against rounding
      if(dir.length()>rem.length())
        dir *= rem.length()/dir.length();
      if(Tempest::Vec3::dotProduct(dir,wall)<0.f || Tempest::Vec3::dotProduct(dir,step)<=0.f)
        continue; // a corner
      DynamicWorld::CollisionTest res;
      const float p = freePart(pos,dir,true,res);
      if(p*dir.length()>movePart*move.length()) {
        move     = dir;
        moveN    = n;
        moveHit  = res;
        movePart = p;
        }
      }
    if(movePart<=0.f)
      break;
    // the body goes straight to where the path ends
    const auto next = pos + move*movePart;
    DynamicWorld::CollisionTest res;
    if(freePart(pos0,next-pos0,true,res)<1.f)
      break;
    pos  = next;
    rem  = move*(1.f-movePart);
    wall = moveN;
    hit  = moveHit;
    }

  const auto done = pos-pos0;
  if(Tempest::Vec2(done.x,done.z).length()<len*minSlide) {
    const auto side = passEdge(pos,Tempest::Vec3(step.x,0,step.z),soft);
    if(side==Tempest::Vec3())
      return R_Blocked;
    pos += side;
    }
  // never more than the hero would have walked
  const float walk = Tempest::Vec2(pos.x-view.x,pos.z-view.z).length();
  if(walk>len)
    pos = view + (pos-view)*(len/walk);
  if(!npc.physic.isFree(pos,hit) || !canStepTo(pos,dp,true))
    return R_Blocked;
  dp = pos-view;
  return R_Moved;
  }

// Somebody in the way or at arm's length, in a door for example: there the hero moves as he always did
bool MoveAlgo::isNpcClose(const Tempest::Vec3& dp) const {
  const auto pos   = npc.position();
  bool       found = false;
  npc.world().detectNpc(pos,150.f,[&](Npc& other) {
    const auto to = other.position()-pos;
    if(&other!=&npc && !other.isDown() && (to.length()<100.f || Tempest::Vec3::dotProduct(to,dp)>0.f))
      found = true;
    });
  return found;
  }

// The hero stands in front of the last hand's breadth of a wall, a door frame or a post. The wide probe reaches past that
// edge on one side and rolls off to it: slower the less of it is past the edge, always slower than the hero walks.
// In front of a wall, between two ways that are alike, and with a character in the way, he stays where he is
Tempest::Vec3 MoveAlgo::passEdge(const Tempest::Vec3& pos, const Tempest::Vec3& dp, float soft) const {
  static const float grid = 4.f;

  const float len   = dp.length();
  const float r     = npc.physic.bodyRadius();
  const float reach = r + soft;
  const auto  fwd   = dp*(1.f/len);
  const auto  side  = Tempest::Vec3(-fwd.z,0,fwd.x);

  // the shift that opens the way, on both sides
  float open[2] = {};
  for(int i=0; i<2; ++i) {
    const auto dir = side*(i==0 ? 1.f : -1.f);
    for(float off=grid; off<=reach+grid; off+=grid) {
      DynamicWorld::CollisionTest hit;
      if(freePart(pos+dir*(off-grid),dir*grid,true,hit,grid)<1.f) {
        if(hit.npc!=nullptr)
          return Tempest::Vec3();
        break;
        }
      if(freePart(pos+dir*off,fwd*(2.f*reach),true,hit,2.f*reach)>=1.f) {
        open[i] = off;
        break;
        }
      if(hit.npc!=nullptr)
        return Tempest::Vec3();
      }
    }
  if((open[0]>0.f)==(open[1]>0.f))
    return Tempest::Vec3();

  const float off  = std::max(open[0],open[1]);
  const float roll = 0.6f - 0.35f*std::clamp((off-r)/soft,0.f,1.f);
  return side*((open[0]>0.f ? 1.f : -1.f)*std::min(off,len*roll));
  }

void MoveAlgo::touchMob(const DynamicWorld::CollisionTest& info) {
  if(info.vob==nullptr || npc.interactive()==info.vob)
    return;
  npc.setDetectedMob(info.vob);
  npc.perceptionProcess(npc,nullptr,0,PERC_MOVEMOB);
  }

void MoveAlgo::onMoveFailed(const Tempest::Vec3& dp, const DynamicWorld::CollisionTest& info, uint64_t dt) {
  static float threshold = 0.4f;
  static float speed     = 360.f;

  if(dp==Tempest::Vec3())
    return;

  const auto  ortho   = Tempest::Vec3::crossProduct(Tempest::Vec3::normalize(dp),Tempest::Vec3(0,1,0));
  const float stp     = speed*float(dt)/1000.f;
  const float val     = Tempest::Vec3::dotProduct(ortho,info.normal);
  const bool  forward = isForward(dp);
  const bool  bump    = checkLastBounce() && (npc.processPolicy()!=NpcProcessPolicy::AiFar2 || npc.moveHint()!=Npc::GT_No);

  if(forward)
    touchMob(info);

  if(npc.moveHint() == Npc::GT_No && npc.processPolicy() > NpcProcessPolicy::AiNormal) {
    // far away interactions. Normally causes issues if npc's have spawns close to one another
    return;
    }

  if(forward && !info.preFall && npc.currentTarget==info.npc && npc.bodyStateMasked()==BS_HIT) {
    // if charge attack run into npc, FAI should be reengaged
    // makes ai behaviour more consistent with vanilla, when fighting field-raiders
    npc.implFaiWait(0);
    return;
    }

  // In front of somebody the hero stands still: turning him aside, as for a wall, pushes him out of doorways
  if(npc.isPlayer() && info.npc!=nullptr && !info.preFall)
    return;

  if(npc.processPolicy()!=NpcProcessPolicy::Player && bump) {
    lastBounce = npc.world().tickCount();
    if(info.npc!=nullptr)
      lastBounce += 800; else
      lastBounce += 1500;
    }

  if(std::abs(val)>=threshold && !info.preFall && bump) {
    // emulate bouncing behaviour of original game
    Tempest::Vec3 corr;
    for(int i=5; i<=35; i+=5) {
      for(float angle:{float(i),-float(i)}) {
        applyRotation(corr,dp,float(angle*M_PI)/180.f);
        if(npc.testMove(npc.position()+corr)) {
          if(forward)
            npc.setDirection(npc.rotation()+angle);
          return;
          }
        }
      }
    }

  if(!forward)
    return;

  if(!info.preFall && npc.isAttackAnim())
    return;

  npc.setAnimRotate(0);
  if(val<-threshold) {
    npc.setDirection(npc.rotation()-stp);
    }
  else if(val>threshold) {
    npc.setDirection(npc.rotation()+stp);
    }
  else switch(npc.moveHint()) {
    case Npc::GT_No:
      npc.setAnim(Npc::Anim::Idle);
      break;
    case Npc::GT_NextFp:
      npc.clearGoTo();
      break;
    case Npc::GT_Item:
      npc.setDirection(npc.rotation()+stp);
      break;
    case Npc::GT_Enemy:
    case Npc::GT_EnemyG:
    case Npc::GT_Way:
    case Npc::GT_Point: {
      if(info.npc!=nullptr || info.preFall) {
        npc.setDirection(npc.rotation()+stp);
        } else {
        // Climbing is for a way that leads up. A way point on the same floor behind a low cupboard or a barrel is walked around:
        // on top of it there is no way down (Orlan and Rukhar in the tavern of Velaya). A way point floats well below 100 above its floor.
        // [PATCHES] climbOnlyUp=0 restores that a walker climbs whatever stands in the way
        const bool up = npc.go2.target().y-npc.position().y>100.f;
        const bool upOnly = Gothic::settingsGetI("PATCHES","climbOnlyUp")!=0;
        auto jc = npc.tryJump();
        if((upOnly && !up) || jc.noClimb)
          npc.setDirection(npc.rotation()+stp); else
        if(!npc.startClimb(jc))
          npc.setDirection(npc.rotation()+stp);
        }
      break;
      }
    case Npc::GT_Flee:
      npc.setDirection(npc.rotation()+stp);
      break;
    }
  }

void MoveAlgo::onGravityFailed(const DynamicWorld::CollisionTest& info, uint64_t dt) {
  auto        norm      = info.normal;
  const float normXZ    = std::sqrt(norm.x*norm.x+norm.z*norm.z);
  const float normXZInv = std::sqrt(1.f - normXZ*normXZ);

  if(normXZ>0.001f && normXZ<std::fabs(norm.y) && normXZInv>0.001f) {
    norm.x = normXZInv*norm.x/normXZ;
    norm.z = normXZInv*norm.z/normXZ;
    norm.y = normXZ   *norm.y/normXZInv;
    }

  auto reflect = [](const Tempest::Vec3& I, const Tempest::Vec3& N) {
    return I - 2.f*Tempest::Vec3::dotProduct(N,I) * N;
    };

  assert(fall.count==0.f);
  if(true || Tempest::Vec3::dotProduct(fall.speed,norm)<0.f) {
    //float len  = fallSpeed.length()/std::max(1.f,fallCount);
    if(Tempest::Vec2::dotProduct({fall.speed.x, fall.speed.z}, {norm.x, norm.z})<0.f) {
      fall.set(reflect(fall.speed, norm) * 0.75f);
      } else {
      fall.set(norm * fall.speed.length());
      }
    } else {
    fall.speed += 10.f*norm*gravity*float(dt);
    }
  }

float MoveAlgo::waterRay(const Tempest::Vec3& pos) const {
  if(std::fabs(cacheW.x-pos.x)>eps || std::fabs(cacheW.y-pos.y)>eps || std::fabs(cacheW.z-pos.z)>eps) {
    // const float threshold = canFlyOverWater() ? -stepHeight() : -0.1f;
    const auto  spos      = pos; //Tempest::Vec3(pos.x, pos.y+threshold, pos.z);
    static_cast<DynamicWorld::RayWaterResult&>(cacheW) = npc.world().physic()->waterRay(spos, stepHeight());
    cacheW.x = pos.x;
    cacheW.y = pos.y;
    cacheW.z = pos.z;
    }
  return cacheW.wdepth;
  }

void MoveAlgo::rayMain(const Tempest::Vec3& pos) const {
  // a mover (elevator) can move the ground under a standing npc, so don't reuse the cached ray
  if(cache.movable || std::fabs(cache.x-pos.x)>eps || std::fabs(cache.y-pos.y)>eps || std::fabs(cache.z-pos.z)>eps) {
    float threshold = npc.physic.groundOffset() + 1.f;
    float dy        = threshold+100;  // 1 meter extra offset
    if(fall.speed.y<0 || false)
      dy = 0; // whole world
    const auto  spos = Tempest::Vec3(pos.x, pos.y+threshold, pos.z);
    static_cast<DynamicWorld::RayLandResult&>(cache) = npc.world().physic()->landRay(spos,dy);
    cache.x = pos.x;
    cache.y = pos.y;
    cache.z = pos.z;
    }
  }

float MoveAlgo::dropRay(const Tempest::Vec3& pos, bool &hasCol) const {
  rayMain(pos);
  hasCol = cache.hasCol;
  return cache.v.y;
  }

Tempest::Vec3 MoveAlgo::normalRay(const Tempest::Vec3& pos) const {
  rayMain(pos);
  return cache.n;
  }

zenkit::MaterialGroup MoveAlgo::groundMaterial() const {
  const float stp = stepHeight();
  if(cacheW.wdepth+stp>cache.v.y)
    return zenkit::MaterialGroup::WATER;
  return cache.mat;
  }

Tempest::Vec3 MoveAlgo::groundNormal() const {
  return cache.n;
  }

std::string_view MoveAlgo::portalName() {
  return portal;
  }

std::string_view MoveAlgo::formerPortalName() {
  return formerPortal;
  }
