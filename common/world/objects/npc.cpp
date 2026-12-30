#include "utils/uitext.h"
#include "graphics/worldview.h"
#include "graphics/dynamic/frustrum.h"
#include "npc.h"

#include "game/barter.h"
#include "utils/feedback.h"

#include <Tempest/Matrix4x4>
#include <Tempest/Log>
#include <cctype>

#include "graphics/mesh/skeleton.h"
#include "graphics/visualfx.h"
#include "game/damagecalculator.h"
#include "game/globaleffects.h"
#include "game/serialize.h"
#include "game/gamescript.h"
#include "utils/string_frm.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/world.h"
#include "world/weatherground.h"
#include "game/gamesession.h"
#include "game/definitions/sounddefinitions.h"
#include "ui/damagenumbers.h"
#include "utils/versioninfo.h"
#include "utils/fileext.h"
#include "utils/dbgpainter.h"
#include "camera.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

/// how long AI_WaitTillEnd waits for a character before the scene goes on (ms)
static constexpr uint64_t WAIT_TILL_END_MAX = 30000;

/// a character that walks to a way point and does not move for that long is carried there (the scenes of the mods; ms)
static constexpr uint64_t GO_STUCK_MAX = 12000;
static constexpr uint64_t GO_NO_PROGRESS_MAX = 20000;
static constexpr uint64_t ANIM_RETRY_MAX = 8000;

static std::string_view humansTorchOverlay = "_TORCH.MDS";

std::string_view Npc::Routine::wayPointName() const {
  return point!=nullptr ? point->name : fallbackName;
  }


void Npc::GoTo::save(Serialize& fout) const {
  fout.write(npc, uint8_t(flag), wp, pos);
  }

void Npc::GoTo::load(Serialize& fin) {
  fin.read(npc, reinterpret_cast<uint8_t&>(flag), wp, pos);
  //NOTE: no real need to version check
  //if(fin.version()<53) {
    if(flag==GoToHint::GT_Enemy || flag==GoToHint::GT_EnemyG)
      clear(); // not persistent flags, and should be cleared by FAI
  //  }
  }

Vec3 Npc::GoTo::target() const {
  if(hasCrumb)
    return crumb;
  if(via!=nullptr)
    return via->position();
  if(npc!=nullptr)
    return npc->centerPosition();
  if(wp!=nullptr)
    return wp->position();
  return pos;
  }

bool Npc::GoTo::isClose(const Npc& self, float dist) const {
  if(flag==GT_Enemy)
    return self.fghAlgo.isInWRange(self, *npc, self.owner.script()); //need to be consistent with implAttack
  if(npc!=nullptr)
    return MoveAlgo::isClose(self, *npc, dist);
  if(wp!=nullptr)
    return MoveAlgo::isClose(self, *wp, dist);
  return MoveAlgo::isClose(self, pos, dist);
  }

bool Npc::GoTo::empty() const {
  return flag==Npc::GT_No;
  }

void Npc::GoTo::clear() {
  npc  = nullptr;
  wp   = nullptr;
  via  = nullptr;
  hasCrumb = false;
  flag = Npc::GT_No;
  }

void Npc::GoTo::set(Npc* to, Npc::GoToHint hnt) {
  hasCrumb = false;
  npc  = to;
  wp   = nullptr;
  via  = nullptr;
  flag = hnt;
  }

void Npc::GoTo::set(const WayPoint* to, GoToHint hnt) {
  hasCrumb = false;
  npc  = nullptr;
  wp   = to;
  via  = nullptr;
  flag = hnt;
  }

void Npc::GoTo::set(const Item* to) {
  hasCrumb = false;
  pos  = to->position();
  flag = Npc::GT_Item;
  }

void Npc::GoTo::set(const Vec3& to) {
  hasCrumb = false;
  pos  = to;
  flag = GT_Point;
  }

void Npc::GoTo::setFlee() {
  hasCrumb = false;
  flag = GT_Flee;
  }


struct Npc::TransformBack {
  static size_t monsterIdAivar(Npc& self) {
    auto* sym = self.owner.script().findSymbol("AIV_MM_REAL_ID");
    if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::INT)
      return size_t(-1);
    return size_t(sym->get_int());
    }

  TransformBack(Npc& self) {
    hnpc        = std::make_shared<zenkit::INpc>(*self.hnpc);
    invent      = std::move(self.invent);
    self.invent = Inventory(); // cleanup

    std::memcpy(talentsSk,self.talentsSk,sizeof(talentsSk));
    std::memcpy(talentsVl,self.talentsVl,sizeof(talentsVl));

    body     = std::move(self.body);
    head     = std::move(self.head);
    vHead    = self.vHead;
    vTeeth   = self.vTeeth;
    vColor   = self.vColor;
    bdColor  = self.bdColor;

    skeleton = self.visual.visualSkeleton();
    }

  TransformBack(Npc& owner, zenkit::DaedalusVm& vm, Serialize& fin) {
    hnpc           = std::make_shared<zenkit::INpc>();
    hnpc->user_ptr = nullptr;
    fin.readNpc(vm, hnpc);
    invent.load(fin,owner);
    fin.read(talentsSk,talentsVl);
    fin.read(body,head,vHead,vTeeth,vColor,bdColor);

    std::string sk;
    fin.read(sk);
    skeleton = Resources::loadSkeleton(sk);
    }

  void undo(Npc& self) {
    int32_t aivar[zenkit::INpc::aivar_count]={};

    auto exp      = self.hnpc->exp;
    auto exp_next = self.hnpc->exp_next;
    auto lp       = self.hnpc->lp;
    auto level    = self.hnpc->level;
    std::memcpy(aivar,self.hnpc->aivar,sizeof(aivar));

    *self.hnpc          = *hnpc;

    self.hnpc->user_ptr = &self;
    self.hnpc->exp      = exp;
    self.hnpc->exp_next = exp_next;
    self.hnpc->lp       = lp;
    self.hnpc->level    = level;
    std::memcpy(self.hnpc->aivar,aivar,sizeof(aivar));
    // The creature has its own id in the aivars (AIV_MM_REAL_ID), set by its instance; it is not the hero's. Left
    // behind, the scripts keep taking him for that creature (Velaya: the potion for resistance asks for a
    // transformation into a dragon snapper and was content with one from days before)
    if(const size_t id = monsterIdAivar(self); id<zenkit::INpc::aivar_count)
      self.hnpc->aivar[id] = hnpc->aivar[id];

    self.invent = std::move(invent);
    std::memcpy(self.talentsSk,talentsSk,sizeof(talentsSk));
    std::memcpy(self.talentsVl,talentsVl,sizeof(talentsVl));

    self.body    = std::move(body);
    self.head    = std::move(head);
    self.vHead   = vHead;
    self.vTeeth  = vTeeth;
    self.vColor  = vColor;
    self.bdColor = bdColor;
    }

  void save(Serialize& fout) {
    fout.write(*hnpc);
    invent.save(fout);
    fout.write(talentsSk,talentsVl);
    fout.write(body,head,vHead,vTeeth,vColor,bdColor);
    fout.write(skeleton!=nullptr ? skeleton->name() : "");
    }

  std::shared_ptr<zenkit::INpc>   hnpc={};
  Inventory                       invent;
  int32_t                         talentsSk[TALENT_MAX_G2]={};
  int32_t                         talentsVl[TALENT_MAX_G2]={};

  std::string                     body,head;
  int32_t                         vHead=0, vTeeth=0, vColor=0;
  int32_t                         bdColor=0;

  const Skeleton*                 skeleton = nullptr;
  };


Npc::Npc(World &owner, size_t instance, std::string_view waypoint, NpcProcessPolicy aiPolicy)
  :owner(owner),aiPolicy(aiPolicy),mvAlgo(*this) {
  outputPipe     = owner.script().openAiOuput();

  hnpc           = std::make_shared<zenkit::INpc>();
  hnpc->user_ptr = this;
  hnpc->id       = int32_t(instance & 0x7FFFFFFF);
  hnpc->wp       = std::string(waypoint);

  if(instance==size_t(-1))
    return;

  owner.script().initializeInstanceNpc(hnpc, instance);

  // vanilla behavior: equip best weapon and set non-zero damage type
  if(!isPlayer())
    invent.autoEquipWeapons(*this);
  if(hnpc->damage_type==0)
    hnpc->damage_type = 2;
  setTrueGuild(hnpc->guild); // https://worldofplayers.ru/threads/12446/post-878087
  setPerceptionTime(5000);   // https://github.com/Try/OpenGothic/pull/720#issuecomment-2602908614
  }

Npc::~Npc(){
  if(currentInteract)
    currentInteract->detach(*this,true);
  if(hnpc!=nullptr && hnpc->user_ptr==this)
    hnpc->user_ptr = nullptr;
  }

void Npc::save(Serialize &fout, size_t id, std::string_view directory) {
  fout.setEntry("worlds/",fout.worldName(),directory,id,"/data");
  fout.write(*hnpc);
  fout.write(body,head,vHead,vTeeth,bdColor,vColor,bdFatness);
  fout.write(x,y,z,angle,sz);
  fout.write(wlkMode,trGuild,talentsSk,talentsVl,refuseTalkMilis);
  fout.write(permAttitude,tmpAttitude);
  fout.write(perceptionTime,perceptionNextTime);
  for(auto& i:perception)
    fout.write(i.func);

  // extra state
  fout.write(lastHitType,lastHitSpell);
  fout.writeSymbol(currentSpellCast);
  fout.write(uint8_t(castLevel),castNextTime,manaInvested,aiExpectedInvest);
  fout.write(spellInfo);

  saveTrState(fout);
  saveAiState(fout);

  fout.write(currentInteract,currentOther,currentVictim);
  fout.write(currentLookAt,currentLookAtNpc,currentTarget,nearestEnemy);

  go2.save(fout);
  fout.write(currentFp,currentFpLock);
  wayPath.save(fout);

  mvAlgo.save(fout);
  fghAlgo.save(fout);
  fout.write(lastEventTime,angleY,runAng);
  fout.write(invTorch);
  fout.write(isUsingTorch() && !nightTorch);

  Vec3 phyPos = physic.position();
  fout.write(phyPos);

  fout.setEntry("worlds/",fout.worldName(),directory,id,"/visual");
  visual.save(fout,*this);

  fout.setEntry("worlds/",fout.worldName(),directory,id,"/inventory");
  if(!invent.isEmpty() || id==size_t(-1))
    invent.save(fout);
  if(!walkStopChasmEnabled) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-movement");
    fout.write(uint8_t(1),walkStopChasmEnabled);
    }
  if(compatDiveLimit>=0) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-breath");
    fout.write(uint8_t(1),compatDiveLimit,compatDiveRemaining);
    }
  if(visual.pose().hasModelClock()) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-model-clock");
    fout.write(uint8_t(1));
    visual.pose().saveModelClock(fout);
    }
  auto endless = visual.endlessEffects();
  endless.insert(endless.end(),restoreEffects.begin(),restoreEffects.end());
  if(!endless.empty()) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-endless-effects");
    fout.write(uint8_t(1),uint32_t(endless.size()));
    for(auto& i:endless)
      fout.write(i);
    }
  if(!randomAni.empty()) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-random-ani");
    fout.write(uint8_t(1),uint32_t(randomAni.size()));
    for(auto& r:randomAni) {
      fout.write(r.base,r.freq,uint32_t(r.list.size()));
      for(auto& i:r.list)
        fout.write(i);
      }
    }
  if(!props.empty()) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-props");
    fout.write(uint8_t(1),uint32_t(props.size()));
    for(auto& i:props)
      fout.write(i.slot,i.visual);
    }
  // an entry of its own: older saves have none, older builds skip it
  if(purse.isOpen()) {
    fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-trader-purse");
    fout.write(uint8_t(1),uint64_t(purse.cash),purse.chapter);
    }
  if(auto* light = owner.script().findSymbol("SPL_LIGHT"); light!=nullptr && light->type()==zenkit::DaedalusDataType::INT) {
    const uint64_t remaining = visual.spellRemainingTime(light->get_int(),owner.tickCount());
    if(remaining>0) {
      fout.setEntry("worlds/",fout.worldName(),directory,id,"/compat-light-spell");
      fout.write(uint8_t(1),light->get_int(),remaining);
      }
    }
  }

void Npc::load(Serialize &fin, size_t id, std::string_view directory) {
  fin.setEntry("worlds/",fin.worldName(),directory,id,"/data");

  hnpc = std::make_shared<zenkit::INpc>();
  hnpc->user_ptr        = this;
  fin.readNpc(owner.script().getVm(), hnpc);
  fin.read(body,head,vHead,vTeeth,bdColor,vColor,bdFatness);

  auto* sym = owner.script().findSymbol(hnpc->symbol_index());
  if (sym != nullptr)
    sym->set_instance(hnpc);

  fin.read(x,y,z,angle,sz);
  fin.read(wlkMode,trGuild,talentsSk,talentsVl,refuseTalkMilis);
  walkOverride.reset();
  durtyTranform = TR_Pos|TR_Rot|TR_Scale;
  if(fin.version()<55)
    angle -= 90;

  fin.read(permAttitude,tmpAttitude);
  fin.read(perceptionTime,perceptionNextTime);
  for(auto& i:perception)
    fin.read(i.func);

  // extra state
  fin.read(lastHitType,lastHitSpell);
  currentSpellCast = fin.readSymbol();
  fin.read(reinterpret_cast<uint8_t&>(castLevel),castNextTime);
  if(fin.version()>44)
    fin.read(manaInvested,aiExpectedInvest);
  fin.read(spellInfo);
  loadTrState(fin);
  loadAiState(fin);

  fin.read(currentInteract,currentOther,currentVictim);
  if(fin.version()>=42)
    fin.read(currentLookAt);
  fin.read(currentLookAtNpc,currentTarget,nearestEnemy);

  go2.load(fin);
  fin.read(currentFp,currentFpLock);
  wayPath.load(fin);

  mvAlgo.load(fin);
  fghAlgo.load(fin);
  fin.read(lastEventTime,angleY,runAng);

  bool isUsingTorch = false;
  if(fin.version()>36) {
    fin.read(invTorch);
    fin.read(isUsingTorch);
    }

  Vec3 phyPos = {};
  fin.read(phyPos);

  fin.setEntry("worlds/",fin.worldName(),directory,id,"/visual");
  visual.load(fin,*this);
  physic.setPosition(phyPos);

  setVisualBody(vHead,vTeeth,vColor,bdColor,body,head);

  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/inventory"))
    invent.load(fin,*this);

  walkStopChasmEnabled = true;
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-movement")) {
    uint8_t version = 0;
    fin.read(version);
    if(version==1)
      fin.read(walkStopChasmEnabled);
    }
  compatDiveLimit = -1;
  compatDiveRemaining = 0;
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-breath")) {
    uint8_t version = 0;
    fin.read(version);
    if(version==1)
      fin.read(compatDiveLimit,compatDiveRemaining);
    }

  restoreEffects.clear();
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-endless-effects")) {
    uint8_t  version = 0;
    uint32_t count   = 0;
    fin.read(version);
    if(version==1) {
      fin.read(count);
      for(uint32_t i=0; i<count && i<64; ++i) {
        std::string name;
        fin.read(name);
        restoreEffects.push_back(std::move(name));
        }
      }
    }

  randomAni.clear();
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-random-ani")) {
    uint8_t  version = 0;
    uint32_t count   = 0;
    fin.read(version);
    if(version==1) {
      fin.read(count);
      for(uint32_t i=0; i<count && i<64; ++i) {
        RandomAni r;
        uint32_t  n = 0;
        fin.read(r.base,r.freq,n);
        for(uint32_t j=0; j<n && j<256; ++j) {
          std::string name;
          fin.read(name);
          r.list.push_back(std::move(name));
          }
        randomAni.push_back(std::move(r));
        }
      }
    }

  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-props")) {
    uint8_t  version = 0;
    uint32_t count   = 0;
    fin.read(version);
    if(version==1) {
      fin.read(count);
      for(uint32_t i=0; i<count && i<16; ++i) {
        std::string slot, mesh;
        fin.read(slot,mesh);
        setProp(slot,mesh);
        }
      }
    }

  purse = TraderPurse();
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-trader-purse")) {
    uint8_t version = 0;
    fin.read(version);
    if(version==1) {
      uint64_t cash = 0;
      fin.read(cash,purse.chapter);
      purse.cash = int64_t(cash);
      }
    }

  // post-alignment
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-model-clock")) {
    uint8_t version = 0;
    fin.read(version);
    if(version==1)
      visual.pose().loadModelClock(fin);
    }
  if(fin.setEntry("worlds/",fin.worldName(),directory,id,"/compat-light-spell")) {
    uint8_t version = 0;
    fin.read(version);
    if(version==1) {
      int32_t spell = -1;
      uint64_t remaining = 0;
      fin.read(spell,remaining);
      auto* light = owner.script().findSymbol("SPL_LIGHT");
      if(light!=nullptr && light->type()==zenkit::DaedalusDataType::INT && light->get_int()==spell)
        visual.restoreLightSpell(owner,*this,spell,remaining);
      }
    }
  updateTransform();
  if(isUsingTorch)
    visual.setTorch(true,owner);
  else
    delOverlay(string_frm(visual.visualSkeletonScheme(), humansTorchOverlay)); // of a torch of the night
  if(isDead())
    physic.setEnable(false);
  }

void Npc::postValidate() {
  if(currentInteract!=nullptr && !currentInteract->isAttached(*this))
    currentInteract = nullptr;
  }

void Npc::saveAiState(Serialize& fout) const {
  fout.write(aniWaitTime,waitTime,faiWaitTime,outWaitTime);
  fout.write(uint8_t(aiPolicy));
  fout.write(aiState.funcIni,aiState.funcLoop,aiState.funcEnd,aiState.sTime,aiState.eTime,aiState.started,aiState.loopNextTime);
  fout.write(aiPrevState);

  aiQueue.save(fout);
  aiQueueOverlay.save(fout);

  fout.write(uint32_t(routines.size()));
  for(auto& i:routines) {
    fout.write(i.start,i.end,i.callback,i.point,i.fallbackName);
    }
  }

void Npc::loadAiState(Serialize& fin) {
  fin.read(aniWaitTime);
  fin.read(waitTime,faiWaitTime);
  fin.read(outWaitTime);
  fin.read(reinterpret_cast<uint8_t&>(aiPolicy));
  fin.read(aiState.funcIni,aiState.funcLoop,aiState.funcEnd,aiState.sTime,aiState.eTime,aiState.started,aiState.loopNextTime);
  fin.read(aiPrevState);

#ifndef NDEBUG
  if(auto s = owner.script().findSymbol(aiState.funcIni.ptr)) {
    aiState.hint = s->name().c_str();
    }
#endif

  aiQueue.load(fin);
  aiQueueOverlay.load(fin);

  uint32_t size=0;
  fin.read(size);
  routines.resize(size);
  for(auto& i:routines) {
    fin.read(i.start,i.end,i.callback,i.point);
    if(fin.version()>51)
      fin.read(i.fallbackName);
    }
  }

void Npc::saveTrState(Serialize& fout) const {
  if(transformSpl!=nullptr) {
    fout.write(true);
    transformSpl->save(fout);
    } else {
    fout.write(false);
    }
  }

void Npc::loadTrState(Serialize& fin) {
  bool hasTr = false;
  fin.read(hasTr);
  if(hasTr) {
    transformSpl.reset(new TransformBack(*this, owner.script().getVm(), fin));
    return;
    }
  // savegames made before the id of the creature was given back at the end of a transformation
  auto* self = owner.script().findSymbol(hnpc->symbol_index());
  if(self!=nullptr && self->name()=="PC_HERO" && guild()<GIL_SEPERATOR_HUM) {
    if(const size_t id = TransformBack::monsterIdAivar(*this); id<zenkit::INpc::aivar_count)
      hnpc->aivar[id] = 0;
    }
  }

bool Npc::setPosition(float ix, float iy, float iz) {
  if(x==ix && y==iy && z==iz)
    return false;
  x = ix;
  y = iy;
  z = iz;
  durtyTranform |= TR_Pos;
  physic.setPosition(Vec3{x,y,z});
  return true;
  }

bool Npc::setPosition(const Tempest::Vec3& pos) {
  return setPosition(pos.x,pos.y,pos.z);
  }

void Npc::setViewPosition(const Tempest::Vec3& pos) {
  x = pos.x;
  y = pos.y;
  z = pos.z;
  durtyTranform |= TR_Pos;
  }

int Npc::aiOutputOrderId() const {
  return aiQueue.aiOutputOrderId();
  }

bool Npc::performOutput(const AiQueue::AiAction &act) {
  if(act.target==nullptr) //FIXME: target is null after loading
    return true;
  const int order = act.target->aiOutputOrderId();
  if(order<act.i0)
    return false;
  if(aiOutputBarrier>owner.tickCount() && act.target==this && !isPlayer())
    return false;
  // A dialog holds the next line back until the last one is over, outside of it only this keeps two speakers apart
  if(act.act==AI_Output && act.target->aiOutputBarrier>owner.tickCount() && outputPipe==owner.script().openAiOuput())
    return false;
  if(act.act==AI_Output && act.s0.empty())
    return true; // no text, no sound: only the place in the order of the lines (TRIA_Start of LeGo)
  if(aiPolicy>=NpcProcessPolicy::AiFar)
    return true; // don't waste CPU on far-away svm-talks
  if(act.act==AI_Output           && outputPipe->output   (*this,act.s0)) {
    // without the dialog window nothing else shows what the hero says or is told
    if(outputPipe==owner.script().openAiOuput() && (isPlayer() || act.target->isPlayer()))
      Gothic::inst().onOverheard(*this,std::string_view(act.s0));
    if(owner.script().hasDma())
      Log::d("[",owner.tickCount(),"] ",displayName().data(),": ",act.s0);
    return true;
    }
  auto svm = owner.script().messageFromSvm(act.s0,hnpc->voice);
  if(act.act==AI_OutputSvm        && outputPipe->outputSvm(*this,svm))
    return true;
  if(act.act==AI_OutputSvmOverlay && outputPipe->outputOv(*this,svm))
    return true;
  return false;
  }

void Npc::setDirection(const Tempest::Vec3& pos) {
  float a = angleDir(pos.x, pos.z);
  setDirection(a);
  }

void Npc::setDirection(float rotation) {
  durtyTranform |= TR_Rot;
  angle = rotation;
  physic.setRotation(angle);
  }

void Npc::setDirectionY(float rotation) {
  if(rotation>90)
    rotation = 90;
  if(rotation<-90)
    rotation = -90;
  rotation = std::fmod(rotation,360.f);
  if(!mvAlgo.isDive() && !(interactive()!=nullptr && interactive()->isLadder()))
    return;
  angleY = rotation;
  durtyTranform |= TR_Rot;
  }

void Npc::setRunAngle(float angle) {
  durtyTranform |= TR_Rot;
  runAng = angle;
  }

float Npc::angleDir(float x, float z) {
  float a = 0;
  if(x!=0.f || z!=0.f)
    a = 180.f*std::atan2(z,x)/float(M_PI);
  return a;
  }

// B_KillNpc gives an old coin to the bodies that must stay in the world (the dead pirates Angus and Hank in the Addon cave)
static bool hasBodyMarker(World& world, const Inventory& inv) {
  const size_t coin = world.script().findSymbolIndex("ITMI_OLDCOIN");
  return coin!=size_t(-1) && inv.itemCount(coin)>0;
  }

// Puts the character on a way point. A fall ends here: the speed it has gathered would take him through the floor of
// the new place in one step
void Npc::placeAt(const Tempest::Vec3& pos) {
  setPosition(pos);
  stopFall();
  }

void Npc::stopFall() {
  if(mvAlgo.stopFall() && !isDead())
    visual.stopAnim(*this,"");
  }

// Who has dropped this far will not land anywhere: he fell out of the world. There he stays alive, talks and is heard,
// but is not seen (Velaya's Irrer, many kilometers deep)
void Npc::rescueFromVoid() {
  if(isPlayer() || isDead() || mvAlgo.fallHeight()<FallOutOfWorld)
    return;
  const WayPoint* at = currentTaPoint();
  if(at==nullptr)
    at = currentFp!=nullptr ? currentFp : owner.findWayPoint(Vec3(x,0,z));
  if(at==nullptr)
    return;
  Log::i("[",displayName().data(),"] fell out of the world at ",x," ",y," ",z,", he is put back to ",at->name);
  placeAt(at->position());
  setDirection(at->direction());
  clearGoTo();
  wayPath.clear();
  }

// Gothic runs the states of the people around the hero only: an AI_GotoNpc to him cannot start, or go on, from far
// away. Here they all run, and whoever wants to talk to him would follow him across the world (Velaya's Irrer). His
// party does follow from anywhere
bool Npc::isPursuitOutOfRange(const Npc& to) const {
  const size_t AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  // 50 m: where Gothic takes a person out of the world (SPAWN_REMOVERANGE of its SystemPack.ini)
  return !isPlayer() && to.isPlayer() && qDistTo(to)>5000.f*5000.f && hnpc->aivar[AIV_PARTYMEMBER]==0;
  }

// He gives up and, as in Gothic when the hero leaves him behind, is found at the place of his routine again. Only while
// nobody looks
void Npc::endFarPursuit() {
  clearGoTo();
  wayPath.clear();
  const WayPoint* at = routines.empty() ? nullptr : currentTaPoint();
  if(at==nullptr || isDown() || interactive()!=nullptr || (at->position()-position()).quadLength()<FarPursuit*FarPursuit)
    return;
  if(auto camera = Gothic::inst().camera()) {
    Frustrum view;
    view.make(camera->viewProj(),1,1);
    if(view.width>0 && (view.testPoint(centerPosition(),300.f) || view.testPoint(at->position(),300.f)))
      return;
    }
  Log::i("[",displayName().data(),"] has lost the hero, he is back at ",at->name);
  placeAt(at->position());
  setDirection(at->direction());
  }

// Cheap test for a character that ought to be on screen but cannot be drawn where he is; nullptr if nothing is wrong
const char* Npc::drawTrouble() const {
  if(visual.visualSkeleton()==nullptr)
    return nullptr;
  if(visual.bodyMissing())
    return "no body mesh";
  const auto& m  = visual.transform();
  const Vec3  at = {m.at(3,0), m.at(3,1), m.at(3,2)};
  if(!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z))
    return "transform is not a number";
  if((at-position()).quadLength()>300.f*300.f)
    return "model is drawn away from the character";
  if(visual.pose().boneCount()>0) {
    const auto& b = visual.pose().bone(0);
    const Vec3  d = Vec3{b.at(3,0), b.at(3,1), b.at(3,2)} - position();
    if(!(d.quadLength()<1000.f*1000.f))
      return "bones are away from the character";
    }
  return nullptr;
  }

// Writes it down once, when it lasted two looks: the evidence for a character that was not seen
void Npc::logDrawTrouble() {
  const char* t = drawTrouble();
  if(t==nullptr) {
    if(drawTroubleCount<2)
      drawTroubleCount = 0;
    return;
    }
  if(drawTroubleCount>=2 || ++drawTroubleCount<2)
    return;
  const auto& m = visual.transform();
  Log::i("[",displayName().data(),"] near and in view but not drawn: ",t," (at ",x," ",y," ",z,", model at ",
         m.at(3,0)," ",m.at(3,1)," ",m.at(3,2),", policy ",int(aiPolicy),", torch ",isUsingTorch(),")");
  }

bool Npc::resetPositionToTA(bool timeSkip) {
  if(held)
    return true;
  const bool g2       = owner.version().game==2;
  const bool isDragon = (g2 && guild()==GIL_DRAGON);
  const bool isDead   = this->isDead();

  if(isDead && !invent.hasMissionItems() && !hasBodyMarker(owner,invent) && !isDragon)
    return false;

  invent.clearSlot(*this,"",currentInteract!=nullptr);
  if(!isPlayer())
    setInteraction(nullptr,true);

  // return monsters to their way-points
  // if(routines.empty() && !isPlayer())
  //   return currentTaPoint()!=nullptr;

  attachToPoint(nullptr);
  // Wld_SetTime moves the characters to their routine, not the hero: what the script queued for him just before stays
  // (Archolos: he joins the guard, Velaya: he is brought to the ceremony at the end of the game)
  if(!isPlayer() || !timeSkip)
    clearAiQueue();

  if(!isDead) {
    visual.stopAnim(*this,"");
    clearState(true);
    }

  if(isPlayer())
    return true;

  auto at = currentTaPoint();
  if(at==nullptr)
    return false;

  if(at->isLocked() && !isDead) {
    auto p = owner.findNextPoint(*at);
    if(p!=nullptr)
      at = p;
    }
  placeAt     (at->position() );
  setDirection(at->direction());
  owner.script().fixNpcPosition(*this,0,100);

  if(!isDead) {
    attachToPoint(at);
    invent.autoEquipWeapons(*this);
    }

  owner.script().invokeRefreshAtInsert(*this);
  return true;
  }

void Npc::stopDlgAnim() {
  visual.stopDlgAnim(*this);
  }

void Npc::stopDlgGestures() {
  visual.stopDlgAnim(*this,false);
  }

void Npc::clearSpeed() {
  mvAlgo.clearSpeed();
  }

void Npc::setProcessPolicy(NpcProcessPolicy t) {
  if(aiPolicy==t)
    return;
  walkOverride.reset();
  if(aiPolicy==NpcProcessPolicy::Player)
    runAng = 0;
  aiPolicy=t;
  }

void Npc::setWalkMode(WalkBit m) {
  //NOTE: other bits are situational, and should not be set directly
  wlkMode = m & (WalkBit::WM_Run | WalkBit::WM_Walk | WalkBit::WM_Sneak);
  }

WalkBit Npc::walkMode() const {
  auto wlk = wlkMode;
  // Analog gait is transient; script and save state retain their own walk mode.
  if(walkOverride.has_value())
    wlk = (wlk & ~WalkBit::WM_Walk) | (*walkOverride ? WalkBit::WM_Walk : WalkBit::WM_Run);
  if(mvAlgo.isDive())
    wlk = WalkBit::WM_Dive;
  else if(mvAlgo.isSwim())
    wlk = WalkBit::WM_Swim;
  else if(mvAlgo.isInWater())
    wlk = WalkBit::WM_Water;
  return wlk;
  }

bool Npc::isPlayer() const {
  return aiPolicy==NpcProcessPolicy::Player;
  }

bool Npc::startClimb(JumpStatus jump) {
  setPosition(physic.position());
  visual.setAnimRotate(*this,0);
  const Vec3 pos0 = position();
  if(jump.back>0.f) {
    const float rot = rotationRad();
    setPosition(pos0 - Vec3(std::cos(rot),0,std::sin(rot))*jump.back);
    }
  if(mvAlgo.startClimb(jump))
    return true;
  setPosition(pos0);
  return false;
  }

void Npc::checkHealth(bool allowUnconscious, HitSound sndMask) {
  int32_t hp = attribute(ATR_HITPOINTS);
  if(hp>1 || (hp==1 && !allowUnconscious)) {
    physic.setEnable(true);
    return;
    }
  if(isDead())
    return;
  if(isUnconscious() && allowUnconscious)
    return;

  bool death = hp<=0 && !allowUnconscious;
  onNoHealth(death,sndMask);
  }

