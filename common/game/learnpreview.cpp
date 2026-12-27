#include "learnpreview.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <tuple>

using namespace LearnPreview;
using zenkit::DaedalusDataType;
using zenkit::DaedalusOpcode;

namespace {

constexpr int32_t PlentyLp   = 10000;
// more than a teacher ever takes: a script that sets the learning points rather than taking some is no lesson
constexpr int32_t MaxCost    = 1000;
constexpr int32_t PlentyGold = 1000000;
constexpr size_t  MaxSteps   = 100000;
constexpr size_t  MaxDepth   = 32;

using Instance = std::shared_ptr<zenkit::DaedalusInstance>;

struct Value {
  enum Type : uint8_t { Unknown, Int, Ref, Inst };
  Type     type = Unknown;
  int32_t  i    = 0;
  uint32_t sym  = 0;
  uint32_t idx  = 0;
  Instance ctx;    // Ref: instance of a member; Inst: the instance

  static Value of(int32_t v) { Value r; r.type = Int; r.i = v; return r; }
  };

using Key = std::tuple<const zenkit::DaedalusInstance*,uint32_t,uint32_t>;

std::string lower(std::string_view s) {
  std::string r(s);
  for(auto& c:r)
    c = char(std::tolower(uint8_t(c)));
  return r;
  }

struct Walker {
  zenkit::DaedalusScript&  script;
  const Instance&          hero;
  uint32_t                 gold;
  Host&                    host;

  uint32_t                 lpSym = uint32_t(-1), attrSym = uint32_t(-1), hitSym = uint32_t(-1);

  std::map<Key,Value>      store;                 // everything that was written
  std::map<uint32_t,Instance>                               instances; // instance variables that were assigned
  std::map<std::pair<const zenkit::DaedalusInstance*,uint32_t>,int32_t> items; // change of the number of items
  std::map<std::tuple<Instance,int,bool>,int32_t>           talents;   // (npc, talent, isValue) that were set
  std::vector<Value>       stack;
  std::vector<std::pair<uint32_t,bool>> calls;    // return address, has a result
  Instance                 context;
  uint32_t                 pc     = 0;
  bool                     failed = false;
  bool                     asksLp = false;

  Value fail() {
    failed = true;
    return Value();
    }

  int32_t realInt(const zenkit::DaedalusInstance* obj, uint32_t sym, uint32_t idx) {
    auto* s = script.find_symbol_by_index(sym);
    return s->get_int(uint16_t(idx),obj);
    }

  Instance instanceOf(uint32_t sym) {
    auto it = instances.find(sym);
    if(it!=instances.end())
      return it->second;
    auto* s = script.find_symbol_by_index(sym);
    if(s==nullptr || s->type()!=DaedalusDataType::INSTANCE || s->is_member())
      return nullptr;
    return s->get_instance();
    }

  // the value behind a reference, without writing to any script symbol
  Value load(const Value& v) {
    if(v.type!=Value::Ref)
      return v;
    auto* s = script.find_symbol_by_index(v.sym);
    if(s==nullptr)
      return Value();
    const zenkit::DaedalusInstance* obj = s->is_member() ? v.ctx.get() : nullptr;
    if(s->is_member() && obj==nullptr)
      return Value();
    if(v.sym==lpSym && obj==hero.get())
      asksLp = true;
    auto it = store.find({obj,v.sym,v.idx});
    if(it!=store.end())
      return it->second;
    if(s->type()==DaedalusDataType::INSTANCE) {
      // an instance used as a number is its symbol, as for the items of the externals
      return Value::of(int32_t(v.sym));
      }
    if((s->type()==DaedalusDataType::INT || s->type()==DaedalusDataType::FUNCTION) && v.idx<s->count())
      return Value::of(s->get_int(uint16_t(v.idx),obj));
    return Value(); // strings and the like: only texts depend on them
    }

  Value pop() {
    if(stack.empty())
      return fail();
    Value v = std::move(stack.back());
    stack.pop_back();
    return v;
    }

  Value popValue() {
    return load(pop());
    }

  int32_t popInt() {
    const Value v = popValue();
    if(v.type!=Value::Int)
      failed = true;
    return v.i;
    }

  Instance popInstance() {
    const Value v = pop();
    if(v.type==Value::Inst)
      return v.ctx;
    if(v.type==Value::Ref) {
      auto* s = script.find_symbol_by_index(v.sym);
      if(s!=nullptr && s->type()==DaedalusDataType::INSTANCE)
        return instanceOf(v.sym);
      }
    return nullptr;
    }

