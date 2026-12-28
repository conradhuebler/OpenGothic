#include "effect.h"

#include <Tempest/Log>
#include <algorithm>

#include "game/gamescript.h"

#include "graphics/mesh/skeleton.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "graphics/worldview.h"
#include "graphics/pfx/particlefx.h"
#include "visualfx.h"
#include "gothic.h"

using namespace Tempest;

Effect::Effect(PfxEmitter&& pfx, std::string_view node)
  :pfx(std::move(pfx)), nodeSlot(node) {
  pos.identity();
  }

Effect::Effect(const VisualFx& vfx, World& owner, const Npc& src, SpellFxKey key)
  :Effect(vfx, owner, src.centerPosition(), key) {
  }

Effect::Effect(const VisualFx& v, World& owner, const Vec3& inPos, SpellFxKey k) {
  root      = &v;
  nodeSlot  = root->emTrjOriginNode;
  pos.identity();
  pos.translate(inPos);
  setKey(owner,k);
  }

Effect::~Effect() {
  pfx.setPhysicsDisable();
  sfx.setLooping(false);
  }

void Effect::setupLight(World& owner) {
  auto* lightPresetName = &root->lightPresetName;
  if(key!=nullptr && !key->lightPresetName.empty())
    lightPresetName = &key->lightPresetName;

  if(lightPresetName->empty()) {
    light = LightGroup::Light();
    return;
    }

  Vec3 pos3 = {pos.at(3,0),pos.at(3,1),pos.at(3,2)};
  light = owner.addLight(*lightPresetName);
  light.setPosition(pos3);
  if(key!=nullptr && key->lightRange>0)
    light.setRange(key->lightRange);
  }

void Effect::setupPfx(World& owner) {
  if(root->visName_S=="time.slw"  ||
     root->visName_S=="morph.fov" ||
     root->visName_S=="screenblend.scx" ||
     root->visName_S=="earthquake.eqk") {
    uint64_t emFXLifeSpan = root->emFXLifeSpan;
    if(key!=nullptr && key->emFXLifeSpan!=0)
      emFXLifeSpan = key->emFXLifeSpan;
    gfx = owner.addGlobalEffect(root->visName_S,emFXLifeSpan,root->userString, zenkit::IEffectBase::user_string_count);
    gfx.setOrigin(origin);
    return;
    }

  const ParticleFx* pfxDecl = Gothic::inst().loadParticleFx(root->visName_S);
  if(key!=nullptr && key->visName!=nullptr)
    pfxDecl = key->visName;

  pfxDecl = Gothic::inst().loadParticleFx(pfxDecl,key);
  if(pfxDecl==nullptr)
    return;

  pfx = owner.addPfxView(pfxDecl);
  if(root->isMeshEmmiter())
    pfx.setMesh(meshEmitter,pose);
  pfx.setActive(active);
  pfx.setLooped(looped);
  }

bool Effect::glowColor(const VisualFx& vfx, const WorldView& view, Vec3& color) {
  if(!vfx.lightPresetName.empty()) {
    color = view.lights().presetColor(vfx.lightPresetName);
    } else {
    const ParticleFx* p = Gothic::inst().loadParticleFx(vfx.visName_S);
    if(p==nullptr || p->visMaterial.alpha!=Material::AdditiveLight || std::max(p->visAlphaStart,p->visAlphaEnd)<=0)
      return false;
    color = (p->visTexColorStart + p->visTexColorEnd)*(0.5f/255.f);
    }
  const float peak = std::max({color.x, color.y, color.z});
  if(peak<=0)
    return false;
  // full brightness for every hue, a quarter of white so that the surroundings keep their colors
  color = color*(0.75f/peak) + Vec3(0.25f,0.25f,0.25f);
  return true;
  }

