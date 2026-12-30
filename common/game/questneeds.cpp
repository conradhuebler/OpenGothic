#include "questneeds.h"

#include <algorithm>
#include <cctype>
#include <memory>

using zenkit::DaedalusOpcode;
using zenkit::DaedalusDataType;
using zenkit::DaedalusSymbol;

// values of the scripts, the same in Gothic 1, 2 and the mods
static constexpr int32_t LOG_RUNNING = 1;
static constexpr int32_t LOG_SUCCESS = 2;
static constexpr int32_t LOG_FAILED  = 3;

static constexpr size_t  MaxSteps = 150000; // instructions of all branches of one function
static constexpr size_t  MaxPaths = 512;
static constexpr size_t  MaxDepth = 32;
static constexpr int     MaxWrites = 8;      // writes to the quest log in one function, itself or through its calls

static std::string lower(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return ret;
  }

// lower case and without umlauts, for Windows-1252 and UTF-8: "Aepfel" has to meet "Apfel"
static std::string fold(std::string_view s) {
  std::string ret;
  ret.reserve(s.size());
  for(size_t i=0; i<s.size(); ++i) {
    auto c = static_cast<unsigned char>(s[i]);
    if(c==0xC3 && i+1<s.size() && (static_cast<unsigned char>(s[i+1])&0xC0)==0x80) {
      c = static_cast<unsigned char>(static_cast<unsigned char>(s[i+1])+0x40);
      ++i;
      }
    switch(c) {
      case 0xC4: case 0xE4: ret+='a'; break;
      case 0xD6: case 0xF6: ret+='o'; break;
      case 0xDC: case 0xFC: ret+='u'; break;
      case 0xDF:            ret+="ss"; break;
      default:              ret+=char(std::tolower(c)); break;
      }
    }
  return ret;
  }

static bool isLetter(char c) {
  const auto u = static_cast<unsigned char>(c);
  return std::isalnum(u) || u>=0x80;
  }

// the endings German puts on a noun: plural, genitive, dative
static bool isEnding(std::string_view tail) {
  static const std::string_view ending[] = {"", "e", "n", "s", "en", "es", "er", "ern", "se", "sen"};
  return std::find(std::begin(ending),std::end(ending),tail)!=std::end(ending);
  }

// the word 'w' of a name at 'at' of the text; the position behind it, npos if it is not there
static size_t wordAt(std::string_view text, size_t at, std::string_view w) {
  if(text.compare(at,w.size(),w)!=0)
    return std::string_view::npos;
  return at+w.size();
  }

// lenient, for what the scripts ask for: has the hero heard of it? Spaces of the name may be left out ("Mana Elixier"
// is said as "Manaelixiere"), and a name of several words counts if every longer word of it stands in one line
static bool mentions(std::string_view text, std::string_view name) {
  if(name.size()<3)
    return false;
  std::vector<std::string_view> words;
  for(size_t i=0; i<name.size();) {
    size_t e = i;
    while(e<name.size() && isLetter(name[e]))
      ++e;
    if(e>i)
      words.push_back(name.substr(i,e-i));
    i = e+1;
    }
  if(words.empty())
    return false;
  auto tailAt = [&](size_t end) {
    size_t e = end;
    while(e<text.size() && isLetter(text[e]))
      ++e;
    return e-end;
    };
  for(size_t at=text.find(words[0]); at!=std::string_view::npos; at=text.find(words[0],at+1)) {
    if(at>0 && isLetter(text[at-1]))
      continue;
    size_t end = at+words[0].size();
    for(size_t i=1; i<words.size() && end!=std::string_view::npos; ++i) {
      if(end<text.size() && (text[end]==' ' || text[end]=='-'))
        ++end;
      end = wordAt(text,end,words[i]);
      }
    if(end!=std::string_view::npos && tailAt(end)<=2)
      return true;
    }
  // "Verwandlung Drachensnapper" for "Verwandlung in einen Drachensnapper"
  if(words.size()<2)
    return false;
  for(size_t from=0; from<text.size();) {
    const size_t to   = std::min(text.find('\n',from),text.size());
    const auto   line = text.substr(from,to-from);
    size_t       n    = 0, found = 0;
    for(auto w:words) {
      if(w.size()<4)
        continue;
      ++n;
      const size_t at = line.find(w);
      found += at!=std::string_view::npos && (at==0 || !isLetter(line[at-1]));
      }
    if(n>=2 && found==n)
      return true;
    from = to+1;
    }
  return false;
  }

// Windows-1252, whatever came in (UTF-8 as well)
static std::string latin(std::string_view s) {
  std::string ret;
  ret.reserve(s.size());
  for(size_t i=0; i<s.size(); ++i) {
    auto c = static_cast<unsigned char>(s[i]);
    if(c==0xC3 && i+1<s.size() && (static_cast<unsigned char>(s[i+1])&0xC0)==0x80)
      c = static_cast<unsigned char>(static_cast<unsigned char>(s[++i])+0x40);
    ret += char(c);
    }
  return ret;
  }

static char lowerLatin(char c) {
  const auto u = static_cast<unsigned char>(c);
  if(u==0xC4 || u==0xD6 || u==0xDC)
    return char(u+0x20);
  return char(std::tolower(u));
  }

// strict, for a guess: the name as a noun of the text. Written with a capital, a German ending at most, an umlaut only
// where a plural adds one ("Aepfel" for "Apfel"), never dropped ("sage" is no "Saege")
static bool namedStrictly(std::string_view rawText, std::string_view rawName) {
  const std::string text = latin(rawText);
  std::string       name = latin(rawName);
  if(name.size()<3)
    return false;
  for(auto& c:name)
    c = lowerLatin(c);
  auto same = [](char t, char n) {
    const auto a = static_cast<unsigned char>(t), b = static_cast<unsigned char>(n);
    return a==b || (b=='a' && a==0xE4) || (b=='o' && a==0xF6) || (b=='u' && a==0xFC);
    };
  for(size_t at=0; at+name.size()<=text.size(); ++at) {
    const auto first = static_cast<unsigned char>(text[at]);
    if(!(std::isupper(first) || first==0xC4 || first==0xD6 || first==0xDC) || (at>0 && isLetter(text[at-1])))
      continue;
    size_t i = 0;
    while(i<name.size() && same(lowerLatin(text[at+i]),name[i]))
      ++i;
    if(i<name.size())
      continue;
    std::string tail;
    for(size_t e=at+name.size(); e<text.size() && isLetter(text[e]); ++e)
      tail += lowerLatin(text[e]);
    if(isEnding(tail))
      return true;
    }
  return false;
  }

