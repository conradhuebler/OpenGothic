#pragma once

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace zenkit {
  struct INpc;
  }

// Names, parameters and results of the OG_ functions of mods (docs/mod-api.md, scripts/mod_api.d), apart from the
// engine so that a test can call them from a script. M is ModWorld, host gives it and the character of an instance
template<class M, class Bind, class Host>
void bindModApi(Bind&& bind, Host host) {
  using Instance = std::shared_ptr<zenkit::INpc>;
  auto upper = [](std::string_view s) {
    std::string ret(s);
    for(auto& c:ret)
      c = char(std::toupper(static_cast<unsigned char>(c)));
    return ret;
    };
  auto place = [](std::string_view wp, int right, int up, int forward, int yaw) {
    return typename M::Place{wp,right,up,forward,yaw};
    };

  bind("og_version", []() -> int { return 1; });

  bind("og_objectadd", [host,place](std::string_view id, std::string_view visual, std::string_view wp,
                                              int right, int up, int forward, int yaw, int flags) mutable -> int {
    return host.mod().addObject(id,visual,place(wp,right,up,forward,yaw),uint8_t(flags)) ? 1 : 0;
    });
  bind("og_objectaddat", [host](std::string_view id, std::string_view visual, int x, int y, int z, int yaw,
                                int flags) mutable -> int {
    return host.mod().addObjectAt(id,visual,{float(x),float(y),float(z)},yaw,uint8_t(flags)) ? 1 : 0;
    });
  bind("og_wayadd", [host](std::string_view name, int x, int y, int z, int yaw) mutable -> int {
    return host.mod().wayAdd(name,{float(x),float(y),float(z)},yaw,false) ? 1 : 0;
    });
  bind("og_spotadd", [host](std::string_view name, int x, int y, int z, int yaw) mutable -> int {
    return host.mod().wayAdd(name,{float(x),float(y),float(z)},yaw,true) ? 1 : 0;
    });
  bind("og_wayremove", [host](std::string_view name) mutable -> int { return host.mod().wayRemove(name) ? 1 : 0; });
  bind("og_waylink", [host](std::string_view a, std::string_view b) mutable -> int {
    return host.mod().wayLink(a,b,true) ? 1 : 0;
    });
  bind("og_wayunlink", [host](std::string_view a, std::string_view b) mutable -> int {
    return host.mod().wayLink(a,b,false) ? 1 : 0;
    });
  bind("og_objectremove", [host](std::string_view id) mutable { host.mod().removeObject(id); });
  bind("og_objectexists", [host](std::string_view id) mutable -> int { return host.mod().hasObject(id) ? 1 : 0; });
  bind("og_firestart", [host,place](std::string_view id, std::string_view wp, int right, int up, int forward,
                                              int size) mutable -> int {
    return host.mod().startFire(id,place(wp,right,up,forward,0),size) ? 1 : 0;
    });
  bind("og_lightadd", [host,place](std::string_view id, std::string_view wp, int right, int up, int forward,
                                             int range, int rgb) mutable -> int {
    return host.mod().addLight(id,place(wp,right,up,forward,0),range,uint32_t(rgb)) ? 1 : 0;
    });
  bind("og_vobshow", [host](std::string_view name, int show, int solid) mutable -> int {
    return host.mod().showVob(name,show!=0,solid!=0) ? 1 : 0;
    });
  bind("og_weather", [host](int kind) mutable { host.mod().setWeather(kind); });
  bind("og_torch", [host](Instance n, int use) mutable {
    if(auto* npc = host.npc(n))
      host.mod().setTorch(*npc,use!=0);
    });

  bind("og_groupadd", [host](std::string_view group, Instance n) mutable {
    if(auto* npc = host.npc(n))
      host.mod().addMember(group,*npc);
    });
  bind("og_groupspawn", [host](std::string_view group, int instance, std::string_view wp,
                                         std::string_view goal) mutable -> int {
    return instance>0 && host.mod().spawn(group,size_t(instance),wp,goal) ? 1 : 0;
    });
  bind("og_groupmarch", [host](std::string_view group, std::string_view goal) mutable { host.mod().march(group,goal); });
  bind("og_groupalive", [host](std::string_view group) mutable -> int { return host.mod().alive(group); });
  bind("og_groupsize",  [host](std::string_view group) mutable -> int { return host.mod().size(group); });
  bind("og_groupat", [host](std::string_view group, std::string_view wp, int radius) mutable -> int {
    return host.mod().near(group,wp,radius);
    });
  bind("og_groupremove", [host](std::string_view group) mutable { host.mod().removeGroup(group,true);  });
  bind("og_groupforget", [host](std::string_view group) mutable { host.mod().removeGroup(group,false); });

  bind("og_shipnew", [host,place](std::string_view id, std::string_view wp, int right, int up, int forward,
                                  int yaw) mutable -> int {
    return host.mod().shipNew(id,place(wp,right,up,forward,yaw)) ? 1 : 0;
    });
  bind("og_shipfromvob", [host](std::string_view id, std::string_view visual, std::string_view wp,
                                int radius) mutable -> int {
    return host.mod().shipFromVob(id,visual,wp,radius) ? 1 : 0;
    });
  bind("og_shipmove", [host,place](std::string_view id, std::string_view wp, int right, int up, int forward,
                                   int yaw) mutable -> int {
    return host.mod().shipMove(id,place(wp,right,up,forward,yaw)) ? 1 : 0;
    });
  bind("og_shipremove", [host](std::string_view id) mutable { host.mod().shipRemove(id); });
  bind("og_shippart", [host](std::string_view id, std::string_view part, std::string_view visual, int forward, int up,
                             int right, int yaw) mutable -> int {
    return host.mod().shipPart(id,part,visual,forward,up,right,yaw) ? 1 : 0;
    });
  bind("og_shippartremove", [host](std::string_view id, std::string_view part) mutable {
    host.mod().shipPartRemove(id,part);
    });
  bind("og_shipput", [host](std::string_view id, Instance n, int forward, int up, int right,
                            int yaw) mutable -> int {
    auto* npc = host.npc(n);
    return npc!=nullptr && host.mod().shipPut(id,*npc,forward,up,right,yaw) ? 1 : 0;
    });
  bind("og_shiprelease", [host](Instance n) mutable {
    if(auto* npc = host.npc(n))
      host.mod().shipRelease(*npc);
    });
  bind("og_shipaboard", [host](std::string_view id, Instance n) mutable -> int {
    auto* npc = host.npc(n);
    return npc!=nullptr && host.mod().shipAboard(id,*npc) ? 1 : 0;
    });
  bind("og_shipsail", [host](std::string_view id, int x, int y, int z, int speed) mutable {
    host.mod().shipSail(id,{float(x),float(y),float(z)},speed);
    });
  bind("og_shipslip", [host](std::string_view id, int x1, int y1, int z1, int x2, int y2, int z2) mutable -> int {
    return host.mod().shipSlip(id,{float(x1),float(y1),float(z1)},{float(x2),float(y2),float(z2)}) ? 1 : 0;
    });
  bind("og_shiplaunch", [host](std::string_view id, int speed) mutable -> int {
    return host.mod().shipLaunch(id,speed) ? 1 : 0;
    });
  bind("og_vobsbreak", [host](int x1, int y1, int z1, int x2, int y2, int z2) mutable -> int {
    return host.mod().vobsBreak({float(x1),float(y1),float(z1)},{float(x2),float(y2),float(z2)});
    });
  bind("og_shipstop",     [host](std::string_view id) mutable { host.mod().shipStop(id); });
  bind("og_shipsailing",  [host](std::string_view id) mutable -> int { return host.mod().shipSailing(id) ? 1 : 0; });
  bind("og_shiptraveled", [host](std::string_view id) mutable -> int { return host.mod().shipTraveled(id); });

  bind("og_timerstart", [host,upper](std::string_view func, int delayMs, int periodMs) mutable {
    host.mod().timers.start(upper(func),delayMs,periodMs);
    });
  bind("og_timerstop", [host,upper](std::string_view func) mutable { host.mod().timers.stop(upper(func)); });
  bind("og_timerrunning", [host,upper](std::string_view func) mutable -> int {
    return host.mod().timers.running(upper(func)) ? 1 : 0;
    });
  }