  void write(const Value& ref, Value v) {
    if(ref.type!=Value::Ref) {
      failed = true;
      return;
      }
    auto* s = script.find_symbol_by_index(ref.sym);
    if(s==nullptr) {
      failed = true;
      return;
      }
    if(s->is_member() && ref.ctx==nullptr)
      return; // as the VM, a member of somebody who is not there is not written
    store[{s->is_member() ? ref.ctx.get() : nullptr,ref.sym,ref.idx}] = std::move(v);
    }

  Value member(const Instance& obj, uint32_t sym, uint32_t idx) {
    Value r;
    r.type = Value::Ref;
    r.sym  = sym;
    r.idx  = idx;
    r.ctx  = obj;
    return r;
    }

  int32_t talent(const Instance& npc, int t, bool value) {
    auto it = talents.find({npc,t,value});
    if(it!=talents.end())
      return it->second;
    return value ? host.talentValue(*npc,t) : host.talentSkill(*npc,t);
    }

  int32_t itemCount(const Instance& npc, uint32_t item) {
    int32_t n = host.itemCount(*npc,item);
    if(npc==hero && item==gold)
      n += PlentyGold;
    auto it = items.find({npc.get(),item});
    return it!=items.end() ? n+it->second : n;
    }

  void external(const zenkit::DaedalusSymbol& fn) {
    const auto name = lower(fn.name());
    if(name=="npc_changeattribute") {
      const int32_t val = popInt(), atr = popInt();
      const auto    npc = popInstance();
      if(npc==nullptr)
        return; // somebody who is not there, never the hero
      if(atr<0 || atr>=8)
        return;
      const Value ref = member(npc,attrSym,uint32_t(atr));
      const Value old = load(ref);
      write(ref, old.type==Value::Int ? Value::of(std::max(old.i+val,0)) : Value());
      return;
      }
    if(name=="npc_settalentskill" || name=="npc_settalentvalue") {
      const int32_t lvl = popInt(), t = popInt();
      const auto    npc = popInstance();
      if(npc!=nullptr)
        talents[{npc,t,name=="npc_settalentvalue"}] = lvl;
      return;
      }
    if(name=="npc_gettalentskill" || name=="npc_gettalentvalue") {
      const int32_t t   = popInt();
      const auto    npc = popInstance();
      stack.push_back(npc!=nullptr ? Value::of(talent(npc,t,name=="npc_gettalentvalue")) : Value::of(0));
      return;
      }
    if(name=="hlp_getnpc") {
      Value r;
      r.type = Value::Inst;
      r.ctx  = host.npc(uint32_t(popInt()));
      stack.push_back(std::move(r));
      return;
      }
    if(name=="npc_isdead") {
      const auto npc = popInstance();
      stack.push_back(Value::of(npc==nullptr || (npc!=hero && host.isDead(*npc)) ? 1 : 0));
      return;
      }
    if(name=="hlp_isvalidnpc") {
      stack.push_back(Value::of(popInstance()!=nullptr ? 1 : 0));
      return;
      }
    if(name=="npc_hasitems") {
      const int32_t item = popInt();
      const auto    npc  = popInstance();
      stack.push_back(npc!=nullptr ? Value::of(itemCount(npc,uint32_t(item))) : Value::of(0));
      return;
      }
    if(name=="npc_removeinvitem" || name=="npc_removeinvitems" || name=="createinvitem" || name=="createinvitems") {
      const bool    many = name.back()=='s';
      const int32_t n    = many ? popInt() : 1;
      const int32_t item = popInt();
      const auto    npc  = popInstance();
      if(npc==nullptr) {
        if(fn.has_return())
          stack.push_back(Value());
        return;
        }
      items[{npc.get(),uint32_t(item)}] += name[0]=='c' ? n : -std::min(n,itemCount(npc,uint32_t(item)));
      if(fn.has_return())
        stack.push_back(Value::of(1));
      return;
      }
    if(name=="npc_knowsinfo") {
      const int32_t info = popInt();
      const auto    npc  = popInstance();
      stack.push_back(npc!=nullptr ? Value::of(host.knowsInfo(npc->symbol_index(),uint32_t(info)) ? 1 : 0) : Value());
      return;
      }
    if(name=="npc_isplayer" || name=="hlp_getinstanceid") {
      const auto npc = popInstance();
      if(npc==nullptr)
        stack.push_back(Value::of(name=="npc_isplayer" ? 0 : -1)); // as the engine answers
      else
        stack.push_back(Value::of(name=="npc_isplayer" ? (npc==hero ? 1 : 0) : int32_t(npc->symbol_index())));
      return;
      }

    for(uint32_t i=fn.count(); i>0; --i)
      pop();
    if(fn.has_return())
      stack.push_back(Value());
    }