namespace {

// a condition that is not decided yet
struct Formula {
  enum Op : uint8_t { Atom, Unknown, Not, And, Or };
  Op                             op    = Atom;
  uint32_t                       id    = 0; // item of an atom, number of an unknown
  int32_t                        count = 0; // "the hero has at least count"
  bool                           taint = false;
  std::shared_ptr<const Formula> a, b;
  };
using Cond = std::shared_ptr<const Formula>;

struct Value {
  enum Type : uint8_t { Int, Str, Ref, Count, Bool, Unknown };
  Type        type  = Unknown;
  bool        taint = true;
  int32_t     i     = 0;       // Int, or the item of a Count
  uint32_t    sym   = 0;       // Ref
  uint32_t    idx   = 0;
  uint32_t    ctx   = 0;       // instance of a member
  std::string s;
  Cond        cond;

  static Value of(int32_t v)          { Value r; r.type=Int; r.i=v; r.taint=false; return r; }
  static Value text(std::string v)    { Value r; r.type=Str; r.s=std::move(v); r.taint=false; return r; }
  static Value open(bool taint)       { Value r; r.taint=taint; return r; }
  };

struct LogEffect {
  std::string topic;
  int32_t     status = 0; // 0: a new entry
  };

struct Frame {
  uint32_t ret   = 0;
  size_t   depth = 0; // of the stack after the return, without the result
  bool     value = false;
  };

struct Path {
  uint32_t                                    pc      = 0;
  uint32_t                                    context = 0;  // set by GMOVI
  std::vector<Frame>                          calls;
  std::vector<Value>                          stack;
  std::map<std::pair<uint32_t,uint32_t>,Value> store;       // what this path has written
  std::map<std::pair<uint32_t,int32_t>,bool>  atoms;        // decided "hero has at least count of item"
  std::map<uint32_t,bool>                     unknowns;
  std::vector<uint32_t>                       choices;      // answers added by Info_AddChoice
  std::set<uint32_t>                          answered;
  std::vector<LogEffect>                      logs;
  std::map<uint32_t,int32_t>                  writes;       // global int variables
  std::set<uint32_t>                          gives;        // items the hero hands over
  std::set<uint32_t>                          heard;        // infos asked about and known to the hero
  bool                                        tainted = false;
  bool                                        result  = false;
  };

}

struct QuestNeeds::Walker {
  Walker(zenkit::DaedalusScript& script, Host& host, const std::set<uint32_t>& housekeeping,
         const std::set<uint32_t>& relevant, uint32_t hero, uint32_t npc)
    :script(script), host(host), housekeeping(housekeeping), relevant(relevant), hero(hero), npc(npc) {}

  zenkit::DaedalusScript& script;
  Host&                        host;
  const std::set<uint32_t>&    housekeeping; // addresses of functions that are not followed
  const std::set<uint32_t>&    relevant;     // addresses of functions that can matter for a quest
  uint32_t                     hero, npc;

  std::vector<Path>       todo, done;
  size_t                  steps   = 0;
  uint32_t                unknown = 0;
  bool                    failed  = false;

  // 0 and 1 decided, -1: 'leaf' has to be decided first
  int eval(const Formula& f, const Path& p, const Formula*& leaf) {
    switch(f.op) {
      case Formula::Atom:
        for(auto& [k,v]:p.atoms) {
          if(k.first!=f.id)
            continue;
          if(v && k.second>=f.count)
            return 1;
          if(!v && k.second<=f.count)
            return 0;
          }
        leaf = &f;
        return -1;
      case Formula::Unknown: {
        auto it = p.unknowns.find(f.id);
        if(it!=p.unknowns.end())
          return it->second ? 1 : 0;
        leaf = &f;
        return -1;
        }
      case Formula::Not: {
        const int a = eval(*f.a,p,leaf);
        return a<0 ? -1 : 1-a;
        }
      case Formula::And:
      case Formula::Or: {
        const int      stop = f.op==Formula::Or ? 1 : 0;
        const Formula* la   = nullptr;
        const Formula* lb   = nullptr;
        const int      a    = eval(*f.a,p,la);
        const int      b    = eval(*f.b,p,lb);
        if(a==stop || b==stop)
          return stop;
        if(a<0)
          leaf = la;
        else if(b<0)
          leaf = lb;
        else
          return 1-stop;
        return -1;
        }
      }
    return 0;
    }

  Cond atom(int32_t item, int32_t count) {
    auto f = std::make_shared<Formula>();
    f->op    = Formula::Atom;
    f->id    = uint32_t(item);
    f->count = count;
    return f;
    }

  static Cond join(Formula::Op op, Cond a, Cond b=nullptr) {
    auto f = std::make_shared<Formula>();
    f->op = op;
    f->a  = std::move(a);
    f->b  = std::move(b);
    return f;
    }

  static Value boolean(Cond c) {
    Value v;
    v.type  = Value::Bool;
    v.cond  = std::move(c);
    v.taint = false;
    return v;
    }

  Cond asCond(const Value& v) {
    if(v.type==Value::Bool)
      return v.cond;
    if(v.type==Value::Count)
      return atom(v.i,1);
    auto f = std::make_shared<Formula>();
    f->op    = Formula::Unknown;
    f->id    = ++unknown;
    f->taint = v.taint;
    return f;
    }

  // the value behind a reference, without writing to any script symbol
  Value load(const Value& v, const Path& p) {
    if(v.type!=Value::Ref)
      return v;
    auto it = p.store.find({v.sym,v.idx});
    if(it!=p.store.end())
      return it->second;
    auto* s = script.find_symbol_by_index(v.sym);
    if(s==nullptr || v.idx>=s->count())
      return Value::open(true);
    const zenkit::DaedalusInstance* inst = nullptr;
    if(s->is_member()) {
      inst = host.instance(v.ctx);
      if(inst==nullptr)
        return Value::open(true);
      }
    try {
      if(s->type()==DaedalusDataType::INT || s->type()==DaedalusDataType::FUNCTION)
        return Value::of(s->get_int(uint16_t(v.idx),inst));
      if(s->type()==DaedalusDataType::STRING)
        return Value::text(s->get_string(uint16_t(v.idx),inst));
      }
    catch(const std::exception&) {
      }
    return Value::open(true);
    }

  Value pop(Path& p) {
    if(p.stack.empty()) {
      failed = true;
      return Value::open(true);
      }
    Value v = std::move(p.stack.back());
    p.stack.pop_back();
    return v;
    }

