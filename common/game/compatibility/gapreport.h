#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

// What a mod asks for and does not get: counted while playing and written to gaps.tsv beside the saves,
// cumulated over all sessions. The mod starter turns the files into a report.
namespace GapReport {
  void add(std::string_view kind, std::string_view what);
  void add(std::string_view kind, uint32_t address);
  // names the script function that runs when add() is called
  void setContext(std::function<std::string()> f);
  void flush();
  }
