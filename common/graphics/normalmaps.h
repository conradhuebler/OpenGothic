#pragma once

#include <Tempest/Texture2d>

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

// Normal maps of texture packs, named as the D3D11 renderer for Gothic expects them: "<texture>_normal.dds" for
// DirectX style maps (green grows downwards in the picture). "<texture>_normal_gl.dds" marks OpenGL style ones.
// Looked up in loose folders first, then in the archives of the game and its mods.
class NormalMaps {
  public:
    struct Map {
      const Tempest::Texture2d* tex    = nullptr;
      bool                      openGl = false;
      };

    void        addFolder(const std::filesystem::path& dir); // earlier folders win
    void        clear();
    size_t      looseCount() const { return loose.size(); }

    const Map&  find(std::string_view texture);

  private:
    struct Entry {
      Map                                  map;
      std::unique_ptr<Tempest::Texture2d> tex;
      };
    Entry load(const std::string& stem);

    std::unordered_map<std::string,std::filesystem::path> loose; // lower case file name
    std::unordered_map<std::string,Entry>                 cache; // lower case texture name without extension
  };
