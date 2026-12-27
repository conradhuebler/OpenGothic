#pragma once

#include <array>
#include <cstddef>
#include <string_view>

// Switches of [PATCHES] a mod holds for as long as it runs: [OPENGOTHIC_FORCE] of its -game ini, and OG_Force/
// OG_Release from its scripts (docs/mod-force.md). They lie on top of the settings of the player and are never written
// to Gothic.ini. Only the keys of the list below can be held, all of them numbers of gameplay or looks.
class ModForce {
  public:
    struct Key {
      const char* name;
      int         min, max;
      };
    static const Key*  keys(size_t& count);
    static const Key*  find(std::string_view name);

    enum class Result { Ok, Clamped, Unknown, BadValue };

    // value of the ini of the mod
    Result          setFromIni(std::string_view name, std::string_view value);
    // value of a script, above the one of the ini until release or the next session
    Result          setFromScript(std::string_view name, int value);
    bool            release(std::string_view name);
    void            releaseScript();

    bool            forced(std::string_view name) const;
    // text of the value in force, empty without one
    std::string_view value(std::string_view name) const;

  private:
    struct Value {
      char text[12] = {};
      void set(int v);
      };
    struct Entry {
      Value ini, script;
      bool  hasIni = false, hasScript = false;
      };
    static constexpr size_t MaxKeys = 192;

    const Entry* entry(std::string_view name) const;
    Entry*       entry(std::string_view name);
    void         recount();

    std::array<Entry,MaxKeys> entries = {};
    size_t                    held    = 0; // none held: nothing to search
  };
