#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

// The switches and values of scripts/modstarter.py as pages of the game menu. Everything is read from and written to
// Gothic.ini, the starter takes over what changed there.
namespace ModOptions {

  enum class Kind {
    Switch, // off or on
    Range,  // slider over values
    Choice, // values with names
    Color,  // RRGGBB or off
    Preset, // sets many keys at once, see quality()
    };

  struct Option {
    const char*      key;
    const char*      section;
    Kind             kind;
    const char*      title;
    const char*      help;
    std::vector<int> values = {};
    const char*      unit   = "";      // behind the number of a Range
    const char*      names  = "";      // a|b|c for a Choice
    const char*      file   = nullptr; // comes with a patch, which the starter only loads while the switch is on
    const char*      needs  = nullptr; // key of the option this one is without effect without
    };

  // A topic on the top page, with a page of its own that lists its pages
  struct Group {
    const char*         menu;
    const char*         title;
    const char*         help;
    };

  struct Page {
    const char*         menu;
    int                 group;  // index into groups()
    const char*         title;
    const char*         help;
    std::vector<Option> options;
    };

  // The page that lists the groups
  inline constexpr std::string_view MenuName = "OPENGOTHIC_MODOPTIONS";

  // In the order of the menu; pages() are sorted by group
  const std::vector<Group>& groups();
  const std::vector<Page>&  pages();
  // Low, medium or high for everything that costs speed, or custom; stands above the list of groups
  const Option&            quality();
  // What the quality preset `level` (0 low, 1 medium, 2 high) sets
  void                     presetValues(int level, const std::function<void(const char* sec, const char* key, int value)>& fn);
  const Group*             findGroup(std::string_view menu);
  const Page*              find(std::string_view menu);
  bool                     isMenu(std::string_view menu);

  // What an item of the menu shows: the values it steps through and where it stands among them
  struct State {
    std::vector<int> values;
    int              index = 0;
    std::string      text; // of a choice box, all of its values
    };

  // A value set by hand in the ini becomes a step of its own
  State       read (const Option& opt);
  void        write(const Option& opt, State& state, int index);
  std::string valueText(const Option& opt, const State& state);
  // The help of the option, or what is missing for it
  std::string help (const Option& opt);
  // Held by the running mod: shown, but not to be changed
  bool        forced(const Option& opt);
  // Whether the options this one needs are on
  bool        active(const Option& opt);
  // How many of them stand above it on its page
  int         depth (const Page& page, const Option& opt);
  // The color a Color option stands on, false for none
  bool        color(const State& state, int& rgb);
  }
