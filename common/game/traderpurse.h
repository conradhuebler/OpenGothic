#pragma once

// [PATCHES] traderPurse: what a trader can pay out in the barter. Besides the coins he carries (those stay items of his
// inventory) he has a till: a budget from the first visit and what the hero paid him. It pays first, then his coins.
// No engine types, tested by tests/barter.

#include <algorithm>
#include <cstdint>

struct TraderPurse {
  // the till of a first visit and of a new chapter: this share of the value of his wares, but not less than Floor
  static constexpr int64_t Floor   = 200;
  static constexpr int64_t Percent = 25;

  int64_t cash    = 0;
  int32_t chapter = -1; // of the last filling, -1 before the first visit

  static int64_t budget(int64_t wares) { return std::max(Floor,std::max<int64_t>(0,wares)*Percent/100); }

  bool isOpen() const { return chapter>=0; }

  // Filled up to the budget on the first visit and once per later chapter, never added on top
  void visit(int32_t now, int64_t wares) {
    now = std::max(now,0);
    if(isOpen() && now<=chapter)
      return;
    cash    = std::max(cash,budget(wares));
    chapter = now;
    }

  int64_t available(int64_t carried) const { return cash+carried; }

  void receive(int64_t v) { cash += std::max<int64_t>(0,v); }

  // Takes "want" from the till; returns what has to come from the coins he carries
  int64_t pay(int64_t want) {
    const int64_t n = std::clamp<int64_t>(want,0,cash);
    cash -= n;
    return std::max<int64_t>(0,want-n);
    }
  };
