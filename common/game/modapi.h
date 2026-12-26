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

  bind("og_timerstart", [host,upper](std::string_view func, int delayMs, int periodMs) mutable {
    host.mod().timers.start(upper(func),delayMs,periodMs);
    });
  bind("og_timerstop", [host,upper](std::string_view func) mutable { host.mod().timers.stop(upper(func)); });
  bind("og_timerrunning", [host,upper](std::string_view func) mutable -> int {
    return host.mod().timers.running(upper(func)) ? 1 : 0;
    });
  }
