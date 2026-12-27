#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

// Block compressed DDS files (DXT1/3/5, ATI1/2) with mip levels, the way the game stores its textures.
namespace DdsMips {

// Removes the finest levels until no side is longer than maxSize: the picture itself is not unpacked.
// Returns the number of levels removed; files of another kind and files without mips stay as they are.
inline uint32_t dropLargest(std::vector<uint8_t>& dds, uint32_t maxSize) {
  enum : size_t { Height=12, Width=16, LinearSize=20, MipCount=28, FourCC=84, HeaderSize=128 };
  if(maxSize==0 || dds.size()<HeaderSize || std::memcmp(dds.data(),"DDS ",4)!=0)
    return 0;
  auto get = [&dds](size_t at) { uint32_t v=0; std::memcpy(&v,dds.data()+at,4); return v; };
  auto set = [&dds](size_t at, uint32_t v) { std::memcpy(dds.data()+at,&v,4); };

  char cc[4] = {};
  std::memcpy(cc,dds.data()+FourCC,4);
  uint32_t block = 0;
  if(std::memcmp(cc,"DXT1",4)==0 || std::memcmp(cc,"ATI1",4)==0 || std::memcmp(cc,"BC4U",4)==0)
    block = 8;
  else if(std::memcmp(cc,"DXT3",4)==0 || std::memcmp(cc,"DXT5",4)==0 || std::memcmp(cc,"ATI2",4)==0 || std::memcmp(cc,"BC5U",4)==0)
    block = 16;
  if(block==0)
    return 0;

  auto levelBytes = [block](uint32_t w, uint32_t h) { return size_t((w+3)/4)*size_t((h+3)/4)*block; };
  uint32_t w = get(Width), h = get(Height), mips = get(MipCount), dropped = 0;
  size_t   skip = 0;
  while(std::max(w,h)>maxSize && mips>1 && HeaderSize+skip+levelBytes(w,h)<dds.size()) {
    skip += levelBytes(w,h);
    w     = std::max(w/2,1u);
    h     = std::max(h/2,1u);
    --mips;
    ++dropped;
    }
  if(dropped==0)
    return 0;
  dds.erase(dds.begin()+HeaderSize, dds.begin()+ptrdiff_t(HeaderSize+skip));
  set(Width,w);
  set(Height,h);
  set(MipCount,mips);
  set(LinearSize,uint32_t(levelBytes(w,h)));
  return dropped;
  }

}