  Value popValue(Path& p) {
    return load(pop(p),p);
    }

  // symbol of the npc instance behind a value, 0 if not known
  uint32_t popNpc(Path& p) {
    Value v = pop(p);
    for(int i=0; i<8; ++i) {
      if(v.type==Value::Int)
        return uint32_t(v.i);
      if(v.type!=Value::Ref)
        return 0;
      auto it = p.store.find({v.sym,0});
      if(it!=p.store.end()) {
        v = it->second;
        continue;
        }
      auto* s = script.find_symbol_by_index(v.sym);
      if(s==nullptr)
        return 0;
      const auto name = lower(s->name());
      if(name=="hero" || name=="other")
        return hero;
      if(name=="self")
        return npc;
      // a variable of the scripts that holds some npc is not followed
      return s->address()!=0 ? v.sym : 0;
      }
    return 0;
    }

  void binary(Path& p, DaedalusOpcode op) {
    Value a = popValue(p);
    Value b = popValue(p);
    const bool logical = op==DaedalusOpcode::AND || op==DaedalusOpcode::ORR ||
                         op==DaedalusOpcode::ANDB || op==DaedalusOpcode::OR;
    if(a.type==Value::Int && b.type==Value::Int) {
      int32_t r = 0;
      const int32_t x = a.i, y = b.i;
      switch(op) {
        case DaedalusOpcode::ADD:  r = x+y; break;
        case DaedalusOpcode::SUB:  r = x-y; break;
        case DaedalusOpcode::MUL:  r = x*y; break;
        case DaedalusOpcode::DIV:  r = y!=0 ? x/y : 0; break;
        case DaedalusOpcode::MOD:  r = y!=0 ? x%y : 0; break;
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
        case DaedalusOpcode::LSL:  r = x<<(y&31); break;
        case DaedalusOpcode::LSR:  r = x>>(y&31); break;
        default: break;
        }
      p.stack.push_back(Value::of(r));
      return;
      }
    if(logical) {
      const bool isOr = op==DaedalusOpcode::ORR || op==DaedalusOpcode::OR;
      for(auto* k:{&a,&b})
        if(k->type==Value::Int && (k->i!=0)==isOr) {
          p.stack.push_back(Value::of(isOr ? 1 : 0));
          return;
          }
      if(a.type==Value::Int) {
        p.stack.push_back(boolean(asCond(b)));
        return;
        }
      if(b.type==Value::Int) {
        p.stack.push_back(boolean(asCond(a)));
        return;
        }
      p.stack.push_back(boolean(join(isOr ? Formula::Or : Formula::And,asCond(a),asCond(b))));
      return;
      }
    // a count of the hero against a number
    if((a.type==Value::Count && b.type==Value::Int) || (b.type==Value::Count && a.type==Value::Int)) {
      const bool    swapped = b.type==Value::Count;
      const int32_t item    = swapped ? b.i : a.i;
      const int32_t n       = swapped ? a.i : b.i;
      auto          o       = op;
      if(swapped) {
        if(o==DaedalusOpcode::LT)       o = DaedalusOpcode::GT;
        else if(o==DaedalusOpcode::GT)  o = DaedalusOpcode::LT;
        else if(o==DaedalusOpcode::LTE) o = DaedalusOpcode::GTE;
        else if(o==DaedalusOpcode::GTE) o = DaedalusOpcode::LTE;
        }
      auto atLeast = [&](int32_t k) { return k<=0 ? Value::of(1) : boolean(atom(item,k)); };
      auto less    = [&](int32_t k) { return k<=0 ? Value::of(0) : boolean(join(Formula::Not,atom(item,k))); };
      switch(o) {
        case DaedalusOpcode::GTE: p.stack.push_back(atLeast(n));   return;
        case DaedalusOpcode::GT:  p.stack.push_back(atLeast(n+1)); return;
        case DaedalusOpcode::LT:  p.stack.push_back(less(n));      return;
        case DaedalusOpcode::LTE: p.stack.push_back(less(n+1));    return;
        case DaedalusOpcode::EQ:
        case DaedalusOpcode::NEQ: {
          Cond c = n<=0 ? join(Formula::Not,atom(item,1))
                        : join(Formula::And,atom(item,n),join(Formula::Not,atom(item,n+1)));
          if(o==DaedalusOpcode::NEQ)
            c = join(Formula::Not,c);
          p.stack.push_back(boolean(c));
          return;
          }
        default: break;
        }
      }
    // a truth value against TRUE or FALSE
    if((op==DaedalusOpcode::EQ || op==DaedalusOpcode::NEQ) &&
       ((a.type==Value::Bool && b.type==Value::Int) || (b.type==Value::Bool && a.type==Value::Int))) {
      const Cond c = a.type==Value::Bool ? a.cond : b.cond;
      const bool t = (a.type==Value::Bool ? b.i : a.i)!=0;
      p.stack.push_back(boolean(t==(op==DaedalusOpcode::EQ) ? c : join(Formula::Not,c)));
      return;
      }
    const bool taint = (a.type==Value::Unknown && a.taint) || (b.type==Value::Unknown && b.taint);
    p.stack.push_back(Value::open(taint));
    }

  void unary(Path& p, DaedalusOpcode op) {
    Value a = popValue(p);
    if(a.type==Value::Int) {
      int32_t r = a.i;
      if(op==DaedalusOpcode::NEGATE)    r = -r;
      else if(op==DaedalusOpcode::NOT)  r = !r;
      else if(op==DaedalusOpcode::CMPL) r = ~r;
      p.stack.push_back(Value::of(r));
      }
    else if(op==DaedalusOpcode::NOT && (a.type==Value::Bool || a.type==Value::Count))
      p.stack.push_back(boolean(join(Formula::Not,asCond(a))));
    else
      p.stack.push_back(Value::open(a.taint));
    }

  void store(Path& p, const Value& ref, Value v) {
    if(ref.type!=Value::Ref) {
      failed = true;
      return;
      }
    auto* s = script.find_symbol_by_index(ref.sym);
    if(s!=nullptr && s->type()==DaedalusDataType::INT && !s->is_member() && v.type==Value::Int &&
       s->name().find('.')==std::string::npos)
      p.writes[ref.sym] = v.i;
    p.store[{ref.sym,ref.idx}] = std::move(v);
    }

