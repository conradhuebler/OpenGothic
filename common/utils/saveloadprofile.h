#pragma once

#include <Tempest/Log>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace SaveLoadProfile {

using Clock = std::chrono::steady_clock;

inline bool enabled() {
  static const bool value = [] {
    std::error_code error;
    return std::filesystem::exists("profile-save-load", error);
    }();
  return value;
  }

inline uint64_t now() {
  return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count());
  }

inline uint64_t operationStart = 0;
inline const char* operation = "";

// Stages of loading are always logged as "load: <stage> <ms> ms"; the rest only with a file "profile-save-load"
inline void report(const char* label, uint64_t ns) {
  const std::string_view name = label;
  const auto ms = double(ns)/1000000.0;
  if(name.starts_with("load/"))
    Tempest::Log::i("load: ", label+5, " ", ms, " ms");
  else if(name.starts_with("finish/") && std::string_view(operation).starts_with("load/"))
    Tempest::Log::i("load: ", label, " ", ms, " ms");
  else if(enabled())
    Tempest::Log::i("[SaveLoad] ", label, " ms=", ms);
  }

inline void begin(const char* label) {
  operation = label;
  operationStart = now();
  }

inline void finish() {
  if(operationStart!=0) {
    report(operation, now()-operationStart);
    operationStart = 0;
    }
  }

class Timer {
  public:
    explicit Timer(const char* label) : label(label), start(now()), last(start) {}
    ~Timer() { report(label, now()-start); }

    void step(const char* phase) {
      const auto time = now();
      report(phase, time-last);
      last = now();
      }

  private:
    const char* label;
    uint64_t start;
    uint64_t last;
  };

class Accumulate {
  public:
    explicit Accumulate(uint64_t& total) : total(total), start(now()) {}
    ~Accumulate() { total += now()-start; }

  private:
    uint64_t& total;
    uint64_t start;
  };

}
