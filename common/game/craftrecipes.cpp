#include "craftrecipes.h"

#include <algorithm>
#include <cctype>
#include <map>

using zenkit::DaedalusOpcode;
using zenkit::DaedalusDataType;

namespace {

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

// what a condition has to hold for the code behind it to run
struct Facts {
  std::string                        station;
  std::set<CraftRecipes::Talent>     talents;
  std::map<uint32_t,int32_t>         items;   // at least so many of the item

  void add(const Facts& o) {
    if(!o.station.empty())
      station = o.station;
    talents.insert(o.talents.begin(),o.talents.end());
    for(auto& [i,n]:o.items)
      items[i] = std::max(items[i],n);
    }
  };

struct Value {
  enum Type : uint8_t { Unknown, Int, Ref, Count, Test };
  Type     type = Unknown;
  int32_t  i    = 0; // Int, or item of Count
  uint32_t sym  = 0;
  uint16_t idx  = 0;
  Facts    facts;    // Test
  };

struct Found {
  std::map<uint32_t,int32_t> made;      // behind a check of the ingredients
  std::map<uint32_t,int32_t> madeFree;  // without one
  std::map<uint32_t,int32_t> removed;
  Facts                      facts;     // of the function and what led to it
  };

struct Choice {
  uint32_t function = 0;
  Facts    facts;
  };

struct Scanner {
  zenkit::DaedalusScript& script;
  std::vector<Value>      stack;

  explicit Scanner(zenkit::DaedalusScript& s):script(s){}

  std::string nameOf(uint32_t sym) {
    auto* s = script.find_symbol_by_index(sym);
    return s==nullptr ? std::string() : upper(s->name());
    }

  Value pop() {
    if(stack.empty())
      return Value();
    Value v = std::move(stack.back());
    stack.pop_back();
    return v;
    }

  int32_t intOf(const Value& v) {
    if(v.type==Value::Int)
      return v.i;
    if(v.type==Value::Ref) {
      auto* s = script.find_symbol_by_index(v.sym);
      if(s!=nullptr && s->is_const() && !s->is_member() && s->type()==DaedalusDataType::INT && v.idx<s->count())
        return s->get_int(v.idx);
      }
    return -1;
    }

  void compare(DaedalusOpcode op) {
    Value a = pop(), b = pop();
    Value r;
    r.type = Value::Test;
    // a count of the hero against a number
    if(a.type==Value::Count || b.type==Value::Count) {
      const bool    swapped = b.type==Value::Count;
      const Value&  cnt     = swapped ? b : a;
      const int32_t n       = intOf(swapped ? a : b);
      auto          o       = op;
      if(swapped) {
        if(o==DaedalusOpcode::LT)       o = DaedalusOpcode::GT;
        else if(o==DaedalusOpcode::GT)  o = DaedalusOpcode::LT;
        else if(o==DaedalusOpcode::LTE) o = DaedalusOpcode::GTE;
        else if(o==DaedalusOpcode::GTE) o = DaedalusOpcode::LTE;
        }
      if(n>=0 && (o==DaedalusOpcode::GTE || o==DaedalusOpcode::EQ) && n>0)
        r.facts.items[uint32_t(cnt.i)] = n;
      else if(n>=0 && o==DaedalusOpcode::GT)
        r.facts.items[uint32_t(cnt.i)] = n+1;
      stack.push_back(std::move(r));
      return;
      }
    if(op==DaedalusOpcode::EQ) {
      // TRUE==PLAYER_TALENT_X[i] and MOBSI_X==PLAYER_MOBSI_PRODUCTION
      for(const Value* v:{&a,&b}) {
        const Value& other = v==&a ? b : a;
        if(v->type!=Value::Ref)
          continue;
        const auto name = nameOf(v->sym);
        if(name.starts_with("PLAYER_TALENT_") && intOf(other)==1)
          r.facts.talents.insert({v->sym,v->idx});
        if(name=="PLAYER_MOBSI_PRODUCTION" && other.type==Value::Ref) {
          const auto station = nameOf(other.sym);
          if(station.starts_with("MOBSI_"))
            r.facts.station = station;
          }
        }
      }
    stack.push_back(std::move(r));
    }