  void external(Path& p, const DaedalusSymbol& fn) {
    const auto name = lower(fn.name());
    if(name=="npc_hasitems") {
      const Value    item = popValue(p);
      const uint32_t who  = popNpc(p);
      if(who==hero && item.type==Value::Int && item.i>0) {
        Value v;
        v.type  = Value::Count;
        v.i     = item.i;
        v.taint = false;
        p.stack.push_back(v);
        } else {
        p.stack.push_back(Value::open(true));
        }
      return;
      }
    if(name=="npc_knowsinfo") {
      const Value    info = popValue(p);
      const uint32_t who  = popNpc(p);
      if(who!=0 && info.type==Value::Int) {
        const bool known = host.knowsInfo(who,uint32_t(info.i));
        if(known && who==hero)
          p.heard.insert(uint32_t(info.i));
        p.stack.push_back(Value::of(known ? 1 : 0));
        } else {
        p.stack.push_back(Value::open(true));
        }
      return;
      }
    // helpers that move items ask it: left open, every call of one would double the ways through the function
    if(name=="npc_isplayer") {
      const uint32_t who = popNpc(p);
      p.stack.push_back(who!=0 ? Value::of(who==hero ? 1 : 0) : Value::open(true));
      return;
      }
    if(name=="npc_isdead") {
      const uint32_t who = popNpc(p);
      p.stack.push_back(who!=0 ? Value::of(host.isDead(who) ? 1 : 0) : Value::open(true));
      return;
      }
    if(name=="hlp_getinstanceid") {
      const uint32_t who = popNpc(p);
      p.stack.push_back(who!=0 ? Value::of(int32_t(who)) : Value::open(true));
      return;
      }
    if(name=="hlp_getnpc") {
      p.stack.push_back(popValue(p));
      return;
      }
    if(name=="log_createtopic") {
      popValue(p);
      popValue(p);
      return;
      }
    if(name=="log_settopicstatus") {
      const Value status = popValue(p);
      const Value topic  = popValue(p);
      if(topic.type==Value::Str && status.type==Value::Int && status.i>0)
        p.logs.push_back({topic.s,status.i});
      return;
      }
    if(name=="log_addentry") {
      popValue(p);
      const Value topic = popValue(p);
      if(topic.type==Value::Str)
        p.logs.push_back({topic.s,0});
      return;
      }
    if(name=="info_addchoice") {
      const Value func = popValue(p);
      popValue(p);
      popValue(p);
      if(func.type==Value::Int)
        p.choices.push_back(uint32_t(func.i));
      return;
      }
    if(name=="info_clearchoices") {
      popValue(p);
      p.choices.clear();
      return;
      }
    if(name=="npc_removeinvitem" || name=="npc_removeinvitems") {
      if(name=="npc_removeinvitems")
        popValue(p);
      const Value    item = popValue(p);
      const uint32_t who  = popNpc(p);
      if(who==hero && item.type==Value::Int)
        p.gives.insert(uint32_t(item.i));
      if(fn.has_return())
        p.stack.push_back(Value::of(1));
      return;
      }

    for(uint32_t i=fn.count(); i>0; --i)
      pop(p);
    if(!fn.has_return())
      return;
    // where somebody stands and what time it is changes on its way to the dialog and is no matter of the quest
    static const std::string_view situation[] = {
      "npc_getdisttowp", "npc_getdisttonpc", "npc_getdisttoplayer", "npc_getdisttoitem", "npc_isinstate",
      "npc_isinplayersroom", "npc_cansee", "npc_canseenpc", "npc_canseenpcfreelos", "wld_istime", "wld_isday",
      "npc_refusetalk", "npc_hasnews", "npc_isinroutine", "npc_wasinstate", "npc_isonfp", "npc_isinfightmode",
      };
    const bool known = std::find(std::begin(situation),std::end(situation),name)!=std::end(situation);
    p.stack.push_back(Value::open(!known));
    }

  void finish(Path&& p) {
    if(!p.choices.empty()) {
      // one of the answers will be picked: every one is a way the dialog can go on
      bool any = false;
      for(auto c:p.choices) {
        if(p.answered.count(c))
          continue;
        auto* s = script.find_symbol_by_index(c);
        if(s==nullptr || s->address()==0)
          continue;
        Path n = p;
        n.answered.insert(c);
        n.choices.erase(std::remove(n.choices.begin(),n.choices.end(),c),n.choices.end());
        n.pc = s->address();
        n.stack.clear();
        n.calls.clear();
        todo.push_back(std::move(n));
        any = true;
        }
      if(any)
        return;
      }
    done.push_back(std::move(p));
    }

