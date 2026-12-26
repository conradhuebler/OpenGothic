#include "../../common/utils/attackbuffer.h"
#include "../../common/utils/releaselatch.h"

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

    // Windows of the one handed swing of HUMANS_1HST1 in milliseconds (frames at 25 per second)
    const std::vector<uint64_t> window = {480,1440, 1880,2840, 3280,4240};
    const std::vector<uint64_t> hitEnd = {1320,2720,4120,4760};
    const ComboTiming::Running  swing  = {window,hitEnd,5600,true};
    const auto wait = [&](bool same,uint16_t len,bool broken,uint64_t t) {
      return ComboTiming::wait(swing,same,len,broken,t);
      };
    check(wait(true,0,false,481)==0,"Inside the window the swing chains at once");
    check(wait(true,0,false,400)==81,"Just before the window: held until it opens");
    check(AttackBuffer::holdBack(wait(true,0,false,400),true),"A slightly early press is kept");
    check(!AttackBuffer::holdBack(wait(true,0,false,100),true),"A much earlier press breaks the chain as before");
    check(wait(true,0,true,600)==721,"A broken chain waits for the end of the step");
    check(!AttackBuffer::holdBack(wait(true,0,true,600),true),"A press long before that end is not kept");
    check(AttackBuffer::holdBack(wait(true,0,true,1200),true),"A press shortly before that end starts the next swing");
    check(wait(true,0,true,1321)==0,"A finished swing takes a press");
    check(wait(false,0,false,400)==81 && wait(false,0,false,600)==0,"Another direction cuts in once the window opened");
    check(wait(true,1,false,1881)==0,"Second step of the chain");

    const std::vector<uint64_t> none;
    const ComboTiming::Running  stop = {none,none,280,true};
    check(ComboTiming::wait(stop,false,0,false,100)==181,"Stopping to stand holds the press");
    check(AttackBuffer::holdBack(181,false),"... and keeps it");
    const ComboTiming::Running  run = {none,none,280,false};
    check(ComboTiming::wait(run,false,0,false,100)==0,"Running takes a swing at once");

    buffer.put(0,1000);
    check(buffer.peek(1500)==0 && buffer.peek(1600)==0,"A held press is kept while looked at");
    check(buffer.peek(1701)<0,"... until it is too old");

    ReleaseLatch latch;
    latch.add({7,3,0});
    check(latch.cancel(7,3),"Release and press of one key before a tick is auto repeat");
    check(latch.take().empty(),"... and releases nothing");
    latch.add({7,3,0});
    latch.add({9,4,0});
    check(!latch.cancel(8,3),"Another key is a new press");
    check(latch.take(3).size()==1,"... before which the old release of the action applies");
    check(latch.take().size()==1 && latch.take().empty(),"A release takes effect once");
    std::cout << "Attack buffer checks passed\n";
    }
  catch(const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
    }
  }
