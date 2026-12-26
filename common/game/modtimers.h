#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// The timers a script of a mod has started (OG_TimerStart): by name of the function to call. Saved with the world.
// Nothing here knows the engine, see tests/controller
struct ModTimers {
  struct Timer {
    std::string name;       // upper case
    uint64_t    left   = 0; // ms of game time until the next call
    uint64_t    period = 0; // ms, 0 calls once
    };
  std::vector<Timer> list;

  void start(const std::string& name, int delayMs, int periodMs) {
    stop(name);
    list.push_back({name, uint64_t(std::max(delayMs,0)), uint64_t(std::max(periodMs,0))});
    }

  void stop(const std::string& name) {
    std::erase_if(list, [&name](const Timer& t) { return t.name==name; });
    }

  bool running(const std::string& name) const {
    return std::any_of(list.begin(), list.end(), [&name](const Timer& t) { return t.name==name; });
    }

  // Names that are due after dt ms, each once at most: a long frame does not call a timer several times
  std::vector<std::string> advance(uint64_t dt) {
    std::vector<std::string> due;
    for(size_t i=0; i<list.size();) {
      auto& t = list[i];
      if(t.left>dt) {
        t.left -= dt;
        ++i;
        continue;
        }
      due.push_back(t.name);
      if(t.period==0) {
        list.erase(list.begin()+ptrdiff_t(i));
        continue;
        }
      const uint64_t over = dt-t.left;
      t.left = over<t.period ? t.period-over : t.period;
      ++i;
      }
    return due;
    }
  };
