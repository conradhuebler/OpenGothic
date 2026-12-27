#pragma once

#include <zenkit/DaedalusScript.hh>

#include <cstdint>
#include <memory>
#include <vector>

/*
  [PATCHES] learnPreview: what a choice at a teacher would do, found by running its compiled function dry.

  An interpreter of its own runs the bytecode of the choice the way the VM would, but every write goes to a shadow
  copy: script variables, members of the characters, talents and items stay as they are. Output, AI and log externals
  are skipped. The hero is given plenty of learning points and gold, so that the price shows even if he cannot pay it.
  The thresholds, limits and costs are thereby those of the scripts of the mod. Anything that cannot be followed,
  such as a decision on the answer of an external that is not known here, gives no numbers.
  */
namespace LearnPreview {

class Host {
  public:
    virtual ~Host()=default;
    virtual int  talentSkill(const zenkit::DaedalusInstance& npc, int talent) = 0;
    virtual int  talentValue(const zenkit::DaedalusInstance& npc, int talent) = 0;
    virtual int  itemCount  (const zenkit::DaedalusInstance& npc, uint32_t item) = 0;
    virtual bool knowsInfo  (uint32_t npc, uint32_t info) = 0;
    virtual bool isDead     (const zenkit::DaedalusInstance& npc) = 0;
    // the character of an instance symbol, null if there is none in the world
    virtual std::shared_ptr<zenkit::DaedalusInstance> npc(uint32_t symbol) = 0;
  };

enum class Kind : uint8_t {
  Attribute,    // index: ATR_*
  HitChance,    // index: TALENT_*
  TalentSkill,
  TalentValue,
  };

struct Change {
  Kind    kind   = Kind::Attribute;
  int32_t index  = 0;
  int32_t before = 0;
  int32_t after  = 0;
  };

struct Result {
  bool                followed = false; // the function could be run to its end
  bool                asksLp   = false; // it looked at the learning points of the hero
  int32_t             lpCost   = 0;
  int32_t             goldCost = 0;
  std::vector<Change> changes;
  };

// self and other of the VM have to be set as for the call of the function; 'gold' is the currency item, 0 for none
Result simulate(zenkit::DaedalusScript& script, uint32_t function,
                const std::shared_ptr<zenkit::DaedalusInstance>& hero, uint32_t gold, Host& host);

}
