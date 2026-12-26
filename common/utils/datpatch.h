#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

// A mod that changes GOTHIC.DAT can be given away without the original in it: scripts/datpatch.py writes what differs
// from the player's own file, the engine puts the two together when it loads ([FILES] GAMEPATCH of the mod ini).
// Copies out of the base and new bytes; the sizes and FNV-1a hashes of both files are checked, so a patch made for
// another edition of the game is refused instead of read as scripts. Nothing here knows the engine, see tests/controller
namespace DatPatch {

  // FNV-1a, 64 bit: G. Fowler, L. C. Noll, K.-P. Vo, RFC 9923
  inline uint64_t hash(const uint8_t* data, size_t size) {
    uint64_t h = 14695981039346656037ull;
    for(size_t i=0; i<size; ++i)
      h = (h ^ data[i])*1099511628211ull;
    return h;
    }

  inline constexpr std::string_view Magic = "OGDATPATCH1\n";

  struct Reader {
    const uint8_t* at  = nullptr;
    size_t         size = 0;

    bool bytes(void* to, size_t n) {
      if(n>size)
        return false;
      std::memcpy(to,at,n);
      at   += n;
      size -= n;
      return true;
      }
    bool number(uint64_t& v, size_t n) {
      uint8_t b[8] = {};
      if(!bytes(b,n))
        return false;
      v = 0;
      for(size_t i=n; i>0; --i)
        v = (v<<8) | b[i-1];
      return true;
      }
    };

  // nullptr if `out` holds the patched file, else why it does not
  inline const char* apply(const std::vector<uint8_t>& base, const std::vector<uint8_t>& patch, std::vector<uint8_t>& out) {
    out.clear();
    Reader r = {patch.data(), patch.size()};
    char   magic[12] = {};
    if(!r.bytes(magic,sizeof(magic)) || std::string_view(magic,sizeof(magic))!=Magic)
      return "not a script patch";
    uint64_t baseSize=0, baseHash=0, outSize=0, outHash=0;
    if(!r.number(baseSize,8) || !r.number(baseHash,8) || !r.number(outSize,8) || !r.number(outHash,8))
      return "the patch is cut off";
    if(baseSize!=base.size() || baseHash!=hash(base.data(),base.size()))
      return "the patch was made for another version of the game scripts";
    if(outSize>(1u<<28))
      return "the patch is broken";
    out.reserve(size_t(outSize));
    for(;;) {
      uint64_t op=0, off=0, len=0;
      if(!r.number(op,1))
        return "the patch is cut off";
      if(op==2)
        break;
      if(op==0) {
        if(!r.number(off,4) || !r.number(len,4) || off+len>base.size() || out.size()+len>outSize)
          return "the patch is broken";
        out.insert(out.end(), base.begin()+ptrdiff_t(off), base.begin()+ptrdiff_t(off+len));
        }
      else if(op==1) {
        if(!r.number(len,4) || len>r.size || out.size()+len>outSize)
          return "the patch is broken";
        out.insert(out.end(), r.at, r.at+len);
        r.at   += len;
        r.size -= size_t(len);
        }
      else {
        return "the patch is broken";
        }
      }
    if(out.size()!=outSize || hash(out.data(),out.size())!=outHash) {
      out.clear();
      return "the patch is broken";
      }
    return nullptr;
    }
  }
