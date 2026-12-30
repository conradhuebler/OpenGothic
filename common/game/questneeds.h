#pragma once

#include <zenkit/DaedalusScript.hh>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

/*
  [PATCHES] questNeeds: what a running quest still wants the hero to bring, read from the compiled scripts.

  The conditions and information functions of the dialogs are walked by an interpreter of their own, which
  writes nothing: assignments go to a copy, externals are only asked. "Npc_HasItems(hero,X)" stays open and the
  walk takes both ways. A requirement is reported only if a branch that needs the items moves the quest log topic
  forward and no branch without them does the same. Anything the walk cannot follow gives nothing.

  A delivery that names no quest belongs to one all the same if it takes everything it asks for, writes to no
  quest log topic itself and its condition asks for an earlier talk with the same person that wrote to this
  topic and no other (Velaya: Thorben's tools for "Hausbau").
  */
class QuestNeeds final {
  public:
    struct Dialog {
      uint32_t info      = 0; // symbol of the C_INFO instance
      uint32_t npc       = 0; // symbol of the npc instance
      uint32_t condition = 0; // symbols of the two functions
      uint32_t function  = 0;
      bool     permanent = false;
      };

    class Host {
      public:
        virtual ~Host()=default;
        virtual int                              itemCount(uint32_t item) = 0;                       // of the hero
        virtual bool                             knowsInfo(uint32_t npc, uint32_t info) = 0;         // as Npc_KnowsInfo
        virtual bool                             isDead(uint32_t npc) = 0;
        virtual const zenkit::DaedalusInstance*  instance(uint32_t symbol) { (void)symbol; return nullptr; }
        virtual std::string                      itemName(uint32_t item) = 0;
        virtual std::string                      dialogLine(std::string_view output) = 0;           // AI_Output
      };

    enum class Mode : int {
      Off       = 0,
      Mentioned = 1,
      All       = 2,
      };

    struct Labels {
      std::string_view head; // "Still needed: "
      std::string_view of;   // " of "
      std::string_view orr;  // " or "
      };

    struct Item {
      uint32_t item  = 0;
      int32_t  count = 0;
      bool operator==(const Item&) const = default;
      auto operator<=>(const Item&) const = default;
      };
    using Option = std::vector<Item>;    // all of them
    struct Need {
      std::vector<Option>   options;     // one of them
      std::vector<uint32_t> dialogs;     // where it comes from
      };

    struct Mark {
      uint32_t item    = 0;
      int32_t  count   = 0;     // 0 for a guess
      bool     guessed = false;
      };

    QuestNeeds(zenkit::DaedalusScript& script, std::vector<Dialog> dialogs);

    /// the items to mark for a quest: what the scripts ask for ("all" or only what was spoken of). "guess": if the
    /// scripts give nothing, those of "carried" whose name stands in heard() as well
    std::vector<Mark> marks(std::string_view topic, const std::vector<std::string>& entries, uint32_t hero, Host& host,
                            bool all, bool guess, const std::vector<uint32_t>& carried);

    std::vector<Need> needs(std::string_view topic, uint32_t hero, Host& host);
    /// what has been said about the quest: its entries and the heard lines of the dialogs, a line each
    std::string       heard(std::string_view topic, const std::vector<std::string>& entries, uint32_t hero, Host& host);
    /// is the item called "name" spoken of in a text of heard()
    static bool       namedIn(std::string_view heard, std::string_view name);
    /// lines for the text of the topic in the quest log, empty if there is nothing to say
    std::string       text (std::string_view topic, const std::vector<std::string>& entries, uint32_t hero,
                            Host& host, Mode mode, const Labels& labels);

  private:
    struct Scan {
      bool                      items = false;   // asks Npc_HasItems
      bool                      knows = false;   // asks Npc_KnowsInfo
      bool                      takes = false;   // moves items out of an inventory
      std::set<uint32_t>        strings;         // string symbols used
      std::set<uint32_t>        ints;            // global int variables used
      std::vector<std::string>  outputs;         // AI_Output names
      };
    struct Walker;

    const Scan& scan(uint32_t function);
    void        scanCode(uint32_t function, Scan& s, std::set<uint32_t>& visited);
    void        linkTopics();
    void        linkTopic(std::string_view topic, uint32_t hero, Host& host);
    bool        touches(const Scan& s, std::string_view topic);
    std::string str(uint32_t symbol);

    zenkit::DaedalusScript&                   script;
    std::vector<Dialog>                       dialogs;
    std::unordered_map<uint32_t,Scan>         scans;
    std::map<uint32_t,std::set<std::string>>  misTopic; // MIS_ variable -> topics
    std::set<uint32_t>                        housekeeping;
    std::set<uint32_t>                        relevant;
    std::set<uint32_t>                        startsSeen; // dialog functions read for their quest start
    std::set<uint32_t>                        unwalkable; // and those that could not be followed
    bool                                      linked = false;
  };