// The original data does not give such a light: the hand effects of some spells name a light preset, but their keys for
// a drawn spell set its range to 0.001, the others name none. The color is the one of that preset, else the one of the
// particles if they glow (additive)
void Effect::setupHandGlow(World& owner, bool always) {
  handGlow = LightGroup::Light();
  if(root==nullptr || (!always && Gothic::settingsGetI("PATCHES","spellGlow")==0))
    return;
  auto view = owner.view();
  if(view==nullptr)
    return;

  Vec3 color;
  if(!glowColor(*root,*view,color))
    return;

  // weaker than a torch (strength 500, reach 900 cm): as bright as a light of 250 cm, fading out at 500 cm
  static const float strength = 250, reach = 500;
  color *= (strength*strength)/(reach*reach);

  zenkit::VLight vob;
  vob.is_static = true;
  vob.range     = reach;
  vob.color     = zenkit::Color(uint8_t(color.x*255.f), uint8_t(color.y*255.f), uint8_t(color.z*255.f), 255);
  handGlow = owner.addLight(vob);
  handGlow.setCarried();
  handGlow.setEnabled(active);
  syncAttachesSingle(pos);
  }

void Effect::setCarried() {
  if(next!=nullptr)
    next->setCarried();
  light   .setCarried();
  handGlow.setCarried();
  }

void Effect::setShadowless(bool s) {
  if(next!=nullptr)
    next->setShadowless(s);
  light   .setShadowless(s);
  handGlow.setShadowless(s);
  }

void Effect::setupSfx(World& owner) {
  auto sfxID        = root->sfxID;
  auto sfxIsAmbient = root->sfxIsAmbient;
  if(key!=nullptr && !key->sfxID.empty()) {
    sfxID        = key->sfxID;
    sfxIsAmbient = key->sfxIsAmbient;
    }

  if(!sfxID.empty()) {
    Vec3 pos3 = {pos.at(3,0),pos.at(3,1),pos.at(3,2)};
    if(sfxIsAmbient)
      sfx = owner.addSoundHandle(WorldSound::T_Ambient, sfxID, pos3, 2500.f, false); else
      sfx = owner.addSoundHandle(WorldSound::T_Regular, sfxID, pos3, 2500.f, false);
    }
  }

bool Effect::is(const VisualFx& vfx) const {
  return root==&vfx;
  }

void Effect::tick(uint64_t dt) {
  if(next!=nullptr)
    next->tick(dt);

  if(root==nullptr)
    return;

  Vec3 vel = root->emSelfRotVel;
  if(key!=nullptr)
    vel = key->emSelfRotVel.value_or(vel);

  selfRotation += (vel*float(dt)/1000.f);
  if(vel!=Vec3())
    syncAttachesSingle(pos);
  }

void Effect::setActive(bool e) {
  active = e;
  if(next!=nullptr)
    next->setActive(e);
  pfx.setActive(e);
  sfx.setActive(e);
  handGlow.setEnabled(e);
  }

void Effect::setLooped(bool l) {
  if(looped==l)
    return;
  looped = l;
  if(next!=nullptr)
    next->setLooped(l);
  pfx.setLooped(l);
  }

void Effect::setTarget(const Npc* tg) {
  if(next!=nullptr)
    next->setTarget(tg);
  target = tg;
  pfx.setTarget(tg);
  syncAttachesSingle(pos);
  }

void Effect::setOrigin(Npc* npc) {
  if(next!=nullptr)
    next->setOrigin(npc);
  origin = npc;
  gfx.setOrigin(npc);
  syncAttachesSingle(pos);
  setupCollision(npc->world());
  }

void Effect::setObjMatrix(const Tempest::Matrix4x4& mt) {
  syncAttaches(mt);
  }

void Effect::syncAttaches(const Matrix4x4& inPos) {
  if(next!=nullptr)
    next->syncAttaches(inPos);
  syncAttachesSingle(inPos);
  }

