#pragma once

#include <cstddef>
#include <vector>

class WayPoint;
class Serialize;

class WayPath final {
  public:
    WayPath();

    void load(Serialize& fin);
    void save(Serialize& fout);

    void add(const WayPoint& p){ dat.push_back(&p); }
    void clear();
    void reverse();

    const WayPoint* pop();
    const WayPoint* first() const;
    size_t          size()  const { return dat.size(); }
    /// the point that pop() returns after `i` others, without taking any
    const WayPoint* peek(size_t i) const { return i<dat.size() ? dat[dat.size()-1-i] : nullptr; }
    const WayPoint* last()  const;

  private:
    std::vector<const WayPoint*> dat;
  };