  void binary(DaedalusOpcode op) {
    const Value a = popValue();
    const Value b = popValue();
    if(a.type!=Value::Int || b.type!=Value::Int) {
      stack.push_back(Value());
      return;
      }
    const int32_t x = a.i, y = b.i;
    const auto    ux = uint32_t(x), uy = uint32_t(y);
    int32_t       r = 0;
    switch(op) {
      case DaedalusOpcode::ADD:  r = int32_t(ux+uy); break;
      case DaedalusOpcode::SUB:  r = int32_t(ux-uy); break;
      case DaedalusOpcode::MUL:  r = int32_t(ux*uy); break;
      case DaedalusOpcode::DIV:  if(y==0 || y==-1) failed = true; else r = x/y; break;
      case DaedalusOpcode::MOD:  if(y==0 || y==-1) failed = true; else r = x%y; break;
      case DaedalusOpcode::OR:   r = x|y; break;
      case DaedalusOpcode::ANDB: r = x&y; break;
      case DaedalusOpcode::LT:   r = x<y; break;
      case DaedalusOpcode::GT:   r = x>y; break;
      case DaedalusOpcode::LTE:  r = x<=y; break;
      case DaedalusOpcode::GTE:  r = x>=y; break;
      case DaedalusOpcode::EQ:   r = x==y; break;
      case DaedalusOpcode::NEQ:  r = x!=y; break;
      case DaedalusOpcode::ORR:  r = x||y; break;
      case DaedalusOpcode::AND:  r = x&&y; break;
      case DaedalusOpcode::LSL:  r = int32_t(ux<<(uy&31)); break;
      case DaedalusOpcode::LSR:  r = x>>(y&31); break;
      default: failed = true; break;
      }
    stack.push_back(Value::of(r));
    }

  // false once the function has returned
  bool step() {
    const auto ins  = script.instruction_at(pc);
    uint32_t   next = pc+ins.size;

    switch(ins.op) {
      case DaedalusOpcode::ADD:  case DaedalusOpcode::SUB:  case DaedalusOpcode::MUL:  case DaedalusOpcode::DIV:
      case DaedalusOpcode::MOD:  case DaedalusOpcode::OR:   case DaedalusOpcode::ANDB: case DaedalusOpcode::LT:
      case DaedalusOpcode::GT:   case DaedalusOpcode::LTE:  case DaedalusOpcode::EQ:   case DaedalusOpcode::NEQ:
      case DaedalusOpcode::GTE:  case DaedalusOpcode::ORR:  case DaedalusOpcode::AND:  case DaedalusOpcode::LSL:
      case DaedalusOpcode::LSR:
        binary(ins.op);
        break;
      case DaedalusOpcode::PLUS: case DaedalusOpcode::NEGATE: case DaedalusOpcode::NOT: case DaedalusOpcode::CMPL: {
        Value a = popValue();
        if(a.type==Value::Int) {
          if(ins.op==DaedalusOpcode::NEGATE)    a.i = int32_t(0u-uint32_t(a.i));
          else if(ins.op==DaedalusOpcode::NOT)  a.i = !a.i;
          else if(ins.op==DaedalusOpcode::CMPL) a.i = ~a.i;
          }
        stack.push_back(a);
        break;
        }
      case DaedalusOpcode::NOP:
        break;
      case DaedalusOpcode::PUSHI:
        stack.push_back(Value::of(ins.immediate));
        break;
      case DaedalusOpcode::PUSHV:
      case DaedalusOpcode::PUSHVI:
      case DaedalusOpcode::PUSHVV: {
        auto* s = script.find_symbol_by_index(ins.symbol);
        if(s==nullptr || s->has_access_trap()) {
          stack.push_back(Value());
          break;
          }
        stack.push_back(member(context,ins.symbol,ins.op==DaedalusOpcode::PUSHVV ? ins.index : 0));
        break;
        }
      case DaedalusOpcode::GMOVI:
        context = instanceOf(ins.symbol);
        break;
      case DaedalusOpcode::MOVI: case DaedalusOpcode::MOVVF: case DaedalusOpcode::MOVF: case DaedalusOpcode::MOVS:
      case DaedalusOpcode::MOVSS: {
        const Value ref = pop();
        write(ref,popValue());
        break;
        }
      case DaedalusOpcode::MOVVI: {
        const Value ref = pop();
        auto        obj = popInstance();
        if(ref.type==Value::Ref)
          instances[ref.sym] = std::move(obj); else
          failed = true;
        break;
        }
      case DaedalusOpcode::ADDMOVI: case DaedalusOpcode::SUBMOVI: case DaedalusOpcode::MULMOVI:
      case DaedalusOpcode::DIVMOVI: {
        const Value ref = pop();
        const Value v   = popValue();
        const Value old = load(ref);
        Value       r;
        if(old.type==Value::Int && v.type==Value::Int) {
          if(ins.op==DaedalusOpcode::ADDMOVI)      r = Value::of(int32_t(uint32_t(old.i)+uint32_t(v.i)));
          else if(ins.op==DaedalusOpcode::SUBMOVI) r = Value::of(int32_t(uint32_t(old.i)-uint32_t(v.i)));
          else if(ins.op==DaedalusOpcode::MULMOVI) r = Value::of(int32_t(uint32_t(old.i)*uint32_t(v.i)));
          else if(v.i!=0 && v.i!=-1)               r = Value::of(old.i/v.i);
          }
        write(ref,r);
        break;
        }
      case DaedalusOpcode::B:
        next = ins.address;
        break;
      case DaedalusOpcode::BZ:
        if(popInt()==0)
          next = ins.address;
        break;
      case DaedalusOpcode::BL: {
        auto* s = script.find_symbol_by_address(ins.address);
        if(s==nullptr || calls.size()>=MaxDepth) {
          failed = true;
          break;
          }
        calls.push_back({next,s->has_return()});
        next = ins.address;
        break;
        }
      case DaedalusOpcode::BE: {
        auto* s = script.find_symbol_by_index(ins.symbol);
        if(s!=nullptr)
          external(*s); else
          failed = true;
        break;
        }
      case DaedalusOpcode::RSR: {
        if(calls.empty())
          return false;
        const auto [ret,result] = calls.back();
        calls.pop_back();
        // the result is read now: a local of the function is written again by the next call
        if(result && !stack.empty())
          stack.back() = load(stack.back());
        next = ret;
        break;
        }
      default:
        failed = true;
        break;
      }
    pc = next;
    return true;
    }
  };

}