void Effect::syncAttachesSingle(const Matrix4x4& inPos) {
  pos = inPos;

  auto  emTrjMode       = VisualFx::TrajectoryNone;
  float emTrjTargetElev = 0;
  Vec3  emSelfRotVel;

  if(root!=nullptr) {
    emTrjMode       = root->emTrjMode;
    emSelfRotVel    = root->emSelfRotVel;
    emTrjTargetElev = root->emTrjTargetElev;
    if(key!=nullptr) {
      if(key->emTrjMode.has_value())
        emTrjMode    = key->emTrjMode.value();
      if(key->emSelfRotVel.has_value())
        emSelfRotVel = key->emSelfRotVel.value();
      }
    }

  auto p = inPos;
  if((emTrjMode & VisualFx::Trajectory::Target)==VisualFx::Trajectory::Target && target!=nullptr) {
    // NOTE: needed for shrink-spell, light-spell
    p.identity();
    p.translate(target->mapBone(nodeSlot));
    }
  else if(true || emTrjMode != VisualFx::Trajectory::TrajectoryNone) {
    if(pose!=nullptr && boneId<pose->boneCount())
      p = pose->bone(boneId);
    else if(target!=nullptr)
      p = target->transform();
    }
  else {
    p = inPos;
    }

  if(selfRotation!=Vec3() && false) {
    // FIXME
    Matrix4x4 m;
    m.rotateOX(selfRotation.x);
    m.rotateOY(selfRotation.y);
    m.rotateOZ(selfRotation.z);
    p.mul(m);
    }

  p.set(3,1, p.at(3,1)+emTrjTargetElev);
  Vec3  pos3 = {p.at(3,0),p.at(3,1),p.at(3,2)};
  pfx  .setObjMatrix(p);
  light.setPosition(pos3);
  sfx  .setPosition(pos3);
  // above the hand, which would else shade half of the surroundings
  handGlow.setPosition(pos3+Vec3(0,20,0));
  }

void Effect::setKey(World& owner, SpellFxKey k, int32_t keyLvl) {
  if(next!=nullptr)
    next->setKey(owner,k);

  if(root==nullptr)
    return;

  keyType = k;
  key     = root->key(k,keyLvl);

  const VisualFx* vfx = root->emFXCreate;
  if(key!=nullptr && key->emCreateFXID!=nullptr)
    vfx  = key->emCreateFXID;

  if(vfx!=nullptr && !(next!=nullptr && next->is(*vfx))) {
    Vec3 pos3 = {pos.at(3,0),pos.at(3,1),pos.at(3,2)};
    auto ex   = Effect(*vfx,owner,pos3,k);
    ex.setActive(active);
    ex.setLooped(looped);
    if(pose!=nullptr && skeleton!=nullptr)
      ex.bindAttaches(*pose,*skeleton);
    next.reset(new Effect(std::move(ex)));
    }
  else if(vfx==nullptr) {
    next.reset(nullptr);
    }

  setupPfx      (owner);
  setupLight    (owner);
  setupSfx      (owner);
  setupCollision(owner);
  syncAttachesSingle(pos);
  }

void Effect::setMesh(const MeshObjects::Mesh* mesh) {
  if(next!=nullptr)
    next->setMesh(mesh);
  meshEmitter = mesh;
  if(root!=nullptr && root->isMeshEmmiter())
    pfx.setMesh(meshEmitter,pose);
  }

void Effect::setBullet(Bullet* b, World& owner) {
  if(next!=nullptr)
    next->setBullet(b,owner);
  bullet = b;
  setupCollision(owner);
  }

void Effect::setSpellId(int32_t s, World& owner) {
  if(next!=nullptr)
    next->setSpellId(s,owner);
  splId = s;
  spellAssigned = true;
  setupCollision(owner);
  }

uint64_t Effect::effectPrefferedTime() const {
  uint64_t ret = next==nullptr ? 0 : next->effectPrefferedTime();

  ret = std::max(ret, root==nullptr ? 0 : root->effectPrefferedTime());
  ret = std::max(ret, pfx  .effectPrefferedTime());
  // ret = std::max(ret, sfx  .effectPrefferedTime());
  ret = std::max(ret, gfx  .effectPrefferedTime());
  // ret = std::max(ret, light.effectPrefferedTime());
  return ret;
  }

bool Effect::isEndless() const {
  // only the effect's own: a child of life -1 ends with its parent
  return gfx.isEndless();
  }

bool Effect::isAlive() const {
  if(pfx.isAlive())
    return true;
  return (next!=nullptr && next->isAlive());
  }

void Effect::setPhysicsDisable() {
  noPhysics = true;
  pfx.setPhysicsDisable();
  }

