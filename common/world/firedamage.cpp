#include "fires.h"

#include "game/constants.h"
#include "game/firehazard.h"
#include "graphics/visualfx.h"
#include "world/objects/npc.h"
#include "world/objects/vob.h"
#include "world/world.h"
#include "gothic.h"

using namespace Tempest;

// [PATCHES] fireDamage. Apart from the fires that go out and are lit again (fires.cpp): every flame counts, also one a
// script has put there, as long as it burns
void Fires::addBlaze(Vob& vob, float radius) {
  blazes.push_back({&vob, radius, true});
  }

void Fires::delBlaze(Vob& vob) {
  std::erase_if(blazes, [&vob](const Blaze& b) { return b.vob==&vob; });
  }

void Fires::setBlazing(Vob& vob, bool burns) {
  for(auto& b:blazes)
    if(b.vob==&vob)
      b.burns = burns;
  }

void Fires::burn(uint64_t dt) {
  burnTime += dt;
  if(burnTime<200)
    return;
  burnTime = 0;

  const bool on = Gothic::settingsGetI("PATCHES","fireDamage")!=0;
  if(!on && !burning)
    return;

  const uint64_t now = world.tickCount();
  const auto*    vfx = Gothic::inst().loadVisualFx("VOB_MAGICBURN");
  bool           any = false;
  world.detectNpc(Vec3(), 1e9f, [&](Npc& npc) {
    bool hot = false;
    if(on && !blazes.empty() && (npc.processPolicy()==NpcProcessPolicy::Player || npc.processPolicy()==NpcProcessPolicy::AiNormal) && canBurn(npc)) {
      const Vec3 at = npc.position();
      for(auto& b:blazes) {
        if(!b.burns)
          continue;
        const Vec3 d = b.vob->position()-at;
        if(FireHazard::inFlame(d.x, d.y, d.z, b.radius)) {
          hot = true;
          break;
          }
        }
      }
    const int dmg = hot ? FireHazard::damage(npc.protection(PROT_FIRE)) : 0;
    if(dmg>0 && now>=npc.burnNext) {
      npc.burnNext = now + FireHazard::HitEvery;
      if(npc.burnUntil==0 && vfx!=nullptr)
        npc.startEffect(npc,*vfx);
      if(npc.burnUntil==0 || now>=npc.burnShout) {
        npc.burnShout = now + 1500;
        npc.emitSoundSVM("SVM_%d_AARGH");
        }
      npc.burnUntil = now + 2*FireHazard::HitEvery;
      // people drop, they do not die: a fire shall not take a quest with it. The hero and beasts die
      npc.changeHitpoints(-dmg, !npc.isPlayer() && npc.isHuman());
      }
    if(npc.burnUntil!=0) {
      if(now>npc.burnUntil || npc.isDead()) {
        npc.burnUntil = 0;
        if(vfx!=nullptr)
          npc.stopEffect(*vfx);
        }
      else {
        any = true;
        }
      }
    });
  burning = any;
  }

// What one does at a fire on purpose never hurts: cooking, sitting, lying, and anybody's daily round. The hero burns
// wherever he walks into flames, others only while they fight
bool Fires::canBurn(const Npc& npc) const {
  if(npc.isDead() || npc.isDown() || npc.interactive()!=nullptr)
    return false;
  const auto bs = npc.bodyStateMasked();
  if(bs==BS_SIT || bs==BS_LIE || bs==BS_SWIM || bs==BS_DIVE || bs==BS_MOBINTERACT)
    return false;
  if(npc.isPlayer())
    return !Gothic::inst().isInDialog();
  return npc.isAttack() || npc.weaponState()!=WeaponState::NoWeapon;
  }
