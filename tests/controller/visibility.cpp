#include "../../common/game/visibility.h"

#include <cstdio>
#include <iostream>
#include <stdexcept>

int main() {
  using namespace Visibility;
  try {
    auto check=[](bool ok,const char* text) { if(!ok) throw std::runtime_error(text); };
    const float noon     = skyLight( 1.0f, -1.f, 0.5f, 0);
    const float overcast = skyLight( 1.0f, -1.f, 0.5f, 1);
    const float fullMoon = skyLight(-1.0f,  1.f, 0.5f, 0);
    const float newMoon  = skyLight(-1.0f,  1.f, 0.0f, 0);
    const float blackest = skyLight(-1.0f,  1.f, 0.5f, 1);
    check(noon>0.99f && overcast>=FullLight,"By day everybody is seen as ever");
    check(fullMoon>newMoon && fullMoon<FullLight && newMoon>blackest,"Moon and clouds count at night");

    check(shelteredSky(noon,0,0,false)<0.1f,"A deep cave is dark at noon");
    check(shelteredSky(noon,0,0,true)>=FullLight,"A house by day is not");
    check(shelteredSky(noon,0,0.5f,false)>shelteredSky(noon,0,0,false),"Under an arch some sky is left");

    check(lampLight(100,500,true)==1.f,"Next to a lamp one stands in full light");
    check(lampLight(600,500,true)==0.f && lampLight(10,0,true)==0.f,"Out of reach and out: no light");
    check(lampLight(450,500,true)<FullLight,"At the rim it is dim");
    check(lampLight(100,500,false)<1.f,"A light without a flame gives less");
    check(addLight(0.3f,0.3f)>0.3f && addLight(1,0.3f)==1.f,"Lights add up to full");

    for(auto e:{Eyes::Human,Eyes::Orc,Eyes::Beast}) {
      check(sightFactor(noon,noon,e,true,1)==1.f,"In the light nothing changes");
      check(sightFactor(0,0,e,false,0)==1.f,"Switched off nothing changes");
      check(sightFactor(0,0,e,false,1)<sightFactor(0.25f,0.25f,e,false,1),"Darker hides better");
      check(sightFactor(0,1,e,false,1)<sightFactor(0,0,e,false,1),"Out of the light one sees worse into the dark");
      check(sightFactor(0,0,e,true,1)<sightFactor(0,0,e,false,1),"Sneaking adds to the dark");
      check(sightFactor(0,0,e,false,0.5f)>sightFactor(0,0,e,false,1),"Half strength is half");
      }
    check(sightFactor(0,0,Eyes::Human,false,1)<sightFactor(0,0,Eyes::Orc,false,1),"Orcs see better than people");
    check(sightFactor(0,0,Eyes::Orc,false,1)<sightFactor(0,0,Eyes::Beast,false,1),"Beasts see better than orcs");

    check(sightRange(3000,0.2f)==600.f,"A share of the range");
    check(sightRange(3000,0.01f)==NearRange,"Never less than the near range");
    check(sightRange(200,0.1f)==200.f,"Nor more than the eyes reach");

    std::printf("sky: noon %.2f overcast %.2f full moon %.2f new moon %.2f overcast night %.2f\n",
                noon,overcast,fullMoon,newMoon,blackest);
    for(float l:{0.f,newMoon,fullMoon,0.5f})
      std::printf("light %.2f: human %.2f orc %.2f beast %.2f, sneaking human %.2f\n",l,
                  sightFactor(l,l,Eyes::Human,false,1),sightFactor(l,l,Eyes::Orc,false,1),
                  sightFactor(l,l,Eyes::Beast,false,1),sightFactor(l,l,Eyes::Human,true,1));
    std::cout<<"dark sight: ok\n";
    }
  catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
    }
  }