void Npc::onNoHealth(bool death, HitSound sndMask) {
  invent.switchActiveWeapon(*this,Item::NSLOT);
  // A monster's runes are body parts (the Gothic 1 ice golem heart is the Ice Cube rune): equipped items are hidden
  // on a body, so the hearts Xardas asks for could not be taken
  if(death && isMonster())
    invent.unequipRunes(*this);
  // B_RemoveNpc queues AI_Teleport to TOT and kills the character in the same call. He is not dying, he leaves the game:
  // nothing falls from his hands, or the militia crossbows of Velaya's plague guards were left in the street to take
  const bool removed = death && !isPlayer() && aiQueue.hasTeleport(owner.deadPoint());
  // CoM: in some scenes the hero keeps the weapon when he falls unconscious
  if(!removed && (death || !owner.script().dmaDropUnconscious(*this)))
    visual.dropWeapon(*this);
  if(!removed)
    visual.dropShield(*this);
  dropTorch(false,removed);
  clearProps();
  visual.setToFightMode(WeaponState::NoWeapon);
  updateWeaponSkeleton();

  setOther(lastHit);
  clearAiQueue();
  attachToPoint(nullptr);
  // his body belongs to TOT as well, not where he stood
  if(removed)
    setPosition(owner.deadPoint().position());

  const char* svm   = death ? "SVM_%d_DEAD" : "SVM_%d_AARGH";
  const char* state = death ? "ZS_Dead"     : "ZS_Unconscious";

  if(!death)
    hnpc->attribute[ATR_HITPOINTS] = 1;

  size_t fdead=owner.script().findSymbolIndex(state);
  startState(fdead,"",gtime::endOfTime(),true);
  // Npc's outside of ai range don't enter ZS_Dead in vanilla.
  //  this quirk has important interaction with merchant npc's.
  // Example:
  //   Sengrath's crossbow lacks MISSION flag and would be removed on ZS_Dead start
  if(aiPolicy==NpcProcessPolicy::AiFar || aiPolicy==NpcProcessPolicy::AiFar2)
    aiState.started = true;
  // Note: clear perceptions for William in Jarkentar
  for(size_t i=0;i<PERC_Count;++i)
    setPerceptionDisable(PercType(i));
  if(hnpc->voice>0 && sndMask!=HS_NoSound && !isDive()) {
    emitSoundSVM(svm);
    }

  setInteraction(nullptr,true);
  invent.clearSlot(*this,"",false);

  if(death)
    physic.setEnable(false);

  if(death)
    setAnim(lastHitType=='A' ? Anim::DeadA        : Anim::DeadB); else
    setAnim(lastHitType=='A' ? Anim::UnconsciousA : Anim::UnconsciousB);
  }

bool Npc::hasAutoroll() const {
  auto gl = std::min<uint32_t>(guild(),GIL_MAX);
  return owner.script().guildVal().disable_autoroll[gl]==0;
  }

void Npc::stopWalkAnimation() {
  if(interactive()==nullptr)
    visual.stopWalkAnim(*this);
  setAnimRotate(0);
  }

World& Npc::world() {
  return owner;
  }

Vec3 Npc::position() const {
  return {x,y,z};
  }

Matrix4x4 Npc::transform() const {
  return visual.transform();
  }

Vec3 Npc::cameraBone(bool isFirstPerson) const {
  const size_t head = visual.pose().findNode("BIP01 HEAD");

  Vec3 r = {};
  if(isFirstPerson && head!=size_t(-1)) {
    r = visual.mapBone(head);
    } else {
    auto mt = visual.pose().rootBone();
    mt.project(r);
    }

  return r;
  }

Matrix4x4 Npc::cameraMatrix(bool isFirstPerson) const {
  const size_t head = visual.pose().findNode("BIP01 HEAD");
  if(isFirstPerson && head!=size_t(-1)) {
    return visual.pose().bone(head);
    }
  return visual.pose().rootBone();
  }

float Npc::rotation() const {
  return angle;
  }

float Npc::rotationRad() const {
  return angle*float(M_PI)/180.f;
  }

float Npc::rotationY() const {
  return angleY;
  }

float Npc::rotationYRad() const {
  return angleY*float(M_PI)/180.f;
  }

Bounds Npc::bounds() const {
  return visual.bounds();
  }

auto Npc::bBoxCol() const -> const Vec3* {
  if(visual.visualSkeleton()==nullptr)
    return nullptr;
  return visual.visualSkeleton()->bboxCol;
  }

auto Npc::bBox() const -> const Vec3* {
  if(visual.visualSkeleton()==nullptr)
    return nullptr;
  return visual.visualSkeleton()->bbox;
  }

Vec3 Npc::centerPosition() const {
  auto p = position();
  // p.y += 15; // seem to be off by ~15 centimeters, according to comparations vanilla testing
  p.y += visual.pose().translateY();
  return p;
  }

Vec3 Npc::collosionCenter() const {
  auto p = position();
  p += physic.centerAsym();
  return p;
  }

Npc* Npc::lookAtTarget() const {
  return currentLookAtNpc;
  }

std::string_view Npc::portalName() {
  return mvAlgo.portalName();
  }

std::string_view Npc::formerPortalName() {
  return mvAlgo.formerPortalName();
  }

float Npc::qDistTo(const Vec3 pos) const {
  auto dp = pos - centerPosition();
  return dp.quadLength();
  }

float Npc::qDistTo(const WayPoint *f) const {
  if(f==nullptr)
    return 0.f;
  return qDistTo(f->position());
  }

float Npc::qDistTo(const Npc &p) const {
  return qDistTo(p.centerPosition());
  }

float Npc::qDistTo(const Interactive &p) const {
  auto pos = p.nearestPoint(*this);
  return qDistTo(pos);
  }

float Npc::qDistTo(const Item& p) const {
  auto pos = p.midPosition();
  return qDistTo(pos);
  }

Tempest::Vec3 Npc::fightDistanceTo(const Npc& tg) const {
  // Game scripts describe combat distance as the distance between BIP01 bones. Animations keep BIP01 over the model's
  // origin, while the skeleton's bind root can sit far off it (Scavenger 78 cm, Giant bug 76 cm, Waran 110 cm),
  // so measure from the origin at the root's height
  auto center = [](const Npc& npc) {
    Vec3 cen = npc.position();
    if(auto sk = npc.visual.visualSkeleton())
      cen.y += sk->rootTr.y;
    return cen;
    };
  return center(*this)-center(tg);
  }

uint8_t Npc::calcAniComb() const {
  if(currentTarget==nullptr)
    return 0;
  auto dpos = currentTarget->position() - position();
  return Pose::calcAniComb(dpos,angle);
  }

std::string_view Npc::displayName() const {
  return hnpc->name[0];
  }

Tempest::Vec3 Npc::displayPosition() const {
  auto p = visual.displayPosition();
  return p+position();
  }

void Npc::setVisual(std::string_view visual) {
  auto skelet = Resources::loadSkeleton(visual);
  setVisual(skelet);
  setPhysic(owner.physic()->addGhostObj(skelet));
  }

bool Npc::hasOverlay(std::string_view sk) const {
  auto skelet = Resources::loadSkeleton(sk);
  return hasOverlay(skelet);
  }

bool Npc::hasOverlay(const Skeleton* sk) const {
  return visual.hasOverlay(sk);
  }

void Npc::addOverlay(std::string_view sk, uint64_t time) {
  auto skelet = Resources::loadSkeleton(sk);
  addOverlay(skelet,time);
  }

void Npc::addOverlay(const Skeleton* sk, uint64_t time) {
  if(time!=0)
    time+=owner.tickCount();
  visual.addOverlay(sk,time);
  }

void Npc::delOverlay(std::string_view sk) {
  visual.delOverlay(sk);
  }

void Npc::delOverlay(const Skeleton *sk) {
  visual.delOverlay(sk);
  }

void Npc::setHeld(bool h) {
  held = h;
  if(!h)
    return;
  attachToPoint(nullptr);
  clearGoTo();
  wayPath.clear();
  }

// [PATCHES] mageLight: the Light spell of the game for who has one of the magic guilds or is a paladin
const VisualFx* Npc::mageLightFx() const {
  if(Gothic::settingsGetI("PATCHES","mageLight")==0 || (uint32_t(hnpc->flags) & 4u)!=0)
    return nullptr;
  const bool     g2  = owner.version().game==2;
  const uint32_t gil = guild();
  const bool     pal = g2 && gil==GIL_PAL;
  const bool     mage = g2 ? (gil==GIL_KDF || gil==GIL_KDW || gil==GIL_DMT)
                           : (gil==GIL_G1_KDF || gil==GIL_G1_KDW || gil==GIL_G1_DMB);
  if(!pal && !mage)
    return nullptr;
  if(pal) {
    if(auto* vfx = Gothic::inst().loadVisualFx("spellFX_PalLight"))
      return vfx;
    }
  return Gothic::inst().loadVisualFx("spellFX_Light");
  }

std::string_view Npc::mageLightAnim() const {
  auto& script = owner.script();
  auto* spell  = guild()==GIL_PAL && owner.version().game==2 ? script.findSymbol("SPL_PALLIGHT") : nullptr;
  if(spell==nullptr)
    spell = script.findSymbol("SPL_LIGHT");
  if(spell==nullptr || spell->type()!=zenkit::DaedalusDataType::INT)
    return "";
  return script.spellAnimLetters(spell->get_int());
  }

// in the dark, not for who shoots or throws spells (his light would only show him), nor who sneaks
bool Npc::mageLightAllowed() {
  const auto ws = weaponState();
  return ws!=WeaponState::Bow && ws!=WeaponState::CBow && ws!=WeaponState::Mage &&
         !isPlayer() && !owner.isControlling(*this) && !isDown() && !isParked() &&
         !bool(walkMode() & WalkBit::WM_Sneak) && bodyStateMasked()!=BS_SNEAK &&
         owner.isLampNight() && portalName().empty() && mageLightFx()!=nullptr;
  }

void Npc::tickMageLight() {
  const bool own = isPlayer() || owner.isControlling(*this);
  if(own && visual.hasMageHandLight())
    visual.setMageHandLight(owner,*this,nullptr);
  if(!visual.hasMageFightLight() && !mageCastTried)
    return;
  const uint64_t now    = owner.tickCount();
  const bool     attack = isAttack();
  if(attack)
    mageFightSeen = now;
  // the next fight may have its light again
  if(!attack && now>=mageFightSeen+10000)
    mageCastTried = false;
  if(!visual.hasMageFightLight())
    return;
  if(attack)
    mageLightUntil = now+10000;
  if(now>=mageLightUntil || !mageLightAllowed())
    visual.setMageFightLight(owner,*this,nullptr);
  }

// Asked where a fighter would draw his blade or raise his fists: true while he casts first
bool Npc::mageCastFirst() {
  if(mageCast!=MageCast::None)
    return true;
  if(mageCastTried || visual.hasMageFightLight() || weaponState()!=WeaponState::NoWeapon)
    return false;
  if(mageLightFx()==nullptr || !isAttack() || !mageLightAllowed() || isSwim() || isDive() || isInAir() || interactive()!=nullptr)
    return false;
  // no light close to a burning lamp, as with the night torches
  const float lit = float(std::clamp(Gothic::settingsGetI("PATCHES","npcTorchLightDistance"),0,100))*100.f;
  if(lit>0 && owner.view()!=nullptr) {
    std::vector<LightGroup::Near> lamps;
    owner.view()->lights().lightsNear(position(), lit, lamps);
    for(auto& l:lamps)
      if(l.lit && !l.carried)
        return false;
    }
  const auto letters = mageLightAnim();
  if(letters.empty() || (!visual.hasAnim(string_frm("T_MAGRUN_2_",letters,"SHOOT")) &&
                         !visual.hasAnim(string_frm("S_",letters,"SHOOT"))))
    return false;
  mageCast        = MageCast::Draw;
  mageCastAnim    = false;
  mageCastTried   = true;
  mageFightSeen   = owner.tickCount();
  mageCastTimeout = mageFightSeen+8000;
  visual.stopWalkAnim(*this);
  return true;
  }

bool Npc::tickMageCast(uint64_t dt) {
  if(mageCast==MageCast::None)
    return false;
  const uint64_t now = owner.tickCount();
  // never leave the fighter waiting: whatever goes wrong, he draws his weapon without the light
  if(now>=mageCastTimeout || !mageLightAllowed() || !isAttack()) {
    endMageCast();
    return false;
    }
  if(mageCastAnim && now>=mageCastStep) {
    mageCastAnim = false;
    if(mageCast==MageCast::Draw) {
      mageCast = MageCast::Cast;
      }
    else if(mageCast==MageCast::Cast) {
      visual.setMageHandLight (owner,*this,nullptr);
      visual.setMageFightLight(owner,*this,mageLightFx());
      mageLightUntil = now+10000;
      mageCast       = MageCast::PutAway;
      }
    else {
      mageCast = MageCast::None;
      return false;
      }
    }
  if(!mageCastAnim) {
    const Animation::Sequence* sq = nullptr;
    if(mageCast==MageCast::Cast)
      sq = visual.startAnimSpell(*this,mageLightAnim(),false); else
      sq = visual.startAnimSpellStance(*this,mageCast==MageCast::Draw);
    if(sq!=nullptr) {
      mageCastAnim = true;
      mageCastStep = now+uint64_t(std::max(sq->totalTime(),0.f));
      // the glow of the spell held ready
      if(mageCast==MageCast::Cast)
        visual.setMageHandLight(owner,*this,mageLightFx());
      }
    }
  if(currentTarget!=nullptr)
    implTurnTo(*currentTarget,AnimationSolver::TurnType::None,dt);
  mvAlgo.tick(dt,MoveAlgo::WaitMove);
  return true;
  }

// broken off: a hit, the fight over, too long
void Npc::endMageCast() {
  if(mageCast==MageCast::None)
    return;
  mageCast = MageCast::None;
  visual.setMageHandLight(owner,*this,nullptr);
  if(!isDown()) {
    visual.interrupt();
    setAnim(Anim::Idle);
    }
  }

void Npc::setNightTorch(bool use) {
  if(visual.hasMageHandLight() && (!use || Gothic::settingsGetI("PATCHES","mageLight")==0))
    visual.setMageHandLight(owner,*this,nullptr);
  if(use) {
    if(isUsingTorch() || visual.hasMageHandLight())
      return;
    if(auto* vfx = mageLightFx()) {
      visual.setMageHandLight(owner,*this,vfx);
      if(visual.hasMageHandLight())
        return;
      }
    setTorch(true);
    nightTorch = isUsingTorch();
    }
  else if(nightTorch) {
    setTorch(false);
    }
  }

bool Npc::toggleTorch() {
  visual.setMageHandLight(owner,*this,nullptr);
  if(isUsingNightTorch())
    setTorch(false); // the one of the pack takes its place
  nightTorch = false;
  string_frm overlay(visual.visualSkeletonScheme(), humansTorchOverlay);
  if(isUsingTorch()) {
    visual.setTorch(false,owner);
    delOverlay(overlay);
    return false;
    }
  visual.setTorch(true,owner);
  addOverlay(overlay,0);
  return true;
  }

void Npc::setTorch(bool use) {
  nightTorch = false;
  if(use)
    visual.setMageHandLight(owner,*this,nullptr);
  if(isUsingTorch()==use)
    return;

  string_frm overlay(visual.visualSkeletonScheme(), humansTorchOverlay);
  visual.setTorch(use,owner);
  if(use) {
    addOverlay(overlay,0);
    } else {
    delOverlay(overlay);
    }
  }

bool Npc::isUsingTorch() const {
  return visual.isUsingTorch();
  }

const std::shared_ptr<zenkit::IItem>& Npc::torchItem() const {
  return visual.torchItem();
  }

void Npc::dropTorch(bool burnout, bool vanish) {
  auto sk = visual.visualSkeleton();
  if(sk==nullptr)
    return;

  if(!isUsingTorch())
    return;

  string_frm overlay(visual.visualSkeletonScheme(), humansTorchOverlay);
  visual.setTorch(false,owner);
  delOverlay(overlay);
  if(nightTorch || vanish) {
    nightTorch = false;
    return;
    }

  size_t torchId = 0;
  if(burnout)
    torchId = owner.script().findSymbolIndex("ItLsTorchburned"); else
    torchId = owner.script().findSymbolIndex("ItLsTorchburning");

  size_t leftHand = sk->findNode("ZS_LEFTHAND");
  if(torchId!=size_t(-1) && leftHand!=size_t(-1)) {

    auto mat = visual.transform();
    if(leftHand<visual.pose().boneCount())
      mat = visual.pose().bone(leftHand);

    owner.addItemDyn(torchId,mat,hnpc->symbol_index());
    }
  }

Tempest::Vec3 Npc::animMoveSpeed(uint64_t dt) const {
  return visual.pose().animMoveSpeed(owner.tickCount(),dt);
  }

void Npc::setVisual(const Skeleton* v) {
  if(visual.visualSkeleton()==v)
    return;
  visual.setVisual(v);
  visual.clearOverlays();
  randomAni.clear();   // they belong to the model
  invalidateTalentOverlays();
  }

void Npc::setVisualBody(int32_t headTexNr, int32_t teethTexNr, int32_t bodyTexNr, int32_t bodyTexColor,
                        std::string_view ibody, std::string_view ihead) {
  body    = ibody;
  head    = ihead;
  vHead   = headTexNr;
  vTeeth  = teethTexNr;
  vColor  = bodyTexNr;
  bdColor = bodyTexColor;

  // Ikarus oCNpc appearance, used by CoM's NPC_ChangeFace and
  // B_RefreshAtInsert. These are engine bitfields, not C_NPC.MISSION.
  hnpc->compat_body_visual = body;
  hnpc->compat_head_visual = head;
  auto packed = [](int32_t value, uint32_t mask, int shift, int32_t previous) {
    return int32_t((uint32_t(previous)&~mask) | ((uint32_t(value)<<shift)&mask));
    };
  hnpc->compat_bitfield[0] = packed(vColor,0x3FFFC000u,14,hnpc->compat_bitfield[0]);
  hnpc->compat_bitfield[1] = packed(vHead, 0xFFFF0000u,16,hnpc->compat_bitfield[1]);
  hnpc->compat_bitfield[2] = packed(vTeeth,0x0000FFFFu, 0,hnpc->compat_bitfield[2]);

  auto  vhead = head.empty() ? MeshObjects::Mesh() : owner.addView(FileExt::addExt(head,".MMB"),vHead,vTeeth,bdColor);
  auto  vbody = body.empty() ? MeshObjects::Mesh() : owner.addView(FileExt::addExt(body,".ASC"),vColor,0,bdColor);
  visual.setVisualBody(*this,std::move(vhead),std::move(vbody),bdColor);
  updateArmor();

  durtyTranform|=TR_Pos; // update obj matrix
  }

void Npc::updateArmor() {
  auto  ar = invent.currentArmor();
  auto& w  = owner;

  if(ar==nullptr) {
    auto  vbody = body.empty() ? MeshObjects::Mesh() : w.addView(FileExt::addExt(body,".ASC"),vColor,0,bdColor);
    visual.setBody(*this,std::move(vbody),bdColor);
    } else {
    auto& itData = ar->handle();
    auto  flag   = ItmFlags(itData.main_flag);
    if(flag & ITM_CAT_ARMOR){
      auto& asc   = itData.visual_change;
      auto  vbody = asc.empty() ? MeshObjects::Mesh() : w.addView(asc,vColor,0,bdColor);
      visual.setArmor(*this,std::move(vbody));
      }
    }

  auto  hl    = invent.currentHelmet();
  auto  vhelm = hl==nullptr ? MeshObjects::Mesh() : w.addView(hl->handle());
  visual.setHelmet(std::move(vhelm));
  }

void Npc::setSword(MeshObjects::Mesh&& s) {
  visual.setSword(std::move(s));
  updateWeaponSkeleton();
  }

void Npc::setRangedWeapon(MeshObjects::Mesh&& b) {
  visual.setRangedWeapon(std::move(b));
  updateWeaponSkeleton();
  }

void Npc::setShield(MeshObjects::Mesh&& s) {
  visual.setShield(std::move(s));
  updateWeaponSkeleton();
  }

void Npc::setMagicWeapon(Effect&& s) {
  s.setOrigin(this);
  visual.setMagicWeapon(std::move(s),owner);
  updateWeaponSkeleton();
  }

void Npc::setSlotItem(MeshObjects::Mesh&& itm, std::string_view slot) {
  visual.setSlotItem(std::move(itm),slot);
  }

void Npc::setStateItem(MeshObjects::Mesh&& itm, std::string_view slot) {
  visual.setStateItem(std::move(itm),slot);
  }

void Npc::setAmmoItem(MeshObjects::Mesh&& itm, std::string_view slot) {
  visual.setAmmoItem(std::move(itm),slot);
  }

void Npc::setAmmoGlow(const zenkit::IItem& item) {
  visual.setAmmoGlow(owner,item);
  }

void Npc::clearSlotItem(std::string_view slot) {
  visual.clearSlotItem(slot);
  }

void Npc::setDecor(MeshObjects::Mesh&& itm, std::string_view slot) {
  visual.setDecor(std::move(itm),slot);
  }

void Npc::clearDecor(std::string_view slot) {
  visual.clearDecor(slot);
  }

void Npc::setProp(std::string_view slot, std::string_view visual) {
  clearProp(slot);
  props.push_back({std::string(slot),std::string(visual)});
  setDecor(owner.addView(visual),slot);
  }

void Npc::clearProp(std::string_view slot) {
  for(size_t i=0; i<props.size(); ++i) {
    if(props[i].slot!=slot)
      continue;
    clearDecor(slot);
    props.erase(props.begin()+ptrdiff_t(i));
    return;
    }
  }

void Npc::clearProps() {
  while(!props.empty())
    clearProp(std::string(props.back().slot));
  }

void Npc::updateWeaponSkeleton() {
  visual.updateWeaponSkeleton(invent.currentMeleeWeapon(),invent.currentRangedWeapon());
  }

void Npc::setPhysic(DynamicWorld::NpcItem &&item) {
  physic = std::move(item);
  physic.setUserPointer(this);
  physic.setPosition(Vec3{x,y,z});
  physic.setRotation(angle);
  // the scale of the model (Mdl_SetModelScale) is set by the script before the body exists, or the body is new
  if(sz[0]!=1.f || sz[1]!=1.f || sz[2]!=1.f)
    physic.setScale(Vec3{sz[0],sz[1],sz[2]});
  }

void Npc::setFatness(float f) {
  bdFatness = f;
  visual.setFatness(f);
  }

void Npc::setScale(float x, float y, float z) {
  sz[0]=x;
  sz[1]=y;
  sz[2]=z;
  durtyTranform |= TR_Scale;
  physic.setScale(Vec3{x,y,z});
  }

const Animation::Sequence* Npc::playAnimByName(std::string_view name, BodyState bs) {
  return visual.startAnimAndGet(*this,name,calcAniComb(),bs);
  }

