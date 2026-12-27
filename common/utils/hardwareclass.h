#pragma once

#include <cstdint>
#include <string_view>

// What the machine can carry, for the defaults of a first start (docs/performance-lowend.md). Only defaults follow
// from it: whatever Gothic.ini or the command line name stays as it is.
struct HardwareClass {
  enum Level : uint8_t {
    Low,    // integrated graphics, or less than 4 GB of video memory
    Medium, // no hardware made for ray tracing, or less than 8 GB of video memory
    High,
    };

  struct Facts {
    std::string_view gpuName;
    bool             discrete = false;
    bool             rayQuery = false; // as the driver reports it
    uint64_t         vramMiB  = 0;     // 0: unknown
    uint64_t         ramMiB   = 0;     // 0: unknown
    };

  Level    level         = High;
  uint64_t vramMiB       = 0;
  uint64_t ramMiB        = 0;
  // Ray queries run on hardware made for them: a discrete card that reports them and is no GeForce GTX. Some drivers
  // offered them for GTX cards too, where shaders do the work; with current drivers this was not checked
  bool     fastRayQuery  = false;
  // Largest side of a texture in pixels, 0 for no limit: larger ones load without their finest levels
  uint32_t textureMaxSize = 0;
  // Megabytes of a prepared level kept for loading it again, see [ENGINE] worldCacheMiB
  int      worldCacheMiB = 512;

  static HardwareClass classify(const Facts& f) {
    HardwareClass ret;
    ret.vramMiB      = f.vramMiB;
    ret.ramMiB       = f.ramMiB;
    ret.fastRayQuery = f.rayQuery && f.discrete && f.gpuName.find("GTX")==std::string_view::npos;

    const bool vramKnown = f.vramMiB>0;
    // a card sold with 4, 6 or 8 GB reports a little less or more than that: the limits lie between the sizes
    if(!f.discrete || (vramKnown && f.vramMiB<3500))
      ret.level = Low;
    else if(!ret.fastRayQuery || (vramKnown && f.vramMiB<7000))
      ret.level = Medium;
    else
      ret.level = High;

    if(vramKnown && f.vramMiB<2500)
      ret.textureMaxSize = 512;
    else if(vramKnown && f.vramMiB<3500)
      ret.textureMaxSize = 1024;
    else if(vramKnown && f.vramMiB<7000)
      ret.textureMaxSize = 2048;

    if(f.ramMiB>0 && f.ramMiB<9000)
      ret.worldCacheMiB = 0;
    return ret;
    }

  // of the graphics card the game runs on
  static const HardwareClass& get();
  static const char*          toString(Level l) { return l==Low ? "low" : (l==Medium ? "medium" : "high"); }
  };
