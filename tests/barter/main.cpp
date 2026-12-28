#include "game/barter.h"
#include "game/traderpurse.h"

#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if(!(x)) { std::printf("line %d: %s\n",__LINE__,#x); std::exit(1); } } while(false)

int main() {
  constexpr size_t Gold=1, Sword=2, Apple=3, Bow=4;
  Barter b;
  // nothing is offered beyond what is owned
  CHECK(b.add(Barter::Give,Apple,10,3,2,false)==3);
  CHECK(b.add(Barter::Give,Apple, 1,3,2,false)==0);
  CHECK(b.remove(Barter::Give,Apple,1)==1);
  CHECK(b.offered(Barter::Give,Apple)==2);
  CHECK(b.value(Barter::Give)==4);

  // short: confirm is refused, the missing gold can be added at once, but only all of it
  CHECK(b.add(Barter::Take,Bow,1,1,100,false)==1);
  CHECK(b.result().missing==96 && !b.result().ok());
  CHECK(b.topUp(Gold,95)==0);
  CHECK(b.topUp(Gold,200)==96);
  CHECK(b.result().ok() && b.result().pay==96 && b.result().change==0);

  // surplus: offered gold goes back first, the trader adds the rest
  CHECK(b.add(Barter::Give,Sword,1,1,30,false)==1);
  CHECK(b.result().pay==66 && b.result().change==0);
  CHECK(b.add(Barter::Give,Sword,1,5,30,false)==1);
  CHECK(b.add(Barter::Give,Sword,3,5,30,false)==3);
  // sword line holds 5: 4+150+96 against 100
  CHECK(b.result().pay==0 && b.result().change==54);

  // the owner lost items meanwhile
  CHECK(b.clamp(Barter::Give,[&](size_t cls){ return cls==Sword ? size_t(1) : (cls==Gold ? size_t(96) : size_t(0)); }));
  CHECK(b.offered(Barter::Give,Sword)==1 && b.offered(Barter::Give,Apple)==0);
  CHECK(b.lines(Barter::Give).size()==2);

  // selling only: all of it comes back as currency
  b.clear();
  CHECK(b.empty());
  b.add(Barter::Give,Sword,2,2,30,false);
  CHECK(b.result().change==60 && b.result().pay==0 && b.result().ok());
  // the trader pays no more than he has
  CHECK(b.result(100).change==60 && b.result(100).unpaid==0);
  CHECK(b.result(25).change==25 && b.result(25).unpaid==35 && b.result(25).ok());
  CHECK(b.result(0).change==0 && b.result(0).unpaid==60);
  b.add(Barter::Give,Gold,10,10,1,true);
  CHECK(b.result(0).pay==0 && b.result(0).unpaid==60 && b.currency(Barter::Give)==10);

  // the purse: a floor, filled once per chapter, never added on top
  TraderPurse p;
  CHECK(!p.isOpen());
  p.visit(1,100);
  CHECK(p.isOpen() && p.cash==TraderPurse::Floor);
  p.visit(1,100000);
  CHECK(p.cash==TraderPurse::Floor);
  CHECK(p.available(30)==TraderPurse::Floor+30);
  // the till first, then his coins
  CHECK(p.pay(150)==0 && p.cash==50);
  CHECK(p.pay(70)==20 && p.cash==0);
  p.receive(500);
  p.visit(2,100);
  CHECK(p.cash==500);
  p.visit(3,4000);
  CHECK(p.cash==1000);
  p.pay(900);
  p.visit(2,4000);
  CHECK(p.cash==100);
  std::puts("barter: ok");
  return 0;
  }
