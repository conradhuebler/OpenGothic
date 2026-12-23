#include "../../common/utils/attackbuffer.h"

#include <iostream>
#include <stdexcept>

int main() {
  try {
    AttackBuffer buffer;
    auto check=[](bool ok,const char* text) { if(!ok) throw std::runtime_error(text); };
    check(buffer.take(0)<0,"Empty buffer holds nothing");
    buffer.put(2,1000);
    check(buffer.take(1360)==2,"A swing pressed during a flinch is played after it");
    check(buffer.take(1360)<0,"A held swing is played only once");
    buffer.put(0,1000);
    buffer.put(3,1100);
    check(buffer.take(1400)==3,"The last press counts");
    buffer.put(0,1000);
    check(buffer.take(1701)<0,"An old press is dropped");
    buffer.put(0,1000);
    check(buffer.take(10)<0,"A press from a later world time is dropped");
    buffer.put(0,1000);
    buffer.clear();
    check(buffer.take(1000)<0,"Clearing forgets the press");
    std::cout << "Attack buffer checks passed\n";
    }
  catch(const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
    }
  }
