#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

// Key releases of the game take effect after the next simulation step, so that a tap shorter than a frame is
// not undone before the game has seen it. It also tells the auto repeat of X11 apart, which sends a release
// and a press for a held key: such a pair cancels out, a held key stays one press
class ReleaseLatch final {
  public:
    struct Release {
      uint32_t key     = 0;
      uint8_t  action  = 0;
      uint8_t  mapping = 0;
      };

    void add(Release r) { pending.push_back(r); }

    // A key is pressed again before its release took effect: true for an auto repeat
    bool cancel(uint32_t key, uint8_t action) {
      for(size_t i=0; i<pending.size(); ++i)
        if(pending[i].key==key && pending[i].action==action) {
          pending.erase(pending.begin()+ptrdiff_t(i));
          return true;
          }
      return false;
      }

    // The pending releases of one action, to apply before it is pressed again
    std::vector<Release> take(uint8_t action) {
      std::vector<Release> ret;
      for(auto& r:pending)
        if(r.action==action)
          ret.push_back(r);
      std::erase_if(pending,[action](const Release& r){ return r.action==action; });
      return ret;
      }

    std::vector<Release> take() {
      std::vector<Release> ret;
      ret.swap(pending);
      return ret;
      }

  private:
    std::vector<Release> pending;
  };
