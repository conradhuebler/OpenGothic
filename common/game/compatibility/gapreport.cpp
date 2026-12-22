#include "gapreport.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

namespace {
struct Entry {
  uint64_t    count = 0;
  std::string where;
  };

struct State {
  std::mutex                                        sync;
  std::map<std::pair<std::string,std::string>,Entry> gaps;
  std::function<std::string()>                      context;
  bool                                              loaded = false;
  bool                                              dirty  = false;
  };

State& state() {
  static State s;
  return s;
  }

const char* const file = "gaps.tsv";

// kind, what, count, script function
void load(State& s) {
  s.loaded = true;
  std::ifstream in(file);
  for(std::string line; std::getline(in,line);) {
    std::istringstream row(line);
    std::string kind, what, count, where;
    if(!std::getline(row,kind,'\t') || !std::getline(row,what,'\t') || !std::getline(row,count,'\t'))
      continue;
    std::getline(row,where,'\t');
    auto& e = s.gaps[{kind,what}];
    e.count += std::strtoull(count.c_str(),nullptr,10);
    e.where  = where;
    }
  }

std::string clean(std::string_view s) {
  std::string ret(s.substr(0,200));
  for(auto& c:ret)
    if(c=='\t' || c=='\n' || c=='\r')
      c = ' ';
  return ret;
  }
}

void GapReport::add(std::string_view kind, std::string_view what) {
  auto&                       s = state();
  std::lock_guard<std::mutex> guard(s.sync);
  if(!s.loaded)
    load(s);
  if(s.gaps.size()>=4000)
    return;
  auto& e = s.gaps[{clean(kind),clean(what)}];
  if(e.where.empty() && s.context)
    e.where = clean(s.context());
  ++e.count;
  s.dirty = true;
  }

void GapReport::add(std::string_view kind, uint32_t address) {
  char buf[16] = {};
  std::snprintf(buf,sizeof(buf),"0x%x",address);
  add(kind,std::string_view(buf));
  }

void GapReport::setContext(std::function<std::string()> f) {
  auto&                       s = state();
  std::lock_guard<std::mutex> guard(s.sync);
  s.context = std::move(f);
  }

void GapReport::flush() {
  auto&                       s = state();
  std::lock_guard<std::mutex> guard(s.sync);
  if(!s.dirty)
    return;
  std::ofstream out(file,std::ios::trunc);
  for(auto& [key,e]:s.gaps)
    out << key.first << '\t' << key.second << '\t' << e.count << '\t' << e.where << '\n';
  s.dirty = false;
  }
