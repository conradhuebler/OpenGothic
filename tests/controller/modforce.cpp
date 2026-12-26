#include "../../common/utils/modforce.h"

#include <iostream>
#include <stdexcept>
#include <string>

int main() {
  try {
    ModForce f;
    auto check=[](bool ok,const char* text) { if(!ok) throw std::runtime_error(text); };
    using R = ModForce::Result;

    check(!f.forced("moonPhases") && f.value("moonPhases").empty(),"Nothing is held at the start");
    check(f.setFromIni("moonphases","0")==R::Ok,"Names know no case");
    check(f.forced("moonPhases") && f.value("moonPhases")=="0","The ini of the mod holds its value");
    check(f.setFromScript("moonPhases",1)==R::Ok && f.value("moonPhases")=="1","A script is above the ini");
    check(f.release("moonPhases") && f.value("moonPhases")=="0","Released, the ini holds again");
    check(!f.release("moonPhases"),"The ini is not released by a script");
    check(f.setFromScript("moonLight",40)==R::Ok,"A script holds on its own");
    f.releaseScript();
    check(!f.forced("moonLight") && f.forced("moonPhases"),"A new session drops the scripts, not the ini");
    check(f.setFromIni("drawDistance","100000")==R::Clamped && f.value("drawDistance")=="500","Out of range is cut");
    check(f.setFromIni("nightBrightness","-5")==R::Clamped && f.value("nightBrightness")=="0","Below the range too");
    check(f.setFromIni("sprint","on")==R::BadValue && !f.forced("sprint"),"Only whole numbers");
    check(f.setFromIni("sprint","1x")==R::BadValue,"Nothing behind the number");
    for(auto name:{"interfaceSize","autosave","logColor","attackLog","VDF","keyUp","renderScale",""})
      check(f.setFromIni(name,"1")==R::Unknown && !f.forced(name),"Only the keys of the list");

    size_t count = 0;
    auto*  keys  = ModForce::keys(count);
    for(size_t i=0; i<count; ++i) {
      check(keys[i].min<=keys[i].max,"Ranges are ranges");
      check(ModForce::find(keys[i].name)==&keys[i],"No key twice");
      }
    std::cout<<"mod force: ok, "<<count<<" keys\n";
    }
  catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
    }
  }
