#include "hardwareclass.h"

#include <Tempest/Device>
#include <Tempest/Log>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "resources.h"

// last: the macros of windows.h must not reach the headers above
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
// without the drawing functions, whose ERROR is a name of the log levels of ZenKit
#define NOGDI
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace Tempest;

#if defined(__APPLE__)
extern "C" {
uint64_t ogAppleVideoMemoryMiB();
uint64_t ogAppleSystemMemoryMiB();
bool     ogAppleSilicon();
}
#endif

#if defined(__APPLE__)
static uint64_t videoMemoryMiB(const Device&) {
  return ogAppleVideoMemoryMiB();
  }
#else
// The two Vulkan types this needs, as vulkan_core.h declares them: the game itself is built without Vulkan headers
namespace {
struct VkMemType { uint32_t propertyFlags; uint32_t heapIndex; };
struct VkMemHeap { uint64_t size; uint32_t flags; };
struct VkMemProps {
  uint32_t  memoryTypeCount;
  VkMemType memoryTypes[32];
  uint32_t  memoryHeapCount;
  VkMemHeap memoryHeaps[16];
  };
#if defined(_WIN32)
#define OG_VKAPI __stdcall
#else
#define OG_VKAPI
#endif
using VkVoidFn             = void (OG_VKAPI*)();
using VkGetInstanceProc    = VkVoidFn (OG_VKAPI*)(void* instance, const char* name);
using VkGetMemoryPropsProc = void (OG_VKAPI*)(void* physicalDevice, VkMemProps* props);
}

static uint64_t videoMemoryMiB(const Device& device) {
  const auto nat = device.native();
  if(nat.instance==nullptr || nat.physicalDevice==nullptr || nat.getInstanceProcAddr==nullptr)
    return 0;
  auto getProc  = reinterpret_cast<VkGetInstanceProc>(nat.getInstanceProcAddr);
  auto getProps = reinterpret_cast<VkGetMemoryPropsProc>(getProc(nat.instance,"vkGetPhysicalDeviceMemoryProperties"));
  if(getProps==nullptr)
    return 0;
  VkMemProps props = {};
  getProps(nat.physicalDevice,&props);
  uint64_t size = 0;
  for(uint32_t i=0; i<props.memoryHeapCount && i<16; ++i)
    if(props.memoryHeaps[i].flags & 0x1) // VK_MEMORY_HEAP_DEVICE_LOCAL_BIT
      size = std::max(size,props.memoryHeaps[i].size);
  return size/(1024*1024);
  }
#endif

static uint64_t systemMemoryMiB() {
#if defined(_WIN32)
  MEMORYSTATUSEX st = {};
  st.dwLength = sizeof(st);
  return GlobalMemoryStatusEx(&st) ? uint64_t(st.ullTotalPhys/(1024*1024)) : 0;
#elif defined(__APPLE__)
  return ogAppleSystemMemoryMiB();
#elif defined(_SC_PHYS_PAGES)
  const long pages = sysconf(_SC_PHYS_PAGES), size = sysconf(_SC_PAGESIZE);
  return pages>0 && size>0 ? uint64_t(pages)*uint64_t(size)/(1024*1024) : 0;
#else
  return 0;
#endif
  }

const HardwareClass& HardwareClass::get() {
  static const HardwareClass ret = []() {
    auto& device = Resources::device();
    auto& gpu    = device.properties();
    Facts f;
    f.gpuName  = gpu.name;
    f.discrete = gpu.type==DeviceType::Discrete;
#if defined(__APPLE__)
    // Metal calls the unified memory of Apple Silicon integrated, but it is the working set of the GPU
    f.discrete = f.discrete || ogAppleSilicon();
#endif
    f.rayQuery = gpu.raytracing.rayQuery;
    f.vramMiB  = videoMemoryMiB(device);
    f.ramMiB   = systemMemoryMiB();
    // For tests on a large card: "vram=6144,ram=8192,rt=0,discrete=1", each part optional
    if(const char* sim = std::getenv("OG_SIM_HARDWARE")) {
      auto value = [sim](const char* key, uint64_t def) {
        for(const char* at = std::strstr(sim,key); at!=nullptr; at = std::strstr(at+1,key))
          if(at==sim || at[-1]==',')
            return uint64_t(std::strtoull(at+std::strlen(key),nullptr,10));
        return def;
        };
      f.vramMiB  = value("vram=",f.vramMiB);
      f.ramMiB   = value("ram=",f.ramMiB);
      f.rayQuery = f.rayQuery && value("rt=",1)!=0;
      f.discrete = value("discrete=",f.discrete ? 1 : 0)!=0;
      if(value("rt=",1)==0)
        f.gpuName = "GTX (simulated)";
      }
    auto c = classify(f);
    Log::i("Hardware: GPU memory MiB=",c.vramMiB," system memory MiB=",c.ramMiB," ray tracing hardware=",c.fastRayQuery,
           " class=",toString(c.level)," texture limit=",c.textureMaxSize," world cache MiB=",c.worldCacheMiB);
    return c;
    }();
  return ret;
  }