Result LearnPreview::simulate(zenkit::DaedalusScript& script, uint32_t function, const Instance& hero,
                              uint32_t gold, Host& host) {
  Result ret;
  auto*  fn = script.find_symbol_by_index(function);
  auto*  lp = script.find_symbol_by_name("C_NPC.LP");
  auto*  at = script.find_symbol_by_name("C_NPC.ATTRIBUTE");
  auto*  hc = script.find_symbol_by_name("C_NPC.HITCHANCE");
  if(fn==nullptr || fn->address()==0 || lp==nullptr || at==nullptr || hero==nullptr)
    return ret;

  Walker w{script,hero,gold,host};
  w.lpSym   = lp->index();
  w.attrSym = at->index();
  w.hitSym  = hc!=nullptr ? hc->index() : uint32_t(-1);
  w.pc      = fn->address();

  try {
    const int32_t realLp = lp->get_int(0,hero.get());
    w.store[{hero.get(),w.lpSym,0}] = Value::of(realLp+PlentyLp);

    size_t steps = 0;
    while(!w.failed && w.step())
      if(++steps>MaxSteps || w.pc>=script.size())
        w.failed = true;
    ret.asksLp = w.asksLp;
    if(w.failed)
      return ret;

    const Value after = w.store[{hero.get(),w.lpSym,0}];
    if(after.type!=Value::Int)
      return ret;
    ret.lpCost = realLp+PlentyLp-after.i;
    if(ret.lpCost>MaxCost) {
      ret.lpCost = 0;
      return ret;
      }
    auto it = w.items.find({hero.get(),gold});
    if(it!=w.items.end())
      ret.goldCost = -it->second;

    auto diff = [&](Kind kind, uint32_t sym, uint32_t idx, int32_t index) {
      auto v = w.store.find({hero.get(),sym,idx});
      if(v==w.store.end())
        return true;
      if(v->second.type!=Value::Int)
        return false;
      const int32_t before = w.realInt(hero.get(),sym,idx);
      if(before!=v->second.i)
        ret.changes.push_back({kind,index,before,v->second.i});
      return true;
      };
    for(uint32_t i=0; i<at->count(); ++i)
      if(!diff(Kind::Attribute,w.attrSym,i,int32_t(i)))
        return ret;
    for(uint32_t i=0; hc!=nullptr && i<hc->count(); ++i)
      if(!diff(Kind::HitChance,w.hitSym,i,int32_t(i)))
        return ret;
    for(auto& [k,v]:w.talents) {
      const auto& [npc,t,isValue] = k;
      if(npc!=hero)
        continue;
      const int32_t before = isValue ? host.talentValue(*hero,t) : host.talentSkill(*hero,t);
      if(before!=v)
        ret.changes.push_back({isValue ? Kind::TalentValue : Kind::TalentSkill,t,before,v});
      }
    ret.followed = true;
    }
  catch(const std::exception&) {
    ret.followed = false;
    ret.asksLp   = w.asksLp;
    }
  return ret;
  }
