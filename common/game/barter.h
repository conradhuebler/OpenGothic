#pragma once

// [PATCHES] barterTrade: the two offers of an exchange as in Gothic I and their arithmetic. An offer only counts items,
// they stay where they are until the exchange is confirmed. No engine types, tested by tests/barter.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

class Barter final {
  public:
    enum Side:uint8_t {
      Give=0, // of the hero
      Take=1  // of the trader
      };

    struct Line {
      size_t  cls      = 0;
      size_t  count    = 0;
      int64_t price    = 0;
      bool    currency = false;
      };

    struct Result {
      int64_t give    = 0; // value of what the hero offers
      int64_t take    = 0; // value of what he wants
      int64_t missing = 0; // by so much his offer falls short
      int64_t change  = 0; // currency the trader adds, after the offered currency went back
      size_t  pay     = 0; // offered currency the hero really parts with
      int64_t unpaid  = 0; // change the trader cannot pay, see traderpurse.h
      bool    ok() const { return missing==0; }
      };

    const std::vector<Line>& lines(Side s) const { return side[s]; }
    bool empty() const { return side[Give].empty() && side[Take].empty(); }
    void clear()       { side[Give].clear(); side[Take].clear(); }

    size_t offered(Side s, size_t cls) const {
      for(auto& i:side[s])
        if(i.cls==cls)
          return i.count;
      return 0;
      }

    // Moves up to "count" into the offer, never more than the owner has. Returns how many were added
    size_t add(Side s, size_t cls, size_t count, size_t owned, int64_t price, bool currency) {
      const size_t in = offered(s,cls);
      const size_t n  = std::min(count, owned>in ? owned-in : size_t(0));
      if(n==0)
        return 0;
      for(auto& i:side[s])
        if(i.cls==cls) {
          i.count += n;
          return n;
          }
      side[s].push_back({cls,n,price,currency});
      return n;
      }

    size_t remove(Side s, size_t cls, size_t count) {
      auto& v = side[s];
      for(size_t i=0; i<v.size(); ++i)
        if(v[i].cls==cls) {
          const size_t n = std::min(count,v[i].count);
          v[i].count -= n;
          if(v[i].count==0)
            v.erase(v.begin()+ptrdiff_t(i));
          return n;
          }
      return 0;
      }

    // Cuts the offer down to what the owner still has: owned(cls) says how much. True if something was cut
    template<class F>
    bool clamp(Side s, const F& owned) {
      bool  cut = false;
      auto& v   = side[s];
      for(auto& i:v) {
        const size_t n = owned(i.cls);
        if(i.count>n) {
          i.count = n;
          cut     = true;
          }
        }
      std::erase_if(v,[](const Line& l){ return l.count==0; });
      return cut;
      }

    int64_t value(Side s) const {
      int64_t ret = 0;
      for(auto& i:side[s])
        ret += i.price*int64_t(i.count);
      return ret;
      }

    size_t currency(Side s) const {
      size_t ret = 0;
      for(auto& i:side[s])
        if(i.currency)
          ret += i.count;
      return ret;
      }

    static constexpr int64_t NoLimit = std::numeric_limits<int64_t>::max();

    // till: the most change the trader can pay
    Result result(int64_t till = NoLimit) const {
      Result r;
      r.give = value(Give);
      r.take = value(Take);
      const int64_t paid = int64_t(currency(Give));
      if(r.give<r.take) {
        r.missing = r.take-r.give;
        r.pay     = size_t(paid);
        return r;
        }
      const int64_t surplus = r.give-r.take;
      r.pay    = size_t(std::max<int64_t>(0,paid-surplus));
      r.change = std::max<int64_t>(0,surplus-paid);
      if(r.change>till) {
        r.unpaid = r.change-std::max<int64_t>(0,till);
        r.change = std::max<int64_t>(0,till);
        }
      return r;
      }

    // Offers as much more currency as is missing, if the hero has all of it. Returns how much was added
    size_t topUp(size_t cls, size_t owned) {
      const auto   r    = result();
      const size_t in   = offered(Give,cls);
      const size_t free = owned>in ? owned-in : 0;
      if(r.missing<=0 || size_t(r.missing)>free)
        return 0;
      return add(Give,cls,size_t(r.missing),owned,1,true);
      }

  private:
    std::array<std::vector<Line>,2> side;
  };
