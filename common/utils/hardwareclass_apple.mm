#include <Metal/Metal.h>
#include <sys/sysctl.h>

#include <cstdint>

// Metal reports the working set as the memory the GPU may use, which for unified memory is what the system grants
extern "C" uint64_t ogAppleVideoMemoryMiB() {
  @autoreleasepool {
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if(device==nil)
      return 0;
    return uint64_t([device recommendedMaxWorkingSetSize]/(1024*1024));
    }
  }

extern "C" uint64_t ogAppleSystemMemoryMiB() {
  uint64_t bytes = 0;
  size_t   size  = sizeof(bytes);
  if(sysctlbyname("hw.memsize",&bytes,&size,nullptr,0)!=0)
    return 0;
  return bytes/(1024*1024);
  }

extern "C" bool ogAppleSilicon() {
  int    value = 0;
  size_t size  = sizeof(value);
  if(sysctlbyname("hw.optional.arm64",&value,&size,nullptr,0)==0)
    return value!=0;
#if defined(__arm64__) || defined(__aarch64__)
  return true;
#else
  return false;
#endif
  }
