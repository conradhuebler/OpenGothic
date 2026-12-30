#include "restart.h"

#include <Tempest/Log>
#include <Tempest/SystemApi>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

using namespace Tempest;

static bool        pending = false;
static std::string nextLevel;

static void setEnv(const char* name, const std::string& value) {
#if defined(_WIN32)
  _putenv_s(name, value.c_str());
#else
  setenv(name, value.c_str(), 1);
#endif
  }

void Restart::request(std::string_view level, std::string_view resume, size_t scriptPos) {
  pending   = true;
  nextLevel = level;
  setEnv("OG_SPACER_RESUME", std::string(resume));
  setEnv("OG_SPACER_SCRIPT_POS", std::to_string(scriptPos));
  setEnv("OG_SPACER_RESTARTED", "1");
  Log::i("switch: the editor starts anew with ", nextLevel);
  SystemApi::exit();
  }

bool Restart::isPending() {
  return pending;
  }

void Restart::run(int argc, const char** argv) {
  // the options as they were, with the other level
  std::vector<std::string> arg;
  bool                     named = false;
  for(int i=0; i<argc; ++i) {
    arg.emplace_back(argv[i]);
    if(arg.back()=="-w" && i+1<argc) {
      arg.push_back(nextLevel);
      named = true;
      ++i;
      }
    }
  if(!named) {
    arg.push_back("-w");
    arg.push_back(nextLevel);
    }
  std::vector<char*> ptr;
  for(auto& i:arg)
    ptr.push_back(i.data());
  ptr.push_back(nullptr);
#if defined(_WIN32)
  _execv(argv[0], ptr.data());
#else
#if defined(__linux__)
  // the program that runs, also if it was started by a relative name from another folder
  execv("/proc/self/exe", ptr.data());
#endif
  execvp(argv[0], ptr.data());
#endif
  std::fprintf(stderr, "switch: unable to start the editor anew: %s\n", std::strerror(errno));
  }
