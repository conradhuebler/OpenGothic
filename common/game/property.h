#pragma once

class Npc;
class Item;
class Interactive;

// Whose things are these: what would count as theft if the hero took it, by the rules of the scripts (B_AssessTheft and
// B_AssessUseMob), whether anybody is there to see it or not
namespace Property {
  bool isOwned(const Npc& hero, const Item& it);
  bool isOwned(const Npc& hero, const Interactive& chest);
  }