static std::string upperName(std::string_view name) {
  std::string ret(name);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

void Npc::setRandomAni(std::string_view base, std::string_view ani) {
  if(base.empty() || ani.empty())
    return;
  const std::string b = upperName(base), a = upperName(ani);
  auto it = std::find_if(randomAni.begin(),randomAni.end(),[&b](const RandomAni& r){ return r.base==b; });
  if(it==randomAni.end()) {
    randomAni.emplace_back();
    randomAni.back().base = b;
    it = randomAni.end()-1;
    }
  if(std::find(it->list.begin(),it->list.end(),a)==it->list.end())
    it->list.push_back(a);
  }

void Npc::setRandomAniFreq(std::string_view base, float seconds) {
  if(base.empty() || !std::isfinite(seconds) || seconds<=0.f)
    return;
  const std::string b = upperName(base);
  auto it = std::find_if(randomAni.begin(),randomAni.end(),[&b](const RandomAni& r){ return r.base==b; });
  if(it==randomAni.end()) {
    randomAni.emplace_back();
    randomAni.back().base = b;
    it = randomAni.end()-1;
    }
  it->freq   = seconds;
  it->nextAt = 0;
  }

void Npc::tickRandomAni() {
  const uint64_t now = owner.tickCount();
  const auto&    pose = visual.pose();

  for(auto& r:randomAni) {
    if(!r.playing.empty()) {
      if(pose.isInAnim(r.playing))
        continue;
      // it has ended: the 'next' of the animation leads back to the base one
      r.playing.clear();
      r.nextAt = 0;
      }

    if(r.list.empty() || !pose.isInAnim(r.base)) {
      r.nextAt = 0;
      continue;
      }

    if(r.nextAt==0) {
      // between half and one and a half of the frequency
      const uint64_t span = uint64_t(double(r.freq)*1000.0);
      r.nextAt = now + span/2 + owner.script().rand(uint32_t(std::min<uint64_t>(span+1,UINT32_MAX)));
      continue;
      }
    if(now<r.nextAt)
      continue;
    r.nextAt = 0;

    // only the animations that lead back to the base one: otherwise the character would be left in a pose that nobody ends
    const std::string& pick = r.list[owner.script().rand(uint32_t(r.list.size()))];
    const auto* sq = visual.findAnim(pick);
    if(sq==nullptr || sq->next!=r.base) {
      Log::d("random animation ",pick," of ",r.base," is not played: ",sq==nullptr ? "there is no such animation" : "it does not lead back");
      r.list.erase(r.list.begin()+(&pick-r.list.data()));
      continue;
      }
    if(playAnimByName(pick,BS_NONE)!=nullptr)
      r.playing = pick;
    }
  }

bool Npc::setAnim(Npc::Anim a) {
  return setAnimAngGet(a)!=nullptr;
  }

const Animation::Sequence* Npc::setAnimAngGet(Anim a) {
  return setAnimAngGet(a,calcAniComb());
  }

const Animation::Sequence* Npc::setAnimAngGet(Anim a, uint8_t comb) {
  auto st  = weaponState();
  auto wlk = walkMode();
  return visual.startAnimAndGet(*this,a,comb,st,wlk);
  }

void Npc::setAnimRotate(int rot) {
  visual.setAnimRotate(*this,rot);
  }

bool Npc::setAnimItem(std::string_view scheme, int state) {
  if(scheme.empty())
    return true;
  if(bodyStateMasked()!=BS_STAND) {
    setAnim(Anim::Idle);
    return false;
    }
  if(auto sq = visual.startAnimItem(*this,scheme,state)) {
    implAniWait(uint64_t(sq->totalTime()));
    return true;
    }
  return false;
  }

void Npc::stopAnim(std::string_view ani) {
  visual.stopAnim(*this,ani);
  }

void Npc::startFaceAnim(std::string_view anim, float intensity, uint64_t duration) {
  visual.startFaceAnim(*this,anim,intensity,duration);
  }

bool Npc::stopItemStateAnim() {
  return visual.stopItemStateAnim(*this);
  }

bool Npc::hasAnim(std::string_view scheme) const {
  return visual.hasAnim(scheme);
  }

bool Npc::hasAnim(Anim a) const {
  auto st  = weaponState();
  auto wlk = walkMode();
  return visual.hasAnim(a,st,wlk);
  }

bool Npc::hasSwimAnimations() const {
  return hasAnim("S_SWIM") && hasAnim("S_SWIMF");
  }

bool Npc::isFinishingMove() const {
  if(weaponState()==WeaponState::NoWeapon)
    return false;
  return visual.pose().isInAnim("T_1HSFINISH") || visual.pose().isInAnim("T_2HSFINISH");
  }

bool Npc::isStanding() const {
  return visual.isStanding();
  }

bool Npc::isSwim() const {
  return mvAlgo.isSwim();
  }

bool Npc::isInWater() const {
  return mvAlgo.isInWater();
  }

bool Npc::isHeaderDive() const {
  return mvAlgo.isHeaderDive();
  }

bool Npc::isDive() const {
  return mvAlgo.isDive();
  }

bool Npc::isCasting() const {
  return castLevel!=CS_NoCast;
  }

bool Npc::isJumpAnim() const {
  return visual.pose().isJumpAnim();
  }

bool Npc::isScriptDriven() {
  if(aiQueue.size()==0 && go2.empty()) {
    aiLockTime = 0;
    return false;
    }
  const uint64_t now = owner.tickCount();
  if(aiLockTime==0 || aiLockSize!=aiQueue.size()) {
    aiLockSize = aiQueue.size();
    aiLockTime = now;
    }
  return now-aiLockTime < 60000;
  }

bool Npc::isCutsceneJump() const {
  return jumpUntil>owner.tickCount();
  }

bool Npc::isFlyAnim() const {
  return visual.pose().isFlyAnim();
  }

bool Npc::isFalling() const {
  return mvAlgo.state()==MoveAlgo::Falling;
  }

bool Npc::isFallingDeep() const {
  return (mvAlgo.isInAir() || mvAlgo.isFalling()) && (visual.pose().isInAnim("S_FALL") || visual.pose().isInAnim("S_FALLB"));
  }

bool Npc::isSlide() const {
  return mvAlgo.state()==MoveAlgo::Slide;
  }

bool Npc::isInAir() const {
  return mvAlgo.state()==MoveAlgo::InAir;
  }

bool Npc::isJump() const {
  return mvAlgo.state()==MoveAlgo::Jump;
  }

bool Npc::isJumpUp() const {
  return mvAlgo.state()==MoveAlgo::JumpUp;
  }

void Npc::invalidateTalentOverlays() {
  const Talent tl[] = {TALENT_1H, TALENT_2H, TALENT_BOW, TALENT_CROSSBOW, TALENT_ACROBAT};
  for(Talent i:tl) {
    invalidateTalentOverlays(i);
    }
  }

void Npc::invalidateTalentOverlays(Talent t) {
  const auto scheme = visual.visualSkeletonScheme();
  if(scheme.empty())
    return;

  const auto lvl = talentsSk[t];
  if(t==TALENT_1H){
    if(lvl==0){
      delOverlay(string_frm(scheme,"_1HST1.MDS"));
      delOverlay(string_frm(scheme,"_1HST2.MDS"));
      }
    else if(lvl==1){
      addOverlay(string_frm(scheme,"_1HST1.MDS"),0);
      delOverlay(string_frm(scheme,"_1HST2.MDS"));
      }
    else if(lvl==2){
      delOverlay(string_frm(scheme,"_1HST1.MDS"));
      addOverlay(string_frm(scheme,"_1HST2.MDS"),0);
      }
    }
  else if(t==TALENT_2H){
    if(lvl==0){
      delOverlay(string_frm(scheme,"_2HST1.MDS"));
      delOverlay(string_frm(scheme,"_2HST2.MDS"));
      }
    else if(lvl==1){
      addOverlay(string_frm(scheme,"_2HST1.MDS"),0);
      delOverlay(string_frm(scheme,"_2HST2.MDS"));
      }
    else if(lvl==2){
      delOverlay(string_frm(scheme,"_2HST1.MDS"));
      addOverlay(string_frm(scheme,"_2HST2.MDS"),0);
      }
    }
  else if(t==TALENT_BOW){
    if(lvl==0){
      delOverlay(string_frm(scheme,"_BOWT1.MDS"));
      delOverlay(string_frm(scheme,"_BOWT2.MDS"));
      }
    else if(lvl==1){
      addOverlay(string_frm(scheme,"_BOWT1.MDS"),0);
      delOverlay(string_frm(scheme,"_BOWT2.MDS"));
      }
    else if(lvl==2){
      delOverlay(string_frm(scheme,"_BOWT1.MDS"));
      addOverlay(string_frm(scheme,"_BOWT2.MDS"),0);
      }
    }
  else if(t==TALENT_CROSSBOW){
    if(lvl==0){
      delOverlay(string_frm(scheme,"_CBOWT1.MDS"));
      delOverlay(string_frm(scheme,"_CBOWT2.MDS"));
      }
    else if(lvl==1){
      addOverlay(string_frm(scheme,"_CBOWT1.MDS"),0);
      delOverlay(string_frm(scheme,"_CBOWT2.MDS"));
      }
    else if(lvl==2){
      delOverlay(string_frm(scheme,"_CBOWT1.MDS"));
      addOverlay(string_frm(scheme,"_CBOWT2.MDS"),0);
      }
    }
  else if(t==TALENT_ACROBAT){
    if(lvl==0)
      delOverlay(string_frm(scheme,"_ACROBATIC.MDS")); else
      addOverlay(string_frm(scheme,"_ACROBATIC.MDS"),0);
    }
  }

void Npc::setTalentSkill(Talent t, int32_t lvl) {
  if(t>=TALENT_MAX_G2)
    return;
  talentsSk[t] = lvl;
  invalidateTalentOverlays(t);
  }

int32_t Npc::talentSkill(Talent t) const {
  if(t<TALENT_MAX_G2)
    return talentsSk[t];
  return 0;
  }

void Npc::setTalentValue(Talent t, int32_t lvl) {
  if(t<TALENT_MAX_G2)
    talentsVl[t] = lvl;
  }

int32_t Npc::talentValue(Talent t) const {
  if(t<TALENT_MAX_G2)
    return talentsVl[t];
  return 0;
  }

int32_t Npc::hitChance(Talent t) const {
  if(t<zenkit::INpc::hitchance_count)
    return hnpc->hitchance[t];
  return 0;
  }

bool Npc::isRefuseTalk() const {
  return refuseTalkMilis>=owner.tickCount();
  }

int32_t Npc::mageCycle() const {
  return talentSkill(TALENT_MAGE);
  }

bool Npc::canSneak() const {
  return talentSkill(TALENT_SNEAK)!=0;
  }

void Npc::setRefuseTalk(uint64_t milis) {
  refuseTalkMilis = owner.tickCount()+milis;
  }

int32_t Npc::attribute(Attribute a) const {
  if(a<ATR_MAX)
    return hnpc->attribute[a];
  return 0;
  }

bool Npc::changeAttribute(Attribute a, int32_t val) {
  if(a>=ATR_MAX || val==0)
    return false;

  // Ikarus and LeGo mods hook oCNpc::ChangeAttribute and may change the value
  val = owner.script().dmaChangeAttribute(*this,int(a),val);
  if(val==0)
    return false;

  if(val<0 && a==ATR_HITPOINTS) {
    if(isPlayer() && Gothic::inst().isGodMode())
      return false;
    if(isPlayer() && owner.currentCs()!=nullptr)
      return false;
    //NOTE: immortals are not considered even for script damage
    if(isImmortal())
      return false;
    }

  const auto previous=hnpc->attribute[a];
  hnpc->attribute[a]+=val;
  if(hnpc->attribute[a]<0)
    hnpc->attribute[a]=0;
  if(a==ATR_HITPOINTS && hnpc->attribute[a]>hnpc->attribute[ATR_HITPOINTSMAX])
    hnpc->attribute[a] = hnpc->attribute[ATR_HITPOINTSMAX];
  if(a==ATR_MANA && hnpc->attribute[a]>hnpc->attribute[ATR_MANAMAX])
    hnpc->attribute[a] = hnpc->attribute[ATR_MANAMAX];

  if(val<0)
    invent.invalidateCond(*this);
  if(a==ATR_HITPOINTS && isPlayer() && hnpc->attribute[a]<previous)
    Feedback::gameplay(Feedback::Effect::Damage);
  return true;
  }

void Npc::changeHitpoints(int32_t val, bool allowUnconscious) {
  if(changeAttribute(ATR_HITPOINTS,val))
    checkHealth(allowUnconscious);
  }

int32_t Npc::protection(Protection p) const {
  if(p<PROT_MAX)
    return hnpc->protection[p];
  return 0;
  }

void Npc::changeProtection(Protection p, int32_t val) {
  if(p<PROT_MAX)
    hnpc->protection[p]=val;
  }

uint32_t Npc::instanceSymbol() const {
  return uint32_t(hnpc->symbol_index());
  }

uint32_t Npc::infoSymbol() const {
  if(transformSpl!=nullptr)
    return uint32_t(transformSpl->hnpc->symbol_index());
  return instanceSymbol();
  }

uint32_t Npc::guild() const {
  return std::min(uint32_t(hnpc->guild), uint32_t(GIL_MAX-1));
  }

bool Npc::isMonster() const {
  const bool g2 = owner.version().game==2;
  const auto SEPERATOR_ORC = g2 ? GIL_SEPERATOR_ORC : GIL_G1_SEPERATOR_ORC;
  const auto SEPERATOR_HUM = g2 ? GIL_SEPERATOR_HUM : GIL_G1_SEPERATOR_HUM;
  return SEPERATOR_HUM<guild() && guild()<SEPERATOR_ORC;
  }

bool Npc::isHuman() const {
  const bool g2 = owner.version().game==2;
  const auto SEPERATOR_HUM = g2 ? GIL_SEPERATOR_HUM : GIL_G1_SEPERATOR_HUM;
  return guild() < SEPERATOR_HUM;
  }

void Npc::setTrueGuild(int32_t g) {
  trGuild = g;
  }

int32_t Npc::trueGuild() const {
  if(trGuild==GIL_NONE)
    return hnpc->guild;
  return trGuild;
  }

int32_t Npc::magicCyrcle() const {
  return talentSkill(TALENT_RUNES);
  }

int32_t Npc::level() const {
  return hnpc->level;
  }

int32_t Npc::experience() const {
  return hnpc->exp;
  }

int32_t Npc::experienceNext() const {
  return hnpc->exp_next;
  }

int32_t Npc::learningPoints() const {
  return hnpc->lp;
  }

int32_t Npc::diveTime() const {
  if(compatDiveLimit>=0 && isDive())
    return int32_t(std::min<int64_t>(int64_t(compatDiveLimit)-compatDiveRemaining,INT32_MAX));
  return mvAlgo.diveTime();
  }

int32_t Npc::diveTimeLimit() const {
  if(compatDiveLimit>=0)
    return compatDiveLimit;
  return int32_t(std::clamp<int64_t>(int64_t(owner.script().guildVal().dive_time[guild()])*1000,
                                    INT32_MIN,INT32_MAX));
  }

void Npc::setDiveBreath(int32_t limit, int32_t remaining) {
  if(limit<0)
    return;
  compatDiveLimit = limit;
  compatDiveRemaining = remaining;
  }

void Npc::setAttitude(Attitude att) {
  permAttitude = att;
  }

bool Npc::isFriend() const {
  bool g2 = owner.version().game==2;
  return ( g2 && hnpc->type==zenkit::NpcType::G2_FRIEND) ||
         (!g2 && hnpc->type==zenkit::NpcType::G1_FRIEND);
  }

void Npc::setTempAttitude(Attitude att) {
  tmpAttitude = att;
  }

bool Npc::implPointAt(const Tempest::Vec3& to) {
  auto    dpos = to-position();
  uint8_t comb = Pose::calcAniComb(dpos,angle);

  return (setAnimAngGet(Npc::Anim::PointAt,comb)!=nullptr);
  }

bool Npc::implLookAtWp(uint64_t dt) {
  if(currentLookAt==nullptr)
    return false;
  auto dvec = currentLookAt->position();
  return implLookAt(dvec.x,dvec.y,dvec.z,dt);
  }

bool Npc::implLookAtNpc(uint64_t dt) {
  if(currentLookAtNpc==nullptr)
    return false;
  auto selfHead  = visual.mapHeadBone();
  auto otherHead = currentLookAtNpc->visual.mapHeadBone();
  auto dvec = otherHead - selfHead;
  return implLookAt(dvec.x,dvec.y,dvec.z,dt);
  }

bool Npc::implLookAt(float dx, float dy, float dz, uint64_t dt) {
  static const float rotSpeed = 200; // deg per second
  static const float maxRot   = 80; // maximum rotation
  Vec2 dst;

  dst.x = visual.viewDirection()-angleDir(dx,dz);
  while(dst.x>180)
    dst.x -= 360;
  while(dst.x<-180)
    dst.x += 360;

  dst.y = std::atan2(dy,std::sqrt(dx*dx+dz*dz));
  dst.y = dst.y*180.f/float(M_PI);

  if(dst.x<-maxRot || dst.x>maxRot) {
    dst.x = 0;
    dst.y = 0;
    }

  if(dst.y<-20)
    dst.y = -20;
  if(dst.y>20)
    dst.y = 20;

  auto rot  = visual.headRotation();
  auto drot = dst-rot;

  drot.x = std::min(std::abs(drot.x),rotSpeed*float(dt)/1000.f);
  drot.y = std::min(std::abs(drot.y),rotSpeed*float(dt)/1000.f);
  if(dst.x<rot.x)
    drot.x = -drot.x;
  if(dst.y<rot.y)
    drot.y = -drot.y;

  rot+=drot;
  visual.setHeadRotation(rot.x,rot.y);

  return false;
  }

bool Npc::implTurnAway(const Npc &oth, uint64_t dt) {
  if(&oth==this)
    return true;

  // turn npc's back to oth, so calculate direction from oth to npc
  auto dx = x-oth.x;
  auto dz = z-oth.z;
  auto  gl   = guild();
  float step = float(owner.script().guildVal().turn_speed[gl]);
  return rotateTo(dx,dz,step,AnimationSolver::TurnType::Std,dt);
  }

bool Npc::implTurnToFai(const Npc& oth, uint64_t dt) {
  if(&oth==this || oth.isDown())
    return false;

  auto ws = weaponState();
  if(ws==WeaponState::NoWeapon)
    return false;

  auto  gl   = guild();
  auto& gv   = owner.script().guildVal();
  float step = float(gv.turn_speed[gl]);
  //auto  dpos = fghAlgo.distVec(*currentTarget, *this);
  auto dpos = currentTarget->collosionCenter() - collosionCenter();

  // vanilla has a bug(or quirk) apparently, for that
  // also would need to fallthru in FAI code, if no animation is performed
  bool skipAnim = gv.turn_speed[gl] >= 100;
  auto anim = skipAnim ? AnimationSolver::TurnType::None : AnimationSolver::TurnType::Std;
  if(ws==WeaponState::Bow || ws==WeaponState::CBow || ws==WeaponState::Mage) {
    anim = AnimationSolver::TurnType::None;
    }

  auto bs = bodyStateMasked();
  if(bs!=BS_HIT) {
    //NOTE: Troll rotates during the hit, but not very fast - seem to be regulat speed
    step *= 2.f; // faster in combat
    }
  return rotateTo(dpos.x,dpos.z,step,anim,dt) && !skipAnim;
  }

bool Npc::implTurnTo(const Npc &oth, uint64_t dt) {
  if(&oth==this)
    return false;
  auto dx = oth.x-x;
  auto dz = oth.z-z;
  return implTurnTo(dx,dz,AnimationSolver::TurnType::Std,dt);
  }

bool Npc::implTurnTo(const Npc& oth, AnimationSolver::TurnType anim, uint64_t dt) {
  if(&oth==this)
    return false;
  auto dx = oth.x-x;
  auto dz = oth.z-z;
  return implTurnTo(dx,dz,anim,dt);
  }

bool Npc::implTurnTo(const WayPoint* wp, AnimationSolver::TurnType anim, uint64_t dt) {
  if(wp==nullptr)
    return false;
  return implTurnTo(wp->dir.x,wp->dir.z,anim,dt);
  }

bool Npc::implTurnTo(float dx, float dz, AnimationSolver::TurnType anim, uint64_t dt) {
  auto  gl   = guild();
  float step = float(owner.script().guildVal().turn_speed[gl]);
  return rotateTo(dx,dz,step,anim,dt);
  }

bool Npc::implWhirlTo(const Npc &oth, uint64_t dt) {
  return implTurnTo(oth,AnimationSolver::TurnType::Whirl,dt);
  }

/// [PATCHES] pathShortcuts: a character that walks the way net, and only that, may leave out the way point ahead. Its
/// current way point (Npc_GetNextWP and others) is then the farther one, the one it walks to. Not for the hero and his
/// companions, not in a fight, not far from the hero
void Npc::implCutCorners() {
  if(go2.flag!=GT_Way || go2.wp==nullptr || isPlayer() || currentTarget!=nullptr || aiPolicy!=NpcProcessPolicy::AiNormal)
    return;
  if(owner.tickCount()<cutCornerTime || wayPath.first()==nullptr)
    return;
  cutCornerTime = owner.tickCount()+500;
  if(Gothic::settingsGetI("PATCHES","pathShortcuts")==0)
    return;
  if(isInAir() || isSlide() || isSwim() || isDive() || isDown() || interactive()!=nullptr)
    return;
  const size_t AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  if(hnpc->aivar[AIV_PARTYMEMBER]!=0 || owner.tickCount()<cutOffUntil)
    return;

  for(int i=0; i<4; ++i) {
    auto next = wayPath.first();
    if(next==nullptr || next==go2.wp)
      break;
    if(!mvAlgo.canCutCorner(*go2.wp,*next))
      break;
    go2.wp = wayPath.pop();
    attachToPoint(go2.wp);
    cutTaken = true;
    }
  }

/// Is the walk straight to `to` plain walking: on the ground, without a wall between
bool Npc::isWayOpenTo(const Npc& to) const {
  const Vec3 a = position();
  const Vec3 b = to.position();
  if(Vec2(b.x-a.x,b.z-a.z).length()>3000.f)
    return false;
  float water = 0;
  Vec3  end;
  if(!mvAlgo.testWalk(a,b,false,water,end) || std::abs(end.y-b.y)>100.f)
    return false;
  return !owner.physic()->ray(a+Vec3(0,100,0),end+Vec3(0,100,0)).hasCol;
  }

/// A person that the player sees neither where he is nor at `to` is moved there
bool Npc::implCarryUnseen(const Vec3& to) {
  if(Gothic::settingsGetI("PATCHES","skipUnseenWalk")==0 || guild()>=GIL_SEPERATOR_HUM)
    return false;
  if(isSeenByPlayer(position()) || isSeenByPlayer(to))
    return false;
  placeAt(to);
  return true;
  }

/// [PATCHES] followDirect: somebody who walks after the hero (or in a FOLLOW state after anybody) walks straight if the way
/// is free, else to the newest point of the hero's trail that he can reach straight. True if that is where he walks now;
/// false leaves it to the way net
bool Npc::implFollowDirect() {
  const Npc&     tg  = *go2.npc;
  const uint64_t now = owner.tickCount();
  // he did not get on: the test was wrong here, the way net has a turn
  if(npcWay.direct && npcWay.still>=1500) {
    npcWay.direct  = false;
    npcWay.blocked = now+4000;
    }
  const Vec3 at = position();
  const bool reached = npcWay.direct && npcWay.onTrail && Vec2(npcWay.crumb.x-at.x,npcWay.crumb.z-at.z).length()<60.f;
  if(now>=npcWay.look || reached) {
    npcWay.look    = now+300;
    npcWay.direct  = false;
    npcWay.onTrail = false;
    const size_t AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
    const bool   follows = !isPlayer() && (tg.isPlayer() || hnpc->aivar[AIV_PARTYMEMBER]!=0 ||
                                           std::string_view(aiState.hint).find("FOLLOW")!=std::string_view::npos);
    if(follows && now>=npcWay.blocked && Gothic::settingsGetI("PATCHES","followDirect")!=0) {
      if(mvAlgo.canFollowTo(tg.position())) {
        npcWay.direct = true;
        }
      else if(tg.followTrail.pick(&owner, at, [this](const Vec3& p){ return mvAlgo.canFollowTo(p); }, npcWay.crumb)) {
        npcWay.direct  = true;
        npcWay.onTrail = true;
        }
      }
    }
  go2.hasCrumb = npcWay.direct && npcWay.onTrail;
  go2.crumb    = npcWay.crumb;
  if(!npcWay.direct)
    return false;
  wayPath.clear();
  npcWay.worse = 0;
  return true;
  }

/// AI_GotoNpc walks straight to the character. Where that cannot work (another floor, a wall, a snag) the walk goes over
/// the way net to a way point next to him, and straight again from where he can be reached. Without this two characters
/// of a scene can wait for each other for ever, one a floor above the other (Boltan and Canthar in Velaya)
void Npc::implWayToNpc(uint64_t dt) {
  go2.via      = nullptr;
  go2.hasCrumb = false;
  if(isInAir() || isSwim() || isDive() || isDown() || interactive()!=nullptr)
    return;
  const Npc&     tg   = *go2.npc;
  const Vec3     at   = position();
  const float    dist = (tg.position()-at).length();
  const uint64_t now  = owner.tickCount();
  // a jump of the clock: the character was not walking in between
  if(npcWay.to!=&tg || now>npcWay.check+5000) {
    npcWay       = {};
    npcWay.to    = &tg;
    npcWay.pos   = at;
    npcWay.best  = dist;
    npcWay.check = now;
    }
  if((at-npcWay.pos).length()>60.f) {
    npcWay.pos   = at;
    npcWay.still = 0;
    } else {
    npcWay.still += dt;
    }
  if(dist<npcWay.best-30.f) {
    npcWay.best  = dist;
    npcWay.worse = 0;
    } else {
    npcWay.worse += dt;
    }

  if(implFollowDirect())
    return;

  while(auto next = wayPath.first()) {
    if(!MoveAlgo::isClose(*this,*next))
      break;
    wayPath.pop();
    }

  const bool stuck = npcWay.still>=1500;
  if(now>=npcWay.check+1000) {
    npcWay.check = now;
    const bool open  = !stuck && isWayOpenTo(tg);
    const bool other = std::abs(tg.position().y-at.y)>150.f;
    if(wayPath.first()!=nullptr && open && now>=npcWay.since+3000) {
      wayPath.clear();
      }
    else if(wayPath.first()!=nullptr || stuck || (!open && (other || npcWay.worse>=3000))) {
      const Vec3 to  = tg.position();
      auto       end = owner.findWayPoint(to, [&](const WayPoint& wp) {
        return wp.isConnected() && std::abs(wp.groundPos.y-to.y)<150.f && tg.canRayHitPoint(wp.pos);
        });
      if(end!=nullptr && end!=wayPath.last()) {
        if(wayPath.first()==nullptr)
          npcWay.since = now;
        wayPath = owner.wayTo(*this,*end);
        }
      }
    }

  auto via = wayPath.first();
  // still not moving: out of sight he is moved along his way at once, in sight after a while
  if(!isPlayer() && npcWay.still>=3000) {
    const Vec3 to = via!=nullptr ? via->position() : tg.position()+Vec3(0,10,0);
    bool moved = via!=nullptr && implCarryUnseen(to);
    if(!moved && npcWay.still>=GO_STUCK_MAX && via!=nullptr && guild()<GIL_SEPERATOR_HUM) {
      Log::i("[",displayName().data(),"] has not moved for ",GO_STUCK_MAX/1000," seconds on the way to ",tg.displayName().data(),
             ", he is carried to the way point ",via->name," (from ",at.x," ",at.y," ",at.z,")");
      placeAt(to);
      moved = true;
      }
    if(moved) {
      npcWay.still = 0;
      npcWay.pos   = position();
      }
    }
  go2.via = via;
  }

bool Npc::implGoTo(uint64_t dt) {
  float dist = 0;
  if(go2.npc) {
    dist = fghAlgo.prefferedAttackDistance(*this,*go2.npc,owner.script());
    } else {
    // use smaller threshold, to avoid edge-looping in script
    dist = MoveAlgo::closeToPointThreshold*0.5f;
    if(!mvAlgo.checkLastBounce())
      dist = MoveAlgo::closeToPointThreshold*1.5f;
    if(go2.wp!=nullptr && go2.wp->useCounter()>1)
      dist = float(MAX_AI_USE_DISTANCE);
    }
  return implGoTo(dt,dist);
  }

bool Npc::implGoTo(uint64_t dt, float destDist) {
  if(go2.flag==GT_No) {
    goStuckTime = 0;
    return false;
    }

  // a scene of a mod waits for the characters that it sends to the way points (AI_WaitTillEnd): one that is blocked by a collision
  // that the scripts should have switched off would hold the scene for ever. The same for a hero who is sent out of the
  // water and cannot get over the bank (the bath of Velaya): without control until there
  const Npc* player = owner.player();
  if(go2.wp!=nullptr && !isInAir() && !isDive() && !isDown() && interactive()==nullptr &&
     (isPlayer() || (!isSwim() && owner.script().hasDma())) && player!=nullptr && (player->position()-position()).length()<4000.f &&   // near the player: a routine or the commands of a script
     (go2.flag==GT_Way || go2.flag==GT_NextFp || go2.flag==GT_Point)) {
    if((position()-goStuckPos).length()>60.f) {
      goStuckPos  = position();
      goStuckTime = 0;
      } else {
      goStuckTime += dt;
      if(goStuckTime>GO_STUCK_MAX) {
        Log::i("[",displayName().data(),"] has not moved for ",GO_STUCK_MAX/1000," seconds on the way to a way point, it is carried there (body state ",
               int(bodyStateMasked()),", waits: ani ",aniWaitTime>=owner.tickCount()," wait ",waitTime>=owner.tickCount()," out ",outWaitTime>owner.tickCount(),
               ", from ",position().x," ",position().y," ",position().z," to ",go2.wp->position().x," ",go2.wp->position().y," ",go2.wp->position().z,")");
        placeAt(go2.wp->position());
        goStuckPos  = position();
        goStuckTime = 0;
        }
      }
    } else {
    goStuckTime = 0;
    goStuckPos  = position();
    }

  // Far from the hero the original does not walk its characters at all. Here they do, and one can be caught for good: behind a door
  // that he has no perception to open, or behind the leaf of the one he opened (Rukhar and Orlan in Velaya's tavern). He is not still
  // then, he only gets no nearer, so he is carried to his way point ([PATCHES] carryStuckNpc=0 restores the old behaviour)
  if(!isPlayer() && go2.flag==GT_Way && go2.wp!=nullptr && !isInAir() && !isSwim() && !isDive() && !isDown() && interactive()==nullptr) {
    const float d = (go2.wp->position()-position()).length();
    if(go2.wp!=goBestWp || d<goBestDist-30.f) {
      goBestWp   = go2.wp;
      goBestDist = d;
      goBestTime = 0;
      }
    else if((goBestTime+=dt)>3000 && cutTaken) {
      // a shortcut that leads nowhere: back to the plain way over the way points
      cutTaken    = false;
      cutOffUntil = owner.tickCount()+60000;
      auto end    = wayPath.size()>0 ? wayPath.last() : go2.wp;
      auto path   = owner.wayTo(*this,*end);
      if(auto wp = path.pop()) {
        wayPath = std::move(path);
        go2.set(wp);
        attachToPoint(wp);
        }
      goBestTime = 0;
      }
    else if(goBestTime>6000 && implCarryUnseen(go2.wp->position())) {
      goBestWp = nullptr;
      }
    else if(goBestTime>GO_NO_PROGRESS_MAX && Gothic::settingsGetI("PATCHES","carryStuckNpc")!=0) {
      Log::i("[",displayName().data(),"] gets no nearer to the way point ",go2.wp->name,", he is carried there (from ",
             position().x," ",position().y," ",position().z,")");
      placeAt(go2.wp->position());
      goBestWp = nullptr;
      }
    }

  if(isInAir() || interactive()!=nullptr) {
    mvAlgo.tick(dt);
    return true;
    }

  if(owner.script().hasDma() && interactive()==nullptr && (int(bodyState()) & int(BS_MAX))==(int(BS_ITEMINTERACT) & int(BS_MAX))) {
    // a character that uses an item (the broom of Martha) does not walk: the original ends the use when the character is sent somewhere
    if(!invent.putState(*this,0,0)) {
      mvAlgo.tick(dt);
      return true;
      }
    }

  auto target = go2.target();
  auto dpos   = target - position();

  if(go2.flag==GT_Flee) {
    // nop
    }
  else if(go2.isClose(*this, destDist)) {
    bool finished = true;
    if(go2.flag==GT_Way) {
      go2.wp = go2.wp->hasLadderConn(wayPath.first()) ? wayPath.first() : wayPath.pop();
      if(go2.wp!=nullptr) {
        attachToPoint(go2.wp);
        cutCornerTime = 0;
        implCutCorners();
        if(setGoToLadder()) {
          mvAlgo.tick(dt);
          return true;
          }
        finished = false;
        }
      }
    if(finished) {
      if(go2.flag==Npc::GT_NextFp && implTurnTo(go2.wp,AnimationSolver::TurnType::Std,dt))
        return true;
      clearGoTo();
      }
    }
  else {
    if(setGoToLadder()) {
      mvAlgo.tick(dt);
      return true;
      }
    if(implFarRoutine())
      return true;
    implSkipUnseenWalk();
    implCutCorners();
    if(go2.flag==GT_Way && go2.npc!=nullptr)
      implWayToNpc(dt);
    target = go2.target();
    dpos   = target - position();
    if(mvAlgo.checkLastBounce() && implTurnTo(dpos.x,dpos.z,AnimationSolver::TurnType::Std,dt)) {
      mvAlgo.tick(dt);
      return true;
      }
    }

  if(!go2.empty()) {
    setAnim(AnimationSolver::Move);
    mvAlgo.tick(dt);
    return true;
    }
  return false;
  }

bool Npc::implAttack(uint64_t dt) {
  if(currentTarget==nullptr || isPlayer() || isTalk())
    return false;

  if(currentTarget->isDown()){
    // NOTE: don't clear internal target, to make scripts happy
    // currentTarget=nullptr;
    fghAlgo.onClearTarget();
    return false;
    }

  if(aiQueue.size()>0) {
    // do not messup weapon change animations by MOVE intruction
    return false;
    }

  const auto ws = weaponState();
  const auto bs = bodyStateMasked();

  if(bs==BS_HIT && (ws==WeaponState::Fist || ws==WeaponState::W1H || ws==WeaponState::W2H)) {
    //NOTE: 'storm' attack has BS_RUN state and not meant to be auto-rotated
    implTurnToFai(*currentTarget,dt);
    mvAlgo.tick(dt,MoveAlgo::FaiMove);
    return true;
    }

  if(!fghAlgo.hasInstructions())
    return false;

  if(bs==BS_LIE) {
    setAnim(Npc::Anim::Idle);
    mvAlgo.tick(dt,MoveAlgo::FaiMove);
    return true;
    }
  if(bs==BS_STUMBLE || bs==BS_FALL || isInAir()) {
    mvAlgo.tick(dt,MoveAlgo::FaiMove);
    return true;
    }

  if(faiWaitTime>=owner.tickCount() || waitTime>=owner.tickCount()) {
    implTurnToFai(*currentTarget,dt);
    mvAlgo.tick(dt,MoveAlgo::FaiMove);
    return true;
    }

  const auto act = fghAlgo.nextFromQueue(*this,*currentTarget,owner.script());

  // NOTE: in original-game, this behaviour seem to be hardcoded
  // test case: wolf jump-back quite often when close, but programmed to jump only if attacked
  // so far promoting wait to jump seem to work best
  const bool jmp = fghAlgo.isInCloseupRange(*this,*currentTarget,owner.script()) && fghAlgo.isInFocusAngle(*this,*currentTarget);

  // vanilla behavior, required for orcs in G1 orcgraveyard
  if(ws==WeaponState::NoWeapon && isAiQueueEmpty() && canSwitchWeapon()) {
    drawWeaponMelee();
    return true;
    }

  if(act==FightAlgo::MV_BLOCK) {
    if(!fghAlgo.isInFocusAngle(*this, *currentTarget)) {
      fghAlgo.consumeAction();
      return true;
      }

    switch(ws) {
      case WeaponState::Fist: {
        if(blockFist())
          fghAlgo.consumeAction();
        break;
        }
      case WeaponState::W1H:
      case WeaponState::W2H: {
        if(blockSword())
          fghAlgo.consumeAction();
        break;
        }
      default:
        fghAlgo.consumeAction();
        break;
      }
    return true;
    }

  if(act==FightAlgo::MV_ATTACK || act==FightAlgo::MV_ATTACKL || act==FightAlgo::MV_ATTACKR) {
    //NOTE: FIGHT_DIST_CANCEL in scipts is often longer, than senses_range of npc
    const auto sense = fghAlgo.isInFocusAngle(*this,*currentTarget,5.f);
    if(!sense) {
      implTurnToFai(*currentTarget,dt);
      mvAlgo.tick(dt,MoveAlgo::FaiMove);
      return true;
      }
#if 0
    fghAlgo.consumeAction(); //debug
    return true;
#endif

    static const Anim ani[4] = {Anim::Attack, Anim::AttackL, Anim::AttackR};
    if((act!=FightAlgo::MV_ATTACK && bodyState()!=BS_RUN) &&
       !fghAlgo.isInWRange(*this,*currentTarget,owner.script())) {
      fghAlgo.consumeAction();
      return true;
      }

    if(ws==WeaponState::Bow || ws==WeaponState::CBow || ws==WeaponState::Mage) {
      bool obsticle = false;
      if(currentTarget!=nullptr) {
        auto hit = owner.physic()->rayNpc(this->mapWeaponBone(),currentTarget->centerPosition(),this);
        if(hit.hasCol && hit.npcHit!=currentTarget) {
          obsticle = true;
          // if(hit.npcHit!=nullptr && owner.script().personAttitude(*this,*hit.npcHit)==ATT_HOSTILE)
          //   obsticle = false;
          if(hit.npcHit!=nullptr && hit.npcHit!=currentTarget && owner.script().isFriendlyFire(*this,*hit.npcHit))
            obsticle = false;
          }
        }
      if(auto spl = activeWeapon()) {
        if(spl->isSpell() && !spl->isSpellShoot())
          obsticle = false;
        }
      if(obsticle) {
        auto anim = (owner.script().rand(2)==0 ? Npc::Anim::MoveL : Npc::Anim::MoveR);
        if(setAnim(anim)){
          visual.setAnimRotate(*this,0);
          implFaiWait(visual.pose().animationTotalTime());
          fghAlgo.consumeAction();
          return true;
          }
        }
      }

    if(ws==WeaponState::Mage) {
      const auto cast = beginCastSpell();
      if(cast==BeginCastResult::BC_No)
        return false;
      fghAlgo.consumeAction();
      }
    else if(ws==WeaponState::Bow || ws==WeaponState::CBow) {
      if(shootBow()) {
        fghAlgo.consumeAction();
        }
      else if(!implTurnToFai(*currentTarget,dt)) {
        aimBow();
        }
      }
    else if(ws==WeaponState::Fist || ws==WeaponState::W1H || ws==WeaponState::W2H) {
      const auto hit = owner.physic()->ray(this->collosionCenter(),currentTarget->collosionCenter());
      if(hit.hasCol) {
        // blocked by wall
        fghAlgo.consumeAction();
        return true;
        }
      const auto atkType = (ws==WeaponState::Fist) ? Anim::Attack : ani[act-FightAlgo::MV_ATTACK];
      const bool atk     = doAttack(atkType, BS_HIT);

      if(atk || mvAlgo.isSwim() || mvAlgo.isDive()) {
        uint64_t aniTime = visual.pose().atkTotalTime()+1;
        implFaiWait(aniTime);
        if(bs==BS_RUN)
          implAniWait(aniTime);
        fghAlgo.consumeAction();
        } else {
        implTurnToFai(*currentTarget,dt);
        }
      }
    else {
      // Attack action without any weapon. Can happend at weapon transition(orc shaman) - skip it.
      fghAlgo.consumeAction();
      }
    return true;
    }

  if(act==FightAlgo::MV_TURN2HIT) {
    if(!implTurnTo(*currentTarget,dt))
      fghAlgo.consumeAction();
    return true;
    }

  if(act==FightAlgo::MV_STRAFEL) {
    if(setAnim(Npc::Anim::MoveL)) {
      visual.setAnimRotate(*this,0);
      implFaiWait(visual.pose().animationTotalTime());
      fghAlgo.consumeAction();
      }
    else if(!hasAnim(Npc::Anim::MoveL)) {
      // avoid soft-locks
      visual.setAnimRotate(*this,0);
      fghAlgo.consumeAction();
      }
    return true;
    }

  if(act==FightAlgo::MV_STRAFER) {
    if(setAnim(Npc::Anim::MoveR)) {
      visual.setAnimRotate(*this,0);
      implFaiWait(visual.pose().animationTotalTime());
      fghAlgo.consumeAction();
      }
    else if(!hasAnim(Npc::Anim::MoveR)) {
      // avoid soft-locks
      visual.setAnimRotate(*this,0);
      fghAlgo.consumeAction();
      }
    return true;
    }

  if(act==FightAlgo::MV_STRAFE_E) {
    // finalize strafe
    if(!setAnim(Npc::Anim::Idle))
      return false;
    fghAlgo.consumeAction();
    return true;
    }

  if(act==FightAlgo::MV_JUMPBACK || (act==FightAlgo::MV_WAIT && jmp) || (act==FightAlgo::MV_TURN && jmp)) {
    if(isSwim()) {
      fghAlgo.consumeAction();
      return true;
      }
    if(bodyStateMasked()==BS_PARADE) {
      fghAlgo.consumeAction();
      return true;
      }
    if(!fghAlgo.isInFocusAngle(*this, *currentTarget) && !jmp) {
      //NOTE: jump-back is ultimate defence, so better to use it only if npc face player directly
      fghAlgo.consumeAction();
      aiState.loopNextTime = owner.tickCount(); // force ZS_MM_Attack_Loop call
      return true;
      }
    if(setAnim(Npc::Anim::MoveBack)) {
      implFaiWait(visual.pose().animationTotalTime());
      fghAlgo.consumeAction();
      }
    return true;
    }

  if(act==FightAlgo::MV_MOVE || act==FightAlgo::MV_TURN) {
    if(currentTarget->isDown()) {
      if(setAnim(Anim::Idle))
        fghAlgo.consumeAction();
      return true;
      }

    const bool prGRange = fghAlgo.isInGRange(*this, *currentTarget, owner.script());
    const bool prWRange = fghAlgo.isInWRange(*this, *currentTarget, owner.script());
    const auto prBs     = bs;

    const float distance = qDistTo(*currentTarget);
    const float range    = float(handle().senses_range);

    if(!prGRange && distance<range*range) {
      // if npc is reasonably far, we can switch to propper pathfinding
      const auto hit = owner.physic()->ray(this->collosionCenter(), currentTarget->collosionCenter());
      if(hit.hasCol) {
        auto near = owner.findWayPoint(currentTarget->position(), [this](const WayPoint &wp) {
          if(!currentTarget->canRayHitPoint(wp.pos))
            return false;
          return true;
          });
        if(near!=nullptr) {
          if(near!=wayPath.last()) {
            wayPath = owner.wayTo(*this,*near);
            go2.set(wayPath.first(), GT_Way);
            }
          return false;
          }
        }
      }

    if(prWRange) {
      //NOTE: bloodfly and other monsters may run to close to player otherwise
      //NOTE2: also for bloodfly we have to use 'hard-stop', to avoid trailing flight
      visual.stopWalkAnim(*this);
      //setAnim(Anim::Idle);
      implTurnToFai(*currentTarget,dt);
      } else {
      if(mvAlgo.checkLastBounce()) {
        if(implTurnToFai(*currentTarget,dt))
          return true;
        }
      setAnim(AnimationSolver::Move);
      go2.set(currentTarget, GT_Enemy);
      mvAlgo.tick(dt, MoveAlgo::FaiMove);
      go2.clear();
      wayPath.clear();
      }

    const bool isGRange = fghAlgo.isInGRange(*this, *currentTarget, owner.script());
    const bool isWRange = fghAlgo.isInWRange(*this, *currentTarget, owner.script());
    const bool isFocus  = fghAlgo.isInFocusAngle(*this, *currentTarget, 5.f);

    if((isWRange || (isGRange!=prGRange) || prBs!=bodyStateMasked()) && isFocus) {
      visual.setAnimRotate(*this, 0);
      fghAlgo.consumeAction();
      aiState.loopNextTime = owner.tickCount(); // force ZS_MM_Attack_Loop call
      implAiTick(dt);
      return true;
      }

    implAiTick(dt);
    return true;
    }

  if(act==FightAlgo::MV_WAIT) {
    implFaiWait(200);
    fghAlgo.consumeAction();
    stopWalkAnimation();
    return true;
    }

  if(act==FightAlgo::MV_WAITLONG) {
    implFaiWait(300);
    fghAlgo.consumeAction();
    stopWalkAnimation();
    return true;
    }

  if(act==FightAlgo::MV_NULL) {
    fghAlgo.consumeAction();
    stopWalkAnimation();
    return true;
    }

  return true;
  }

bool Npc::implAiTick(uint64_t dt) {
  // Note AI-action queue takes priority, test case: Vatras pray at night
  if(aiQueue.size()==0) {
    tickRoutine();
    if(aiQueue.size()>0)
      nextAiAction(aiQueue,dt);
    return false;
    }
  nextAiAction(aiQueue,dt);
  return true;
  }

void Npc::implAiWait(uint64_t dt) {
  auto w = owner.tickCount()+dt;
  if(w>waitTime)
    waitTime = w;
  }

void Npc::implAniWait(uint64_t dt) {
  auto w = owner.tickCount()+dt;
  if(w>aniWaitTime)
    aniWaitTime = w;
  }

void Npc::implFaiWait(uint64_t dt) {
  faiWaitTime          = owner.tickCount()+dt;
  aiState.loopNextTime = faiWaitTime;
  }

void Npc::implSetFightMode(const Animation::EvCount& ev) {
  const auto ws = visual.fightMode();
  if(!visual.setFightMode(ev.weaponCh))
    return;

  if(ev.weaponCh==zenkit::MdsFightMode::NONE && (ws==WeaponState::W1H || ws==WeaponState::W2H)) {
    if(auto melee = invent.currentMeleeWeapon()) {
      auto at = centerPosition();
      if(melee->handle().material==ItemMaterial::MAT_METAL)
        sfxWeapon = owner.addSoundHandle(WorldSound::T_Regular, "UNDRAWSOUND_ME.WAV", at, 2500, false); else
        sfxWeapon = owner.addSoundHandle(WorldSound::T_Regular, "UNDRAWSOUND_WO.WAV", at, 2500, false);
      }
    }
  else if(ev.weaponCh==zenkit::MdsFightMode::SINGLE_HANDED || ev.weaponCh==zenkit::MdsFightMode::DUAL_HANDED) {
    if(auto melee = invent.currentMeleeWeapon()) {
      auto at = centerPosition();
      if(melee->handle().material==ItemMaterial::MAT_METAL)
        sfxWeapon = owner.addSoundHandle(WorldSound::T_Regular, "DRAWSOUND_ME.WAV", at, 2500, false); else
        sfxWeapon = owner.addSoundHandle(WorldSound::T_Regular, "DRAWSOUND_WO.WAV", at, 2500, false);
      }
    }
  else if(ev.weaponCh==zenkit::MdsFightMode::BOW || ev.weaponCh==zenkit::MdsFightMode::CROSSBOW) {
    auto at = centerPosition();
    sfxWeapon = owner.addSoundHandle(WorldSound::T_Regular, "DRAWSOUND_BOW", at, 2500, false);
    }
  // [PATCHES] torchInFight: the hero keeps the torch in the left hand with a one-handed weapon
  const bool keepTorch = isPlayer() && invent.currentShield()==nullptr &&
                         (ev.weaponCh==zenkit::MdsFightMode::SINGLE_HANDED || ev.weaponCh==zenkit::MdsFightMode::NONE) &&
                         ws!=WeaponState::W2H &&
                         Gothic::settingsGetI("PATCHES","torchInFight")!=0;
  if(!keepTorch)
    dropTorch();
  if(ev.weaponCh!=zenkit::MdsFightMode::NONE && visual.hasMageHandLight())
    visual.setMageHandLight(owner,*this,nullptr);
  visual.stopDlgAnim(*this);
  updateWeaponSkeleton();
  }

bool Npc::implAiFlee(uint64_t dt) {
  if(currentTarget==nullptr)
    return true;

  if(isFalling())
    return true;

  auto& oth = *currentTarget;

  const WayPoint* wp      = nullptr;
  const float     maxDist = 5*100; // 5 meters

  owner.findWayPoint(position(),[&](const WayPoint& p) {
    if(p.useCounter()>0 || qDistTo(&p)>maxDist*maxDist)
      return false;
    if(p.underWater)
      return false;
    if(!canRayHitPoint(p.position() + Vec3(0,10,0),true))
      return false;
    if(wp==nullptr || oth.qDistTo(&p)>oth.qDistTo(wp))
      wp = &p;
    return false;
    });

  if(go2.flag!=GT_Flee && go2.flag!=GT_No) {
    clearGoTo();
    }

  auto anim = (go2.flag!=GT_No)?AnimationSolver::TurnType::None:AnimationSolver::TurnType::Std;
  if(wp==nullptr || oth.qDistTo(wp)<oth.qDistTo(*this)) {
    auto  dx  = oth.x-x;
    auto  dz  = oth.z-z;
    if(implTurnTo(-dx,-dz,anim,dt))
      return (go2.flag==GT_Flee);
    } else {
    auto  dx  = wp->pos.x-x;
    auto  dz  = wp->pos.z-z;
    if(implTurnTo(dx,dz,anim,dt))
      return (go2.flag==GT_Flee);
    }

  go2.setFlee();
  setAnim(Anim::Move);
  return true;
  }

bool Npc::setGoToLadder() {
  if(go2.wp==nullptr || go2.wp!=wayPath.first())
    return false;
  auto inter = go2.wp->ladder;
  if(inter==nullptr)
    return false;
  auto pos   = inter->nearestPoint(*this);
  if(MoveAlgo::isClose(*this,pos,MAX_AI_USE_DISTANCE)) {
    if(!inter->isAvailable())
      setAnim(AnimationSolver::Idle);
    else if(setInteraction(inter))
      wayPath.pop();
    return true;
    }
  return false;
  }

// [PATCHES] noFriendlyFire spares what is hit by accident. A second blow at the same friend is none, as some quests ask
// for one to be knocked down; it counts for as long as the blows go on. Companions are always spared
bool Npc::meansIt(Npc& other) {
  const int  AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  if(other.handle().aivar[AIV_PARTYMEMBER]!=0)
    return false;
  const uint64_t now   = owner.tickCount();
  const bool     again = sparedNpc==other.handle().id && now>sparedAt+300 && now<sparedAt+6000;
  // a blow of the same swing, told twice, is still the first
  if(sparedNpc!=other.handle().id || now>sparedAt+6000) {
    // say what happened, or the blow looks like a miss
    Gothic::inst().onPrint(UiText::tr("Friend spared - strike again to hit"));
    Feedback::gameplay(Feedback::Effect::Reject);
    }
  if(sparedNpc!=other.handle().id || now>sparedAt+300) {
    sparedNpc = other.handle().id;
    sparedAt  = now;
    }
  return again;
  }

void Npc::commitDamage() {
  if(currentTarget==nullptr)
    return;
  // The original tests the weapon against the body of the target, here the distance of the two decides. The
  // flinch of a target often carries it just past that before the second blow of a combo. See [PATCHES] meleeReach
  const float reach = isPlayer() ? float(Gothic::settingsGetI("PATCHES","meleeReach")) : 0.f;
  if(!fghAlgo.isInAttackRange(*this,*currentTarget,owner.script(),reach))
    return;
  if(!fghAlgo.isInFocusAngle(*this,*currentTarget))
    return;
  if(isPlayer() && owner.script().isFriendlyFire(*this,*currentTarget) && !meansIt(*currentTarget))
    return;
  // Union 1H/2H Splash by Hedin (Spine 571) ships no source. Assumed: a blow of the hero with a sword or an axe
  // also hits the nearest enemies in front of him, as many and as far as its menu offers.
  std::vector<Npc*> splash;
  const auto        ws = weaponState();
  if(isPlayer() && (ws==WeaponState::W1H || ws==WeaponState::W2H) && Gothic::settingsGetI("PATCHES","splash")!=0) {
    const float dist = float(Gothic::settingsGetI("PATCHES","splashDistance"));
    owner.detectNpc(position(),dist,[&](Npc& n) {
      if(&n==this || &n==currentTarget || n.isDown() || !fghAlgo.isInFocusAngle(*this,n,90.f))
        return;
      // ghosts (NPC_FLAG_GHOST) stand for what once was, as in Velaya's battle: a sweep passes them by unless
      // they come for the hero
      if(n.target()!=this && (uint32_t(n.handle().flags) & 4u)!=0)
        return;
      if(n.target()==this || owner.script().personAttitude(*this,n)==ATT_HOSTILE)
        splash.push_back(&n);
      });
    std::sort(splash.begin(),splash.end(),[this](Npc* a, Npc* b) { return qDistTo(*a)<qDistTo(*b); });
    splash.resize(std::min(splash.size(),size_t(std::max(0,Gothic::settingsGetI("PATCHES","splashEnemies")))));
    }
  for(auto n:splash)
    n->takeDamage(*this,nullptr);
  currentTarget->takeDamage(*this,nullptr);
  }

void Npc::takeDamage(Npc &other, const Bullet* b) {
  if(isDown())
    return;

  assert(b==nullptr || !b->isSpell());
  const auto& pose    = visual.pose();
  // A backstep escapes a blow by getting out of reach, which commitDamage has measured already. Without the setting it
  // also dodges while the blade is in the body, as in an animal wedged against a tree. A parry window stays
  const bool  byDistance = Gothic::settingsGetI("PATCHES","dodgeByDistance")!=0;
  const bool  isJumpb    = pose.isJumpBack(owner.tickCount(),byDistance) && fghAlgo.isInJumpBackAngle(*this,other);
  // [PATCHES] backParry: the hero who steps back with a blade or axe parries all the way, not only in the window of
  // the parade. The steps back of the fight are of the parade's body state
  const auto  ws      = weaponState();
  const bool  backing = isPlayer() && (ws==WeaponState::W1H || ws==WeaponState::W2H) && bodyStateMasked()==BS_PARADE &&
                        Gothic::settingsGetI("PATCHES","backParry")!=0;
  const bool  isBlock = (!other.isMonster() || other.inventory().activeWeapon()!=nullptr) &&
                         fghAlgo.isInFocusAngle(*this,other) &&
                         (pose.isDefence(owner.tickCount()) || backing);

  lastHit = &other;
  if(!isPlayer())
    setOther(&other);
  owner.sendPassivePerc(*this,other,*this,PERC_ASSESSFIGHTSOUND);

  if(!(isBlock || isJumpb) || b!=nullptr) {
    takeDamage(other,b,COLL_DOEVERYTHING,0,false);
    } else {
    if(invent.activeWeapon()!=nullptr)
      visual.emitBlockEffect(*this,other);
    }
  }

void Npc::takeDamage(Npc& other, const Bullet* b, const VisualFx* vfx, int32_t splId) {
  if(isDown())
    return;

  lastHitSpell = splId;
  lastHit      = &other;
  if(!isPlayer())
    setOther(&other);

  CollideMask bMask = owner.script().canNpcCollideWithSpell(*this,&other,splId);
  if(bMask!=COLL_DONOTHING)
    Effect::onCollide(owner,vfx,position(),this,&other,splId);
  takeDamage(other,b,bMask,splId,true);
  }

void Npc::takeDamage(Npc& other, const Bullet* b, const CollideMask bMask, int32_t splId, bool isSpell) {
  float a  = angleDir(other.x-x,other.z-z);
  float da = a-angle;
  if(std::cos(da*M_PI/180.0)<0)
    lastHitType='A'; else
    lastHitType='B';

  DamageCalculator::Damage dmg={};
  DamageCalculator::Val    hitResult;
  SpellCategory            splCat     = SpellCategory::SPELL_BAD;
  bool                     dontKill   = ((b==nullptr && splId==0) || (bMask & COLL_DONTKILL)) && !isSwim() &&
                                        owner.script().canNpcDropUnconscious(*this,other);
  int32_t                  damageType = DamageCalculator::damageTypeMask(other);

  if(isSpell) {
    auto& spl  = owner.script().spellDesc(splId);
    splCat     = SpellCategory(spl.spell_type);
    damageType = spl.damage_type;
    for(size_t i=0; i<zenkit::DamageType::NUM; ++i)
      if((damageType&(1<<i))!=0)
        dmg[i] = spl.damage_per_level;
    }

  // mods of Ikarus and LeGo hook oCNpc::OnDamage: they take the armor into account and may forbid to kill
  if(b!=nullptr)
    dmg = b->damage();
  else if(!isSpell)
    for(size_t i=0; i<zenkit::DamageType::NUM; ++i)
      dmg[i] = other.handle().damage[i];
  auto dmaDamage = owner.script().dmaDamageBegin(*this,other,isSpell,splId,b!=nullptr && !isSpell,dontKill,dmg);
  dontKill       = dmaDamage.dontKill;
  if(isSpell)
    dmg = dmaDamage.damage;
  hitResult = DamageCalculator::damageValue(other,*this,b,isSpell,dmg,bMask);
  if(hitResult.hasHit && !hitResult.invincible)
    hitResult.value = owner.script().dmaDamageResult(*this,other,hitResult.value,dmaDamage);
  owner.script().dmaDamageEnd(*this,dmaDamage);
  dontKill = dmaDamage.dontKill;
  if(!isSpell && !isDown() && hitResult.hasHit)
    owner.addWeaponHitEffect(other,b,*this);

  if(hitResult.hasHit) {
    // [PATCHES] mageLight: a hit spoils the cast, no second try in this fight
    endMageCast();
    auto state = bodyStateMasked();
    if(interactive()==nullptr && ((state&BS_FLAG_INTERRUPTABLE)!=BS_NONE || state==BS_RUN || state==BS_NONE)) {
      //NONE/RUN requires for monsters like waran
      const bool noInter = (hnpc->bodystate_interruptable_override!=0);
      if(!noInter) {
        //NOTE: kepp rotation animation: this results in more accurate fight with trolls
        // visual.setAnimRotate(*this,0);
        visual.interrupt(); // TODO: put down in pipeline, at Pose and merge with setAnimAngGet
        }

      if((damageType & (1<<zenkit::DamageType::FLY))==0)
        setAnimAngGet(lastHitType=='A' ? Anim::StumbleA  : Anim::StumbleB);
      }
    }

  // throw enemy
  if(hitResult.hasHit && (damageType & (1<<zenkit::DamageType::FLY))) {
    mvAlgo.accessDamFly(x-other.x, z-other.z, lastHitType);
    }

  if(hitResult.value>0) {
    currentOther = &other;
    const auto previous=attribute(ATR_HITPOINTS);
    changeHitpoints(-hitResult.value,dontKill);
    DamageNumbers::onHit(*this,other,previous-attribute(ATR_HITPOINTS));
    if(other.isPlayer() && attribute(ATR_HITPOINTS)<previous)
      Feedback::gameplay(Feedback::Effect::Hit);

    if(bMask&(COLL_APPLYVICTIMSTATE|COLL_DOEVERYTHING)) {
      owner.sendPassivePerc(*this,other,*this,PERC_ASSESSOTHERSDAMAGE);
      if(isUnconscious()){
        owner.sendPassivePerc(*this,other,*this,PERC_ASSESSDEFEAT);
        }
      else if(isDead()) {
        owner.sendPassivePerc(*this,other,*this,PERC_ASSESSMURDER);
        }
      else {
        if(owner.script().rand(2)==0) {
          emitSoundSVM("SVM_%d_AARGH");
          }
        }
      }
    }

  if(!isDown() && (!isSpell || splCat==SpellCategory::SPELL_BAD)) {
    perceptionProcess(other,this,0,PERC_ASSESSDAMAGE);
    fghAlgo.onTakeHit();
    implFaiWait(0);
    checkHealth(false,HS_NoSound);
    }
  }

void Npc::takeFallDamage(const Vec3& fallSpeed, float fallHeight) {
  owner.script().dmaFallDamage(*this);
  if(bodyStateMasked()==BS_FALL) {
    if(!isFallingDeep()) {
      // small fall
      setAnim(Anim::Idle);
      } else {
      const float a  = angleDir(-fallSpeed.x,-fallSpeed.z);
      const float da = a-angle;
      if(std::cos(da*M_PI/180.0)<0 || Vec2(fallSpeed.x,fallSpeed.z).length()<0.1f)
        lastHitType='A'; else
        lastHitType='B';
      setAnim(lastHitType=='A' ? Anim::FallenA : Anim::FallenB);
      }
    }
  // Only the drop counts: not the sideways speed of a running jump, nor speed gathered while stuck on an edge
  auto dmg = DamageCalculator::damageFall(*this,std::max(fallHeight, 0.f));
  if(!dmg.hasHit)
    return;
  int32_t hp = attribute(ATR_HITPOINTS);
  if(hp>dmg.value) {
    emitSoundSVM("SVM_%d_AARGH");
    clearState(true);
    }
  changeHitpoints(-dmg.value,false);
  }

// [PATCHES] npcPeaceRadius, meters: people do not go hunting. An animal farther off than this that troubles nobody of
// them is left alone; one that goes for them, for the hero or a companion is fought as ever
bool Npc::leavesInPeace(Npc& animal) {
  const float radius = float(std::clamp(Gothic::settingsGetI("PATCHES","npcPeaceRadius"),0,100))*100.f;
  if(radius<=0 || isPlayer() || !isHuman() || !animal.isMonster())
    return false;
  const int AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  if(handle().aivar[AIV_PARTYMEMBER]!=0)
    return false;
  // only hunting is meant: ghosts (NPC_FLAG_GHOST) and orcs are foes to fight, whatever they are called
  if(((uint32_t(handle().flags) | uint32_t(animal.handle().flags)) & 4u)!=0 || animal.guild()>GIL_SEPERATOR_ORC)
    return false;
  const Npc* prey = animal.currentTarget;
  if(prey!=nullptr && (prey==this || prey->isPlayer() || prey->isHuman()))
    return false;
  return qDistTo(animal)>radius*radius;
  }

Npc *Npc::updateNearestEnemy() {
  if(aiPolicy!=NpcProcessPolicy::AiNormal)
    return nullptr;

  Npc*  ret  = nullptr;
  float dist = std::numeric_limits<float>::max();
  if(nearestEnemy!=nullptr &&
     (!nearestEnemy->isDown() && canDetectNpc(*nearestEnemy,true)!=SensesBit::SENSE_NONE) &&
     owner.script().dmaEnemyCandidate(*this,*nearestEnemy) && !leavesInPeace(*nearestEnemy)) {
    ret  = nearestEnemy;
    dist = qDistTo(*ret);
    }

  owner.detectNpcNear([this,&ret,&dist](Npc& n){
    if(!isEnemy(n) || n.isDown() || &n==this)
      return;

    float d = qDistTo(n);
    if(d<dist && canDetectNpc(n,true)!=SensesBit::SENSE_NONE && owner.script().dmaEnemyCandidate(*this,n) && !leavesInPeace(n)) {
      ret  = &n;
      dist = d;
      }
    });
  nearestEnemy = ret;
  return nearestEnemy;
  }

Npc* Npc::updateNearestBody() {
  if(aiPolicy!=NpcProcessPolicy::AiNormal)
    return nullptr;

  Npc*  ret  = nullptr;
  float dist = std::numeric_limits<float>::max();

  owner.detectNpcNear([this,&ret,&dist](Npc& n){
    if(!n.isDead())
      return;

    float d = qDistTo(n);
    if(d<dist && canSenseNpc(n,true)!=SensesBit::SENSE_NONE) {
      ret  = &n;
      dist = d;
      }
    });
  return ret;
  }

void Npc::tickTimedEvt(Animation::EvCount& ev) {
  if(ev.timed.empty())
    return;

  std::sort(ev.timed.begin(),ev.timed.end(),[](const Animation::EvTimed& a,const Animation::EvTimed& b){
    return a.time<b.time;
    });

  // https://auronen.cokoliv.eu/gmc/zengin/anims/events/
  for(auto& i:ev.timed) {
    switch(i.def) {
      case zenkit::MdsEventType::ITEM_CREATE: {
        if(auto it = invent.addItem(i.item,1,world())) {
          invent.putToSlot(*this,it->clsId(),i.slot[0]);
          }
        break;
        }
      case zenkit::MdsEventType::ITEM_INSERT: {
        invent.putCurrentToSlot(*this,i.slot[0]);
        break;
        }
      case zenkit::MdsEventType::ITEM_REMOVE:
      case zenkit::MdsEventType::ITEM_DESTROY: {
        invent.clearSlot(*this, "", i.def != zenkit::MdsEventType::ITEM_REMOVE);
        break;
        }
      case zenkit::MdsEventType::ITEM_PLACE: {
        if(currentInteract!=nullptr)
          Inventory::moveItem(*this, invent, *currentInteract);
        break;
        }
      case zenkit::MdsEventType::ITEM_EXCHANGE: {
        if(!invent.clearSlot(*this,i.slot[0],true)) {
          // fallback for cooking animations
          invent.putCurrentToSlot(*this,i.slot[0]);
          invent.clearSlot(*this,"",true);
          }
        if(auto it = invent.addItem(i.item,1,world())) {
          invent.putToSlot(*this,it->clsId(),i.slot[0]);
          }
        break;
        }
      case zenkit::MdsEventType::SET_FIGHT_MODE:
        break;
      case zenkit::MdsEventType::MUNITION_PLACE: {
        auto active=invent.activeWeapon();
        if(active!=nullptr) {
          const int32_t munition = active->handle().munition;
          invent.putAmmunition(*this,uint32_t(munition),i.slot[0]);
          }
        break;
        }
      case zenkit::MdsEventType::MUNITION_REMOVE: {
        invent.putAmmunition(*this,0,"");
        break;
        }
      case zenkit::MdsEventType::TORCH_DRAW:
        setTorch(true);
        break;
      case zenkit::MdsEventType::TORCH_INVENTORY:
        processDefInvTorch();
        break;
      case zenkit::MdsEventType::TORCH_DROP:
        dropTorch();
        break;
      case zenkit::MdsEventType::SOUND_DRAW:
        break;
      case zenkit::MdsEventType::SOUND_UNDRAW:
        break;
      case zenkit::MdsEventType::MESH_SWAP:
        break;
      case zenkit::MdsEventType::HIT_LIMB:
        break;
      case zenkit::MdsEventType::HIT_DIRECTION:
        break;
      case zenkit::MdsEventType::DAMAGE_MULTIPLIER:
        break;
      case zenkit::MdsEventType::PARRY_FRAME:
        break;
      case zenkit::MdsEventType::OPTIMAL_FRAME:
        break;
      case zenkit::MdsEventType::HIT_END:
        break;
      case zenkit::MdsEventType::COMBO_WINDOW:
        break;
      case zenkit::MdsEventType::UNKNOWN:
        break;
      }
    }
  }

void Npc::tickRegen(int32_t& v, const int32_t max, const int32_t chg, const uint64_t dt) {
  uint64_t tick = owner.tickCount();
  if(tick<dt || chg==0)
    return;
  int32_t time0 = int32_t(tick%1000);
  int32_t time1 = time0+int32_t(dt);

  int32_t val0 = (time0*chg)/1000;
  int32_t val1 = (time1*chg)/1000;

  int32_t nextV = std::max(0,std::min(v+val1-val0,max));
  if(v!=nextV)
    v = nextV;
  }

std::vector<Npc::AnimLayer> Npc::animationLayers() const {
  std::vector<Pose::LayerInfo> info;
  visual.pose().layerInfo(info,owner.tickCount());

  std::vector<AnimLayer> ret;
  for(auto& i:info) {
    if(i.seq==nullptr)
      continue;
    AnimLayer l;
    l.name    = i.seq->name;
    l.elapsed = i.elapsed;
    l.comb    = i.comb;
    l.bs      = uint32_t(i.bs);
    ret.push_back(std::move(l));
    }
  return ret;
  }

void Npc::dropUnconscious(Npc* attacker) {
  if(isDead() || isUnconscious())
    return;
  if(attacker!=nullptr && attacker!=this)
    lastHit = attacker;
  onNoHealth(false,HS_Dead);
  }

void Npc::debugUnconscious(bool on) {
  if(isDead())
    return;
  if(on && !isUnconscious()) {
    onNoHealth(false,HS_NoSound);
    } else
  if(!on) {
    clearState(true);
    clearAiQueue();
    aiPush(AiQueue::aiStandupQuick());
    }
  }

void Npc::tickAnimationTags() {
  Animation::EvCount ev;
  const bool hasEvents = visual.processEvents(owner,lastEventTime,ev);
  visual.processLayers(owner);
  visual.setNpcEffect(owner,*this,hnpc->effect,hnpc->flags);
  if(!hasEvents)
    return;

  for(auto& i:ev.morph)
    visual.startMMAnim(*this,i.anim,i.node);
  if(ev.groundSounds>0 && isPlayer() && bodyStateMasked()!=BodyState::BS_SNEAK)
    world().sendImmediatePerc(*this,*this,*this,PERC_ASSESSQUIETSOUND);
  if(ev.def_opt_frame>0)
    commitDamage();
  // [PATCHES] mageLight: who casts the light makes the movements of drawing a spell without having one drawn; drawSpell
  // sets weapon 7, which is saved, so this holds after loading too
  if(!(ev.weaponCh==zenkit::MdsFightMode::MAGIC && !isPlayer() && hnpc->weapon!=7 && mageLightFx()!=nullptr))
    implSetFightMode(ev);
  tickTimedEvt(ev);
  }

// Spells slow and hurry a model. With the free aiming of this port an archer also draws and loads as the talent
// allows: three quarters of the pace of the animation without any, a tenth over it for a master
float Npc::modelTimeScale() const {
  float scale = 1.f;
  if(auto* effects = owner.globalFx())
    scale = effects->modelTimeScale(*this);
  const auto ws = weaponState();
  if(isPlayer() && (ws==WeaponState::Bow || ws==WeaponState::CBow) && owner.freeAimSpread()>0.f) {
    const auto bs = bodyStateMasked();
    if(bs==BS_AIMNEAR || bs==BS_AIMFAR || bs==BS_HIT) {
      const auto talent = ws==WeaponState::CBow ? TALENT_CROSSBOW : TALENT_BOW;
      scale *= 0.75f + 0.35f*float(std::clamp<int>(hnpc->hitchance[talent],0,100))/100.f;
      }
    }
  return scale;
  }

// An interrupted meal never comes to the event of its animation that takes the food out of the hand
void Npc::tickFoodInHand(uint64_t dt) {
  if(isPlayer() || !invent.holdsUsedItem() || interactive()!=nullptr || visual.pose().hasState(BS_ITEMINTERACT)) {
    foodIdle = 0;
    return;
    }
  foodIdle += dt;
  if(foodIdle<2000)
    return;
  foodIdle = 0;
  invent.putUsedItemAway(*this);
  }

void Npc::tick(uint64_t dt) {
  if(!restoreEffects.empty()) {
    for(auto& i:restoreEffects)
      if(auto* vfx = Gothic::inst().loadVisualFx(i))
        startEffect(*this,*vfx);
    restoreEffects.clear();
    }
  tickFoodInHand(dt);
  visual.pose().setTimeScale(modelTimeScale(),owner.tickCount());
  static bool dbg = false;
  static int  kId = 432;
  if(dbg && !isPlayer() && hnpc->id!=kId)
    return;

  assert(go2.flag!=GoToHint::GT_Enemy && go2.flag!=GoToHint::GT_EnemyG);

  if(!isDead()) {
    tickRegen(hnpc->attribute[ATR_HITPOINTS],hnpc->attribute[ATR_HITPOINTSMAX],
              hnpc->attribute[ATR_REGENERATEHP],dt);
    tickRegen(hnpc->attribute[ATR_MANA],hnpc->attribute[ATR_MANAMAX],
              hnpc->attribute[ATR_REGENERATEMANA],dt);
    }
  // npc could be killed by script e.g. swampdrone explosion
  checkHealth(false,HS_NoSound);

  tickAnimationTags();
  rescueFromVoid();

  if(!visual.pose().hasAnim())
    setAnim(AnimationSolver::Idle);

  if(owner.isControlling(*this) && !isDown()) {
    tickRoutine();
    mvAlgo.tick(dt,MoveAlgo::WaitMove);
    return;
    }

  if(!randomAni.empty() && !isDead())
    tickRandomAni();

  if(compatDiveLimit>=0) {
    // Gothic counts remaining milliseconds down under water, and refills them
    // at twice that rate outside it. CoM's Dive10 buff writes 30000/31000 every
    // second; keep those values independent of the movement animation clock.
    const int64_t step = int64_t(std::min<uint64_t>(dt,INT32_MAX));
    const int64_t left = int64_t(compatDiveRemaining) + (isDive() ? -step : 2*step);
    compatDiveRemaining = int32_t(isDive() ? std::max<int64_t>(left,INT32_MIN)
                                         : std::min<int64_t>(left,compatDiveLimit));
    }
  if(isDive()) {
    int32_t  v  = diveTimeLimit();
    int32_t  t  = diveTime();
    if(v>=0 && t>v+int(dt)) {
      int tickSz = world().script().npcDamDiveTime();
      if(tickSz>0) {
        t-=v;
        int dmg = t/tickSz - (t-int(dt))/tickSz;
        if(dmg>0) {
          lastHit = nullptr;
          changeHitpoints(-dmg,false);
          }
        }
      }
    }

  if(isPlayer() && !isInAir() && !isSwim() && !isDive() && !isDown() && interactive()==nullptr)
    followTrail.add(&owner,position());

  nextAiAction(aiQueueOverlay,dt);

  if(tickCast(dt) || owner.isControlling(*this))
    return;

  if(tickMageCast(dt))
    return;

  if(waitTime>=owner.tickCount() || aniWaitTime>=owner.tickCount() || outWaitTime>owner.tickCount()) {
    if(!isPlayer() && go2.flag!=GT_Flee && faiWaitTime<owner.tickCount() && currentTarget!=nullptr) {
      implTurnToFai(*currentTarget,dt);
      }
    mvAlgo.tick(dt,MoveAlgo::WaitMove);
    return;
    }

  if(!isDown()) {
    implLookAtNpc(dt);
    implLookAtWp(dt);

    if(implAttack(dt))
      return;

    if(go2.flag==GT_Way && go2.npc!=nullptr && isPursuitOutOfRange(*go2.npc))
      endFarPursuit();

    if(implGoTo(dt)) {
      if(go2.flag==GT_Flee)
        implAiTick(dt);
      return;
      }
    }

  mvAlgo.tick(dt);
  implAiTick(dt);
  }

bool Npc::prepareTurn() {
  const auto st = bodyStateMasked();
  if(interactive()==nullptr && (st==BS_WALK || st==BS_SNEAK)) {
    visual.stopWalkAnim(*this);
    setAnimRotate(0);
    return false;
    }
  if(interactive()==nullptr) {
    visual.stopWalkAnim(*this);
    visual.stopDlgAnim(*this);
    }
  return true;
  }

void Npc::nextAiAction(AiQueue& queue, uint64_t dt) {
  if(isInAir())
    return;
  if(queue.size()==0)
    return;
  auto act = queue.pop();
  if(held) {
    switch(act.act) {
      case AI_GoToNpc:
      case AI_GoToPoint:
      case AI_GoToNextFp:
      case AI_Teleport:
      case AI_UseMob:
        return;
      default:
        break;
      }
    }
  switch(act.act) {
    case AI_None: break;
    case AI_LookAtNpc:{
      currentLookAt=nullptr;
      currentLookAtNpc=act.target;
      break;
      }
    case AI_LookAt:{
      currentLookAtNpc=nullptr;
      currentLookAt=act.point;
      break;
      }
    case AI_TurnAway: {
      if(!prepareTurn()) {
        queue.pushFront(std::move(act));
        break;
        }
      if(act.target!=nullptr && implTurnAway(*act.target,dt)) {
        queue.pushFront(std::move(act));
        break;
        }
      break;
      }
    case AI_TurnToNpc: {
      if(!prepareTurn()) {
        queue.pushFront(std::move(act));
        break;
        }
      if(act.target!=nullptr && implTurnTo(*act.target,dt)) {
        queue.pushFront(std::move(act));
        break;
        }
      // Not looking quite correct in dialogs, when npc turns around
      // Example: Esteban dialog
      // currentLookAt    = nullptr;
      // currentLookAtNpc = nullptr;
      break;
      }
    case AI_TurnToPoint: {
      if(!prepareTurn()) {
        queue.pushFront(std::move(act));
        break;
        }
      if(act.point!=nullptr) {
        const auto dp = act.point->position()-position();
        if(implTurnTo(dp.x,dp.z,AnimationSolver::TurnType::Std,dt))
          queue.pushFront(std::move(act));
        }
      break;
      }
    case AI_WhirlToNpc: {
      if(!prepareTurn()) {
        queue.pushFront(std::move(act));
        break;
        }
      if(act.target!=nullptr && implWhirlTo(*act.target,dt)) {
        queue.pushFront(std::move(act));
        break;
        }
      break;
      }
    case AI_GoToNpc:
      if(act.target!=nullptr && isPursuitOutOfRange(*act.target)) {
        endFarPursuit();
        break;
        }
      if(!setInteraction(nullptr)) {
        queue.pushFront(std::move(act));
        break;
        }
      attachToPoint(nullptr);
      go2.set(act.target);
      wayPath.clear();
      break;
    case AI_GoToNextFp: {
      if(!setInteraction(nullptr)) {
        queue.pushFront(std::move(act));
        break;
        }
      auto fp = owner.findNextFreePoint(*this,act.s0);
      if(fp!=nullptr) {
        attachToPoint(fp);
        go2.set(fp,GoToHint::GT_NextFp);
        wayPath.clear();
        }
      break;
      }
    case AI_GoToPoint: {
      // AI_GotoFP after AI_GotoWP or AI_Teleport means a free point near the new place
      if(!act.s0.empty())
        act.point = owner.findFreePoint(*this,act.s0);
      if(act.point==nullptr)
        break;
      if(isInAir() || !setInteraction(nullptr)) {
        queue.pushFront(std::move(act));
        break;
        }
      if(go2.npc!=nullptr)
        wayPath.clear();
      if(wayPath.last()!=act.point) {
        wayPath     = owner.wayTo(*this,*act.point);
        auto wpoint = wayPath.pop();

        if(wpoint!=nullptr) {
          go2.set(wpoint);
          attachToPoint(wpoint);
          } else
        if(aiPolicy==NpcProcessPolicy::AiFar2 && !MoveAlgo::isClose(*this,*act.point)) {
          // Away from the player the original engine takes a character out of the world and inserts it again at its routine point,
          // so a character the scripts parked on a lone point comes back (the villagers of CoM wait on TOT2 during the prologue)
          attachToPoint(act.point);
          clearGoTo();
          setPosition (act.point->position());
          setDirection(act.point->direction());
          owner.script().fixNpcPosition(*this,0,100);
          } else
        if(owner.script().hasDma() && !MoveAlgo::isClose(*this,*act.point)) {
          // the way net has no path (the points of a scene on a ship are not connected): the scene of a mod still needs the character
          // at the point, so he walks to it straight
          Log::d("[",displayName().data(),"] AI_GotoWP: no path to '",act.point->name,"', goes straight");
          go2.set(act.point);
          attachToPoint(act.point);
          } else {
          attachToPoint(act.point);
          clearGoTo();
          }
        }
      break;
      }
    case AI_StopLookAt:
      currentLookAtNpc=nullptr;
      currentLookAt=nullptr;
      visual.setHeadRotation(0,0);
      break;
    case AI_RemoveWeapon:
      if(!isDead()) {
        if(closeWeapon(false)) {
          stopWalkAnimation();
          }
        auto ws = weaponState();
        if(ws!=WeaponState::NoWeapon){
          queue.pushFront(std::move(act));
          }
        }
      break;
    case AI_StartState: {
      // NOTE: a new state can be started within a daily routine, such as TA_Sleep, with: ZS_GotoBed -> ZS_Sleep.
      // In such cases it's important to preserve aiState.eTime.
      // The mods of Ikarus queue the commands after the one that starts a state (the lines of a character of a trialog after
      // AI_StartState(npc, ZS_TRIA)): they stay in the queue.
      const bool keep = &queue==&aiQueue && queue.size()>0 && owner.script().hasDma();
      AiQueue::Saved saved;
      if(keep)
        saved = queue.take();
      // Npc_ExchangeRoutine ends the state of the old routine by setting its end time to now; a state the script starts
      // right after it must not inherit that (the second guard at the bridge of Velaya dropped out of the talk at once)
      gtime end = aiState.eTime;
      if(end<=owner.time()) {
        auto& r = currentRoutine();
        end = r.callback.isValid() ? endTime(r) : gtime::endOfTime();
        }
      // The state the script asks for wins over one that the end of the talk asks for: ZS_Talk_End sends a character who
      // does not like the hero in his room to watch him, which would replace the new state before it has begun. In
      // Velaya the ceremony of Lord Andre was lost that way when the hero stood in the town hall
      const bool endsTalk = act.i0!=0 && aiState.started && aiState.funcIni==owner.script().talkState() &&
                            act.func!=aiState.funcIni;
      if(startState(act.func,act.s0,end,act.i0==0)) {
        if(endsTalk)
          aiQueue.dropStartStates();
        setOther(act.target);
        setVictim(act.victim);
        }
      if(keep)
        queue.restore(std::move(saved));
      break;
      }
    case AI_ForceFall: {
      // the animation of the jump of a cutscene (T_CUTSCENEJUMP_START) goes off the edge of the plank: the collision of the character
      // keeps him on it, so the jump ends there. He is carried over the edge and falls.
      if((position()-jumpFrom).length()<150.f) {
        const float   r   = rotationRad();
        const Tempest::Vec3 fwd(std::cos(r),0.f,std::sin(r));
        const auto to = position()+fwd*400.f;
        Log::i("[",displayName().data(),"] has not left the edge after the jump of the cutscene, it is carried forward");
        setPosition(to);
        }
      break;
      }
    case AI_PlayAnim:{
      if(act.s0.find("T_PET")==0 || act.s0.find("CALL ")==0 || act.s0=="T_NO")
        Log::d("AI_PlayAni: ", act.s0, " (", isPlayer() ? "player" : "npc", ")");
      owner.script().eventPlayAni(*this, act.s0);
      if(auto sq = playAnimByName(act.s0,BS_NONE)) {
        implAniWait(uint64_t(sq->totalTime()));
        implFaiWait(uint64_t(sq->totalTime()));
        if(owner.script().hasDma() && act.s0.size()>=17 && std::strncmp(act.s0.c_str(),"T_CUTSCENEJUMP",14)==0) {
          Log::i("[",displayName().data(),"] plays ",act.s0," (",sq->totalTime()," ms) at ",position().x," ",position().y," ",position().z);
          jumpFrom  = position();
          jumpUntil = owner.tickCount() + uint64_t(sq->totalTime()) + 2000;
          queue.pushFront(AiQueue::aiForceFall());
          }
        } else {
        if(act.s0.compare(0,14,"T_CUTSCENEJUMP")==0)
          Log::i("[",displayName().data(),"] the animation ",act.s0," was not found");
        if(visual.hasAnim(act.s0))
          queue.pushFront(std::move(act));
        }
      break;
      }
    case AI_PlayAnimBs:{
      BodyState bs = BodyState(act.i0);
      if(auto sq = playAnimByName(act.s0,bs)) {
        animRetrySince = 0;
        implAniWait(uint64_t(sq->totalTime()));
        implFaiWait(uint64_t(sq->totalTime()));
        } else {
        if(visual.hasAnim(act.s0)) {
          const uint64_t now = owner.tickCount();
          if(animRetrySince==0)
            animRetrySince = now;
          if(owner.script().hasDma() && now-animRetrySince>ANIM_RETRY_MAX) {
            // the animation cannot start (the character stands where the scripts did not expect him): the queue must go on, otherwise
            // the routine of the character never starts
            Log::i("[",displayName().data(),"] cannot start the animation ",act.s0," for ",ANIM_RETRY_MAX/1000," seconds, it is skipped (",debugAiQueue(),")");
            animRetrySince = 0;
            } else {
            queue.pushFront(std::move(act));
            }
          } else {
          /* ZS_MM_Rtn_Sleep will set NPC_WALK mode and run T_STAND_2_SLEEP animation.
           * The problem is: T_STAND_2_SLEEP may not exists, in that case only NPC_WALK should be applied,
           * we will do so by playing Idle anim.
           */
          setAnim(Anim::Idle);
          }
        }
      break;
      }
    case AI_Synchronize:
      break; // AiQueue::pop completes the ticket after all preceding commands.
    case AI_WaitTillEnd:
      if(act.i1==1 && act.target!=nullptr && act.target->aiOutputBarrier>owner.tickCount()) {
        queue.pushFront(std::move(act));
        break;
        }
      if(act.target!=nullptr && act.target!=this && !act.target->isDown() &&
         !act.target->aiQueue.isSynchronized(uint32_t(act.i0))) {
        // a scene must not wait for ever for a character that is stuck (a blocked path, a missing animation): his queue does not
        // move for a long time. A long talk is not that, the queue goes on with every line.
        const uint64_t now = owner.tickCount();
        auto& tg = *act.target;
        if(tg.aiWatchSize!=tg.aiQueue.size() || tg.aiWatchSync!=tg.aiQueue.syncDone() || tg.aiWatchTime==0) {
          tg.aiWatchSize = tg.aiQueue.size();
          tg.aiWatchSync = tg.aiQueue.syncDone();
          tg.aiWatchTime = now;
          }
        if(now-tg.aiWatchTime>WAIT_TILL_END_MAX) {
          tg.aiWatchTime = now;
          Log::e("[",displayName().data(),"] AI_WaitTillEnd: [",act.target->displayName().data(),
                 "] has not finished for ",WAIT_TILL_END_MAX/1000," seconds: ",act.target->debugAiQueue());
          break;
          }
        queue.pushFront(std::move(act));
        }
      break;
    case AI_AimAt:
    case AI_ShootAt: {
      if(act.target==nullptr || act.target->isDead() || isDown())
        break;
      const auto ws = weaponState();
      if(ws!=WeaponState::Bow && ws!=WeaponState::CBow)
        break;
      setTarget(act.target);
      if(implTurnTo(*act.target,dt)) {
        queue.pushFront(std::move(act));
        break;
        }
      if(act.act==AI_AimAt) {
        if(!aimBow())
          queue.pushFront(std::move(act));
        } else if(hasAmmunition()) {
        const auto state = bodyStateMasked();
        if(state!=BS_STAND && state!=BS_AIMNEAR && state!=BS_AIMFAR && state!=BS_HIT) {
          setAnim(Anim::Idle);
          queue.pushFront(std::move(act));
          break;
          }
        if(shootBow())
          implAniWait(visual.pose().animationTotalTime());
        else
          queue.pushFront(std::move(act));
        }
      break;
      }
    case AI_StopAim:
      setAnim(Anim::Idle);
      setTarget(nullptr);
      fghAlgo.onClearTarget();
      break;
    case AI_DropItem:
      if(act.i0>0 && invent.itemCount(size_t(act.i0))>0) {
        const auto count = invent.itemCount(size_t(act.i0));
        dropItem(size_t(act.i0),1);
        if(invent.itemCount(size_t(act.i0))==count)
          queue.pushFront(std::move(act));
        else
          implAniWait(visual.pose().animationTotalTime());
        }
      break;
    case AI_SndPlay:
      if(aiPolicy<NpcProcessPolicy::AiFar2)
        Gothic::inst().emitGlobalSound(act.s0);
      break;
    case AI_StopFx:
      if(auto* fx = Gothic::inst().loadVisualFx(act.s0))
        stopEffect(*fx);
      break;
    case AI_PlayFx:
      if(act.target!=nullptr && aiPolicy<NpcProcessPolicy::AiFar2)
        if(auto* fx = Gothic::inst().loadVisualFx(act.s0))
          startEffect(*act.target,*fx);
      break;
    case AI_SndPlay3d:
      if(act.target!=nullptr && aiPolicy<NpcProcessPolicy::AiFar2)
        owner.addSound(WorldSound::T_3D, act.s0, act.target->centerPosition(), 0.f, false);
      break;
    case AI_Wait:
      implAiWait(uint64_t(act.i0));
      break;
    case AI_StandUp:
    case AI_StandUpQuick: {
      const auto bs = bodyStateMasked();
      // NOTE: B_ASSESSTALK calls AI_StandUp, to make npc stand, if it's not on a chair or something
      if(interactive()!=nullptr) {
        if((interactive()->isLadder() && !isPlayer()) || !setInteraction(nullptr,false)) {
          queue.pushFront(std::move(act));
          }
        break;
        }
      else if(bs==BS_UNCONSCIOUS || bs==BS_LIE) {
        if(!setAnim(Anim::Idle))
          queue.pushFront(std::move(act)); else
          implAniWait(visual.pose().animationTotalTime());
        }
      else if(bs!=BS_DEAD) {
        visual.stopAnim(*this,"");
        setStateItem(MeshObjects::Mesh(),"");
        setAnim(Anim::Idle);
        }
      break;
      }
    case AI_EquipArmor:
      invent.equipArmor(act.i0,*this);
      break;
    case AI_EquipBestArmor:
      invent.equipBestArmor(*this);
      break;
    case AI_EquipMelee:
      invent.equipBestMeleeWeapon(*this);
      break;
    case AI_EquipRange:
      invent.equipBestRangedWeapon(*this);
      break;
    case AI_UseMob: {
      if(act.i0<0) {
        if(!setInteraction(nullptr))
          queue.pushFront(std::move(act));
        break;
        }
      /*
       * Rhademes doesn't quit talk properly
      if(owner.script().isTalk(*this)) {
        queue.pushFront(std::move(act));
        break;
        }*/

      auto inter = owner.availableMob(*this,act.s0);
      if(inter==nullptr) {
        /* in L`Hiver, version 1.3 there is a typo: "COOL" instead of "BSCOOL"
         * maybe 'scheme' need to be checked loosely, or maybe ignored.
         *
         * For now, if no mob found - discard command, to avoid npc soft-lock.
         */
        // queue.pushFront(std::move(act));
        break;
        }

      if(currentInteract!=nullptr && inter!=currentInteract) {
        setInteraction(nullptr);
        queue.pushFront(std::move(act));
        break;
        }

      if(inter!=nullptr) {
        auto pos = inter->nearestPoint(*this);
        if(currentInteract==nullptr && !MoveAlgo::isClose(*this, pos, MAX_AI_USE_DISTANCE)) { // too far
          go2.set(pos);
          // go to MOBSI and then complete AI_UseMob
          queue.pushFront(std::move(act));
          return;
          }
        if(!setInteraction(inter)) {
          // queue.pushFront(std::move(act));
          }
        }

      if(currentInteract==nullptr || currentInteract->stateId()!=act.i0) {
        queue.pushFront(std::move(act));
        return;
        }

      clearGoTo();
      break;
      }
    case AI_UseItem: {
      if(!isStanding()) {
        setAnim(Npc::Anim::Idle);
        queue.pushFront(std::move(act));
        break;
        }
      if(act.i0!=0)
        useItem(uint32_t(act.i0));
      break;
      }
    case AI_UseItemToState:
      if(act.i0!=0) {
        uint32_t itm   = uint32_t(act.i0);
        int      state = act.i1;
        if(state>0)
          visual.stopDlgAnim(*this);
        if(!invent.putState(*this,state>=0 ? itm : 0,state))
          queue.pushFront(std::move(act));
        }
      break;
    case AI_Teleport: {
      placeAt     (act.point->position() );
      setDirection(act.point->direction());
      if(isPlayer()) {
        updateTransform();
        Gothic::inst().camera()->reset(this);
        Feedback::gameplay(Feedback::Effect::Teleport);
        }
      }
      break;
    case AI_DrawWeapon:
      if(canSwitchWeapon()) {
        // or the bow would be drawn in place of the blade which waits for the cast
        if(mageCastFirst()) {
          queue.pushFront(std::move(act));
          break;
          }
        if(!drawWeaponMelee() &&
           !drawWeaponBow())
          queue.pushFront(std::move(act));
        }
      break;
    case AI_DrawWeaponMelee:
      if(canSwitchWeapon()) {
        if(!drawWeaponMelee())
          queue.pushFront(std::move(act));
        }
      break;
    case AI_DrawWeaponRange:
      if(canSwitchWeapon()) {
        if(!drawWeaponBow())
          queue.pushFront(std::move(act));
        }
      break;
    case AI_DrawSpell: {
      if(canSwitchWeapon()) {
        const int32_t spell = act.i0;
        if(!invent.hasSpell(spell))
          break;
        if(drawSpell(spell))
          aiExpectedInvest = act.i1; else
          queue.pushFront(std::move(act));
        }
      break;
      }
    case AI_Attack:
      if(currentTarget!=nullptr) {
        if(!fghAlgo.fetchInstructions(*this,*currentTarget,owner.script()))
          queue.pushFront(std::move(act));
        }
      break;
    case AI_Flee:
      if(!implAiFlee(dt))
        queue.pushFront(std::move(act));
      break;
    case AI_Dodge:
      if(auto sq = setAnimAngGet(Anim::MoveBack)) {
        visual.setAnimRotate(*this,0);
        implAniWait(uint64_t(sq->totalTime()));
        }
      else if(hasAnim(Anim::MoveBack)) {
        // only when the model can step back at all, otherwise the command would stay in the queue for ever
        queue.pushFront(std::move(act));
        }
      break;
    case AI_UnEquipWeapons:
      invent.unequipWeapons(owner.script(),*this);
      break;
    case AI_UnEquipArmor:
      invent.unequipArmor(owner.script(),*this);
      break;
    case AI_Output:
    case AI_OutputSvm:
    case AI_OutputSvmOverlay:{
      if(performOutput(act)) {
        if(act.act!=AI_OutputSvmOverlay) {
          visual.startAnimDialog(*this);
          visual.setAnimRotate(*this,0);
          }
        } else {
        queue.pushFront(std::move(act));
        }
      break;
      }
    case AI_ProcessInfo: {
      const int PERC_DIST_DIALOG = 2000;

      if(act.target==nullptr)
        break;

      if(owner.isInDialog()) {
        queue.pushFront(std::move(act));
        break;
        }
      owner.script().dmaDialogBegin(*this,*act.target);

      if(this!=act.target && act.target->isPlayer() && act.target->currentInteract!=nullptr) {
        //queue.pushFront(std::move(act));
        break;
        }

      if(act.target->qDistTo(*this)>PERC_DIST_DIALOG*PERC_DIST_DIALOG) {
        break;
        }

      if(act.target->interactive()==nullptr && !act.target->isAiBusy())
        act.target->stopWalkAnimation();
      if(interactive()==nullptr && !isAiBusy())
        stopWalkAnimation();

      if(auto p = owner.script().openDlgOuput(*this,*act.target)) {
        outputPipe = p;
        setOther(act.target);
        act.target->setOther(this);
        act.target->outputPipe = p;
        } else {
        queue.pushFront(std::move(act));
        }
      }
      break;
    case AI_StopProcessInfo:
      if(outputPipe->close()) {
        outputPipe = owner.script().openAiOuput();
        if(currentOther!=nullptr)
          currentOther->outputPipe = owner.script().openAiOuput();
        } else {
        queue.pushFront(std::move(act));
        }
      break;
    case AI_ContinueRoutine: {
      // B_StartOtherRoutine(Canthar,"MARKTSTAND"), AI_Teleport(Canthar,"NW_CITY_SARAH"): the start of the state clears the queue,
      // but what the script queued after the command is still to be done
      auto saved = queue.take();
      resumeAiRoutine();
      queue.restore(std::move(saved));
      break;
      }
    case AI_AlignToWp:
    case AI_AlignToFp:{
      if(auto fp = currentFp){
        if(fp->dir.x!=0.f || fp->dir.z!=0.f){
          if(implTurnTo(fp->dir.x,fp->dir.z,AnimationSolver::TurnType::Std,dt))
            queue.pushFront(std::move(act));
          }
        }
      break;
      }
    case AI_SetNpcsToState:{
      const int32_t r = act.i0*act.i0;
      owner.detectNpc(position(),float(hnpc->senses_range),[&act,this,r](Npc& other) {
        if(&other==this)
          return;
        if(other.isDead())
          return;
        if(qDistTo(other)>float(r))
          return;
        // The caster is 'other' of the new state: the Fear spell's flee state runs away from 'other'
        other.aiPush(AiQueue::aiStartState(act.func,1,this,other.currentVictim,other.hnpc->wp));
        });
      break;
      }
    case AI_SetWalkMode:{
      setWalkMode(WalkBit(act.i0));
      break;
      }
    case AI_FinishingMove:{
      if(act.target==nullptr || !act.target->isUnconscious())
        break;

      if(!fghAlgo.isInFinishRange(*this,*act.target,owner.script())){
        queue.pushFront(std::move(act));
        go2.set(act.target);
        setAnim(Npc::Anim::Move);
        implGoTo(dt,fghAlgo.attackFinishDistance(owner.script()));
        }
      else if(!isStanding()) {
        clearGoTo();
        queue.pushFront(std::move(act));
        }
      else if(!implTurnTo(*act.target,dt)) {
        queue.pushFront(std::move(act));
        }
      else if(canFinish(*act.target)){
        setTarget(act.target);
        if(!finishingMove())
          queue.pushFront(std::move(act));
        }
      break;
      }
    case AI_TakeItem:{
      if(act.item==nullptr)
        break;
      if(takeItem(*act.item)==nullptr)
        queue.pushFront(std::move(act));
      break;
      }
    case AI_GotoItem:{
      go2.set(act.item);
      break;
      }
    case AI_PointAt:{
      if(act.point==nullptr)
        break;
      if(!implPointAt(act.point->position()) && hasAnim(Anim::PointAt))
        queue.pushFront(std::move(act));
      break;
      }
    case AI_PointAtNpc:{
      if(act.target==nullptr)
        break;
      if(!implPointAt(act.target->position()) && hasAnim(Anim::PointAt))
        queue.pushFront(std::move(act));
      break;
      }
    case AI_StopPointAt:{
      visual.stopAnim(*this,"T_POINT");
      break;
      }
    case AI_PrintScreen:{
      auto  msg     = act.s0;
      auto  posx    = act.i0;
      auto  posy    = act.i1;
      int   timesec = act.i2;
      auto  font    = act.s1;

      bool complete = false;
      if(aiOutputBarrier<=owner.tickCount()) {
        if(outputPipe->printScr(*this,timesec,msg,posx,posy,font))
          complete = true;
        }

      if(!complete)
        queue.pushFront(std::move(act));
      break;
      }
    }
  }

bool Npc::startState(ScriptFn id, std::string_view wp) {
  return startState(id,wp,gtime::endOfTime(),false);
  }

bool Npc::startState(ScriptFn id, std::string_view wp, gtime endTime, bool noFinalize) {
  if(!id.isValid())
    return false;

  if(aiState.funcIni==id) {
    if(!noFinalize) {
      // NOTE: B_AssessQuietSound can cause soft-lock on npc without this
      aiState.started = false;
      }
    if(!wp.empty())
      hnpc->wp = wp;
    return true;
    }

  clearAiQueue();
  clearState(noFinalize);
  if(!wp.empty())
    hnpc->wp = wp;

  {
    // ZS_GotoBed -> ZS_Sleep relie on clean state
    for(size_t i=0; i<PERC_Count; ++i)
      setPerceptionDisable(PercType(i));
  }

  if(wp=="TOT" && aiPolicy!=NpcProcessPolicy::Player && aiPolicy!=NpcProcessPolicy::AiNormal) {
    // workaround for Pedro removal script
    auto& point = owner.deadPoint();
    attachToPoint(nullptr);
    setPosition(point.position());
    }

  auto& st = owner.script().aiState(id);
  if(isPlayer() && !isPlayerEnabledState(st)) {
    // disable for now, as it causes infinite lock in freeze state
    // https://github.com/Try/OpenGothic/issues/906
    // extra 'aiStandup' to avoid issue with B_StopMagicFreeze
    aiPush(AiQueue::aiStandup());
    return false;
    }

  aiState.started      = false;
  aiState.funcIni      = st.funcIni;
  aiState.funcLoop     = st.funcLoop;
  aiState.funcEnd      = st.funcEnd;
  aiState.sTime        = owner.tickCount();
  aiState.eTime        = endTime;
  aiState.loopNextTime = owner.tickCount();
  aiState.hint         = st.name();
  return true;
  }

void Npc::clearState(bool noFinalize) {
  if(aiState.funcIni.isValid() && aiState.started) {
    if(!noFinalize) {
      const bool prev = inOwnState;
      inOwnState = true;
      owner.script().invokeState(this,currentOther,currentVictim,aiState.funcEnd);  // cleanup
      inOwnState = prev;
      }
    aiPrevState = aiState.funcIni;
    invent.putState(*this,0,0);
    visual.stopItemStateAnim(*this);
    }
  aiState = AiState();
  }

bool Npc::isPlayerEnabledState(const ::AiState& st) const {
  // allowed player states are hard-coded
  // https://forum.worldofplayers.de/forum/threads/1533803-G1-AI_StartState-hardcoded-ZS-states-for-Player?p=26034737&viewfull=1#post26034737

  static const std::array playerEnabledStatesG1 = {
    "ZS_DEAD",   "ZS_UNCONSCIOUS", "ZS_MAGICFREEZE",
    "ZS_PYRO",   "ZS_ASSESSMAGIC", "ZS_ASSESSSTOPMAGIC",
    "ZS_ZAPPED", "ZS_SHORTZAPPED", "ZS_MAGICSLEEP",
    "ZS_MAGICFEAR"
    };
  static const std::array playerEnabledStatesG2 = {
    "ZS_DEAD",   "ZS_UNCONSCIOUS", "ZS_MAGICFREEZE",
    "ZS_PYRO",   "ZS_ASSESSMAGIC", "ZS_ASSESSSTOPMAGIC",
    "ZS_ZAPPED", "ZS_SHORTZAPPED", "ZS_MAGICSLEEP",
    "ZS_WHIRLWIND"
    };

  const auto* sym = owner.script().findSymbol(st.funcIni);
  if(sym==nullptr)
    return false;

  const auto& playerEnabledStates = (owner.version().game==2 ? playerEnabledStatesG2 : playerEnabledStatesG1);
  for(auto* pState:playerEnabledStates)
    if(sym->name()==pState)
      return true;
  return false;
  }

void Npc::tickRoutine() {
  if(!aiState.funcIni.isValid() && !isPlayer()) {
    auto r = currentRoutine();
    if(r.callback.isValid()) {
      auto t = endTime(r);
      startState(r.callback, r.wayPointName(), t, false);
      }
    else if(hnpc->start_aistate!=0) {
      auto endTime = owner.time();
      endTime.addMilis(uint64_t(gtime(4, 0).toInt()));
      startState(uint32_t(hnpc->start_aistate), "", endTime, false);
      }
    }

  if(!aiState.funcIni.isValid())
    return;

  auto& sc = owner.script();
  if(!aiState.started) {
    aiState.started      = true;
    aiState.loopNextTime = owner.tickCount();
    // WA: for gothic1 dialogs
    perceptionNextTime   = owner.tickCount();
    const bool prev = inOwnState;
    inOwnState = true;
    sc.invokeState(this,currentOther,currentVictim,aiState.funcIni);
    inOwnState = prev;
    return;
    }

  const bool fastPath = (aiPolicy==NpcProcessPolicy::AiFar2 && routines.empty()); //HACK: don't process far away Npc
  if(aiState.loopNextTime<=owner.tickCount()) {
    // A state loop may watch a narrow range of distances (plague guards of Velaya warn at 10 to 13 m and shoot closer), so the
    // 5 s of an NPC whose script never set a perception time are too slow for it. [PATCHES] stateLoopSecond=0 keeps the old interval
    const uint64_t interval = Gothic::settingsGetI("PATCHES","stateLoopSecond")!=0
                                ? std::min<uint64_t>(perceptionTimeClampt(), 1000)
                                : perceptionTimeClampt();
    aiState.loopNextTime = owner.tickCount() + interval;
    int loop = LOOP_CONTINUE;
    const bool prev = inOwnState;
    inOwnState = true;
    if(aiState.funcLoop.isValid()) {
      static const float MAX_DIST = 300;
      if(fastPath && currentFp!=nullptr && qDistTo(currentFp) < MAX_DIST*MAX_DIST) {
        loop = LOOP_CONTINUE;
        }
      else if(fastPath && currentFp!=nullptr) {
        // for debugging
        loop = sc.invokeState(this,currentOther,currentVictim,aiState.funcLoop);
        }
      else {
        loop = sc.invokeState(this,currentOther,currentVictim,aiState.funcLoop);
        }
      } else {
      // ZS_DEATH   have no loop-function, in G1, G2-classic
      // ZS_GETMEAT have no loop-function, in G2-notr
      loop = owner.version().hasZSStateLoop() ? 1 : 0;
      }
    inOwnState = prev;

    if(aiState.eTime<=owner.time()) {
      // Avoid interruption of non-daily routine states
      if(isInDailyRoutine())
        loop = LOOP_END;
      }

    if(loop!=LOOP_CONTINUE) {
      clearState(false);
      currentOther  = nullptr;
      currentVictim = nullptr;
      }
    }
  }

bool Npc::isInDailyRoutine() const {
  // NOTE: a new state can be started within a daily routine, such as TA_Sleep, with: ZS_GotoBed -> ZS_Sleep.
  // In vanilla ZS_Sleep is then treated as routine and takes over ZS_GotoBed's end time.
  // Detect these cases with a heuristic.
  ScriptFn fn = currentRoutine().callback;
  if(fn.isValid() && aiState.funcIni==fn)
    return true;
  return (currentTarget==nullptr && outputPipe->isFinished());
}

void Npc::setTarget(Npc *t) {
  if(currentTarget==t)
    return;

  currentTarget = t;
  if(!go2.empty() && !isPlayer())
    clearGoTo();
  }

Npc *Npc::target() const {
  return currentTarget;
  }

void Npc::clearNearestEnemy() {
  nearestEnemy = nullptr;
  }

void Npc::setOther(Npc *ot) {
  if(isTalk() && ot && !ot->isPlayer())
    Log::e("unxepected perc acton");
  currentOther = ot;
  }

void Npc::setVictim(Npc* ot) {
  currentVictim = ot;
  }

bool Npc::haveOutput() const {
  if(owner.tickCount()<aiOutputBarrier)
    return true;
  return aiOutputOrderId()!=std::numeric_limits<int>::max();
  }

void Npc::setAiOutputBarrier(uint64_t dt, bool overlay) {
  aiOutputBarrier = owner.tickCount()+dt;
  if(!overlay)
    outWaitTime = aiOutputBarrier;
  }

void Npc::emitSoundEffect(std::string_view sound, float range, bool freeSlot) {
  owner.addSound(WorldSound::T_Regular, sound, centerPosition(), range, freeSlot);
  }

bool Npc::emitWeatherStep(std::string_view event, float range, bool freeSlot, float volume) {
  if(Gothic::settingsGetI("PATCHES","weatherSteps")==0 || isSwim() || isDive())
    return false;
  const auto mat = mvAlgo.groundMaterial();
  // wading stays as it is, with lily pads and all
  if(mat==zenkit::MaterialGroup::WATER)
    return false;

  WeatherGround::Kind kind = WeatherGround::Dry;
  if(mat==zenkit::MaterialGroup::SNOW) {
    // the game names no sound for snow; a level or mod that does keeps it
    if(Gothic::sfx().find(string_frm(event, "_SNOW"))!=nullptr)
      return false;
    kind = WeatherGround::Graupel;
    } else {
    const auto& weather = owner.gameSession().weather();
    const WeatherGround::State s = {weather.wetness(), weather.puddles(), weather.wetnessStrength(), weather.hailCover()};
    if(s.wetness<=0.f && s.puddles<=0.f && s.hail<=0.f)
      return false;
    const auto camera = Gothic::inst().camera();
    const float dist  = camera!=nullptr ? (camera->originLwc()-position()).length() : 0.f;
    kind = WeatherGround::at(owner.roofMap(), position(), mvAlgo.groundNormal(), dist, s);
    }

  if(kind==WeatherGround::Dry || (kind==WeatherGround::Soaked && mat!=zenkit::MaterialGroup::EARTH))
    return false;

  const std::string_view how = bool(walkMode() & WalkBit::WM_Sneak) ? std::string_view("SNEAK") : event;
  // closest of the game's own sounds: sand crunches like graupel, a step in water for a puddle
  const string_frm name(how, kind==WeatherGround::Graupel ? "_SAND" : "_WATER");
  if(Gothic::sfx().find(name)==nullptr)
    return false;
  if(kind==WeatherGround::Soaked) {
    // mud: the step on earth with a little water under it, there is no sound of its own
    owner.addSound(WorldSound::T_Regular, string_frm(how, "_", Material::materialName(mat)), position(), range, freeSlot, volume);
    owner.addSound(WorldSound::T_Regular, name, position(), range, freeSlot, 0.35f*volume);
    return true;
    }
  if(kind==WeatherGround::Puddle)
    volume *= 0.7f; // shallower than wading
  owner.addSound(WorldSound::T_Regular, name, position(), range, freeSlot, volume);
  return true;
  }

void Npc::emitSoundLanding() {
  emitWeatherStep("RUN", 2500, false, 1.4f);
  }

void Npc::emitSoundGround(std::string_view sound, float range, bool freeSlot) {
  if(emitWeatherStep(sound, range, freeSlot, 1.f))
    return;
  auto mat = mvAlgo.groundMaterial();
  string_frm buf(sound, "_", Material::materialName(mat));
  owner.addSound(WorldSound::T_Regular, buf, position(), range, freeSlot);
  }

void Npc::emitSoundSVM(std::string_view svm) {
  if(hnpc->voice==0)
    return;
  char frm [32]={};
  std::snprintf(frm,sizeof(frm),"%.*s",int(svm.size()),svm.data());

  char name[32]={};
  std::snprintf(name,sizeof(name),frm,int(hnpc->voice));
  emitSoundEffect(name,2500,true);
  }

void Npc::startEffect(Npc& to, const VisualFx& vfx) {
  Effect e(vfx,owner,*this,SpellFxKey::Cast);
  e.setOrigin(this);
  e.setActive(true);
  e.setTarget(&to);
  visual.startEffect(owner, std::move(e), 0, true);
  }

void Npc::stopEffect(const VisualFx& vfx) {
  std::erase(restoreEffects,vfx.scriptName);
  visual.stopEffect(vfx);
  }

void Npc::runEffect(Effect&& e) {
  visual.startEffect(owner, std::move(e), 0, true);
  }

bool Npc::isTargetableBySpell(TargetType t) const {
  if(bool(t&(TARGET_TYPE_ALL|TARGET_TYPE_NPCS)))
    return true;

  const Guild gil = Guild(trueGuild());

  const bool g2 = owner.version().game==2;
  const auto SEPERATOR_ORC = g2 ? GIL_SEPERATOR_ORC : GIL_G1_SEPERATOR_ORC;
  const auto G1_UNDEAD = (gil == GIL_G1_ZOMBIE || gil == GIL_G1_UNDEADORC || gil == GIL_G1_SKELETON);
  const auto G2_UNDEAD = (gil == GIL_GOBBO_SKELETON ||
    gil == GIL_SUMMONED_GOBBO_SKELETON || gil == GIL_SKELETON      ||
    gil == GIL_SUMMONED_SKELETON       || gil == GIL_SKELETON_MAGE ||
    gil == GIL_SHADOWBEAST_SKELETON    || gil == GIL_ZOMBIE);

  if(bool(t&TARGET_TYPE_HUMANS) && isHuman())
    return true;
  if(bool(t&TARGET_TYPE_ORCS) && gil>SEPERATOR_ORC)
    return true;
  if(bool(t&TARGET_TYPE_UNDEAD) && g2 && G2_UNDEAD)
    return true;
  if(bool(t&TARGET_TYPE_UNDEAD) && !g2 && G1_UNDEAD)
    return true;

  return false;
  }

void Npc::commitSpell() {
  auto active = invent.getItem(currentSpellCast);
  if(active==nullptr || !active->isSpellOrRune())
    return;

  const int32_t splId = active->spellId();
  const auto&   spl   = owner.script().spellDesc(splId);

  if(isPlayer() && !owner.script().isTeleportSpell(splId))
    Feedback::gameplay(Feedback::Effect::Cast);

  if(owner.version().game==2)
    owner.script().invokeSpell(*this,currentTarget,*active);

  if(active->isSpellShoot()) {
    const int lvl = (castLevel-CS_Emit_0)+1;
    DamageCalculator::Damage dmg={};
    for(size_t i=0; i<zenkit::DamageType::NUM; ++i)
      if((spl.damage_type&(1<<i))!=0) {
        dmg[i] = spl.damage_per_level*lvl;
        }

    auto& b = owner.shootSpell(*active, *this, currentTarget);
    b.setDamage(dmg);
    b.setOrigin(this);
    b.setTarget(nullptr);
    visual.setMagicWeaponKey(owner,SpellFxKey::Init);
    } else {
    // NOTE: use pfx_ppsIsLoopingChg ?
    const VisualFx* vfx = owner.script().spellVfx(splId);
    if(vfx!=nullptr) {
      auto e = Effect(*vfx,owner,Vec3(x,y,z),SpellFxKey::Cast);
      e.setOrigin(this);
      e.setTarget((currentTarget==nullptr) ? this : currentTarget);
      e.setSpellId(splId,owner);
      e.setActive(true);
      visual.startEffect(owner,std::move(e),0,true);
      }
    visual.setMagicWeaponKey(owner,SpellFxKey::Init);
    if(currentTarget!=nullptr) {
      currentTarget->lastHitSpell = splId;
      currentTarget->perceptionProcess(*this,nullptr,0,PERC_ASSESSMAGIC);
      }
    }

  // CoM: the scroll of the lock picking spell stays when the lock is not opened
  if(active->isSpell() && !owner.script().dmaSpellKeepsItem(splId)) {
    size_t cnt = active->count();
    invent.delItem(active->clsId(),1,*this);
    if(cnt<=1) {
      Item* spl = nullptr;
      for(uint8_t i=0;i<8;++i) {
        if(auto s = invent.currentSpell(i)) {
          spl = s;
          break;
          }
        }
      if(spl==nullptr) {
        if(spellInfo==0)
          aiPush(AiQueue::aiRemoveWeapon());
        } else {
        drawSpell(spl->spellId());
        }
      }
    }

  if(spellInfo!=0 && owner.script().isControlSpell(splId)) {
    if(currentTarget!=nullptr)
      owner.startControl(*this,*currentTarget);
    } else if(spellInfo>0 && transformSpl==nullptr && owner.script().isNpcInstance(size_t(spellInfo))) {
    transformSpl.reset(new TransformBack(*this));
    invent.updateView(*this);

    owner.script().initializeInstanceNpc(hnpc, size_t(spellInfo));
    spellInfo  = 0;
    hnpc->level = transformSpl->hnpc->level;
    }
  }

const Npc::Routine& Npc::currentRoutine(bool assertWp) const {
  // find routine for current time
  // if there is no such routine search counter clock-wise until one is found
  auto time = owner.time().timeInDay();
  for(auto& i:routines) {
    if(assertWp && i.point==nullptr)
      continue;
    if(i.end<i.start && (time<i.end || i.start<=time))
      return i;
    if(i.start<=time && time<i.end)
      return i;
    }

  const auto     day   = gtime(24,0).toInt();
  const Routine* rtn   = nullptr;
  int64_t        delta = std::numeric_limits<int64_t>::max();
  for(auto& i:routines) {
    if(assertWp && i.point==nullptr)
      continue;
    int64_t d = time.toInt() - i.end.toInt();
    if(d<0)
      d += day;
    // take the last one if multiple with same end time exist
    if(d<=delta) {
      rtn   = &i;
      delta = d;
      }
    }

  if(rtn!=nullptr)
    return *rtn;
  static Routine r;
  return r;
  }

const WayPoint* Npc::currentTaPoint() const {
  if(routines.empty())
    return owner.findPoint(hnpc->wp,false);
  return currentRoutine(true).point;
  }

gtime Npc::endTime(const Npc::Routine &r) const {
  auto wtime = owner.time();
  auto time  = wtime.timeInDay();

  //NOTE: should we consider time extension for invalid routine sequences?
  if(r.end<r.start) {
    if(time<r.end)
      return gtime(wtime.day(),r.end.hour(),r.end.minute());
    return gtime(wtime.day()+1,r.end.hour(),r.end.minute());
    }
  if(r.start<r.end) {
    if(r.end.hour()==0 || r.end<time)
      return gtime(wtime.day()+1,r.end.hour(),r.end.minute()); else
      return gtime(wtime.day(),r.end.hour(),r.end.minute());
    }
  if(r.start==r.end && r.end.toInt()==0) {
    // for example Rtn_Start_1081 in NTR is filled with zeros
    return gtime(wtime.day()+1,r.end.hour(),r.end.minute());
    }
  // error - routine is not active now
  return wtime;
  }

BodyState Npc::bodyState() const {
  if(isDead())
    return BS_DEAD;
  if(isUnconscious())
    return BS_UNCONSCIOUS;
  if(isFalling())
    return BS_FALL;

  uint32_t s = visual.pose().bodyState();
  if(auto i = interactive())
    s = i->stateMask();
  if(owner.isControlling(*this))
    s = BS_CONTROLLING;
  if(owner.isControlled(*this))
    s |= BS_MOD_CONTROLLED;
  return BodyState(s);
  }

BodyState Npc::bodyStateMasked() const {
  BodyState bs = bodyState();
  return BodyState(bs & (BS_MAX | BS_FLAG_MASK));
  }

bool Npc::hasState(BodyState s) const {
  if((s==BS_CONTROLLING && owner.isControlling(*this)) || (s==BS_MOD_CONTROLLED && owner.isControlled(*this)))
    return true;
  if(visual.pose().hasState(s))
    return true;
  if(auto i = interactive())
    return s==i->stateMask();
  return false;
  }

bool Npc::hasStateFlag(BodyState flg) const {
  if((flg & BS_MOD_CONTROLLED)!=0 && owner.isControlled(*this))
    return true;
  if(visual.pose().hasStateFlag(flg))
    return true;
  if(auto i = interactive())
    return flg==(i->stateMask() & (BS_FLAG_MASK|BS_MOD_MASK));
  return false;
  }

void Npc::setToFightMode(const size_t item) {
  if(invent.itemCount(item)==0)
    addItem(item,1);

  invent.equip(item,*this,true);
  invent.switchActiveWeapon(*this,1);

  auto w = invent.currentMeleeWeapon();
  if(w==nullptr || w->clsId()!=item)
    return;

  auto weaponSt = WeaponState::W1H;
  if(w->is2H()) {
    weaponSt = WeaponState::W2H;
    } else {
    weaponSt = WeaponState::W1H;
    }

  if(visual.setToFightMode(weaponSt))
    updateWeaponSkeleton();

  auto& weapon = *currentMeleeWeapon();
  auto  st     = weapon.is2H() ? WeaponState::W2H : WeaponState::W1H;
  hnpc->weapon  = (st==WeaponState::W1H ? 3:4);
  }

void Npc::setToFistMode() {
  auto weaponSt=weaponState();
  if(weaponSt==WeaponState::Fist)
    return;
  invent.switchActiveWeaponFist();
  if(visual.setToFightMode(WeaponState::Fist))
    updateWeaponSkeleton();
  hnpc->weapon  = 1;
  }

void Npc::aiPush(AiQueue::AiAction&& a) {
  if(a.act==AI_OutputSvmOverlay) {
    aiQueueOverlay.pushBack(std::move(a));
    }
  else {
    walkOverride.reset();
    aiQueue.pushBack(std::move(a));
    }
  }

void Npc::resumeAiRoutine() {
  clearState(false);
  auto& r = currentRoutine();
  if(r.callback.isValid()) {
    auto t = endTime(r);
    startState(r.callback,r.wayPointName(),t,false);
    }
  }

Item* Npc::addItem(const size_t item, size_t count) {
  Item* ret = invent.addItem(item,count,owner);
  notifyItemTaken(ret);
  return ret;
  }

Item* Npc::addItem(std::unique_ptr<Item>&& i) {
  Item* ret = invent.addItem(std::move(i));
  notifyItemTaken(ret);
  return ret;
  }

/// Ikarus and LeGo mods hook oCNpcInventory::Insert, the quests of such mods wait for the items that the player takes
void Npc::notifyItemTaken(Item* it) {
  if(it!=nullptr && isPlayer())
    owner.script().dmaItemTaken(*this,*it);
  }

Item* Npc::takeItem(Item& item, bool animate) {
  if(interactive()!=nullptr)
    return nullptr;
  if(item.isTorchBurn() && (isUsingTorch() || weaponState()!=WeaponState::NoWeapon))
    return nullptr;

  auto state = bodyStateMasked();
  // The hero takes items while walking or running, without stopping for the animation
  const bool onTheMove = isPlayer() && (state==BS_WALK || state==BS_RUN || state==BS_SPRINT);
  if(state!=BS_STAND && state!=BS_SNEAK && state!=BS_SWIM && state!=BS_DIVE && !onTheMove) {
    return nullptr;
    }

  const Animation::Sequence* sq = nullptr;
  // Optional for the hero: take items instantly, without bending down and waiting for the animation.
  const bool instant = onTheMove || (isPlayer() && Gothic::settingsGetI("GAME","skipPickupAnimation")!=0);
  const bool waterPickup = isDive() && owner.script().dmaUnderwaterPickup();
  if(animate && !instant) {
    if(waterPickup) {
      // CoM's diving hook uses this animation instead of the ground pickup.
      sq = playAnimByName("T_WATERTAKEITEM",BS_DIVE);
      if(sq==nullptr)
        Log::e("Npc: no T_WATERTAKEITEM animation, nothing is picked up under water");
      } else {
      const auto dpos = item.midPosition()-centerPosition();
      sq = setAnimAngGet(Npc::Anim::ItmGet,Pose::calcAniCombVert(dpos));
      }
    if(sq==nullptr)
      return nullptr;
    }

  std::unique_ptr<Item> ptr = owner.takeItem(item);
  if(ptr!=nullptr && ptr->isTorchBurn()) {
   if(!toggleTorch())
     return nullptr;
    size_t torchId = owner.script().findSymbolIndex("ItLsTorch");
    if(torchId!=size_t(-1))
      return nullptr;
    ptr.reset(new Item(owner,torchId,Item::T_Inventory));
    }

  auto it = ptr.get();
  if(it==nullptr)
    return nullptr;

  it = addItem(std::move(ptr));
  if(isPlayer() && it!=nullptr)
    owner.sendPassivePerc(*this,*this,*it,PERC_ASSESSTHEFT);

  if(sq!=nullptr)
    implAniWait(uint64_t(sq->totalTime()));
  if(it!=nullptr && animate && waterPickup && isPlayer()) {
    auto* received = owner.script().getVm().find_symbol_by_name("PRINT_ADDON_ERHALTEN");
    if(received!=nullptr && received->type()==zenkit::DaedalusDataType::STRING)
      Gothic::inst().onPrint(std::string(it->displayName())+received->get_string());
    }
  return it;
  }

void Npc::onWldItemRemoved(const Item& itm) {
  aiQueue.onWldItemRemoved(itm);
  aiQueueOverlay.onWldItemRemoved(itm);
  }

void Npc::addItem(size_t id, Interactive &chest, size_t count) {
  Inventory::transfer(invent,chest.inventory(),nullptr,id,count,owner);
  notifyItemTaken(invent.getItem(id));
  }

void Npc::addItem(size_t id, Npc &from, size_t count) {
  Inventory::transfer(invent,from.invent,&from,id,count,owner);
  notifyItemTaken(invent.getItem(id));
  }

void Npc::moveItem(size_t id, Interactive &to, size_t count) {
  Inventory::transfer(to.inventory(),invent,this,id,count,owner);
  }

void Npc::sellItem(size_t id, Npc &to, size_t count) {
  if(id==owner.script().goldId()->index())
    return;
  // mods of Ikarus and LeGo (CoM) do not let the player sell the important items
  if(isPlayer()) {
    if(auto* itm = invent.getItem(id))
      if(owner.script().dmaSellItem(*this,*itm))
        return;
    }
  int32_t price = invent.sellPriceOf(id);
  Inventory::transfer(to.invent,invent,this,id,count,owner);
  invent.addItem(owner.script().goldId()->index(),size_t(price)*count,owner);
  }

void Npc::buyItem(size_t id, Npc &from, size_t count) {
  if(id==owner.script().goldId()->index())
    return;

  int32_t price = from.invent.priceOf(id);
  if(price>0 && size_t(price)*count>invent.goldCount()) {
    count = invent.goldCount()/size_t(price);
    }
  if(count==0) {
    owner.script().printCannotBuyError(*this);
    return;
    }

  Inventory::transfer(invent,from.invent,nullptr,id,count,owner);
  notifyItemTaken(invent.getItem(id));
  if(price>=0)
    invent.delItem(owner.script().goldId()->index(),size_t( price)*count,*this); else
    invent.addItem(owner.script().goldId()->index(),size_t(-price)*count,owner);
  }

void Npc::openPurse() {
  purse.visit(owner.script().chapter(),invent.waresValue());
  }

bool Npc::barter(Npc& trader, const Barter& offer, bool limited) {
  // coins of the trader the hero asks for are not there to pay change with
  const auto till = limited ? std::max<int64_t>(0,trader.purseValue()-int64_t(offer.currency(Barter::Take)))
                            : Barter::NoLimit;
  const auto r    = offer.result(till);
  const auto gold = owner.script().goldId()->index();
  if(!r.ok() || offer.empty())
    return false;

  for(auto& i:offer.lines(Barter::Give))
    if(!i.currency)
      Inventory::transfer(trader.invent,invent,this,i.cls,i.count,owner);
  // currency the hero pays is gone, as with every purchase, or goes into the trader's till
  if(r.pay>0) {
    invent.delItem(gold,r.pay,*this);
    if(limited)
      trader.purse.receive(int64_t(r.pay));
    }

  for(auto& i:offer.lines(Barter::Take)) {
    Inventory::transfer(invent,trader.invent,nullptr,i.cls,i.count,owner);
    notifyItemTaken(invent.getItem(i.cls));
    }
  // and the trader's change comes as with every sale, or out of his till and then out of his coins
  if(r.change>0) {
    if(limited) {
      const int64_t coins = trader.purse.pay(r.change);
      if(coins>0)
        trader.invent.delItem(gold,size_t(coins),trader);
      }
    invent.addItem(gold,size_t(r.change),owner);
    }
  return true;
  }

void Npc::dropItem(size_t id, size_t count) {
  if(id==size_t(-1))
    return;
  size_t cnt = invent.itemCount(id);
  if(count>cnt)
    count = cnt;
  if(count<1)
    return;

  // mods of Ikarus and LeGo (CoM) keep the important items
  if(isPlayer()) {
    if(auto* itm = invent.getItem(id))
      if(owner.script().dmaDropVob(*this,*itm))
        return;
    }

  auto sk = visual.visualSkeleton();
  if(sk==nullptr)
    return;

  size_t rightHand = sk->findNode("ZS_RIGHTHAND");
  if(rightHand==size_t(-1))
    return;

  if(!setAnim(Anim::ItmDrop))
    return;

  auto mat = visual.transform();
  if(rightHand<visual.pose().boneCount())
    mat = visual.pose().bone(rightHand);

  auto it = owner.addItemDyn(id,mat,hnpc->symbol_index());
  it->setCount(count);
  invent.delItem(id,count,*this);
  if(isPlayer())
    owner.script().dmaItemDropped(*this,*it);
  }

void Npc::clearInventory() {
  invent.clear(owner.script(),*this);
  }

Item* Npc::itemInSlot(std::string_view slot) {
  if(auto* it = invent.itemInSlot(slot))
    return it;
  std::string name(slot);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  const auto mode = visual.fightMode();
  const bool meleeDrawn = mode==WeaponState::W1H || mode==WeaponState::W2H;
  const bool rangedDrawn = mode==WeaponState::Bow || mode==WeaponState::CBow;
  auto* melee = invent.currentMeleeWeapon();
  auto* ranged = invent.currentRangedWeapon();
  if(name=="ZS_RIGHTHAND") {
    if(meleeDrawn)
      return melee;
    if(mode==WeaponState::CBow)
      return ranged;
    } else if(name=="ZS_LEFTHAND") {
    if(mode==WeaponState::Bow)
      return ranged;
    } else if(name=="ZS_SWORD" || name=="ZS_LONGSWORD") {
    if(!meleeDrawn && melee!=nullptr && name==(melee->is2H() ? "ZS_LONGSWORD" : "ZS_SWORD"))
      return melee;
    } else if(name=="ZS_BOW" || name=="ZS_CROSSBOW") {
    if(!rangedDrawn && ranged!=nullptr && name==(ranged->isCrossbow() ? "ZS_CROSSBOW" : "ZS_BOW"))
      return ranged;
    } else if(name=="ZS_LEFTARM" || name=="ZS_SHIELD") {
    if(name==(mode==WeaponState::W1H ? "ZS_LEFTARM" : "ZS_SHIELD"))
      return invent.currentShield();
    }
  return nullptr;
  }

bool Npc::dropFromSlot(std::string_view slot) {
  std::string name(slot);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  if(name=="ZS_LEFTHAND" && isUsingTorch()) {
    dropTorch();
    return !isUsingTorch();
    }
  auto* it = itemInSlot(name);
  auto* sk = visual.visualSkeleton();
  if(it==nullptr || sk==nullptr || it->count()==0)
    return false;
  const auto bone = sk->findNode(name);
  if(bone==size_t(-1))
    return false;
  if(isPlayer() && owner.script().dmaDropVob(*this,*it))
    return false;
  const auto cls = it->clsId();
  auto mat = visual.transform();
  if(bone<visual.pose().boneCount())
    mat = visual.pose().bone(bone);
  auto* dropped = owner.addItemDyn(cls,mat,hnpc->symbol_index());
  if(dropped==nullptr)
    return false;
  dropped->setCount(1);
  invent.clearSlot(*this,name,false);
  invent.unequip(cls,*this);
  invent.delItem(cls,1,*this);
  return true;
  }

bool Npc::isSpellActive(int32_t spell) const {
  return visual.isSpellActive(spell,owner.tickCount());
  }

Item* Npc::currentArmor() {
  return invent.currentArmor();
  }

Item* Npc::currentMeleeWeapon() {
  return invent.currentMeleeWeapon();
  }

Item* Npc::currentRangedWeapon() {
  return invent.currentRangedWeapon();
  }

Item* Npc::currentShield() {
  return invent.currentShield();
  }

Vec3 Npc::mapWeaponBone() const {
  return visual.mapWeaponBone();
  }

Vec3 Npc::mapHeadBone() const {
  return visual.mapHeadBone();
  }

Vec3 Npc::mapBone(std::string_view bone) const {
  if(auto sk = visual.visualSkeleton()) {
    size_t id = sk->findNode(bone);
    if(id!=size_t(-1))
      return visual.mapBone(id);
    }

  Vec3 ret = {};
  ret.y = physic.centerY()-y;
  return ret+position();
  }

bool Npc::turnTo(float dx, float dz, bool noAnim, uint64_t dt) {
  return implTurnTo(dx,dz,noAnim?AnimationSolver::TurnType::None:AnimationSolver::TurnType::Std,dt);
  }

bool Npc::rotateTo(float dx, float dz, float step, AnimationSolver::TurnType anim, uint64_t dt) {
  //step *= (float(dt)/1000.f)*60.f/100.f;
  step *= (float(dt)/1000.f);

  if(dx==0.f && dz==0.f) {
    setAnimRotate(0);
    return false;
    }

  if(!isRotationAllowed())
    return false;

  float a  = angleDir(dx,dz);
  float da = a-angle;

  if(anim == AnimationSolver::TurnType::None || std::cos(double(da)*M_PI/180.0)>0) {
    if(float(std::abs(int(da)%360))<=(step*2.f)) {
      setAnimRotate(0);
      setDirection(a);
      return false;
      }
    } else {
    visual.stopWalkAnim(*this);
    }

  const auto sgn = std::sin(double(da)*M_PI/180.0);
  if(sgn==0) {
    setAnimRotate(0);
    } else {
    const int rot = (sgn<0) ? +1 : -1;
    switch(anim) {
      case AnimationSolver::TurnType::Std:
        setAnimRotate(rot);
        break;
      case AnimationSolver::TurnType::None:
        setAnimRotate(0);
        break;
      case AnimationSolver::TurnType::Whirl:
        visual.setAnimWhirl(*this, rot);
        break;
      }
    setDirection(angle - float(rot)*step);
    }
  return true;
  }

bool Npc::isRotationAllowed() const {
  auto bs  = bodyStateMasked();
  bool air = (!isPlayer() && isInAir()) || isFallingDeep();
  return currentInteract==nullptr && !isFinishingMove() && bs!=BS_CLIMB && bs!=BS_LIE && !air;
  }

bool Npc::checkGoToNpcdistance(const Npc &other) {
  return fghAlgo.isInAttackRange(*this,other,owner.script());
  }

size_t Npc::itemCount(size_t id) const {
  return invent.itemCount(id);
  }

Item* Npc::activeWeapon() {
  return invent.activeWeapon();
  }

Item *Npc::getItem(size_t id) {
  return invent.getItem(id);
  }

void Npc::delItem(size_t item, uint32_t amount) {
  invent.delItem(item,amount,*this);
  }

void Npc::useItem(size_t item) {
  useItem(item,Item::NSLOT,false);
  }

void Npc::useItem(size_t item, uint8_t slotHint, bool force) {
  invent.use(item,*this,slotHint,force);
  }

void Npc::equipItem(size_t item) {
  auto* it = invent.getItem(item);
  if(it==nullptr)
    return;
  // Equip is idempotent. Inventory::use toggles equipment, including torches.
  if((uint32_t(it->itemFlag()) & ITM_TORCH)!=0) {
    setTorch(true);
    return;
    }
  invent.equip(item,*this,true);
  }

void Npc::setCurrentItem(size_t item) {
  invent.setCurrentItem(item);
  }

void Npc::equipBestWeapon(ItmFlags category) {
  if(category==ITM_CAT_NF)
    invent.equipBestMeleeWeapon(*this);
  else if(category==ITM_CAT_FF)
    invent.equipBestRangedWeapon(*this);
  }

void Npc::unequipItem(size_t item) {
  invent.unequip(item,*this);
  }

bool Npc::canSwitchWeapon() const {
  if(isUnconscious())
    return false;
  auto bs = bodyStateMasked();
  if(bs==BS_STAND || bs==BS_WALK || bs==BS_RUN || bs==BS_SNEAK || bs==BS_NONE)
    return true;
  return false;
  // return !(mvAlgo.isFalling() || mvAlgo.isInAir() || mvAlgo.isSlide() || mvAlgo.isSwim());
  }

bool Npc::closeWeapon(bool noAnim) {
  auto weaponSt=weaponState();
  if(weaponSt==WeaponState::NoWeapon)
    return true;
  if(!noAnim && !visual.startAnim(*this,WeaponState::NoWeapon)) {
    // Monsters have no animation to put their fists away (Zombie.mds): AI_RemoveWeapon waited for it for ever, and with
    // it everything after ZS_Attack_End, the return to the routine as well. The same for a character of a human guild
    // whose model has none
    if(!isMonster() && visual.hasAnim(WeaponState::NoWeapon))
      return false;
    noAnim = true;
    }
  visual.setAnimRotate(*this,0);
  if(isPlayer())
    setTarget(nullptr);
  invent.switchActiveWeapon(*this,Item::NSLOT);
  invent.putAmmunition(*this,0,"");
  if(noAnim) {
    visual.setToFightMode(WeaponState::NoWeapon);
    updateWeaponSkeleton();
    }
  hnpc->weapon      = 0;
  // clear spell-cast state
  castLevel        = CS_NoCast;
  currentSpellCast = size_t(-1);
  castNextTime     = 0;
  if(isPlayer())
    owner.sendPassivePerc(*this,*this,PERC_ASSESSREMOVEWEAPON);
  return true;
  }

// A model without the animation to draw a weapon gets it without one: AI_DrawWeapon and AI_ReadySpell would wait for
// ever for what cannot come (a character with a weapon or a spell on the model of a monster)
bool Npc::startWeaponAnim(WeaponState st) {
  if(visual.startAnim(*this,st))
    return true;
  if(visual.hasAnim(st))
    return false;
  if(visual.setToFightMode(st))
    updateWeaponSkeleton();
  return true;
  }

bool Npc::drawWeaponFist() {
  if(!canSwitchWeapon())
    return false;
  auto weaponSt=weaponState();
  if(weaponSt==WeaponState::Fist)
    return true;
  if(weaponSt!=WeaponState::NoWeapon) {
    closeWeapon(false);
    return false;
    }

  if(mageCastFirst())
    return false;

  if(isMonster()) {
    if(!visual.startAnim(*this,WeaponState::Fist))
      visual.setToFightMode(WeaponState::Fist);
    } else {
    if(!visual.startAnim(*this,WeaponState::Fist))
      return false;
    }

  invent.switchActiveWeaponFist();
  hnpc->weapon = 1;
  return true;
  }

bool Npc::drawWeaponMelee() {
  if(!canSwitchWeapon())
    return false;
  auto weaponSt=weaponState();
  if(weaponSt==WeaponState::Fist || weaponSt==WeaponState::W1H || weaponSt==WeaponState::W2H)
    return true;
  if(invent.currentMeleeWeapon()==nullptr)
    return drawWeaponFist();
  if(weaponSt!=WeaponState::NoWeapon) {
    closeWeapon(false);
    return false;
    }

  if(mageCastFirst())
    return false;

  if(!setInteraction(nullptr,true))
    return false;

  auto& weapon = *invent.currentMeleeWeapon();
  auto  st     = weapon.is2H() ? WeaponState::W2H : WeaponState::W1H;
  if(!startWeaponAnim(st))
    return false;

  invent.switchActiveWeapon(*this,1);
  hnpc->weapon = (st==WeaponState::W1H ? 3:4);
  return true;
  }

bool Npc::drawWeaponBow() {
  if(!canSwitchWeapon())
    return false;
  auto weaponSt=weaponState();
  if(weaponSt==WeaponState::Bow || weaponSt==WeaponState::CBow || invent.currentRangedWeapon()==nullptr)
    return true;
  if(weaponSt!=WeaponState::NoWeapon) {
    closeWeapon(false);
    return false;
    }

  if(!setInteraction(nullptr,true))
    return false;

  auto& weapon = *invent.currentRangedWeapon();
  auto  st     = weapon.isCrossbow() ? WeaponState::CBow : WeaponState::Bow;
  if(!startWeaponAnim(st))
    return false;
  invent.switchActiveWeapon(*this,2);
  hnpc->weapon = (st==WeaponState::Bow ? 5:6);
  return true;
  }

bool Npc::drawMage(uint8_t slot) {
  if(!canSwitchWeapon())
    return false;
  Item* it = invent.currentSpell(uint8_t(slot-3));
  if(it==nullptr) {
    closeWeapon(false);
    return true;
    }
  return drawSpell(it->spellId());
  }

bool Npc::drawSpell(int32_t spell) {
  if(mvAlgo.isFalling() || mvAlgo.isSwim() || bodyStateMasked()==BS_CASTING)
    return false;
  auto weaponSt=weaponState();
  if(weaponSt!=WeaponState::NoWeapon && weaponSt!=WeaponState::Mage) {
    closeWeapon(false);
    return false;
    }

  if(!setInteraction(nullptr,true))
    return false;

  if(!startWeaponAnim(WeaponState::Mage))
    return false;

  invent.switchActiveSpell(spell,*this);
  hnpc->weapon = 7;

  updateWeaponSkeleton();
  return true;
  }

WeaponState Npc::weaponState() const {
  return visual.fightMode();
  }

bool Npc::canFinish(Npc& oth) {
  auto ws = weaponState();
  if(ws!=WeaponState::W1H && ws!=WeaponState::W2H)
    return false;

  if(!oth.isUnconscious())
    return false;

  if(!fghAlgo.isInFinishRange(*this,oth,owner.script()))
    return false;
  return true;
  }

bool Npc::doAttack(Anim anim, BodyState bs) {
  auto weaponSt = weaponState();
  if(weaponSt==WeaponState::NoWeapon || weaponSt==WeaponState::Mage)
    return false;

  if(mvAlgo.isSwim())
    return false;

  if(bs==BS_PARADE && hasState(BS_PARADE))
    return false;

  const auto wlk = walkMode();
  visual.setAnimRotate(*this,0);
  if(auto sq = visual.continueCombo(*this,anim,bs,weaponSt,wlk)) {
    (void)sq;
    // implAniWait(uint64_t(sq->atkTotalTime(visual.comboLength())+1));
    return true;
    }
  return false;
  }

void Npc::fistShoot() {
  doAttack(Anim::Attack,BS_HIT);
  }

bool Npc::blockFist() {
  auto weaponSt=weaponState();
  if(weaponSt!=WeaponState::Fist)
    return false;
  visual.setAnimRotate(*this,0);
  return setAnim(Anim::AttackBlock);
  }

bool Npc::finishingMove() {
  if(currentTarget==nullptr || !canFinish(*currentTarget))
    return false;

  // mods of Ikarus and LeGo (CoM) hook the finishing move of the player
  if(isPlayer() && !isFinishingMove() && owner.script().dmaFinishingMove(*this,*currentTarget))
    return false;

  if(doAttack(Anim::AttackFinish,BS_HIT)) {
    currentTarget->lastHit = this;   // the killer: OTHER of ZS_DEAD (the experience of the player)
    if(owner.script().hasDma()) {
      // the mods of Ikarus and LeGo hook ChangeAttribute (CoM keeps its important characters alive, hit points stay 1)
      currentTarget->changeHitpoints(-currentTarget->hnpc->attribute[ATR_HITPOINTS]);
      if(currentTarget->hnpc->attribute[ATR_HITPOINTS]>0)
        return true;
      } else {
      currentTarget->hnpc->attribute[ATR_HITPOINTS] = 0;
      currentTarget->onNoHealth();
      }
    owner.sendPassivePerc(*this,*this,*currentTarget,PERC_ASSESSMURDER);
    return true;
    }
  return false;
  }

void Npc::swingSword() {
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return;
  doAttack(Anim::Attack,BS_HIT);
  }

bool Npc::swingSwordL() {
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return false;
  return doAttack(Anim::AttackL,BS_HIT);
  }

bool Npc::swingSwordR() {
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return false;
  return doAttack(Anim::AttackR,BS_HIT);
  }

uint64_t Npc::attackWait(int side, bool& inChain) {
  const auto anim = side<0 ? Anim::AttackL : (side>0 ? Anim::AttackR : Anim::Attack);
  return visual.attackWait(*this,anim,weaponState(),walkMode(),inChain);
  }

bool Npc::blockSword() {
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return false;
  return doAttack(Anim::AttackBlock,BS_PARADE);
  // return setAnimAngGet(Anim::AttackBlock,calcAniComb())!=nullptr;
  }

Npc::BeginCastResult Npc::beginCastSpell() {
  if(castLevel!=CS_NoCast)
    return BeginCastResult::BC_No;

  auto bs = bodyStateMasked();
  if(bs!=BS_STAND)
    return BeginCastResult::BC_No;

  auto active=invent.activeWeapon();
  if(active==nullptr)
    return BeginCastResult::BC_No;

  setAnimRotate(0);
  if(attribute(ATR_MANA)<=0) {
    setAnim(Anim::MagNoMana);
    return BeginCastResult::BC_NoMana;
    }

  // castLevel        = CS_Invest_0;
  owner.script().dmaSpellBegin(*this);
  currentSpellCast = active->clsId();
  castNextTime     = owner.tickCount();
  castFeedbackTime = 0;
  hnpc->aivar[88]  = 0; // HACK: clear AIV_SpellLevel
  manaInvested     = 0;

  const SpellCode code = SpellCode(owner.script().invokeMana(*this,currentTarget,manaInvested));
  switch(code) {
    case SPL_SENDSTOP:
    case SPL_DONTINVEST:
      setAnim(Anim::MagNoMana);
      castLevel        = CS_NoCast;
      currentSpellCast = size_t(-1);
      castNextTime     = 0;
      return BeginCastResult::BC_NoMana;
    case SPL_STATUS_CANINVEST_NO_MANADEC:
    case SPL_RECEIVEINVEST:
    case SPL_NEXTLEVEL: {
      ++manaInvested;
      auto ani = owner.script().spellCastAnim(*this,*active);
      if(!visual.startAnimSpell(*this,ani,true))
        Log::d("Couldn't start animation for spell '",currentSpellCast,"'");
      castLevel = CS_Invest_0;
      return BeginCastResult::BC_Invest;
      }
    case SPL_SENDCAST: {
      // A spell that is cast at once, but has no throw straight out of the stance in the animation set (fire ball
      // gesture: fire storm), goes through its cast animation; tickCast throws when that one lets go
      const auto ani = owner.script().spellCastAnim(*this,*active);
      if(!visual.hasAnim(string_frm("T_MAGRUN_2_",ani,"SHOOT")) && visual.hasAnim(string_frm("T_MAGRUN_2_",ani,"CAST")))
        visual.startAnimSpell(*this,ani,true);
      castLevel = CS_Cast_0;
      return BeginCastResult::BC_Cast;
      }
    default:
      Log::d("unexpected Spell_ProcessMana result: '",int(code),"' for spell '",currentSpellCast,"'");
      endCastSpell();
      return BeginCastResult::BC_No;
    }

  return BeginCastResult::BC_No;
  }

bool Npc::tickCast(uint64_t dt) {
  if(castLevel==CS_NoCast)
    return false;

  auto active = currentSpellCast!=size_t(-1) ? invent.getItem(currentSpellCast) : nullptr;

  if(currentSpellCast!=size_t(-1)) {
    if(active==nullptr || !active->isSpellOrRune() || isDown()) {
      // canot cast spell
      castLevel        = CS_NoCast;
      currentSpellCast = size_t(-1);
      castNextTime     = 0;
      return true;
      }

    if(!isPlayer() && currentTarget!=nullptr) {
      implTurnTo(*currentTarget,AnimationSolver::TurnType::None,dt);
      }
    }

  if(CS_Cast_0<=castLevel && castLevel<=CS_Cast_Last) {
    // cast anim
    if(active!=nullptr) {
      auto ani = owner.script().spellCastAnim(*this,*active);
      bool g2  = owner.version().game==2;
      if(g2 || visual.hasAnim(string_frm("T_MAGRUN_2_",ani,"CAST")))
        if(!visual.startAnimSpell(*this,ani,false))
          return true;
      }
    castLevel    = CastState(int(castLevel) + int(CS_Emit_0) - int(CS_Cast_0));
    castNextTime = 0;
    if(isPlayer() && active!=nullptr && owner.script().isTeleportSpell(active->spellId()))
      Feedback::spellCharge(1.f);
    return true;
    }

  if((CS_Emit_0<=castLevel && castLevel<=CS_Emit_Last) || castLevel==CS_Finalize) {
    // final commit
    if(!setAnim(Npc::Anim::Idle))
      return true;
    if(castLevel!=CS_Finalize)
      commitSpell();
    castLevel        = CS_NoCast;
    currentSpellCast = size_t(-1);
    castNextTime     = 0;
    spellInfo        = 0;
    return false;
    }

  if(active==nullptr)
    return false;

  if(bodyStateMasked()!=BS_CASTING)
    return true;

  if(isPlayer() && owner.script().isTeleportSpell(active->spellId())) {
    // This is a tactile ramp, not an estimate of the script's remaining cast time.
    // Finite pulses stop naturally when casting is interrupted or the game pauses.
    castFeedbackTime=std::min<uint64_t>(castFeedbackTime+dt,2000);
    Feedback::spellCharge(float(castFeedbackTime)/2000.f);
    }

  if(owner.tickCount()<castNextTime)
    return true;

  const SpellCode code = SpellCode(owner.script().invokeMana(*this,currentTarget,manaInvested));

  if(owner.version().game==1) {
    changeAttribute(ATR_MANA,-1);
    if(!isPlayer() && code!=SpellCode::SPL_SENDCAST)
      assert(attribute(ATR_MANA)>0);
    }

  if(!isPlayer() && aiExpectedInvest<=manaInvested) {
    endCastSpell();
    return true;
    }

  switch(code) {
    case SpellCode::SPL_NEXTLEVEL:
    case SpellCode::SPL_RECEIVEINVEST:
    case SpellCode::SPL_STATUS_CANINVEST_NO_MANADEC: {
      if(code==SPL_NEXTLEVEL) {
        int32_t castLvl = int(castLevel)-int(CS_Invest_0);
        if(castLvl<15)
          castLevel = CastState(castLevel+1);
        visual.setMagicWeaponKey(owner,SpellFxKey::Invest,castLvl+1);
        }
      auto& spl = owner.script().spellDesc(active->spellId());
      castNextTime += uint64_t(spl.time_per_mana);
      ++manaInvested;
      return true;
      }
    case SpellCode::SPL_DONTINVEST:
    case SpellCode::SPL_SENDCAST:
    case SpellCode::SPL_SENDSTOP: {
      if(code==SPL_DONTINVEST && isPlayer())
        return true;
      endCastSpell();
      return true;
      }
    default:
      Log::d("unexpected Spell_ProcessMana result: '",int(code),"' for spell '",currentSpellCast,"'");
      return false;
    }
  return true;
  }

void Npc::endCastSpell(bool playerCtrl) {
  if(castLevel<CS_Invest_0 || castLevel>CS_Invest_Last)
    return;
  int32_t castLvl = int(castLevel)-int(CS_Invest_0);
  if(!playerCtrl) {
    castLevel = CastState(castLvl+CS_Cast_0);
    return;
    }
  SpellCode code = SpellCode(owner.script().invokeManaRelease(*this,currentTarget,manaInvested));
  if(code==SpellCode::SPL_SENDCAST)
    castLevel = CastState(castLvl+CS_Cast_0); else
    castLevel = CS_Finalize;
  }

void Npc::setActiveSpellInfo(int32_t info) {
  spellInfo = info;
  }

int32_t Npc::activeSpellLevel() const {
  if(CS_Cast_0<=castLevel && castLevel<=CS_Cast_Last)
    return int(castLevel)-int(CS_Cast_0)+1;
  if(CS_Invest_0<=castLevel && castLevel<=CS_Invest_Last)
    return int(castLevel)-int(CS_Invest_0)+1;
  if(CS_Emit_0<=castLevel && castLevel<=CS_Emit_Last)
    return int(castLevel)-int(CS_Emit_0)+1;
  return 0;
  }

// The way of an arrow from `from` to a mark, raised by what it falls on the way there
static Tempest::Vec3 arcTo(const Tempest::Vec3& from, const Tempest::Vec3& mark) {
  Tempest::Vec3 dir = mark-from;
  const float   t   = std::sqrt(dir.x*dir.x+dir.z*dir.z)/DynamicWorld::bulletSpeed;
  dir.y += 0.5f*DynamicWorld::gravity*t*t;
  return dir;
  }

void Npc::tickAimPose() {
  const auto ws = weaponState();
  const auto bs = bodyStateMasked();
  // the arrow lies along -x of the hand that holds it, checked on the data of Gothic II only
  const auto* sk = visual.visualSkeleton();
  if(Gothic::inst().version().game!=2 || sk==nullptr || (ws!=WeaponState::Bow && ws!=WeaponState::CBow) ||
     (bs!=BS_AIMNEAR && bs!=BS_AIMFAR && bs!=BS_HIT)) {
    visual.pose().clearAim();
    return;
    }
  const size_t arrow = sk->findNode(ws==WeaponState::Bow ? "ZS_RIGHTHAND" : "ZS_LEFTHAND");
  if(arrow==size_t(-1)) {
    visual.pose().clearAim();
    return;
    }
  const auto from = visual.mapBone(arrow);

  Tempest::Vec3 dir;
  if(const auto aim = isPlayer() && owner.script().freeAim() ? owner.freeAimPoint() : std::nullopt) {
    // as in World::shootBullet, a point the bow has already reached is moved ahead
    const float ahead = Tempest::Vec3::dotProduct(aim->point-from, aim->forward);
    dir = aim->point + aim->forward*std::max(0.f,30.f-ahead) - from;
    }
  else if(currentTarget!=nullptr) {
    dir = arcTo(from,currentTarget->collosionCenter());
    }
  else if(bowMark!=nullptr) {
    dir = arcTo(from,bowMark->position());
    }
  else {
    const float a = rotationRad();
    dir = Tempest::Vec3(std::cos(a),0,std::sin(a));
    }
  visual.pose().setAim(visual.findAnim(ws==WeaponState::Bow ? "S_BOWAIM" : "S_CBOWAIM"), dir, arrow);
  }

bool Npc::aimBow(const Interactive* focus) {
  bowMark = focus;
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return false;
  auto bs = bodyStateMasked();
  if(bs!=BS_STAND && bs!=BS_AIMNEAR && bs!=BS_AIMFAR && bs!=BS_HIT) {
    setAnim(Anim::Idle);
    return false;
    }
  if(!setAnim(Anim::AimBow))
    return false;
  visual.setAnimRotate(*this,0);
  return true;
  }

bool Npc::shootBow(Interactive* focOverride) {
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return false;

  auto bs = bodyStateMasked();
  if(bs!=BS_STAND && bs!=BS_AIMNEAR && bs!=BS_AIMFAR && bs!=BS_HIT) {
    setAnim(Anim::Idle);
    return true;
    }

  const int32_t munition = active->handle().munition;
  if(!hasAmmunition())
    return false;

  if(!setAnim(Anim::Attack))
    return false;

  auto itm = invent.getItem(size_t(munition));
  if(itm==nullptr)
    return false;

  auto& b = owner.shootBullet(*itm,*this,currentTarget,focOverride);
  if(isPlayer())
    Feedback::gameplay(Feedback::Effect::Shoot);
  ++rangedProjectiles;

  invent.delItem(size_t(munition),1,*this);
  b.setOrigin(this);
  b.setDamage(DamageCalculator::rangeDamageValue(*this));
  auto rgn = currentRangedWeapon();
  if(Gothic::inst().version().game==1) {
    b.setHitChance(float(hnpc->attribute[ATR_DEXTERITY])/100.f);
    if(rgn!=nullptr && rgn->isCrossbow())
      b.setCritChance(float(talentsVl[TALENT_CROSSBOW])/100.f); else
      b.setCritChance(float(talentsVl[TALENT_BOW]     )/100.f);
    }
  else {
    if(rgn!=nullptr && rgn->isCrossbow())
      b.setHitChance(float(hnpc->hitchance[TALENT_CROSSBOW])/100.f); else
      b.setHitChance(float(hnpc->hitchance[TALENT_BOW]     )/100.f);
    }
  if(b.isAimed()) {
    // the configuration of the mod sets the damage of the arrow, without dexterity; one damage type only
    auto        dmg   = DamageCalculator::rangeDamageValue(*this);
    const auto* wpn   = invent.activeWeapon();
    int         types = 0, type = 0;
    for(int i=0; wpn!=nullptr && i<int(zenkit::DamageType::NUM); ++i)
      if(wpn->handle().damage[i]!=0) {
        ++types;
        type = i;
        }
    if(const auto aim = types==1 ? owner.freeAimPoint() : std::nullopt) {
      const int base = wpn->handle().damage[type];
      dmg[size_t(type)] += owner.script().dmaFreeAimBaseDamage(*this, base, type, (aim->point-centerPosition()).length()) - base;
      b.setDamage(dmg);
      }
    owner.script().dmaFreeAimReload();
    }
  return true;
  }

bool Npc::hasAmmunition() const {
  auto active=invent.activeWeapon();
  if(active==nullptr)
    return false;
  const int32_t munition = active->handle().munition;
  if(munition<0 || invent.itemCount(size_t(munition))<=0)
    return false;
  return true;
  }

bool Npc::isEnemy(const Npc &other) const {
  return owner.script().personAttitude(*this,other)==ATT_HOSTILE;
  }

bool Npc::isDead() const {
  return owner.script().isDead(*this);
  }

bool Npc::isAtDeadPoint() const {
  // A world without TOT has no dead point, only a stand-in
  if(isPlayer() || isDead() || !owner.hasDeadPoint())
    return false;
  return qDistTo(owner.deadPoint().position())<300.f*300.f;
  }

bool Npc::isParked() const {
  if(isAtDeadPoint())
    return true;
  // several of them push each other away from the point; a routine that keeps one there tells it too
  return !isPlayer() && owner.hasDeadPoint() && currentTaPoint()==&owner.deadPoint() &&
         qDistTo(owner.deadPoint().position())<1000.f*1000.f;
  }

bool Npc::isLie() const {
  return bodyStateMasked()==BS_LIE;
  }

bool Npc::isUnconscious() const {
  return owner.script().isUnconscious(*this);
  }

bool Npc::isDown() const {
  return isUnconscious() || isDead();
  }

bool Npc::isAttack() const {
  return owner.script().isAttack(*this);
  }

bool Npc::isTalk() const {
  return owner.script().isTalk(*this);
  }

bool Npc::isAttackAnim() const {
  return visual.pose().isAttackAnim();
  }

bool Npc::isPrehit() const {
  return visual.pose().isPrehit(owner.tickCount());
  }

bool Npc::isImmortal() const {
  return hnpc->flags & zenkit::NpcFlag::IMMORTAL;
  }

void Npc::setPerceptionTime(uint64_t time) {
  perceptionTime = time;
  }

uint64_t Npc::perceptionTimeClampt() const {
  return std::max<uint64_t>(perceptionTime, 1);
  }

void Npc::setPerceptionEnable(PercType t, size_t fn) {
  if(t>0 && t<PERC_Count)
    perception[t].func = fn;
  }

void Npc::setPerceptionDisable(PercType t) {
  if(t>0 && t<PERC_Count)
    perception[t].func = ScriptFn();
  }

void Npc::startDialog(Npc& pl) {
  if(pl.isDown() || pl.isInAir() || isPlayer() || isAtDeadPoint())
    return;
  if(!perceptionProcess(pl,nullptr,0,PERC_ASSESSTALK))
    return;
  setOther(&pl);
  // The script has taken the talk: it starts now, not after the line he preaches or says to another. B_AssessTalk drops
  // the queue itself, but not the line already running, and the queue waits for that. A refusal is left as it is
  if(aiQueue.hasStartState(owner.script().talkState()))
    breakOffSpeech();
  }

void Npc::breakOffSpeech() {
  waitTime = 0;
  if(owner.tickCount()>=aiOutputBarrier)
    return;
  outputSound.stop();
  visual.stopDlgAnim(*this);
  aiOutputBarrier = 0;
  outWaitTime     = 0;
  }

bool Npc::perceptionProcess(Npc &pl) {
  if(owner.isControlling(*this))
    return false;
  static bool dbg = false;
  static int  kId = -1;
  if(dbg && hnpc->id!=kId)
    return false;

  if(isPlayer())
    return true;

  bool ret=false;
  if(processPolicy()!=NpcProcessPolicy::AiNormal) {
    perceptionNextTime = owner.tickCount()+perceptionTimeClampt();
    return ret;
    }

  const float quadDist = pl.qDistTo(*this);
  // the dark hides only from who means harm: a friend still greets and calls, dialogs start as ever
  if(hasPerc(PERC_ASSESSPLAYER) && (isEnemy(pl) ? canDetectNpc(pl,false) : canSenseNpc(pl,false))!=SensesBit::SENSE_NONE) {
    if(perceptionProcess(pl,nullptr,quadDist,PERC_ASSESSPLAYER)) {
      ret = true;
      }
    }

  Npc* enem=hasPerc(PERC_ASSESSENEMY) ? updateNearestEnemy() : nullptr;
  if(enem!=nullptr){
    float dist=qDistTo(*enem);
    if(perceptionProcess(*enem,nullptr,dist,PERC_ASSESSENEMY)){
      ret          = true;
      } else {
      nearestEnemy = nullptr;
      }
    }

  Npc* body=hasPerc(PERC_ASSESSBODY) ? updateNearestBody() : nullptr;
  if(body!=nullptr){
    float dist=qDistTo(*body);
    if(perceptionProcess(*body,nullptr,dist,PERC_ASSESSBODY)) {
      ret = true;
      }
    }

  // if(aiQueue.size()==0) // NOTE: Gothic1 fights
  perceptionNextTime = owner.tickCount()+perceptionTimeClampt();
  return ret;
  }

bool Npc::perceptionProcess(Npc &pl, Npc* victim, float quadDist, PercType perc) {
  if(owner.isControlling(*this) && perc!=PERC_ASSESSDAMAGE && perc!=PERC_ASSESSMAGIC)
    return false;
  if(!aiState.started && aiState.funcIni.isValid()) {
    // avoid ugly soft-lock (ZS_MM_Attack <-> B_MM_AssessWarn) for the orks near ramp
    return false;
    }

  float r = float(world().script().percRanges().at(perc, hnpc->senses_range));
  r = r*r;

  if(quadDist>r)
    return false;

  if(hasPerc(perc)) {
    owner.script().invokeState(this,&pl,victim,perception[perc].func);
    return true;
    }
  if(perc==PERC_ASSESSMAGIC && isPlayer()) {
    auto defaultFn = owner.script().playerPercAssessMagic();
    if(defaultFn.isValid())
      owner.script().invokeState(this,&pl,victim,defaultFn);
    return true;
    }
  return false;
  }

bool Npc::hasPerc(PercType perc) const {
  return perception[perc].func.isValid();
  }

uint64_t Npc::percNextTime() const {
  return perceptionNextTime;
  }

bool Npc::setInteraction(Interactive *id, bool quick) {
  if(currentInteract==id)
    return true;

  if(currentInteract!=nullptr) {
    return currentInteract->detach(*this,quick);
    }

  if(id==nullptr)
    return (currentInteract==nullptr);

  if(id->attach(*this)) {
    currentInteract = id;
    attachToPoint(nullptr); //NOTE: Fajeth campfire
    if(!quick) {
      visual.stopAnim(*this,"");
      setAnimRotate(0);
      }
    return true;
    }

  return false;
  }

void Npc::quitInteraction() {
  if(currentInteract==nullptr)
    return;
  if(invTorch)
    processDefInvTorch();
  setDirectionY(0);
  currentInteract=nullptr;
  }

void Npc::processDefInvTorch() {
  if(invTorch || isUsingTorch()) {
    visual.setTorch(invTorch,owner);
    invTorch = !invTorch;
    }
  }

void Npc::setDetectedMob(Interactive* id) {
  moveMob         = id;
  moveMobCacheKey = position();
  }

Interactive* Npc::detectedMob() const {
  if(currentInteract!=nullptr)
    return currentInteract;
  if((moveMobCacheKey-position()).quadLength()<10.f*10.f)
    return moveMob;
  return nullptr;
  }

bool Npc::isInState(ScriptFn stateFn) const {
  return aiState.funcIni==stateFn;
  }

bool Npc::isInStateOrQueued(ScriptFn stateFn) const {
  return isInState(stateFn) || aiQueue.hasStartState(stateFn);
  }

bool Npc::isInRoutine(ScriptFn stateFn) const {
  auto& rout = currentRoutine();
  return rout.callback==stateFn && aiState.funcIni==stateFn;
  }

bool Npc::wasInState(ScriptFn stateFn) const {
  return aiPrevState==stateFn;
  }

uint64_t Npc::stateTime() const {
  return owner.tickCount()-aiState.sTime;
  }

void Npc::setStateTime(int64_t time) {
  aiState.sTime = owner.tickCount()-uint64_t(time);
  }

void Npc::addRoutine(gtime s, gtime e, uint32_t callback, std::string_view point) {
  auto wp = world().findPoint(point,false);

  Routine r;
  r.start    = s;
  r.end      = e;
  r.callback = callback;
  r.point    = wp;
  if(wp==nullptr)
    r.fallbackName = point;
  routines.push_back(r);

  std::stable_sort(routines.begin(), routines.end(), [](const Routine& l, const Npc::Routine& r) {
    return l.start < r.start;
    });
  }

void Npc::excRoutine(size_t callback) {
  routines.clear();
  owner.script().invokeState(this,currentOther,currentVictim,callback);
  // The way point of the new routine is known at once, not only when its state starts: after a talk in a room ZS_ObservePlayer comes first,
  // and a guide who measures the way to self.wp there would think he has arrived (the bloody Tobi of Velaya, still beside his bed)
  if(!isPlayer()) {
    auto& r = currentRoutine();
    if(r.callback.isValid() && !r.wayPointName().empty())
      hnpc->wp = r.wayPointName();
    }
  // (not from a function of the state that is ended here: a state that changes the routine of its own character would end itself, Lokvar's
  // ZS_RAMHASLEEP of SQ121 in Archolos checks right after the change that he still sleeps)
  if(!isPlayer() && !inOwnState && !isTalk() && !isDown() && currentTarget==nullptr && owner.script().hasDma() && aiState.funcIni.isValid()) {
    // The scenes of the mods (CoM) move a character to another place with the new routine (B_StartOtherRoutine, TeleportNpcToWP): the state
    // of the old routine must not go on, the character would walk back to its free point (Ezekiel on the ship, after the teleport to the beach)
    // (the commands in the queue stay: the scripts that queue the change of the routine of the character queue the rest of the scene
    // for him as well, Fabio of Q102)
    clearGoTo();
    clearState(false);
    }
  // update npc state immediately if it's a daily routine
  if(isInDailyRoutine())
    aiState.eTime = owner.time();
  }

void Npc::multSpeed(float s) {
  mvAlgo.multSpeed(s);
  }

bool Npc::testMove(const Vec3& pos) {
  DynamicWorld::CollisionTest out;
  return physic.testMove(pos,out);
  }

bool Npc::testMove(const Vec3& pos, const Vec3& from) {
  DynamicWorld::CollisionTest out;
  return physic.testMove(pos,from,out);
  }

bool Npc::isWayBlocked() {
  constexpr float step = 100;
  const float     rot  = rotationRad();
  DynamicWorld::CollisionTest out;
  return !physic.testMove(physic.position()+Vec3(std::cos(rot),0,std::sin(rot))*step,out);
  }

bool Npc::tryMove(const Vec3& dp) {
  DynamicWorld::CollisionTest out;
  return tryMove(dp, out);
  }

bool Npc::tryMove(const Vec3& dp, DynamicWorld::CollisionTest& out) {
  return tryTranslate(Vec3(x,y,z) + dp, out);
  }

bool Npc::tryTranslate(const Vec3& to) {
  DynamicWorld::CollisionTest out;
  return tryTranslate(to,out);
  }

bool Npc::tryTranslate(const Vec3& to, DynamicWorld::CollisionTest& out) {
  switch(physic.tryMove(to, out)) {
    case DynamicWorld::MoveCode::MC_Fail:
      return false;
    case DynamicWorld::MoveCode::MC_Partial:
      setViewPosition(out.partial);
      return true;
    case DynamicWorld::MoveCode::MC_Skip:
    case DynamicWorld::MoveCode::MC_OK:
      setViewPosition(to);
      return true;
    }
  return false;
  }

bool Npc::isWalledIn(float dist) {
  // No direction lets the hero walk dist away, step by step along the floor: the body is blocked,
  // or the ground rises in a step too high to walk up. The body shape covers only the upper half,
  // so a rock lip below the hips needs the ground check.
  constexpr float stepLen = 50, stepUp = 50;
  const auto pos0 = physic.position();
  auto& dyn = *owner.physic();
  DynamicWorld::CollisionTest info;
  for(int i=0; i<12; ++i) {
    const float a   = float(i)*float(M_PI)/6.f;
    const Vec3  dir = Vec3(std::cos(a),0,std::sin(a));
    bool open = true;
    Vec3 at   = pos0;
    for(float d=stepLen; d<=dist && open; d+=stepLen) {
      auto next = pos0+dir*d;
      // From just above the step, so a ceiling or an overhang is not taken for the ground
      const auto ray = dyn.ray(Vec3(next.x,at.y+150,next.z),Vec3(next.x,at.y-1000,next.z));
      // No ground at all means the probe is inside the rock
      open   = ray.hasCol && ray.v.y<=at.y+stepUp;
      next.y = ray.v.y;
      open   = open && physic.testMove(next,at,info);
      at     = next;
      }
    if(open)
      return false;
    }
  return true;
  }

// Under an overhang (the cornices of the monastery of Velaya) the way straight up to the ledge is blocked, although
// the ledge is in reach from a short step further back: the hero takes off from there
Npc::JumpStatus Npc::tryJump() {
  const Vec3 pos0     = physic.position();
  bool       overhang = false;
  JumpStatus ret      = implTryJump(pos0,overhang);
  if(!overhang || !isPlayer() || mvAlgo.isJumpUp())
    return ret;

  const float rot  = rotationRad();
  const Vec3  fwd  = Vec3(std::cos(rot),0,std::sin(rot));
  const float step = float(owner.script().guildVal().step_height[guild()]);
  auto&       dyn  = *owner.physic();
  const float top  = dyn.landRay(pos0 + fwd*MoveAlgo::climbMove + Vec3(0,float(owner.script().guildVal().jumpup_height[guild()]
                                 + owner.script().guildVal().jumplow_height[guild()]),0)).v.y;
  // The step back is a jump in position: only from free to free, with a free body all along the way and nothing in
  // between from either side, also below the body shape (railings, low walls). Not higher: the overhang itself reaches
  // behind him
  DynamicWorld::CollisionTest info;
  if(!physic.isFree(pos0,info))
    return ret;
  float checked = 0;
  for(float back=10; back<=50; back+=10) {
    const Vec3 pos = pos0 - fwd*back;
    for(; checked<back; ) {
      checked = std::min(checked+4.f, back);
      if(!physic.isFree(pos0 - fwd*checked,info))
        return ret;
      }
    for(float h=30; h<=150; h+=30) {
      const Vec3 a = pos0 + Vec3(0,h,0);
      const Vec3 b = a - fwd*(back+15.f);
      if(dyn.ray(a,b).hasCol || dyn.ray(b,a).hasCol)
        return ret;
      }
    // there has to be a floor to take off from
    const auto floor = dyn.landRay(pos + Vec3(0,step,0), 2.f*step);
    if(!floor.hasCol)
      break;
    bool       blocked = false;
    JumpStatus jump    = implTryJump(pos,blocked);
    if(blocked || jump.noClimb || jump.anim==Anim::Jump || jump.anim==Anim::Idle)
      continue;
    // the same ledge, not another one further down or up
    const auto ledge = dyn.landRay(pos + fwd*MoveAlgo::climbMove + Vec3(0,float(owner.script().guildVal().jumpup_height[guild()]
                                   + owner.script().guildVal().jumplow_height[guild()]),0));
    if(std::fabs(ledge.v.y-top)>30.f)
      continue;
    jump.back = back;
    return jump;
    }
  return ret;
  }

// The face below a ledge may lean back (the rock above the ship of Velaya): at climbMove the probe hits this face,
// which nobody can stand on, while the flat top is just a bit further. Only a face which rises without a break up to a
// walkable top counts, only a steep one (a bank which leans back further is a slope, not a wall), and only for a top
// that is too high to step up without the hands
bool Npc::ledgeBeyondFace(const Vec3& pos0, const Vec3& fwd, float probeY, float minY, float& len, float& height) {
  static const float step = 5, maxReach = 2.f*MoveAlgo::climbMove, tread = 15;
  static const float wall = 0.5f; // y of the normal, 60 degrees
  auto& dyn  = *owner.physic();
  auto  top  = [&](float d) { return dyn.landRay(Vec3(pos0.x+fwd.x*d, probeY, pos0.z+fwd.z*d)); };

  DynamicWorld::CollisionTest out;
  float prev = height;
  if(std::fabs(top(MoveAlgo::climbMove).surfaceNormal.y)>=wall)
    return false;
  for(float d=MoveAlgo::climbMove+step; d<=maxReach; d+=step) {
    const auto l = top(d);
    if(!l.hasCol || l.v.y<prev)
      return false;
    prev = l.v.y;
    if(mvAlgo.testSlide(l.v,out)) {
      if(std::fabs(l.surfaceNormal.y)>=wall)
        return false;
      continue;
      }
    // not only a bump in the face
    const auto next = top(d+tread);
    if(l.v.y<minY || !next.hasCol || next.v.y<l.v.y-step || mvAlgo.testSlide(next.v,out))
      return false;
    len    = d+step;
    height = top(len).v.y;
    return true;
    }
  return false;
  }

Npc::JumpStatus Npc::implTryJump(const Vec3& pos0, bool& overhang) {
  float len = MoveAlgo::climbMove;
  float rot = rotationRad();
  float s   = std::sin(rot), c = std::cos(rot);
  Vec3  dp  = Vec3{len*c, 0, len*s};

  auto& g  = owner.script().guildVal();
  auto  gl = guild();

  if(isSlide() || isSwim() || isDive()) {
    JumpStatus ret;
    ret.anim   = Anim::Idle;
    return ret;
    }

  const float jumpLow = float(g.jumplow_height[gl]);
  const float jumpMid = float(g.jumpmid_height[gl]);
  const float jumpUp  = float(g.jumpup_height[gl]);

  JumpStatus ret;
  DynamicWorld::CollisionTest info;
  if(!mvAlgo.isJumpUp() && physic.testMove(pos0+dp,info)) {
    // jump forward
    ret.anim   = Anim::Jump;
    ret.noClimb = true;
    return ret;
    }

  auto  lnd   = owner.physic()->landRay(pos0 + dp + Vec3(0, jumpUp + jumpLow, 0));
  float jumpY = lnd.v.y;
  // in the jump up the hero rises past the face, and what was too high for a step comes within its reach
  if(isPlayer() && lnd.hasCol && (jumpY>y || mvAlgo.isJumpUp())) {
    DynamicWorld::CollisionTest out;
    if(mvAlgo.testSlide(Vec3(pos0.x+dp.x,jumpY,pos0.z+dp.z),out) &&
       ledgeBeyondFace(pos0, Vec3(c,0,s), pos0.y+jumpUp+jumpLow, mvAlgo.isJumpUp() ? y : y+jumpLow, len, jumpY)) {
      dp        = Vec3(c,0,s)*len;
      ret.reach = len - MoveAlgo::climbMove;
      }
    }
  auto  pos1  = Vec3(pos0.x,jumpY,pos0.z);
  auto  pos2  = pos1 + dp;

  float dY    = jumpY - y;

  if(dY<=0.f ||
     !physic.testMove(pos2,pos1,info)) {
    ret.anim    = Anim::JumpUp;
    ret.height  = y + jumpUp;
    ret.noClimb = true;
    return ret;
    }

  overhang = !physic.testMove(pos1,pos0,info);
  if(overhang ||
     !physic.testMove(pos2,pos1,info)) {
    // check approximate path of climb failed
    ret.anim    = Anim::JumpUp;
    ret.noClimb = true;
    return ret;
    }

  if(dY>=jumpUp || dY>=jumpMid) {
    // Jump to the edge, and then pull up. Height: 200-350cm
    ret.anim   = Anim::JumpUp;
    ret.height = y + jumpUp;
    return ret;
    }

  DynamicWorld::CollisionTest out;
  if(mvAlgo.testSlide(Vec3{pos0.x,jumpY,pos0.z}+dp,out)) {
    // cannot climb to non angled surface
    ret.anim    = Anim::Jump;
    ret.noClimb = true;
    return ret;
    }

  if(mvAlgo.isJumpUp() && dY<=jumpLow + visual.pose().translateY()) {
    // jumpup -> climb
    ret.anim   = Anim::JumpHang;
    ret.height = jumpY;
    return ret;
    }

  if(mvAlgo.isJumpUp()) {
    ret.anim    = Anim::Idle;
    ret.noClimb = true;
    return ret;
    }

  if(dY<=jumpLow) {
    // Without using the hands, just big footstep. Height: 50-100cm
    ret.anim   = Anim::JumpUpLow;
    ret.height = jumpY;
    return ret;
    }

  if(dY<=jumpMid) {
    // Supported on the hands in one sentence. Height: 100-200cm
    ret.anim   = Anim::JumpUpMid;
    ret.height = jumpY;
    return ret;
    }

  return JumpStatus(); // error
  }

void Npc::startDive() {
  mvAlgo.startDive();
  }

void Npc::transformBack() {
  if(transformSpl==nullptr)
    return;
  transformSpl->undo(*this);
  setVisual(transformSpl->skeleton);
  setVisualBody(vHead,vTeeth,vColor,bdColor,body,head);
  closeWeapon(true);

  invent.updateView(*this);
  transformSpl.reset();
  }

std::vector<GameScript::DlgChoice> Npc::dialogChoices(Npc& player,const std::vector<uint32_t> &except,bool includeImp) {
  return owner.script().dialogChoices(player.hnpc,this->hnpc,except,includeImp);
  }

bool Npc::isAiQueueEmpty() const {
  return aiQueue.size()==0 &&
         go2.empty() &&
         waitTime<owner.tickCount();
  }

void Npc::aiWaitForTalk() {
  auto other = currentOther;
  if(!isPlayer() || other==nullptr || other==this || !other->haveOutput())
    return;
  auto a = AiQueue::aiWaitTillEnd(*other,other->aiQueue.synchronize());
  a.i1 = 1; // and until the last line is heard, the queue moves on as it starts
  aiPush(std::move(a));
  }

void Npc::aiWaitTillEnd(Npc& other) {
  if(&other==this)
    return;
  const uint32_t ticket = other.aiQueue.synchronize();
  aiPush(AiQueue::aiWaitTillEnd(other,ticket));
  }

/// The state and the queue of the character in words: the developer tools show who waits for whom in a scene
std::string Npc::debugAiQueue() const {
  std::string ret = "state ";
  if(aiState.funcIni.isValid()) {
    if(auto* sym = owner.script().findSymbol(aiState.funcIni.ptr))
      ret += sym->name();
    } else {
    ret += "-";
    }
  ret += ", queue:" + aiQueue.describe();
  if(!go2.empty())
    ret += ", walking";
  ret += ", body " + std::to_string(int(bodyStateMasked()));
  if(isInAir())    ret += " air";
  if(isSlide())    ret += " slide";
  if(isStanding()) ret += " standing";
  if(interactive()!=nullptr) ret += " mobsi";
  ret += " walk " + std::to_string(int(walkMode()));
  ret += " fall " + std::to_string(int(mvAlgo.falldownHeight()));
  {
  // what plays: the sequences with their time, the cause of a character that does not walk
  std::vector<Pose::LayerInfo> layers;
  visual.pose().layerInfo(layers,owner.tickCount());
  ret += ", plays";
  for(auto& l:layers)
    if(l.seq!=nullptr)
      ret += " [" + std::string(l.seq->name) + " " + std::to_string(l.elapsed) + "ms bs " + std::to_string(int(l.bs)) + "]";
  }
  if(waitTime>=owner.tickCount())
    ret += ", waiting " + std::to_string((waitTime-owner.tickCount())/1000) + "s";
  return ret;
  }

void Npc::debugDrainQueue(DrainReport& rep, int maxActions) {
  for(int n=0; n<maxActions && aiQueue.size()>0; ++n) {
    auto act = aiQueue.pop();
    ++rep.actions;
    switch(act.act) {
      case AI_Output:
      case AI_OutputSvm:
      case AI_OutputSvmOverlay: {
        if(act.s0.empty())
          break;
        ++rep.outputs;
        if(act.act==AI_Output) {
          if(owner.script().messageByName(act.s0).empty())
            rep.issues.push_back("no text of the line (OU): "+act.s0);
          }
        break;
        }
      case AI_PlayAnim:
      case AI_PlayAnimBs: {
        if(act.s0.compare(0,5,"CALL ")==0) {
          owner.script().eventPlayAni(*this,act.s0);
          break;
          }
        if(!act.s0.empty() && act.s0!="T_NO" && !visual.hasAnim(act.s0))
          rep.issues.push_back("no animation "+act.s0+" in the model of "+std::string(displayName()));
        break;
        }
      case AI_Teleport:
        if(act.point!=nullptr)
          setPosition(act.point->position());
        break;
      case AI_StartState:
        if(!act.func.isValid())
          rep.issues.push_back("AI_StartState without a function");
        break;
      default:
        break;
      }
    }
  if(aiQueue.size()>0) {
    rep.issues.push_back("the queue of "+std::string(displayName())+" has not ended after "+std::to_string(maxActions)+" commands");
    aiQueue.clear();
    }
  }

bool Npc::isAiBusy() const {
  return !isAiQueueEmpty() ||
         aniWaitTime>=owner.tickCount() ||
         outWaitTime>=owner.tickCount();
  }

void Npc::clearAiQueue() {
  currentLookAt    = nullptr;
  currentLookAtNpc = nullptr;
  visual.setHeadRotation(0,0);

  aiQueue.clear();
  aiQueueOverlay.clear();
  aniWaitTime = 0;
  waitTime    = 0;
  faiWaitTime = 0;
  fghAlgo.onClearTarget();
  wayPath.clear();
  clearGoTo();
  }

void Npc::attachToPoint(const WayPoint *p) {
  currentFp     = p;
  currentFpLock = FpLock(currentFp);
  }

void Npc::clearGoTo() {
  goBestWp = nullptr;
  if(!go2.empty()) {
    stopWalking();
    if(go2.npc!=nullptr)
      wayPath.clear(); // the way to a character is over, AI_GotoWP must not take it for its own
    go2.clear();
    }
  }

void Npc::stopWalking() {
  if(setAnim(Anim::Idle))
    return;
  // hard stop
  stopWalkAnimation();
  }

void Npc::drawVobBox(DbgPainter& p) const {
  physic.debugDraw(p);

  p.setBrush(Tempest::Color(0,1,0));
  p.drawPoint(position());

  const auto cen = centerPosition();
  p.setBrush(Tempest::Color(0,0,1));
  p.drawPoint(cen);

  p.setPen(Tempest::Color(1,1,1));
  p.drawLine(cen, cen+Tempest::Vec3(0,25,0));
  p.setPen(Tempest::Color(1,1,0));
  p.drawLine(cen, cen+Tempest::Vec3(25,0,0));
  p.setPen(Tempest::Color(1,0.5f,0));
  p.drawLine(cen, cen+Tempest::Vec3(0,0,25));

  if(auto sk = visual.visualSkeleton()) {
    auto bbox = sk->bboxCol;

    auto tr = transform();
    tr.translate(0,visual.pose().translateY(),0);

    p.setPen(Color(1,0,0));
    p.drawObb(tr, bbox);
    }
  }

void Npc::drawVobRay(DbgPainter& p, const Npc& oth) const {
  const bool freeLos = true;
  const auto mid     = oth.physic.center();
  p.setPen(Color(0,1,0));

  if(canRayHitPoint(mid,freeLos)) {
    // mid of dead npc may endedup inside a wall; extra check for physical center
    p.drawLine(mapHeadBone(), mid);
    return;
    }
  if(oth.visual.visualSkeleton()==nullptr)
    return;
  if(oth.visual.visualSkeleton()->BIP01_HEAD==size_t(-1))
    return;
  auto head = oth.visual.mapHeadBone();
  if(canRayHitPoint(head,freeLos)) {
    p.drawLine(mapHeadBone(), head);
    return;
    }
  p.setPen(Color(1,0,0));
  p.drawLine(mapHeadBone(), head);
  }

bool Npc::canSeeNpc(const Npc &oth, bool freeLos) const {
  const auto mid = oth.physic.center();
  if(canRayHitPoint(mid,freeLos)) {
    // mid of dead npc may endedup inside a wall; extra check for physical center
    return true;
    }
  if(oth.visual.visualSkeleton()==nullptr)
    return false;
  if(oth.visual.visualSkeleton()->BIP01_HEAD==size_t(-1))
    return false;
  auto head = oth.visual.mapHeadBone();
  if(canRayHitPoint(head,freeLos))
    return true;
  return false;
  }

bool Npc::canSeeSource() const {
  const auto head = visual.mapHeadBone();
  const bool ret  = owner.canSeeSoundSource(head);
  if(ret)
    return ret;
  if(currentLookAtNpc!=nullptr)
    return canSeeNpc(*currentLookAtNpc, false);
  return false;
  }

bool Npc::canRayHitPoint(const Tempest::Vec3 pos, bool freeLos, float extRange) const {
  float ang = freeLos ? 180.f : -1;
  return canRayHitPoint(pos, ang, extRange);
  }

bool Npc::canRayHitPoint(const Tempest::Vec3 pos, float angOverride, float extRange) const {
  const float range = float(hnpc->senses_range) + extRange;
  if(qDistTo(pos)>range*range)
    return false;
  // npc eyesight height by default
  return canRayHitPoint(visual.mapHeadBone(), pos, angOverride, extRange);
  }

bool Npc::canRayHitPoint(const Tempest::Vec3 self, const Tempest::Vec3 pos, float angOverride, float extRange) const {
  const float range = float(hnpc->senses_range) + extRange;
  if(qDistTo(pos)>range*range)
    return false;

  static const double ref = std::cos(100*M_PI/180.0); // spec requires +-100 view angle range
  const DynamicWorld* w   = owner.physic();
  bool freeLos = angOverride>=180.f;
  if(freeLos) {
    return !w->ray(self, pos).hasCol;
    }

  float dx  = pos.x-self.x, dz=pos.z-self.z;
  float dir = angleDir(dx,dz);
  float da  = float(M_PI)*(visual.viewDirection()-dir)/180.f;
  auto  ca  = angOverride > 0 ? std::cos(angOverride*M_PI/180.0) : ref;
  if(double(std::cos(da))>=ca) {
    if(!w->ray(self, pos).hasCol)
      return true;
    }
  return false;
  }

SensesBit Npc::canSenseNpc(const Npc &oth, bool freeLos, float extRange) const {
  // NOTE1: https://github.com/Try/OpenGothic/pull/589#issuecomment-2045897394
  // NOTE2: interacting with chest(lockpicking) or some MOBSI should not produce 'noise'
  // NOTE3: seem npc can't hear player in general case, and hearing relevant only for sendImmediatePerc cases
  const bool isNoisy = false;
  const auto mid     = oth.centerPosition();
  return canSenseNpc(mid,freeLos,isNoisy,extRange);
  }

SensesBit Npc::canSenseNpc(const Tempest::Vec3 pos, bool freeLos, bool isNoisy, float extRange) const {
  const float range = float(hnpc->senses_range)+extRange;
  if(qDistTo(pos)>range*range)
    return SensesBit::SENSE_NONE;

  SensesBit ret = SensesBit::SENSE_SMELL;

  if(isNoisy) {
    // no need to be in same room: https://github.com/Try/OpenGothic/issues/420
    ret = ret | SensesBit::SENSE_HEAR;
    }

  if((hnpc->senses & int32_t(SensesBit::SENSE_SEE))!=0 && canRayHitPoint(pos, freeLos, extRange)) {
    ret = ret | SensesBit::SENSE_SEE;
    }

  return ret & SensesBit(hnpc->senses);
  }

float Npc::lightExposure() const {
  const uint64_t now = owner.tickCount();
  if(exposureAt==0 || now>=exposureAt+300 || now<exposureAt) {
    exposureAt = now+1;
    // who carries a light is seen by it
    exposure   = isUsingTorch() || visual.hasMageHandLight() || visual.hasMageFightLight() ? 1.f : owner.lightAt(centerPosition()+Tempest::Vec3(0,30,0));
    }
  return exposure;
  }

Visibility::Eyes Npc::eyes() const {
  if(isHuman())
    return Visibility::Eyes::Human;
  return guild()>GIL_SEPERATOR_ORC ? Visibility::Eyes::Orc : Visibility::Eyes::Beast;
  }

bool Npc::visibleInDark(const Npc& oth) const {
  const int strength = Gothic::settingsGetI("PATCHES","darkSight");
  if(strength<=0 || isPlayer())
    return true;
  // somebody noticed stays noticed, and the companions of the hero keep their eyes
  if(currentTarget==&oth || nearestEnemy==&oth)
    return true;
  const int AIV_PARTYMEMBER = (owner.version().game==2) ? 15 : 36;
  if(hnpc->aivar[AIV_PARTYMEMBER]!=0)
    return true;
  const float range = float(hnpc->senses_range);
  const float dist  = qDistTo(oth);
  if(dist<=Visibility::NearRange*Visibility::NearRange)
    return true;
  const float f = Visibility::sightFactor(oth.lightExposure(), lightExposure(), eyes(),
                                          bool(oth.walkMode() & WalkBit::WM_Sneak), float(strength)*0.01f);
  const float r = Visibility::sightRange(range,f);
  return dist<=r*r;
  }

SensesBit Npc::canDetectNpc(const Npc& oth, bool freeLos) const {
  auto ret = canSenseNpc(oth,freeLos);
  if((ret & SensesBit::SENSE_SEE)!=SensesBit::SENSE_NONE && !visibleInDark(oth))
    ret = ret & SensesBit(~int32_t(SensesBit::SENSE_SEE));
  return ret;
  }

bool Npc::canSeeItem(const Item& it, bool freeLos) const {
  static const double ref = std::cos(100*M_PI/180.0); // spec requires +-100 view angle range

  const auto  itMid = it.midPosition();
  const auto  cen   = visual.mapHeadBone();
  const auto  dir   = itMid - cen;
  const float range = float(hnpc->senses_range);

  if(dir.quadLength()>range*range)
    return false;

  if(!freeLos) {
    float dx  = dir.x, dz = dir.z;
    float dir = angleDir(dx,dz);
    float da  = float(M_PI)*(visual.viewDirection()-dir)/180.f;
    if(double(std::cos(da))<ref)
      return false;
    }

  // An item pressed into the surface it lies on is hit by the ray in that surface right at the item, which does not hide it
  // (the stone tablet half buried in the ice dragon's gold)
  const float embedded = 30.f;

  if(auto bbox = it.bBox()) {
    // npc eyesight height
    auto  at     = it.midPosition();
    auto  tMax   = (at - cen).length();
    auto  dir    = (at - cen)/tMax;
    float tHit   = DynamicWorld::rayBox(cen, dir, tMax, it.transform(), bbox[0], bbox[1]);

    const auto r = owner.physic()->ray(cen, cen+dir*tHit);
    if(r.hasCol) {
      auto inv = it.transform();
      auto hit = r.v;
      inv.inverse();
      inv.project(hit);
      const bool atItem = hit.x>=bbox[0].x-embedded && hit.y>=bbox[0].y-embedded && hit.z>=bbox[0].z-embedded &&
                          hit.x<=bbox[1].x+embedded && hit.y<=bbox[1].y+embedded && hit.z<=bbox[1].z+embedded;
      if(!atItem)
        return false;
      }
    } else {
    const auto r = owner.physic()->ray(cen, itMid);
    if(r.hasCol && (r.v-itMid).length()>embedded)
      return false;
    }

  return true;
  }

bool Npc::isAlignedToGround() const {
  auto gl = guild();
  return (owner.script().guildVal().surface_align[gl]!=0) || isDead() || isLie();
  }

Vec3 Npc::groundNormal() const {
  if(!isAlignedToGround() || mvAlgo.isInAir() || mvAlgo.isSwim())
    return {0,1,0};
  // The slope of the ground the body stands on, not of the one triangle under its middle: in a small dent of a road
  // the animals stood askew
  const float r    = 70.f;
  const auto  at   = position();
  auto*       phys = owner.physic();
  auto        h    = [&](float dx, float dz) {
    const auto hit = phys->ray(at+Vec3(dx,100.f,dz), at+Vec3(dx,-150.f,dz));
    return hit.hasCol ? hit.v.y : at.y;
    };
  const Vec3  n     = Vec3::normalize({(h(-r,0)-h(r,0))/(2.f*r), 1.f, (h(0,-r)-h(0,r))/(2.f*r)});
  // level up to 8 degrees, the whole slope from 14 on
  const float angle = std::acos(std::clamp(n.y,-1.f,1.f))*180.f/float(M_PI);
  const float k     = std::clamp((angle-8.f)/6.f, 0.f, 1.f);
  return Vec3::normalize({n.x*k, n.y*k + (1.f-k), n.z*k});
  }

void Npc::noteSentAway() {
  if(isPlayer() && currentOther!=nullptr && currentOther!=this) {
    currentOther->sentAwayAt  = owner.tickCount();
    currentOther->sentAwayFar = 0;
    }
  }

bool Npc::hasSentAway(const Npc& pl) {
  if(sentAwayAt==0 || owner.tickCount()>sentAwayAt+20000)
    return false;
  // as long as the hero does not come closer again
  const float d = (pl.position()-position()).length();
  sentAwayFar = std::max(sentAwayFar,d);
  if(d>=sentAwayFar-100.f)
    return true;
  sentAwayAt = 0;
  return false;
  }

Matrix4x4 Npc::mkPositionMatrix() const {
  const auto ground = groundNormal();
  const bool align  = isAlignedToGround();

  float angY = mvAlgo.isDive() ? angleY : 0;
  if(align) {
    float rot  = rotationRad();
    float s    = std::sin(rot), c = std::cos(rot);
    auto  dir  = Vec3(c,0,s);
    auto  norm = Vec3::normalize(ground);

    float cx = Vec3::dotProduct(norm,dir);
    angY = -std::asin(cx)*180.f/float(M_PI);
    }

  Matrix4x4 mt = Matrix4x4();
  mt.identity();
  mt.translate(x,y+seaBob,z);
  mt.rotateOY(90-angle);
  float tilt = 0, pivot = 0;
  if(mvAlgo.headerTilt(tilt,pivot)) {
    mt.translate(0,pivot,0);
    mt.rotateOX(-tilt);
    mt.translate(0,-pivot,0);
    }
  else if(angY!=0) {
    mt.rotateOX(-angY);
    }
  if(isPlayer() && !align) {
    mt.rotateOZ(runAng);
    }
  mt.scale(sz[0],sz[1],sz[2]);
  return mt;
  }

bool Npc::isSpeaking() const {
  return owner.tickCount()<aiOutputBarrier;
  }

// Whom a character looks at of its own accord: the partner of its talk
const Npc* Npc::attention(const Presentation& pr) const {
  const Npc*  ret  = nullptr;
  float       dist = 600.f;
  const Vec3  pos  = position();
  const float rot  = rotationRad();
  const Vec3  fwd  = Vec3(std::cos(rot),0,std::sin(rot));
  auto consider = [&](const Npc* n, float range) {
    const Vec3  d = n->position()-pos;
    const float l = d.length();
    // ahead or beside, on the same floor
    if(n==this || n->isDown() || l>=range || l>=dist || std::abs(d.y)>250.f || Vec3::dotProduct(d,fwd)<-0.3f*l)
      return;
    ret  = n;
    dist = l;
    };
  // Only those in the same talk: who speaks to this one, or whom this one speaks to. Turning after everybody who
  // passes or speaks nearby broke up the talks of the people
  if(pr.speakers!=nullptr)
    for(auto n:*pr.speakers)
      if(n->currentOther==this)
        consider(n,600.f);
  if(ret==nullptr && currentOther!=nullptr && isSpeaking())
    consider(currentOther,600.f);
  return ret;
  }

// How the character is drawn, not where it is: see PoseDisplay
void Npc::updatePresentation(uint64_t dt, const Presentation& pr) {
  // in first person the camera sits at the head of the pose, the drawn body must not move away from it
  if(const auto camera = Gothic::inst().camera(); isPlayer() && camera!=nullptr && camera->isFirstPerson()) {
    visual.present(nullptr);
    return;
    }

  PoseDisplay::Params p;
  p.now    = owner.tickCount();
  p.dt     = float(dt)/1000.f;
  // the animations of beds and other furniture move the body about while the character is set into place: blended,
  // it jerked
  p.smooth = pr.smooth && pr.dist<3000.f && interactive()==nullptr && !isLie();

  // monsters that are turned as a whole to the slope have their feet on it already
  if(pr.footIk && pr.dist<2000.f && !isAlignedToGround()) {
    const auto bs = bodyStateMasked();
    p.ground   = owner.physic();
    p.feetDown = (bs==BS_NONE || bs==BS_STAND || bs==BS_WALK || bs==BS_SNEAK || bs==BS_RUN || bs==BS_SPRINT ||
                  bs==BS_HIT  || bs==BS_PARADE || bs==BS_AIMNEAR || bs==BS_AIMFAR || bs==BS_CASTING) &&
                 !isDown() && !isDead() && interactive()==nullptr && !mvAlgo.isInAir() && !mvAlgo.isFalling() &&
                 !mvAlgo.isSwim() && !mvAlgo.isDive() && !mvAlgo.isSlide() && !mvAlgo.isJumpUp();
    }

  if(pr.lean && pr.dist<3000.f) {
    const auto bs = bodyStateMasked();
    p.lean = (bs==BS_NONE || bs==BS_STAND || bs==BS_WALK || bs==BS_SNEAK || bs==BS_RUN || bs==BS_SPRINT) &&
             !isDown() && !isDead() && interactive()==nullptr && !mvAlgo.isInAir() && !mvAlgo.isFalling() &&
             !mvAlgo.isSwim() && !mvAlgo.isDive() && !mvAlgo.isSlide();
    // the game already rolls the running hero in a turn (runAng)
    if(isPlayer())
      p.leanSide = 1.f - std::min(std::abs(runAng)/5.f, 1.f);
    }

  if(pr.look && pr.dist<2000.f && isHuman()) {
    const auto  bs  = bodyStateMasked();
    const float rot = rotationRad();
    p.facing   = Vec3(std::cos(rot),0,std::sin(rot));
    p.gameLook = currentLookAt!=nullptr || currentLookAtNpc!=nullptr;
    // not while busy with a fight, a fall or sleep
    if((bs==BS_NONE || bs==BS_STAND || bs==BS_WALK || bs==BS_SIT) && !isDown() && !isDead() &&
       weaponState()==WeaponState::NoWeapon && !mvAlgo.isInAir() && !mvAlgo.isSwim()) {
      const Npc* to = p.gameLook ? currentLookAtNpc : attention(pr);
      if(to!=nullptr) {
        p.look   = true;
        p.lookAt = to->visual.mapHeadBone();
        }
      }
    }

  // lean and gaze are kept while they return to rest
  const bool any = p.smooth || p.ground!=nullptr || (pr.lean && pr.dist<3000.f) || (pr.look && pr.dist<2000.f);
  visual.present(any ? &p : nullptr);
  }

void Npc::updateTransform() {
  updateAnimation(0, true);
  }

void Npc::updateAnimation(uint64_t dt, bool force) {
  visual.pose().setTimeScale(modelTimeScale(),owner.tickCount());
  const auto camera = Gothic::inst().camera();
  if(isPlayer() && camera!=nullptr && camera->isFree())
    dt = 0;

  // The surface of the sea is drawn with waves, the swimmer stays on the still water for the physics. Show the body
  // where the water is
  float bob = 0;
  if(mvAlgo.isSwim() && !isDown() && owner.view()!=nullptr) {
      auto view = owner.view();
      bob = std::clamp(view->waterSurfaceOffset(position()), -150.f, 150.f);
      // the stroke lays the body flat, lower in the water than when treading it. Asked of the animation, not of the
      // way made: waves and rivers carry a swimmer who only treads water
      const bool stroke = visual.pose().isInAnim("S_SWIMF") || visual.pose().isInAnim("S_SWIMB");
      if(dt>0)
        strokeLift += ((stroke ? 25.f : 0.f) - strokeLift)*std::min(1.f, float(dt)/250.f);
      bob += strokeLift;
    } else {
    strokeLift = 0;
    }
  if(bob!=seaBob) {
    seaBob = bob;
    durtyTranform |= TR_Pos;
    }

  if(durtyTranform) {
    const auto ground = groundNormal();
    if(lastGroundNormal!=ground) {
      durtyTranform |= TR_Rot;
      lastGroundNormal = ground;
      }

    sfxWeapon.setPosition(x,y,z);
    Matrix4x4 pos;
    if(durtyTranform==TR_Pos) {
      pos = visual.transform();
      pos.set(3,0,x);
      pos.set(3,1,y+seaBob);
      pos.set(3,2,z);
      } else {
      pos = mkPositionMatrix();
      }

    // The dead lie on the deck when the ship of the dead of Velaya goes back up to where the level parks it: what
    // is not drawn of the ship there, is not drawn of them
    if(isDead() && !isPlayer() && owner.view()!=nullptr && Vob::isAboveLand(*owner.view(),y))
      pos.set(3,1,-1000000.f);

    visual.setObjMatrix(pos,false);
    durtyTranform = 0;
    }

  tickAimPose();
  bool syncAtt = visual.updateAnimation(this,nullptr,owner,dt,force);
  if(syncAtt)
    visual.syncAttaches();
  }
