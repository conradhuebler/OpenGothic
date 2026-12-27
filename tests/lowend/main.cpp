#include "../../common/utils/ddsmips.h"
#include "../../common/utils/hardwareclass.h"

#include <iostream>
#include <stdexcept>

static void check(bool ok, const char* message) {
  if(!ok)
    throw std::runtime_error(message);
  }

static HardwareClass card(const char* name, bool discrete, bool rayQuery, uint64_t vram, uint64_t ram) {
  HardwareClass::Facts f;
  f.gpuName  = name;
  f.discrete = discrete;
  f.rayQuery = rayQuery;
  f.vramMiB  = vram;
  f.ramMiB   = ram;
  return HardwareClass::classify(f);
  }

static std::vector<uint8_t> dds(const char* fourCC, uint32_t w, uint32_t h, uint32_t mips, uint32_t block) {
  std::vector<uint8_t> ret(128);
  std::memcpy(ret.data(),"DDS ",4);
  std::memcpy(ret.data()+12,&h,4);
  std::memcpy(ret.data()+16,&w,4);
  std::memcpy(ret.data()+28,&mips,4);
  std::memcpy(ret.data()+84,fourCC,4);
  for(uint32_t i=0; i<mips; ++i) {
    // every level is filled with its own number
    ret.insert(ret.end(), size_t((w+3)/4)*size_t((h+3)/4)*block, uint8_t(i));
    w = std::max(w/2,1u);
    h = std::max(h/2,1u);
    }
  return ret;
  }

static uint32_t u32(const std::vector<uint8_t>& d, size_t at) {
  uint32_t v = 0;
  std::memcpy(&v,d.data()+at,4);
  return v;
  }

int main() {
  try {
    auto c = card("NVIDIA GeForce RTX 5070 Ti",true,true,16303,64000);
    check(c.level==HardwareClass::High && c.fastRayQuery && c.textureMaxSize==0 && c.worldCacheMiB==512,
          "a large card with ray tracing hardware keeps everything");
    c = card("NVIDIA GeForce GTX 1660",true,true,6144,16000);
    check(c.level==HardwareClass::Medium && !c.fastRayQuery && c.textureMaxSize==2048,
          "a GTX card reports ray queries without the hardware for them");
    c = card("NVIDIA GeForce RTX 2060",true,true,6144,16000);
    check(c.level==HardwareClass::Medium && c.fastRayQuery, "6 GB with ray tracing hardware is medium and keeps the rays");
    c = card("AMD Radeon RX 580",true,false,8192,7800);
    check(c.level==HardwareClass::Medium && !c.fastRayQuery && c.textureMaxSize==0 && c.worldCacheMiB==0,
          "8 GB of memory do not keep the prepared level");
    c = card("NVIDIA GeForce GTX 1050",true,false,2048,8000);
    check(c.level==HardwareClass::Low && c.textureMaxSize==512, "2 GB is low");
    c = card("NVIDIA GeForce GTX 1050 Ti",true,false,4096,16000);
    check(c.level==HardwareClass::Medium && c.textureMaxSize==2048, "4 GB is medium");
    c = card("NVIDIA GeForce GTX 1060 3GB",true,false,3072,16000);
    check(c.level==HardwareClass::Low && c.textureMaxSize==1024, "3 GB is low");
    c = card("Intel(R) UHD Graphics 630",false,false,16000,16000);
    check(c.level==HardwareClass::Low && c.textureMaxSize==0, "integrated graphics is low, its memory is the system's");
    c = card("Some card",true,true,0,0);
    check(c.level==HardwareClass::High && c.textureMaxSize==0 && c.worldCacheMiB==512, "unknown sizes change nothing");

    auto d = dds("DXT1",1024,512,11,8);
    const size_t before = d.size();
    check(DdsMips::dropLargest(d,2048)==0 && d.size()==before, "a texture within the limit stays");
    check(DdsMips::dropLargest(d,256)==2, "1024 to 256 drops two levels");
    check(u32(d,16)==256 && u32(d,12)==128 && u32(d,28)==9, "the header names the new size");
    check(u32(d,20)==64*32*8 && d[128]==2 && d.size()==before-(256*128+128*64)*8, "the data starts at the third level");
    d = dds("DXT5",2048,2048,1,16);
    check(DdsMips::dropLargest(d,512)==0, "a texture without mips stays");
    d = dds("DXT5",2048,2048,12,16);
    check(DdsMips::dropLargest(d,1)==11 && u32(d,16)==1 && u32(d,28)==1 && d.size()==128+16, "the last level is kept");
    d = dds("DX10",2048,2048,12,16);
    check(DdsMips::dropLargest(d,512)==0, "other formats stay");
    d = dds("ATI2",4096,4096,13,16);
    d.resize(128+1000); // cut short
    check(DdsMips::dropLargest(d,512)==0, "a broken file stays");
    d = dds("DXT3",300,200,4,16);
    check(DdsMips::dropLargest(d,150)==1 && u32(d,16)==150 && u32(d,12)==100 && d[128]==1, "sizes that are no power of two");
    d = dds("DXT1",512,512,10,8);
    check(DdsMips::dropLargest(d,0)==0, "0 is no limit");
    std::cout << "low end tests passed\n";
    return 0;
    }
  catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
    }
  }
