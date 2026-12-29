#pragma once

#include <filesystem>
#include <string>

class WorldEdit;

// Where the editor writes. Levels never go back into the game or a mod: they are written into a folder of the
// editor's own, laid out like a mod folder, which the game takes with -overlay.
class EditorOutput final {
  public:
    static void setRoot(const std::filesystem::path& root);
    static auto root() -> const std::filesystem::path&;

    // Returns the path of the level written; throws with the reason when nothing was written
    static auto save(WorldEdit& world) -> std::filesystem::path;

  private:
    static void pack(const std::filesystem::path& worlds);
  };