  // true: the path goes on
  bool step(Path& p, bool isCondition) {
    const auto ins  = script.instruction_at(p.pc);
    uint32_t   next = p.pc+ins.size;

    switch(ins.op) {
      case DaedalusOpcode::ADD:  case DaedalusOpcode::SUB:  case DaedalusOpcode::MUL:  case DaedalusOpcode::DIV:
      case DaedalusOpcode::MOD:  case DaedalusOpcode::OR:   case DaedalusOpcode::ANDB: case DaedalusOpcode::LT:
      case DaedalusOpcode::GT:   case DaedalusOpcode::LTE:  case DaedalusOpcode::EQ:   case DaedalusOpcode::NEQ:
      case DaedalusOpcode::GTE:  case DaedalusOpcode::ORR:  case DaedalusOpcode::AND:  case DaedalusOpcode::LSL:
      case DaedalusOpcode::LSR:
        binary(p,ins.op);
        break;
      case DaedalusOpcode::PLUS: case DaedalusOpcode::NEGATE: case DaedalusOpcode::NOT: case DaedalusOpcode::CMPL:
        unary(p,ins.op);
        break;
      case DaedalusOpcode::NOP:
        break;
      case DaedalusOpcode::PUSHI:
        p.stack.push_back(Value::of(ins.immediate));
        break;
      case DaedalusOpcode::PUSHV:
      case DaedalusOpcode::PUSHVI:
      case DaedalusOpcode::PUSHVV: {
        Value v;
        v.type  = Value::Ref;
        v.taint = false;
        v.sym   = ins.symbol;
        v.idx   = ins.op==DaedalusOpcode::PUSHVV ? ins.index : 0;
        v.ctx   = p.context;
        p.stack.push_back(v);
        break;
        }
      case DaedalusOpcode::GMOVI: {
        Value v;
        v.type = Value::Ref;
        v.sym  = ins.symbol;
        p.stack.push_back(v);
        p.context = popNpc(p);
        break;
        }
      case DaedalusOpcode::MOVI: case DaedalusOpcode::MOVVF: case DaedalusOpcode::MOVF: case DaedalusOpcode::MOVS:
      case DaedalusOpcode::MOVSS: {
        const Value ref = pop(p);
        store(p,ref,popValue(p));
        break;
        }
      case DaedalusOpcode::MOVVI: {
        const Value    ref = pop(p);
        const uint32_t who = popNpc(p);
        store(p,ref,who!=0 ? Value::of(int32_t(who)) : Value::open(true));
        break;
        }
      case DaedalusOpcode::ADDMOVI: case DaedalusOpcode::SUBMOVI: case DaedalusOpcode::MULMOVI:
      case DaedalusOpcode::DIVMOVI: {
        const Value ref = pop(p);
        const Value v   = popValue(p);
        const Value old = load(ref,p);
        Value       r   = Value::open(true);
        if(old.type==Value::Int && v.type==Value::Int) {
          if(ins.op==DaedalusOpcode::ADDMOVI)      r = Value::of(old.i+v.i);
          else if(ins.op==DaedalusOpcode::SUBMOVI) r = Value::of(old.i-v.i);
          else if(ins.op==DaedalusOpcode::MULMOVI) r = Value::of(old.i*v.i);
          else if(v.i!=0)                          r = Value::of(old.i/v.i);
          }
        store(p,ref,r);
        break;
        }
      case DaedalusOpcode::B:
        next = ins.address;
        break;
      case DaedalusOpcode::BZ: {
        if(p.stack.empty()) {
          failed = true;
          return false;
          }
        Value v = load(p.stack.back(),p);
        int   r = -1;
        if(v.type==Value::Int) {
          r = v.i!=0;
          } else {
          const Cond     c    = asCond(v);
          const Formula* leaf = nullptr;
          p.stack.back() = boolean(c);
          while((r = eval(*c,p,leaf))<0) {
            // take both ways: the other one decides the same leaf the other way
            Path other = p;
            if(leaf->op==Formula::Atom) {
              p.atoms    [{leaf->id,leaf->count}] = true;
              other.atoms[{leaf->id,leaf->count}] = false;
              } else {
              p.unknowns    [leaf->id] = true;
              other.unknowns[leaf->id] = false;
              p.tainted     = p.tainted     || leaf->taint;
              other.tainted = other.tainted || leaf->taint;
              }
            todo.push_back(std::move(other));
            if(todo.size()+done.size()>MaxPaths) {
              failed = true;
              return false;
              }
            }
          }
        p.stack.pop_back();
        if(r==0)
          next = ins.address;
        break;
        }
      case DaedalusOpcode::BL: {
        auto* s = script.find_symbol_by_address(ins.address);
        if(s!=nullptr && lower(s->name())=="b_giveinvitems" && s->count()==4) {
          popValue(p);
          const Value    item = popValue(p);
          popNpc(p);
          const uint32_t from = popNpc(p);
          if(from==hero && item.type==Value::Int)
            p.gives.insert(uint32_t(item.i));
          if(s->has_return())
            p.stack.push_back(Value::of(1));
          break;
          }
        if(s!=nullptr && (housekeeping.count(s->address()) || (!s->has_return() && !relevant.count(s->address())))) {
          for(uint32_t i=s->count(); i>0; --i)
            pop(p);
          if(s->has_return())
            p.stack.push_back(Value::open(true));
          break;
          }
        if(p.calls.size()>=MaxDepth) {
          failed = true;
          return false;
          }
        Frame frame;
        frame.ret   = next;
        frame.depth = SIZE_MAX;
        if(s!=nullptr && p.stack.size()>=s->count()) {
          frame.depth = p.stack.size()-s->count();
          frame.value = s->has_return();
          }
        p.calls.push_back(frame);
        next = ins.address;
        break;
        }
      case DaedalusOpcode::BE: {
        auto* s = script.find_symbol_by_index(ins.symbol);
        if(s==nullptr) {
          failed = true;
          return false;
          }
        external(p,*s);
        break;
        }
      case DaedalusOpcode::RSR: {
        if(!p.calls.empty()) {
          const Frame frame = p.calls.back();
          next = frame.ret;
          p.calls.pop_back();
          if(frame.depth!=SIZE_MAX) {
            // the result is read now: a local of the function is written again by the next call
            Value result = Value::open(true);
            if(frame.value && p.stack.size()>frame.depth)
              result = load(p.stack.back(),p);
            p.stack.resize(frame.depth);
            if(frame.value)
              p.stack.push_back(std::move(result));
            }
          break;
          }
        if(!isCondition) {
          finish(std::move(p));
          return false;
          }
        const Value v = p.stack.empty() ? Value::of(0) : load(p.stack.back(),p);
        if(v.type==Value::Int) {
          p.result = v.i!=0;
          done.push_back(std::move(p));
          return false;
          }
        const Cond     c    = asCond(v);
        const Formula* leaf = nullptr;
        p.stack.back() = boolean(c);
        const int r = eval(*c,p,leaf);
        if(r>=0) {
          p.result = r!=0;
          done.push_back(std::move(p));
          return false;
          }
        Path other = p;
        if(leaf->op==Formula::Atom) {
          p.atoms    [{leaf->id,leaf->count}] = true;
          other.atoms[{leaf->id,leaf->count}] = false;
          } else {
          p.unknowns    [leaf->id] = true;
          other.unknowns[leaf->id] = false;
          p.tainted     = p.tainted     || leaf->taint;
          other.tainted = other.tainted || leaf->taint;
          }
        todo.push_back(std::move(other));
        return true; // the same instruction again
        }
      default:
        failed = true;
        return false;
      }
    p.pc = next;
    return true;
    }

  // all ways through the function; false if it could not be followed to the end
  bool walk(uint32_t function, bool isCondition) {
    auto* fn = script.find_symbol_by_index(function);
    if(fn==nullptr || fn->address()==0)
      return false;
    Path start;
    start.pc = fn->address();
    todo.push_back(std::move(start));
    while(!todo.empty() && !failed) {
      Path p = std::move(todo.back());
      todo.pop_back();
      while(!failed && step(p,isCondition)) {
        if(++steps>MaxSteps || p.pc>=script.size())
          failed = true;
        }
      if(todo.size()+done.size()>MaxPaths)
        failed = true;
      }
    return !failed;
    }
  };

QuestNeeds::QuestNeeds(zenkit::DaedalusScript& script, std::vector<Dialog> dialogs)
  :script(script), dialogs(std::move(dialogs)) {
  }

