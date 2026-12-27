// Runs every function of the compiled scripts dry, as LearnPreview does for a choice of a dialog, and lists
// those that cost learning points, with the price and the change for a hero of a few levels.
#include <zenkit/DaedalusVm.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/addon/daedalus.hh>

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "game/learnpreview.h"

struct Host : LearnPreview::Host {
  int talentSkill(const zenkit::DaedalusInstance&, int) override { return 0; }
  int talentValue(const zenkit::DaedalusInstance&, int) override { return 0; }
  int itemCount(const zenkit::DaedalusInstance&, uint32_t) override { return 0; }
  bool knowsInfo(uint32_t, uint32_t) override { return false; }
  bool isDead(const zenkit::DaedalusInstance&) override { return false; }
  std::shared_ptr<zenkit::DaedalusInstance> npc(uint32_t) override { return nullptr; }
  };

int main(int argc, char** argv) {
  if(argc<2)
    return 2;
  bool verbose = false;
  const char* dat = nullptr;
  for(int i=2; i<argc; ++i)
    if(std::strcmp(argv[i],"-v")==0) verbose = true; else dat = argv[i];

  zenkit::DaedalusScript file;
  if(dat!=nullptr) {
    zenkit::Vfs vfs;
    vfs.mount_disk(std::string(argv[1]));
    auto* node = vfs.find(dat);
    if(node==nullptr) {
      std::printf("%s is not in the archive\n",dat);
      return 2;
      }
    auto rd = node->open_read();
    file.load(rd.get());
    } else {
    auto rd = zenkit::Read::from(std::string(argv[1]));
    file.load(rd.get());
    }
  zenkit::DaedalusVm vm(std::move(file));
  zenkit::INpc::register_(vm);

  auto* heroSym = vm.find_symbol_by_name("PC_HERO");
  auto  hero    = vm.allocate_instance<zenkit::INpc>(heroSym);
  auto  self    = vm.allocate_instance<zenkit::INpc>(vm.find_symbol_by_name("SELF"));
  for(auto n:{"OTHER","HERO"})
    vm.find_symbol_by_name(n)->set_instance(hero);
  vm.find_symbol_by_name("SELF")->set_instance(self);
  auto*          g    = vm.find_symbol_by_name("ITMI_GOLD");
  const uint32_t gold = g!=nullptr ? g->index() : 0;

  struct State { int lp, attr, hit; };
  int failedAsking = 0, teaching = 0;
  Host host;
  for(const State st : {State{100,10,10}, State{100,60,45}, State{3,95,80}}) {
    hero->lp = st.lp;
    for(auto& a:hero->attribute) a = st.attr;
    for(auto& h:hero->hitchance) h = st.hit;
    std::printf("--- lp %d, attributes %d, hit chance %d\n",st.lp,st.attr,st.hit);
    for(uint32_t i=0; i<vm.symbols().size(); ++i) {
      auto* s = vm.find_symbol_by_index(i);
      if(s->type()!=zenkit::DaedalusDataType::FUNCTION || !s->is_const() || s->count()!=0 || s->has_return() ||
         s->is_external() || s->name().find('.')!=std::string::npos)
        continue;
      auto r = LearnPreview::simulate(vm,i,hero,gold,host);
      if(!r.followed && r.asksLp) {
        ++failedAsking;
        std::printf("? %s\n",s->name().c_str());
        }
      if(!r.followed || r.lpCost<=0)
        continue;
      ++teaching;
      if(!verbose && st.attr!=10)
        continue;
      std::printf("%s: lp %d gold %d",s->name().c_str(),r.lpCost,r.goldCost);
      for(auto& c:r.changes) {
        static const char* kind[] = {"attr","hit","skill","value"};
        std::printf("  %s[%d] %d->%d",kind[int(c.kind)],c.index,c.before,c.after);
        }
      std::printf("\n");
      }
    // nothing was written
    for(auto a:hero->attribute)
      if(a!=st.attr) return 1;
    if(hero->lp!=st.lp) return 1;
    }
  std::printf("teaching runs: %d, asked for LP but not followed: %d\n",teaching,failedAsking);
  return 0;
  }