  // walks the code of a function once from start to end, "out" collects what it does
  void run(uint32_t address, const Facts& outer, Found* out, std::vector<Choice>* choices, Facts* conditions, int depth) {
    if(address==0 || depth>3)
      return;
    struct Guard { uint32_t until; Facts facts; };
    std::vector<Guard> guards;

    uint32_t end = address;
    for(uint32_t pc=address; pc<script.size();) {
      const auto ins = script.instruction_at(pc);
      std::erase_if(guards,[pc](const Guard& g){ return pc>=g.until; });
      if(ins.op==DaedalusOpcode::B || ins.op==DaedalusOpcode::BZ)
        end = std::max(end,uint32_t(ins.address));

      auto here = [&]() {
        Facts f = outer;
        for(auto& g:guards)
          f.add(g.facts);
        return f;
        };

      switch(ins.op) {
        case DaedalusOpcode::PUSHI: {
          Value v;
          v.type = Value::Int;
          v.i    = ins.immediate;
          stack.push_back(std::move(v));
          break;
          }
        case DaedalusOpcode::PUSHV:
        case DaedalusOpcode::PUSHVI:
        case DaedalusOpcode::PUSHVV: {
          Value v;
          v.type = Value::Ref;
          v.sym  = ins.symbol;
          v.idx  = ins.op==DaedalusOpcode::PUSHVV ? ins.index : 0;
          stack.push_back(std::move(v));
          break;
          }
        case DaedalusOpcode::EQ:  case DaedalusOpcode::NEQ: case DaedalusOpcode::LT:  case DaedalusOpcode::GT:
        case DaedalusOpcode::LTE: case DaedalusOpcode::GTE:
          compare(ins.op);
          break;
        case DaedalusOpcode::AND: case DaedalusOpcode::ANDB: {
          Value a = pop(), b = pop(), r;
          r.type = Value::Test;
          r.facts.add(a.facts);
          r.facts.add(b.facts);
          stack.push_back(std::move(r));
          break;
          }
        case DaedalusOpcode::ADD: case DaedalusOpcode::SUB: case DaedalusOpcode::MUL: case DaedalusOpcode::DIV:
        case DaedalusOpcode::MOD: case DaedalusOpcode::OR:  case DaedalusOpcode::ORR: case DaedalusOpcode::LSL:
        case DaedalusOpcode::LSR:
          pop();
          pop();
          stack.push_back(Value());
          break;
        case DaedalusOpcode::NOT: case DaedalusOpcode::NEGATE: case DaedalusOpcode::PLUS: case DaedalusOpcode::CMPL:
          pop();
          stack.push_back(Value());
          break;
        case DaedalusOpcode::MOVI:  case DaedalusOpcode::MOVVF: case DaedalusOpcode::MOVF:  case DaedalusOpcode::MOVS:
        case DaedalusOpcode::MOVSS: case DaedalusOpcode::MOVVI:
        case DaedalusOpcode::ADDMOVI: case DaedalusOpcode::SUBMOVI: case DaedalusOpcode::MULMOVI: case DaedalusOpcode::DIVMOVI:
          pop();
          pop();
          break;
        case DaedalusOpcode::BZ: {
          Value c = pop();
          if(c.type==Value::Count)
            c.facts.items[uint32_t(c.i)] = 1;
          if(conditions!=nullptr)
            conditions->add(c.facts);
          guards.push_back({ins.address,std::move(c.facts)});
          break;
          }
        case DaedalusOpcode::BL: {
          auto* s = script.find_symbol_by_address(ins.address);
          if(s!=nullptr && depth<3) {
            run(ins.address,here(),out,choices,nullptr,depth+1);
            break;
            }
          for(uint32_t i=0; s!=nullptr && i<s->count(); ++i)
            pop();
          if(s!=nullptr && s->has_return())
            stack.push_back(Value());
          break;
          }
        case DaedalusOpcode::BE: {
          auto* s = script.find_symbol_by_index(ins.symbol);
          if(s==nullptr)
            break;
          external(*s,here(),out,choices);
          break;
          }
        case DaedalusOpcode::RSR:
          if(pc>=end)
            return;
          break;
        default:
          break;
        }
      pc += ins.size>0 ? ins.size : 1;
      }
    }