std::string QuestNeeds::str(uint32_t symbol) {
  auto* s = script.find_symbol_by_index(symbol);
  if(s==nullptr || s->type()!=DaedalusDataType::STRING || s->is_member() || s->count()==0)
    return "";
  return s->get_string();
  }

void QuestNeeds::scanCode(uint32_t function, Scan& s, std::set<uint32_t>& visited) {
  auto* fn = script.find_symbol_by_index(function);
  if(fn==nullptr || fn->address()==0 || !visited.insert(function).second || visited.size()>200)
    return;

  uint32_t end    = fn->address();
  uint32_t lastI  = 0;
  uint32_t lastS  = 0;
  for(uint32_t pc=fn->address(), n=0; n<20000 && pc<script.size(); ++n) {
    const auto ins = script.instruction_at(pc);
    if(ins.op==DaedalusOpcode::B || ins.op==DaedalusOpcode::BZ)
      end = std::max(end,uint32_t(ins.address));
    if(ins.op==DaedalusOpcode::RSR && pc>=end)
      break;
    switch(ins.op) {
      case DaedalusOpcode::PUSHI:
        lastI = uint32_t(ins.immediate);
        break;
      case DaedalusOpcode::PUSHV:
        if(auto* v = script.find_symbol_by_index(ins.symbol)) {
          if(v->type()==DaedalusDataType::STRING) {
            s.strings.insert(ins.symbol);
            lastS = ins.symbol;
            }
          else if(v->type()==DaedalusDataType::INT && !v->is_member() && !v->is_const()) {
            s.ints.insert(ins.symbol);
            }
          }
        break;
      case DaedalusOpcode::BE:
        if(auto* e = script.find_symbol_by_index(ins.symbol)) {
          const auto name = lower(e->name());
          if(name=="npc_hasitems")
            s.items = true;
          else if(name=="npc_knowsinfo")
            s.knows = true;
          else if(name=="npc_removeinvitem" || name=="npc_removeinvitems")
            s.takes = true;
          else if(name=="ai_output")
            s.outputs.push_back(str(lastS));
          else if(name=="info_addchoice")
            scanCode(lastI,s,visited);
          }
        break;
      case DaedalusOpcode::BL:
        // a function that closes all topics at once would make every dialog that calls it speak of every quest
        if(auto* f = script.find_symbol_by_address(ins.address)) {
          if(lower(f->name())=="b_giveinvitems")
            s.takes = true;
          if(!housekeeping.count(f->address()))
            scanCode(f->index(),s,visited);
          }
        break;
      default:
        break;
      }
    pc += ins.size;
    }
  }

const QuestNeeds::Scan& QuestNeeds::scan(uint32_t function) {
  auto it = scans.find(function);
  if(it!=scans.end())
    return it->second;
  Scan s;
  std::set<uint32_t> visited;
  scanCode(function,s,visited);
  return scans.emplace(function,std::move(s)).first->second;
  }

// once for the scripts: the MIS_ variables that are named like a topic, and which functions to follow
void QuestNeeds::linkTopics() {
  if(linked)
    return;
  linked = true;

  std::map<std::string,uint32_t> mis;
  std::vector<uint32_t>          functions;
  for(uint32_t i=0; i<script.symbols().size(); ++i) {
    auto* s    = script.find_symbol_by_index(i);
    auto  name = lower(s->name());
    if(s->type()==DaedalusDataType::INT && !s->is_const() && !s->is_member() && name.starts_with("mis_"))
      mis[name.substr(4)] = i;
    if(s->type()==DaedalusDataType::FUNCTION && s->is_const() && !s->is_external() && s->address()!=0)
      functions.push_back(i);
    }
  for(uint32_t i=0; i<script.symbols().size(); ++i) {
    auto* s    = script.find_symbol_by_index(i);
    auto  name = lower(s->name());
    if(s->type()!=DaedalusDataType::STRING || !name.starts_with("topic_"))
      continue;
    auto it = mis.find(name.substr(6));
    if(it!=mis.end() && !str(i).empty())
      misTopic[it->second].insert(str(i));
    }

  // which functions write to the quest log themselves, and which can matter for a quest at all
  std::set<uint32_t>                                  writers;
  std::unordered_map<uint32_t,std::vector<uint32_t>>  calls;
  std::unordered_map<uint32_t,int>                    direct;  // writes to the log in the function itself
  for(auto f:functions) {
    auto*    fn  = script.find_symbol_by_index(f);
    uint32_t end = fn->address();
    uint32_t var = 0; // the last operand
    for(uint32_t pc=fn->address(), n=0; n<20000 && pc<script.size(); ++n) {
      const auto ins = script.instruction_at(pc);
      if(ins.op==DaedalusOpcode::B || ins.op==DaedalusOpcode::BZ)
        end = std::max(end,uint32_t(ins.address));
      if(ins.op==DaedalusOpcode::RSR && pc>=end)
        break;
      if(ins.op==DaedalusOpcode::PUSHV) {
        var = ins.symbol;
        }
      else if(ins.op==DaedalusOpcode::MOVI) {
        auto* v = script.find_symbol_by_index(var);
        if(v!=nullptr && lower(v->name()).starts_with("mis_"))
          relevant.insert(fn->address());
        }
      else if(ins.op==DaedalusOpcode::BL) {
        calls[fn->address()].push_back(ins.address);
        auto* e = script.find_symbol_by_address(ins.address);
        if(e!=nullptr && lower(e->name())=="b_giveinvitems")
          relevant.insert(fn->address());
        }
      else if(ins.op==DaedalusOpcode::BE) {
        auto*      e    = script.find_symbol_by_index(ins.symbol);
        const auto name = e!=nullptr ? lower(e->name()) : std::string();
        if(name=="log_settopicstatus" || name=="log_addentry") {
          writers.insert(fn->address());
          ++direct[fn->address()];
          }
        if(name=="log_settopicstatus" || name=="log_addentry" || name=="info_addchoice" || name=="info_clearchoices" ||
           name=="npc_removeinvitem" || name=="npc_removeinvitems")
          relevant.insert(fn->address());
        }
      pc += ins.size;
      }
    }
  for(bool more=true; more;) {
    more = false;
    for(auto& [from,to]:calls)
      if(!relevant.count(from) && std::any_of(to.begin(),to.end(),[&](uint32_t c){ return relevant.count(c)!=0; }))
        more = relevant.insert(from).second || more;
    }

  // a function that closes or opens topics by the dozen (a change of chapter, a trainer) is nothing one dialog is about
  std::set<uint32_t> dialogCode;
  for(auto& d:dialogs)
    if(auto* s = script.find_symbol_by_index(d.function))
      dialogCode.insert(s->address());
  for(auto f:functions) {
    const uint32_t from = script.find_symbol_by_index(f)->address();
    if(dialogCode.count(from))
      continue;
    int n = direct.count(from) ? direct[from] : 0;
    if(auto it = calls.find(from); it!=calls.end())
      n += int(std::count_if(it->second.begin(),it->second.end(),[&](uint32_t c){ return writers.count(c)!=0; }));
    if(n>MaxWrites)
      housekeeping.insert(from);
    }
  }

