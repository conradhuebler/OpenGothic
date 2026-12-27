#pragma once

#include <zenkit/DaedalusScript.hh>

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

/*
  What the hero can make at a station, read from the compiled scripts (the combined screen, [PATCHES] allView).

  Gothic makes potions, forged weapons and runes with dialogs of the hero: the condition of such a dialog asks for the
  station (PLAYER_MOBSI_PRODUCTION==MOBSI_...) and a talent, its function asks for the ingredients, takes them and
  creates the product. The functions are read statically, nothing is run or written. What does not have that shape
  (cooking, the steps at the anvil, which are events of the animations; recipes of mods with their own menus) gives
  nothing here.
  */
namespace CraftRecipes {
  struct Dialog {
    uint32_t info      = 0;
    uint32_t condition = 0; // symbols of the two functions
    uint32_t function  = 0;
    };

  struct Item {
    uint32_t item  = 0;
    int32_t  count = 0;
    };

  struct Talent {
    uint32_t symbol = 0; // script variable, for example PLAYER_TALENT_ALCHEMY
    uint16_t index  = 0;
    auto operator<=>(const Talent&) const = default;
    };

  struct Recipe {
    std::string         station; // name of the constant, for example MOBSI_POTIONALCHEMY
    std::vector<Talent> talents; // all of them have to be TRUE
    std::vector<Item>   product;
    std::vector<Item>   needs;
    };

  // "dialogs" are those of the hero (C_INFO whose npc is the hero)
  std::vector<Recipe> read(zenkit::DaedalusScript& script, const std::vector<Dialog>& dialogs);
  }
