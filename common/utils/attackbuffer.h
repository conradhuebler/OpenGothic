#pragma once

#include <cstdint>

// A swing pressed while the hero is locked by a flinch, a parry or a step back, held until he is free again.
// See [PATCHES] attackBuffer
class AttackBuffer final {
  public:
    void put(int action, uint64_t now) {
      pending   = action;
      pressedAt = now;
      }

    // The held action, or -1 if there is none or it is too old
    int take(uint64_t now) {
      const int ret = (pending>=0 && now>=pressedAt && now-pressedAt<=HoldMs) ? pending : -1;
      clear();
      return ret;
      }

    void clear() { pending = -1; }

  private:
    // The longest of these locks is a parry of the human model, 600 ms
    static constexpr uint64_t HoldMs = 700;
    int      pending   = -1;
    uint64_t pressedAt = 0;
  };
