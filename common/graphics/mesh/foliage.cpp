#include "foliage.h"

#include <zenkit/Texture.hh>
#include <zenkit/Vfs.hh>

#include <mutex>
#include <string>
#include <unordered_map>

#include "graphics/mesh/submesh/packedmesh.h"
#include "resources.h"
#include "utils/fileext.h"

static std::string upperName(std::string_view s) {
  std::string name(s);
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return name;
  }

static bool isPlantMesh(std::string_view visual) {
  const std::string name = upperName(visual);
  if(name.find("STREET")!=std::string::npos) // contains TREE
    return false;
  for(const char* k:{"TREE","BAUM","BUSH","BUSCH","PINE","TANNE","FARN","FERN","ASPEN","IVY","PLANT"})
    if(name.find(k)!=std::string::npos)
      return true;
  return false;
  }

// whether more than a fifth of the texture is see-through, as between leaves and needles
static bool isCutOut(const std::string& texture, const VdfsIndex& files) {
  static std::mutex                           sync;
  static std::unordered_map<std::string,bool> cache; // the files of the game stay the same for the whole run
  const std::string key = upperName(texture);
  {
  std::lock_guard<std::mutex> g(sync);
  if(auto it=cache.find(key); it!=cache.end())
    return it->second;
  }

  bool        cut  = false;
  std::string name = key;
  if(FileExt::exchangeExt(name,"TGA","TEX"))
    name.insert(name.size()-4,"-C");
  if(const auto* entry = files.find(name)) {
    try {
      zenkit::Texture tex;
      auto reader = entry->open_read();
      tex.load(reader.get());
      const auto px = tex.as_rgba8(tex.mipmaps()>2 ? 2 : 0);
      size_t clear = 0;
      for(size_t i=3; i<px.size(); i+=4)
        clear += px[i]<128 ? 1 : 0;
      cut = clear*5 > px.size()/4;
      }
    catch(const std::exception&) {
      // unreadable: stays solid
      }
    }

  std::lock_guard<std::mutex> g(sync);
  cache[key] = cut;
  return cut;
  }

void passThroughFoliage(std::string_view visual, PackedMesh& mesh, const VdfsIndex& files) {
  if(!isPlantMesh(visual))
    return;
  for(auto& i:mesh.subMeshes)
    if(!i.material.disable_collision && isCutOut(i.material.texture,files))
      i.material.disable_collision = true;
  }