  void external(const zenkit::DaedalusSymbol& fn, const Facts& facts, Found* out, std::vector<Choice>* choices) {
    const auto name = upper(fn.name());
    std::vector<Value> args(fn.count());
    for(size_t i=args.size(); i>0; --i)
      args[i-1] = pop();

    if(name=="NPC_HASITEMS" && args.size()==2) {
      Value v;
      v.type = Value::Count;
      v.i    = intOf(args[1]);
      stack.push_back(v.i>0 ? v : Value());
      return;
      }
    if(out!=nullptr && (name=="CREATEINVITEMS" || name=="CREATEINVITEM") && args.size()>=2) {
      const int32_t item  = intOf(args[1]);
      const int32_t count = args.size()>2 ? intOf(args[2]) : 1;
      if(item>0 && count>0) {
        auto& m = facts.items.empty() ? out->madeFree : out->made;
        m[uint32_t(item)] += count;
        }
      }
    else if(out!=nullptr && (name=="NPC_REMOVEINVITEMS" || name=="NPC_REMOVEINVITEM") && args.size()>=2) {
      const int32_t item  = intOf(args[1]);
      const int32_t count = args.size()>2 ? intOf(args[2]) : 1;
      if(item>0 && count>0)
        out->removed[uint32_t(item)] += count;
      }
    else if(choices!=nullptr && name=="INFO_ADDCHOICE" && args.size()==3) {
      const int32_t function = intOf(args[2]);
      if(function>0)
        choices->push_back({uint32_t(function),facts});
      }
    if(out!=nullptr && !facts.items.empty()) {
      // the ingredients checked around a product are needed even if nothing takes them
      out->facts.add(facts);
      }
    if(fn.has_return())
      stack.push_back(Value());
    }
  };

struct Candidate {
  Found found;
  };


}

std::vector<CraftRecipes::Recipe> CraftRecipes::read(zenkit::DaedalusScript& script, const std::vector<Dialog>& dialogs) {
  Scanner                scan(script);
  std::vector<Candidate> list;
  std::set<std::pair<uint32_t,std::string>> seen;

  auto functionAddress = [&](uint32_t symbol) -> uint32_t {
    auto* s = script.find_symbol_by_index(symbol);
    return s==nullptr ? 0 : s->address();
    };

  for(auto& d:dialogs) {
    Facts cond;
    scan.stack.clear();
    scan.run(functionAddress(d.condition),Facts(),nullptr,nullptr,&cond,0);
    // praying at idols and shrines gives things too, but it is no craft
    if(cond.station.empty() || cond.station.find("PRAY")!=std::string::npos)
      continue;

    std::vector<Choice> todo = {{d.function,cond}};
    for(size_t i=0; i<todo.size() && i<200; ++i) {
      const Choice c = todo[i];
      if(!seen.insert({c.function,c.facts.station}).second)
        continue;
      Candidate           candidate;
      std::vector<Choice> more;
      scan.stack.clear();
      candidate.found.facts = c.facts;
      scan.run(functionAddress(c.function),c.facts,&candidate.found,&more,nullptr,0);
      todo.insert(todo.end(),more.begin(),more.end());
      list.push_back(std::move(candidate));
      }
    }

  // Each recipe gives the tool of its station back, without any check: an item several of them create is no product
  std::map<std::pair<std::string,uint32_t>,int> tools;
  for(auto& c:list)
    for(auto& [item,n]:c.found.madeFree)
      tools[{c.found.facts.station,item}]++;

  std::vector<Recipe> ret;
  for(auto& c:list) {
    Recipe r;
    r.station = c.found.facts.station;
    r.talents.assign(c.found.facts.talents.begin(),c.found.facts.talents.end());

    auto made = c.found.made;
    for(auto& [item,n]:c.found.madeFree)
      if(tools[{r.station,item}]<2 && c.found.made.empty())
        made[item] += n;
    // the item of the station that comes back with the product is not part of it
    if(made.size()>1)
      std::erase_if(made,[&](const auto& m){ return tools[{r.station,m.first}]>=2; });
    for(auto& [item,n]:made)
      r.product.push_back({item,n});
    if(r.product.empty())
      continue;

    auto needs = c.found.facts.items;
    for(auto& [item,n]:c.found.removed)
      needs[item] = std::max(needs[item],n);
    // the item of the station (flask, rune blank, blade): the hero brings it, a canceled try gives it back
    for(auto& [key,count]:tools)
      if(key.first==r.station && count>=2)
        needs[key.second] = std::max(needs[key.second],1);
    for(auto& [item,n]:needs)
      r.needs.push_back({item,n});
    ret.push_back(std::move(r));
    }
  return ret;
  }