void Effect::bindAttaches(const Pose& p, const Skeleton& to) {
  if(next!=nullptr)
    next->bindAttaches(p,to);

  skeleton = &to;
  pose     = &p;
  boneId   = to.findNode(nodeSlot);
  if(boneId==size_t(-1)) {
    // case: VOB_MAGICBURN
    boneId = to.findRootNode();
    }
  if(root!=nullptr && root->isMeshEmmiter())
    pfx.setMesh(meshEmitter,pose);
  }

void Effect::onCollide(World& world, const VisualFx* root, const Vec3& pos, Npc* npc, Npc* other, int32_t splId) {
  if(root==nullptr)
    return;

  const VisualFx* vfx = root->emFXCollStat;
  if(npc!=nullptr)
    vfx = root->emFXCollDyn;

   // Gothic 1 uses emFXCollDyn->sendAssessMagic as check for PERC_ASSESSMAGIC
   // Gothic 2 instead introduced new vfx emFXCollDynPerc specific for this purpose
  const bool g2     = world.version().game==2;
  const auto sender = g2 ? root->emFXCollDynPerc : vfx;
  if(sender!=nullptr && sender->sendAssessMagic && npc!=nullptr) {
    auto oth = other==nullptr ? npc : other;
    npc->perceptionProcess(*oth,npc,0,PERC_ASSESSMAGIC);
    }

  if(vfx!=nullptr) {
    Effect eff(*vfx,world,pos,SpellFxKey::Collide);
    eff.setStruck(npc);
    eff.setSpellId(splId,world);
    eff.setOrigin(other);
    eff.setActive(true);
    if(npc!=nullptr) {
      npc ->runEffect(std::move(eff));
      } else {
      world.runEffect(std::move(eff));
      }
    }

  if(npc!=nullptr && root->emFXCollDynPerc!=nullptr) {
    const VisualFx* vfxDyn = root->emFXCollDynPerc;
    Effect eff(*vfxDyn,world,pos,SpellFxKey::Collide);
    eff.setActive(true);
    npc->runEffect(std::move(eff));
    }
  }

void Effect::setupCollision(World& owner) {
  if(root==nullptr) {
    pfx.setPhysicsDisable();
    return;
    }

  bool emCheckCollision = root->emCheckCollision;
  if(key!=nullptr)
    emCheckCollision = key->emCheckCollision;

  // An explosion that asks for collisions itself is the area of the spell (the spreads of fire storm, pyrokinesis and
  // skull). The keys of such an effect do not set emCheckCollision, so the one of the effect counts
  const bool burst = spellAssigned && root->emCheckCollision && keyType==SpellFxKey::Collide;

  bool physics = false;
  if(root->emFXCollDyn!=nullptr || root->emFXCollDynPerc!=nullptr)
    physics = true;
  if(emCheckCollision)
    physics = true;
  if(noPhysics)
    physics = false;

  if(!pfx.isEmpty() && physics) {
    auto vfx = root;
    auto n   = origin;
    auto sId = splId;
    auto b   = bullet;
    if(burst) {
      // one hit for each, though he may leave the flames and come back into them
      std::vector<const Npc*> hit;
      if(struck!=nullptr)
        hit.push_back(struck);
      pfx.setPhysicsEnable(owner,[vfx,n,sId,hit](Npc& npc) mutable {
        if(n==&npc || std::find(hit.begin(),hit.end(),&npc)!=hit.end())
          return;
        hit.push_back(&npc);
        if(n!=nullptr && npc.world().script().isFriendlyFire(*n,npc))
          return;
        auto src = (n!=nullptr ? n : &npc);
        npc.takeDamage(*src,nullptr,vfx,sId);
        },true);
      return;
      }
    pfx.setPhysicsEnable(owner,[vfx,n,sId,b](Npc& npc) {
      if(b!=nullptr) {
        b->onEffectCollide(npc);
        }
      else if(n!=&npc) {
        auto src = (n!=nullptr ? n : &npc);
        npc.takeDamage(*src,b,vfx,sId);
        }
      });
    }
  }
