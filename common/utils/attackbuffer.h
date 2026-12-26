#pragma once

#include <cstdint>
#include <vector>

// The last melee press of the hero, kept until a swing can take it. See [PATCHES] attackBuffer
class AttackBuffer final {
  public:
    // A press made this long before the combo window of a swing opens (or before its end) is played then.
    // An earlier one counts as before and breaks the chain: the timing of a combo still matters.
    static constexpr uint64_t EarlyMs = 200;
    // Longest hold of a press while something else runs (flinch, parry, step back, drawing, stopping)
    static constexpr uint64_t HoldMs  = 700;

    void put(int action, uint64_t now) {
      pending   = action;
      pressedAt = now;
      }

    // The held action, or -1 if there is none or it is too old
    int peek(uint64_t now) {
      if(pending>=0 && !(now>=pressedAt && now-pressedAt<=HoldMs))
        clear();
      return pending;
      }

    int take(uint64_t now) {
      const int ret = peek(now);
      clear();
      return ret;
      }

    void clear() { pending = -1; }

    // wait: milliseconds until the swing is taken; inChain: the running animation has a combo window
    static bool holdBack(uint64_t wait, bool inChain) {
      return wait>0 && wait<=(inChain ? EarlyMs : HoldMs);
      }

  private:
    int      pending   = -1;
    uint64_t pressedAt = 0;
  };

// When would a swing started now be taken? Mirrors Pose::continueCombo and Animation::Sequence::canInterrupt
namespace ComboTiming {
  struct Running {
    const std::vector<uint64_t>& window;  // pairs of begin and end, one for each step of the chain
    const std::vector<uint64_t>& hitEnd;  // end of each step
    uint64_t                     total;   // length of the whole animation
    bool                         transition;
    };

  // Milliseconds from t (time since the running animation started), 0 if a press takes effect now
  inline uint64_t wait(const Running& r, bool sameSwing, uint16_t len, bool broken, uint64_t t) {
    if(r.window.empty() || r.hitEnd.empty()) {
      if(!r.transition || t>r.total)
        return 0;
      return r.total-t+1;
      }
    const uint64_t end = len<r.hitEnd.size() ? r.hitEnd[len] : r.total;
    if(t>end)
      return 0;
    const size_t id  = size_t(len)*2;
    const bool   win = id+1<r.window.size();
    if(!sameSwing) // another swing may cut in once the window of this step has opened
      return win ? (t>r.window[id] ? 0 : r.window[id]-t+1) : end-t+1;
    if(win && !broken) {
      if(t<=r.window[id])
        return r.window[id]-t+1;
      if(t<=r.window[id+1])
        return 0;
      }
    return end-t+1;
    }
  }
