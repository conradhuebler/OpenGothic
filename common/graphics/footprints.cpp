#include "footprints.h"

#include <Tempest/Device>
#include <algorithm>
#include <cmath>

#include "graphics/mesh/skeleton.h"
#include "world/objects/npc.h"
#include "world/world.h"

using namespace Tempest;

static constexpr float    Reach    = 3000; // cm from the camera
static constexpr uint64_t Sample   = 50;   // ms between two looks at the feet
static constexpr float    MinStep  = 25;   // cm between two prints of the same foot

void Footprints::clear() {
  owner = nullptr;
  if(prints.empty() && walkers.empty())
    return;
  walkers.clear();
  legs.clear();
  prints = std::vector<Print>();
  // frames still in flight may read their copies: each is freed by prepare, when its turn comes again
  for(size_t i=0; i<Resources::MaxFramesInFlight; ++i) {
    dirty[i] = std::vector<uint32_t>();
    stale[i] = true;
    }
  }

const Footprints::Legs& Footprints::legsOf(const Skeleton& sk, bool boots) {
  auto [it,fresh] = legs.try_emplace(&sk);
  auto& l = it->second;
  if(!fresh)
    return l;
  // two legs, or four: the forelegs of the animals are the hands of their skeletons
  static const char* names[4] = {"BIP01 L FOOT","BIP01 R FOOT","BIP01 L HAND","BIP01 R HAND"};
  for(size_t i=0; i<(boots ? 2 : 4); ++i) {
    const size_t id = sk.findNode(names[i]);
    if(id==size_t(-1))
      continue;
    l.bone[l.count]   = id;
    l.hand[l.count++] = i>=2;
    }
  return l;
  }

void Footprints::update(const World& world, const Vec3& camera, uint64_t time, float fall, bool graupel) {
  if(time<lastTime || (owner!=nullptr && owner!=&world))
    clear(); // another world or a loaded game
  lastTime = time;
  if(owner==nullptr) {
    owner = &world;
    start = time;
    lastSnow = -SnowLife;
    }
  lying = graupel;
  header.now  = float(time-start)*0.001f;
  header.fall = fall;

  for(uint32_t i=0; i<world.npcCount(); ++i) {
    const Npc* npc = const_cast<World&>(world).npcById(i);
    if(npc==nullptr || npc->isDown())
      continue;
    const Vec3 d = npc->position()-camera;
    if(d.x*d.x+d.z*d.z>Reach*Reach || std::abs(d.y)>Reach)
      continue;
    auto [it,fresh] = walkers.try_emplace(npc);
    auto& w = it->second;
    w.seen = time;
    if(fresh || time>=w.sample+Sample)
      walk(world,*npc,w,time,fall);
    }
  std::erase_if(walkers, [&](auto& w) { return w.second.seen!=time; });
  }

void Footprints::walk(const World& world, const Npc& npc, Walker& w, uint64_t time, float fall) {
  const Skeleton* sk    = npc.visualSkeleton();
  const uint32_t  guild = npc.guild();
  // what flies leaves none, and beetles are too small to leave any; skeletons without feet leave none either
  if(sk==nullptr || guild==GIL_BLOODFLY || guild==GIL_MEATBUG)
    return;
  // people, and what walks upright like them
  const bool boots = guild<GIL_SEPERATOR_HUM || guild>GIL_SEPERATOR_ORC ||
                     guild==GIL_SKELETON || guild==GIL_SUMMONED_SKELETON || guild==GIL_SKELETON_MAGE || guild==GIL_ZOMBIE;
  const Legs& l     = legsOf(*sk,boots);
  const Vec3  pos   = npc.position();
  const float dt    = float(time-w.sample)*0.001f;
  const float moved = std::sqrt((pos.x-w.pos.x)*(pos.x-w.pos.x) + (pos.z-w.pos.z)*(pos.z-w.pos.z));
  // a first look, a long gap or a jump of the place (teleport): nobody walked there
  const bool  fresh = w.skeleton!=sk || time>w.sample+250 || moved>300.f;
  const bool  air   = npc.isInAir() || npc.isFalling() || npc.isJump() || npc.isSwim() || npc.isDive();
  w.skeleton = sk;
  w.pos      = pos;
  w.sample   = time;

  const float yaw  = npc.rotationRad();
  const Vec3  fwd  = Vec3(std::cos(yaw),0,std::sin(yaw));
  // size of the animal by the height of its pelvis
  const float hip  = sk->rootNodes.empty() ? 100.f : npc.mapBoneAt(sk->rootNodes[0]).y - pos.y;
  const float half = boots ? 14.f : std::clamp(hip*0.11f, 5.f, 20.f);

  const float body = dt>0 ? moved/dt : 0.f;
  for(size_t i=0; i<l.count; ++i) {
    auto&      f  = w.foot[i];
    const Vec3 at = npc.mapBoneAt(l.bone[i]);
    if(fresh || air) {
      f.last  = at;
      f.swung = false;
      if(fresh)
        f.printed = at;
      continue;
      }
    const float speed = std::sqrt((at.x-f.last.x)*(at.x-f.last.x) + (at.z-f.last.z)*(at.z-f.last.z))/dt;
    f.last = at;
    // A foot swings faster than the body moves and then stays behind where it was put down. By its speed, not its
    // height: on a slope the ground under a foot is not the ground under the body
    if(speed>std::max(body*1.15f, 60.f)) {
      f.swung = true;
      continue;
      }
    if(!f.swung || speed>std::max(body*0.7f, 35.f))
      continue;
    // A paw held up in the air is not put down. The hands of those who walk on two legs, golems and trolls among
    // them, hang high above the ground
    if(at.y-pos.y > (l.hand[i] ? std::max(hip*0.3f, 15.f) : std::max(half*5.f, 60.f)))
      continue;
    f.swung = false;
    if((at-f.printed).length()<MinStep)
      continue;
    f.printed = at;
    // the bone of a boot is the ankle, the sole reaches ahead of it
    stamp(world, boots ? at+fwd*6.f : at, yaw, half, !boots, time, fall);
    }
  }