// the MIS_ variable of a topic, from the dialog that starts both: any helper of the scripts may do the writing
void QuestNeeds::linkTopic(std::string_view topic, uint32_t hero, Host& host) {
  for(auto& d:dialogs) {
    if(startsSeen.count(d.function))
      continue;
    const Scan& is = scan(d.function);
    if(std::none_of(is.strings.begin(),is.strings.end(),[&](uint32_t i){ return str(i)==topic; }))
      continue;
    startsSeen.insert(d.function);
    Walker info(script,host,housekeeping,relevant,hero,d.npc);
    if(!info.walk(d.function,false)) {
      unwalkable.insert(d.function);
      continue;
      }
    for(auto& p:info.done) {
      std::set<std::string_view> running;
      std::set<uint32_t>         started;
      for(auto& l:p.logs)
        if(l.status==LOG_RUNNING)
          running.insert(l.topic);
      for(auto& [var,value]:p.writes)
        if(value==LOG_RUNNING && lower(script.find_symbol_by_index(var)->name()).starts_with("mis_"))
          started.insert(var);
      if(running.size()==1 && started.size()==1)
        misTopic[*started.begin()].insert(std::string(*running.begin()));
      }
    }
  }

bool QuestNeeds::touches(const Scan& s, std::string_view topic) {
  for(auto i:s.strings)
    if(str(i)==topic)
      return true;
  for(auto i:s.ints) {
    auto it = misTopic.find(i);
    if(it!=misTopic.end() && it->second.count(std::string(topic)))
      return true;
    }
  return false;
  }

static QuestNeeds::Option optionOf(const std::map<std::pair<uint32_t,int32_t>,bool>& a,
                                   const std::map<std::pair<uint32_t,int32_t>,bool>& b) {
  std::map<uint32_t,int32_t> m;
  for(auto* atoms:{&a,&b})
    for(auto& [k,v]:*atoms)
      if(v)
        m[k.first] = std::max(m[k.first],k.second);
  QuestNeeds::Option ret;
  for(auto& [item,count]:m)
    ret.push_back({item,count});
  return ret;
  }

static bool contradicts(const Path& a, const Path& b) {
  for(auto& [k,v]:a.atoms)
    for(auto& [k2,v2]:b.atoms)
      if(k.first==k2.first && v && !v2 && k.second>=k2.second)
        return true;
  return false;
  }

std::vector<QuestNeeds::Need> QuestNeeds::needs(std::string_view topic, uint32_t hero, Host& host) {
  linkTopics();
  linkTopic(topic,hero,host);

  auto ofTopic = [&](uint32_t var) {
    auto it = misTopic.find(var);
    return it!=misTopic.end() && it->second.count(std::string(topic));
    };

  // the topics a way through a dialog writes to
  auto written = [&](const std::vector<Path>& paths, std::set<std::string>& out) {
    for(auto& p:paths) {
      for(auto& l:p.logs)
        out.insert(l.topic);
      for(auto& [var,value]:p.writes) {
        auto it = misTopic.find(var);
        if(it!=misTopic.end())
          out.insert(it->second.begin(),it->second.end());
        else if(lower(script.find_symbol_by_index(var)->name()).starts_with("mis_"))
          out.insert(""); // some quest, not known which
        }
      }
    };
  std::map<uint32_t,std::set<std::string>> byInfo; // written() of dialogs a condition asks about
  auto topicsOf = [&](uint32_t info, uint32_t npc) -> const std::set<std::string>& {
    auto it = byInfo.find(info);
    if(it!=byInfo.end())
      return it->second;
    auto& out = byInfo[info];
    for(auto& d:dialogs) {
      if(d.info!=info || d.npc!=npc)
        continue;
      Walker w(script,host,housekeeping,relevant,hero,d.npc);
      if(w.walk(d.function,false))
        written(w.done,out);
      }
    return out;
    };

  std::vector<Need> ret;
  for(auto& d:dialogs) {
    const Scan& cs = scan(d.condition);
    const Scan& is = scan(d.function);
    if(!cs.items && !is.items)
      continue;
    // a dialog that names no quest can still be the delivery one has agreed on, see below
    const bool named = touches(cs,topic) || touches(is,topic);
    if(!named && (d.permanent || !cs.knows || !is.takes))
      continue;
    if(unwalkable.count(d.function))
      continue;
    if((!d.permanent && host.knowsInfo(hero,d.info)) || host.isDead(d.npc))
      continue;

    Walker cond(script,host,housekeeping,relevant,hero,d.npc);
    if(!cond.walk(d.condition,true))
      continue;

    std::vector<const Path*> open;
    for(auto& p:cond.done)
      if(p.result && !p.tainted)
        open.push_back(&p);
    if(open.empty())
      continue;

    // follow-up: the condition asks for an earlier talk with the same person, which wrote to this quest and no other
    bool follows = false;
    if(!named) {
      std::set<std::string> before;
      for(auto* p:open)
        for(auto i:p->heard) {
          auto& t = topicsOf(i,d.npc);
          before.insert(t.begin(),t.end());
          }
      follows = before.size()==1 && *before.begin()==topic;
      if(!follows)
        continue;
      }

    Walker info(script,host,housekeeping,relevant,hero,d.npc);
    if(!info.walk(d.function,false)) {
      unwalkable.insert(d.function);
      continue;
      }
    // such a delivery writes nothing itself, else what it writes says where it belongs
    if(follows) {
      std::set<std::string> own;
      written(info.done,own);
      if(!own.empty())
        continue;
      }

    // the scan reads all helpers and finds more than this dialog does. Belonging to the topic is: a way through it
    // writes there, or the condition itself reads the MIS_ variable of the topic
    bool belongs = follows;
    for(auto& p:info.done) {
      for(auto& l:p.logs)
        belongs |= l.topic==topic;
      for(auto& [var,value]:p.writes)
        belongs |= ofTopic(var);
      }
    for(auto var:cs.ints)
      belongs |= ofTopic(var);
    if(!belongs)
      continue;
    // the dialog that sets the topic running gives the quest: what it asks for is no part of the quest yet
    bool gives = false;
    for(auto& p:info.done)
      for(auto& l:p.logs)
        gives |= l.topic==topic && l.status==LOG_RUNNING;
    if(gives)
      continue;

    // how far a way through the dialog brings the topic: 3 ends it, 2 takes the items, 1 writes an entry
    auto strength = [&](const Path& p, const Option& o) {
      int s = 0;
      for(auto& l:p.logs)
        if(l.topic==topic)
          s = std::max(s, (l.status==LOG_SUCCESS || l.status==LOG_FAILED) ? 3 : 1);
      for(auto& [var,value]:p.writes)
        if(ofTopic(var))
          s = std::max(s, value==LOG_SUCCESS ? 3 : 1);
      for(auto& i:o)
        if(p.gives.count(i.item))
          s = std::max(s, 2);
      return s;
      };

    struct Way { Option option; int strength; };
    std::vector<Way> ways;
    int              best = 0;
    for(auto* c:open)
      for(auto& p:info.done) {
        if(contradicts(*c,p))
          continue;
        Way w;
        w.option   = optionOf(c->atoms,p.atoms);
        w.strength = strength(p,w.option);
        // a follow-up counts only where it takes all it asks for
        if(follows && !std::all_of(w.option.begin(),w.option.end(),[&](const Item& i){ return p.gives.count(i.item)!=0; }))
          w.strength = 0;
        if(!w.option.empty())
          best = std::max(best,w.strength);
        ways.push_back(std::move(w));
        }
    // a shop or a teacher stays in the menu: there an entry alone is not enough
    if(best==0 || (d.permanent && best<2))
      continue;


    std::vector<Option> options;
    bool                free = false;
    for(auto& w:ways) {
      if(w.strength<best)
        continue;
      if(w.option.empty())
        free = true; else
        options.push_back(w.option);
      }
    if(free)
      continue;
 // the same is to be had without the items

    // drop the ways that ask for all of another one and more
    std::sort(options.begin(),options.end());
    options.erase(std::unique(options.begin(),options.end()),options.end());
    auto covers = [](const Option& big, const Option& small) {
      return std::all_of(small.begin(),small.end(),[&](const Item& s){
        return std::any_of(big.begin(),big.end(),[&](const Item& b){ return b.item==s.item && b.count>=s.count; });
        });
      };
    std::vector<Option> least;
    for(size_t i=0; i<options.size(); ++i) {
      bool more = false;
      for(size_t r=0; r<options.size(); ++r)
        more |= r!=i && covers(options[i],options[r]);
      if(!more)
        least.push_back(options[i]);
      }
    if(least.empty() || least.size()>3)
      continue; // too many ways to name them

    auto it = std::find_if(ret.begin(),ret.end(),[&](const Need& n){ return n.options==least; });
    if(it==ret.end())
      ret.push_back({std::move(least),{d.info}}); else
      it->dialogs.push_back(d.info);
    }
  return ret;
  }

