// The pure parts of the mod functions: script patches (utils/datpatch.h) and timers (game/modtimers.h)
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/game/modtimers.h"
#include "../../common/utils/datpatch.h"

static void check(bool ok, const char* what) {
  if(ok)
    return;
  std::fprintf(stderr,"failed: %s\n",what);
  std::exit(1);
  }

static void number(std::vector<uint8_t>& out, uint64_t v, size_t n) {
  for(size_t i=0; i<n; ++i)
    out.push_back(uint8_t(v>>(8*i)));
  }

static std::vector<uint8_t> bytes(std::string_view s) {
  return std::vector<uint8_t>(s.begin(),s.end());
  }

static void datPatch() {
  const auto base = bytes("the original scripts of the game");
  const auto want = bytes("the changed scripts of the mod");

  auto patch = bytes(DatPatch::Magic);
  number(patch,base.size(),8);
  number(patch,DatPatch::hash(base.data(),base.size()),8);
  number(patch,want.size(),8);
  number(patch,DatPatch::hash(want.data(),want.size()),8);
  auto copy = [&](uint32_t off, uint32_t len) { number(patch,0,1); number(patch,off,4); number(patch,len,4); };
  auto add  = [&](std::string_view s) {
    number(patch,1,1);
    number(patch,s.size(),4);
    patch.insert(patch.end(),s.begin(),s.end());
    };
  copy(0,4);
  add("changed");
  copy(12,16);
  add("mod");
  number(patch,2,1);

  std::vector<uint8_t> out;
  check(DatPatch::apply(base,patch,out)==nullptr && out==want, "patch gives the file");

  auto other = base;
  other[0] = 'T';
  check(DatPatch::apply(other,patch,out)!=nullptr && out.empty(), "another base is refused");
  for(size_t n=0; n<patch.size(); ++n) {
    auto cut = patch;
    cut.resize(n);
    check(DatPatch::apply(base,cut,out)!=nullptr, "a cut off patch is refused");
    }
  auto wild = patch;
  wild[DatPatch::Magic.size()+32+1] = 200; // offset of the first copy, past the end of the base
  check(DatPatch::apply(base,wild,out)!=nullptr, "a copy past the end is refused");
  // FNV-1a of the reference: https://www.rfc-editor.org/rfc/rfc9923
  check(DatPatch::hash(base.data(),0)==0xcbf29ce484222325ull, "hash of nothing");
  const uint8_t a = 'a';
  check(DatPatch::hash(&a,1)==0xaf63dc4c8601ec8cull, "hash of a");
  }

static void timers() {
  ModTimers t;
  t.start("WAVE",1000,500);
  t.start("ONCE",300,0);
  check(t.advance(299).empty(), "not yet");
  auto due = t.advance(1);
  check(due.size()==1 && due[0]=="ONCE" && !t.running("ONCE"), "a timer without period runs once");
  check(t.advance(699).empty() && t.advance(1).size()==1, "first call after the delay");
  check(t.advance(499).empty() && t.advance(1).size()==1, "then after the period");
  check(t.advance(5000).size()==1, "a long frame calls once");
  check(t.advance(1).empty(), "and does not catch up");
  t.start("WAVE",100,0);
  check(t.list.size()==1 && t.list[0].left==100, "the same name replaces");
  t.stop("WAVE");
  check(t.list.empty(), "stop");
  }

int main() {
  datPatch();
  timers();
  return 0;
  }