void Footprints::stamp(const World& world, Vec3 at, float yaw, float halfLength, bool paw, uint64_t time, float fall) {
  const auto ground = world.physic()->landRay(Vec3(at.x, at.y+60.f, at.z), 200.f);
  const bool snow = ground.hasCol && ground.mat==zenkit::MaterialGroup::SNOW;
  if(!ground.hasCol || (!snow && !lying))
    return;
  if(prints.empty())
    prints.resize(size_t(Cells)*Cells*Slots);
  Print p;
  p.x          = at.x;
  p.y          = ground.v.y;
  p.z          = at.z;
  p.yaw        = yaw;
  p.halfLength = snow ? halfLength*1.15f : halfLength; // snow gives way around a foot
  p.birth      = float(time-start)*0.001f;
  p.fall       = fall;
  p.kind       = (paw ? 1.f : 0.f) + (snow ? 2.f : 0.f);
  if(snow)
    lastSnow = p.birth;

  // into every cell the print reaches, with its rim
  const float r  = p.halfLength*1.6f;
  const int   x0 = int(std::floor((at.x-r)/Cell)), x1 = int(std::floor((at.x+r)/Cell));
  const int   z0 = int(std::floor((at.z-r)/Cell)), z1 = int(std::floor((at.z+r)/Cell));
  for(int z=z0; z<=z1; ++z)
    for(int x=x0; x<=x1; ++x) {
      const uint32_t cell = uint32_t(z&(Cells-1))*Cells + uint32_t(x&(Cells-1));
      Print*         slot = prints.data() + size_t(cell)*Slots;
      // the slots fill from the first, then the oldest gives way
      Print* to = slot;
      for(int i=0; i<Slots; ++i) {
        if(slot[i].halfLength<=0) {
          to = &slot[i];
          break;
          }
        if(slot[i].birth<to->birth)
          to = &slot[i];
        }
      *to = p;
      for(size_t f=0; f<Resources::MaxFramesInFlight; ++f)
        if(!gpu[f].isEmpty())
          dirty[f].push_back(cell);
      }
  }

void Footprints::prepare(uint8_t fId) {
  auto& device = Resources::device();
  if(prints.empty()) {
    gpu[fId] = StorageBuffer();
    if(none.isEmpty()) {
      const std::vector<uint8_t> zero(sizeof(Header)+sizeof(Print));
      none = device.ssbo(BufferHeap::Upload, zero.data(), zero.size());
      }
    current = &none;
    return;
    }
  auto&        buf  = gpu[fId];
  const size_t size = prints.size()*sizeof(Print);
  header.cells = Cells;
  if(buf.isEmpty() || stale[fId]) {
    if(buf.isEmpty())
      buf = device.ssbo(BufferHeap::Device, Tempest::Uninitialized, sizeof(Header)+size); // read by every pixel
    stale[fId] = false;
    buf.update(prints.data(), sizeof(Header), size);
    } else {
    auto& d = dirty[fId];
    std::sort(d.begin(), d.end());
    d.erase(std::unique(d.begin(), d.end()), d.end());
    for(auto cell:d)
      buf.update(&prints[size_t(cell)*Slots], sizeof(Header) + size_t(cell)*Slots*sizeof(Print), Slots*sizeof(Print));
    }
  dirty[fId].clear();
  buf.update(&header, 0, sizeof(header));
  current = &buf;
  }