std::string QuestNeeds::heard(std::string_view topic, const std::vector<std::string>& entries, uint32_t hero, Host& host) {
  linkTopics();
  std::string ret;
  for(auto& e:entries)
    ret += e+'\n';
  for(auto& d:dialogs) {
    if(!host.knowsInfo(hero,d.info))
      continue;
    const Scan& is = scan(d.function);
    if(!touches(is,topic))
      continue;
    for(auto& o:is.outputs)
      ret += host.dialogLine(o)+'\n';
    }
  return ret;
  }

bool QuestNeeds::namedIn(std::string_view heard, std::string_view name) {
  return mentions(fold(heard),fold(name));
  }

auto QuestNeeds::marks(std::string_view topic, const std::vector<std::string>& entries, uint32_t hero, Host& host,
                       bool all, bool guess, const std::vector<uint32_t>& carried) -> std::vector<Mark> {
  std::vector<Mark> ret;
  const auto list = needs(topic,hero,host); // links the topic, before heard()
  const auto said = heard(topic,entries,hero,host);
  const auto text = fold(said);
  auto find = [&](uint32_t item) {
    return std::find_if(ret.begin(),ret.end(),[&](const Mark& i){ return i.item==item; });
    };
  for(auto& need:list)
    for(auto& option:need.options)
      for(auto& i:option) {
        // as in the journal: nothing nobody has spoken of, unless all is to be told
        if(!all && !mentions(text,fold(host.itemName(i.item))))
          continue;
        auto at = find(i.item);
        if(at==ret.end())
          ret.push_back({i.item,i.count,false}); else
          at->count = std::max(at->count,i.count);
        }
  // where the scripts say what is wanted, a name in the journal adds nothing
  if(!guess || !list.empty())
    return ret;
  for(auto item:carried)
    if(find(item)==ret.end() && namedStrictly(said,host.itemName(item)))
      ret.push_back({item,0,true});
  return ret;
  }

std::string QuestNeeds::text(std::string_view topic, const std::vector<std::string>& entries, uint32_t hero,
                             Host& host, Mode mode, const Labels& labels) {
  if(mode==Mode::Off)
    return "";
  const auto list = needs(topic,hero,host);
  if(list.empty())
    return "";

  const std::string said = mode==Mode::Mentioned ? heard(topic,entries,hero,host) : std::string();

  std::vector<std::string> lines;
  for(auto& n:list) {
    std::string line;
    bool        satisfied = false;
    for(auto& o:n.options) {
      std::string part;
      bool        all = true;
      for(auto& i:o) {
        const int have = host.itemCount(i.item);
        all &= have>=i.count;
        const auto name = host.itemName(i.item);
        if(name.empty() || (mode==Mode::Mentioned && !namedIn(said,name)))
          continue;
        if(!part.empty())
          part += ", ";
        part += name;
        part += ' ';
        part += std::to_string(std::min(have,i.count));
        part += labels.of;
        part += std::to_string(i.count);
        }
      satisfied |= all;
      if(part.empty())
        continue;
      if(!line.empty())
        line += labels.orr;
      line += part;
      }
    if(satisfied || line.empty())
      continue;
    if(std::find(lines.begin(),lines.end(),line)==lines.end())
      lines.push_back(std::move(line));
    }
  // that many different wishes under one topic are not what the player has to bring
  if(lines.size()>4)
    return "";

  std::string ret;
  for(auto& l:lines) {
    if(!ret.empty())
      ret += '\n';
    ret += labels.head;
    ret += l;
    }
  return ret;
  }
