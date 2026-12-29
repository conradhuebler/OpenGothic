#include "property.h"

#include "game/constants.h"
#include "game/gamescript.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "physics/dynamicworld.h"
#include "world/world.h"

// Is there somebody of this instance who still has a say? The dead have none, and neither have enemies of the hero.
// Somebody unconscious counts as an enemy only by what he is, not by the temper of the fight that put him down:
// a friend knocked out in a brawl keeps his things.
static bool ownerObjects(const Npc& hero, size_t instance, bool absent) {
  auto& world = const_cast<Npc&>(hero).world();
  bool  found = false, objects = false;
  world.detectNpc(hero.position(),1e9f,[&](Npc& n) {
    if(&n==&hero || n.instanceSymbol()!=instance)
      return;
    found = true;
    if(n.isDead())
      return;
    Attitude att = ATT_NULL;
    if(n.isDown()) {
      att = n.attitude();
      if(att==ATT_NULL)
        att = world.script().guildAttitude(n,hero);
      } else {
      att = world.script().personAttitude(n,hero);
      }
    objects |= att!=ATT_HOSTILE;
    });
  return found ? objects : absent;
  }

// The guild of a room whose people can be stolen from: not the hero's own, and not one that fights him anyway
static bool foreignGuild(const Npc& hero, int32_t guild) {
  auto& script = const_cast<Npc&>(hero).world().script();
  return guild>int32_t(GIL_NONE) && guild!=int32_t(hero.guild()) &&
         (guild==int32_t(GIL_PUBLIC) || script.guildAttitude(guild,int32_t(hero.guild()))!=ATT_HOSTILE);
  }

// A room the scripts gave to a guild, public ones too: what lies there is not for the taking
static bool foreignRoom(const Npc& hero, const Tempest::Vec3& at) {
  auto&         world = const_cast<Npc&>(hero).world();
  const int32_t here  = world.guildOfRoom(const_cast<Npc&>(hero).portalName());
  // the room of the thing as that of a person is found: by the floor under it. The point of a thing on a table or a
  // shelf often lies in no room of the level, and what stood free seen from the door was property once inside
  const int32_t there = world.assignedRoomGuild(at);
  const auto    floor = world.physic()->landRay(at+Tempest::Vec3(0,20,0),500);
  const int32_t under = floor.sector!=nullptr ? world.guildOfRoom(std::string_view(floor.sector)) : GIL_NONE;
  return foreignGuild(hero,here) || foreignGuild(hero,there) || foreignGuild(hero,under);
  }

bool Property::isOwned(const Npc& hero, const Item& it) {
  const auto& h       = it.handle();
  const bool  dropped = (uint32_t(h.flags) & ITM_DROPPED)!=0;
  const auto  me      = int32_t(hero.instanceSymbol());
  if(h.owner==me)
    return false;
  // somebody who is gone keeps only what was made his, not what fell from him
  if(h.owner!=0 && ownerObjects(hero,size_t(h.owner),!dropped))
    return true;
  if(dropped)
    return false;
  if(h.owner_guild!=0 && h.owner_guild!=int32_t(hero.guild()))
    return true;
  return foreignRoom(hero,it.midPosition());
  }

bool Property::isOwned(const Npc& hero, const Interactive& chest) {
  auto& script = const_cast<Npc&>(hero).world().script();
  if(!chest.ownerName().empty()) {
    const size_t id = script.findSymbolIndex(chest.ownerName());
    if(id==hero.instanceSymbol())
      return false;
    if(id!=size_t(-1) && ownerObjects(hero,id,true))
      return true;
    }
  if(!chest.ownerGuildName().empty()) {
    // levels name guilds the scripts do not know (BAU_GLD): somebody's all the same
    auto* sym = script.findSymbol(chest.ownerGuildName());
    if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::INT || foreignGuild(hero,sym->get_int()))
      return true;
    }
  return foreignRoom(hero,chest.position());
  }
