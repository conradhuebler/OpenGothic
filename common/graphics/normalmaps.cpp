#include "normalmaps.h"

#include <Tempest/File>
#include <Tempest/Log>
#include <Tempest/MemReader>
#include <Tempest/Pixmap>
#include <Tempest/TextCodec>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <vector>

#include "resources.h"
#include "utils/ddsmips.h"

using namespace Tempest;

static std::string lowerCase(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::tolower(uint8_t(c)));
  return ret;
  }

static uint32_t readU32(const std::vector<uint8_t>& d, size_t at) {
  uint32_t v = 0;
  std::memcpy(&v,d.data()+at,4);
  return v;
  }

// One BC4 block: two end points and 3 bits per texel
static void decodeBc4(const uint8_t* block, uint8_t (&out)[16], bool isSigned) {
  int v[8] = {};
  v[0] = isSigned ? int(int8_t(block[0]))+128 : block[0];
  v[1] = isSigned ? int(int8_t(block[1]))+128 : block[1];
  if(v[0]>v[1]) {
    for(int i=1; i<7; ++i)
      v[i+1] = ((7-i)*v[0] + i*v[1])/7;
    } else {
    for(int i=1; i<5; ++i)
      v[i+1] = ((5-i)*v[0] + i*v[1])/5;
    v[6] = 0;
    v[7] = 255;
    }
  uint64_t bits = 0;
  std::memcpy(&bits,block+2,6);
  for(int i=0; i<16; ++i)
    out[i] = uint8_t(std::clamp(v[(bits>>(3*i)) & 7u], 0, 255));
  }

// BC5 is not known to the image codecs of the engine: unpack the largest level to RGBA8
static bool decodeBc5(const std::vector<uint8_t>& dds, Pixmap& out) {
  if(dds.size()<128 || std::memcmp(dds.data(),"DDS ",4)!=0)
    return false;
  const uint32_t h      = readU32(dds,12);
  const uint32_t w      = readU32(dds,16);
  const uint32_t fourCC = readU32(dds,84);

  auto   is     = [fourCC](const char* c) { return std::memcmp(&fourCC,c,4)==0; };
  size_t offset = 128;
  bool   sign   = is("BC5S");
  if(is("DX10") && dds.size()>=148) {
    const uint32_t dxgi = readU32(dds,128);
    if(dxgi!=83 && dxgi!=84) // DXGI_FORMAT_BC5_UNORM / _SNORM
      return false;
    sign   = dxgi==84;
    offset = 148;
    }
  else if(!is("ATI2") && !is("BC5U") && !sign) {
    return false;
    }

  const size_t bw = (w+3)/4, bh = (h+3)/4;
  if(w==0 || h==0 || w>16384 || h>16384 || dds.size()<offset+bw*bh*16)
    return false;

  Pixmap pm(w,h,TextureFormat::RGBA8);
  auto*  px = reinterpret_cast<uint8_t*>(pm.data());
  for(size_t by=0; by<bh; ++by)
    for(size_t bx=0; bx<bw; ++bx) {
      const uint8_t* block = dds.data()+offset+(by*bw+bx)*16;
      uint8_t        r[16], g[16];
      decodeBc4(block,   r,sign);
      decodeBc4(block+8, g,sign);
      for(size_t i=0; i<16; ++i) {
        const size_t x = bx*4+i%4, y = by*4+i/4;
        if(x>=w || y>=h)
          continue;
        uint8_t* p = px+(y*w+x)*4;
        p[0] = r[i];
        p[1] = g[i];
        p[2] = 255; // the shader rebuilds z from x and y
        p[3] = 255;
        }
      }
  out = std::move(pm);
  return true;
  }

void NormalMaps::addFolder(const std::filesystem::path& dir) {
  std::error_code ec;
  if(!std::filesystem::is_directory(dir,ec))
    return;
  size_t count = 0;
  using std::filesystem::recursive_directory_iterator;
  using std::filesystem::directory_options;
  auto it = recursive_directory_iterator(dir,directory_options::skip_permission_denied,ec);
  for(; !ec && it!=recursive_directory_iterator(); it.increment(ec)) {
    if(!it->is_regular_file(ec))
      continue;
    auto u8   = it->path().filename().u8string();
    auto name = lowerCase(std::string_view(reinterpret_cast<const char*>(u8.data()),u8.size()));
    if(name.find("_normal")==std::string::npos || (!name.ends_with(".dds") && !name.ends_with(".png")))
      continue;
    if(loose.emplace(std::move(name),it->path()).second)
      ++count;
    }
  if(count>0) {
    auto u8 = dir.u8string();
    Log::i("Normal maps: ",count," in \"",std::string(u8.begin(),u8.end()),"\"");
    }
  cache.clear();
  }

void NormalMaps::clear() {
  cache.clear();
  loose.clear();
  }

const NormalMaps::Map& NormalMaps::find(std::string_view texture) {
  auto stem = lowerCase(texture.substr(0,texture.rfind('.')));
  auto it   = cache.find(stem);
  if(it!=cache.end())
    return it->second.map;

  Entry e = load(stem);
  if(e.map.tex==nullptr) {
    // skin colours of one body share their geometry, packs often bring one map for all: HUM_BODY_V0_C1 -> .._V0
    const size_t c = stem.rfind("_c");
    if(c!=std::string::npos && c+2<stem.size() &&
       std::all_of(stem.begin()+ptrdiff_t(c+2), stem.end(), [](char ch){ return std::isdigit(uint8_t(ch))!=0; }))
      e.map = find(std::string_view(stem).substr(0,c)); // owned by the entry of the base name
    }
  return cache.emplace(std::move(stem),std::move(e)).first->second.map;
  }

NormalMaps::Entry NormalMaps::load(const std::string& stem) {
  static const char* suffix[] = {"_normal.dds", "_normal.png", "_normal_gl.dds", "_normal_gl.png"};

  std::vector<uint8_t> raw;
  std::string          name;
  bool                 openGl = false;
  // every loose file before anything from the archives
  for(int pass=0; pass<2 && raw.empty(); ++pass)
    for(int i=0; i<4 && raw.empty(); ++i) {
      name   = stem+suffix[i];
      openGl = i>=2;
      if(pass==0) {
        auto f = loose.find(name);
        if(f==loose.end())
          continue;
        std::ifstream fin(f->second,std::ios::binary);
        raw.assign(std::istreambuf_iterator<char>(fin), std::istreambuf_iterator<char>());
        }
      else if(const auto* entry = Resources::vdfsIndex().find(name)) {
        auto reader = entry->open_read();
        reader->seek(0, zenkit::Whence::END);
        raw.resize(reader->tell());
        reader->seek(0, zenkit::Whence::BEG);
        reader->read(raw.data(), raw.size());
        }
      }

  Entry ret;
  if(raw.empty())
    return ret;
  try {
    DdsMips::dropLargest(raw,Resources::getTextureMaxSize());
    Pixmap pm;
    if(!decodeBc5(raw,pm)) {
      MemReader rd(raw.data(),raw.size());
      pm = Pixmap(rd);
      }
    // mips are needed against flicker: packs without them get unpacked and mipped
    ret.tex        = std::make_unique<Texture2d>(Resources::device().texture(pm,true));
    ret.map.tex    = ret.tex.get();
    ret.map.openGl = openGl;
    }
  catch(...) {
    Log::e("unable to load normal map \"",name,"\"");
    ret = Entry();
    }
  return ret;
  }
