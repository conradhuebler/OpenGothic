#pragma once

#include <Tempest/Event>

#include <string>

#include "game/constants.h"

class Item;
class Npc;

/*
  [PATCHES] numberSlots: items of the inventory on the number keys 1 to 0, kept in the savegame.

  A slot with an item the hero carries takes its key over, from the game (1 melee weapon, 2 ranged weapon, 3 to 0 the
  spells) and from the hooks of mods; an empty slot leaves the key as it was.
  */
namespace NumberSlots {
  constexpr int count = 10;

  bool  enabled();
  // 0..9 for the keys 1..9 and 0, -1 for any other
  int   slotOf(Tempest::Event::KeyType key);
  char  digit (int slot);
  // nullptr if the slot is empty or the hero has the item no more
  Item* resolve(Npc& pl, int slot);
  // puts the item on the key, or takes it off if it is there already
  void  toggle (Npc& pl, int slot, const Item& item);
  // what the key did before it was taken, in the language of the game
  std::string replaced(Npc& pl, int slot);
  }
