#pragma once

#include <vector>
#include <string>
#include <cstdint>

class Serialize;

class QuestLog final {
  public:
    QuestLog();

    enum class Status : uint8_t {
      Running  = 1,
      Success  = 2,
      Failed   = 3,
      Obsolete = 4
      };

    enum Section : uint8_t {
      Mission = 0,
      Note    = 1
      };

    struct Quest {
      std::string name;
      Section     section=Section::Mission;
      Status      status =Status::Running;

      std::vector<std::string> entry;
      };

    Quest& add      (std::string_view name, Section s);
    /// the notes whose name begins so: the pages of a mod are written anew from its scripts
    void   removeNotes(std::string_view prefix);
    void   setStatus(std::string_view name, Status  s);
    void   addEntry (std::string_view name, std::string_view entry);
    /// the journal shows the newest topic first: LOG_MoveToTop of the mods makes a topic the newest
    void   moveToTop(std::string_view name);
    // "OrderedLogs": a topic is unread from a new entry on until it is opened; not part of the savegame
    bool   isUnread(std::string_view name) const;
    void   markRead(std::string_view name) const;
    // Quests the player marked on the combined screen: their items are pointed out in the inventory
    bool   isMarked  (std::string_view name) const;
    void   toggleMark(std::string_view name) const;
    bool   hasMarks() const { return !marked.empty(); }
    // an entry of their own in the savegame: saves without it have no marks, older builds do not read it
    void   saveMarks(Serialize &fout) const;
    // Quests whose items have been announced as gathered, once for each; kept in the savegame too
    bool   isGathered (std::string_view name) const;
    void   setGathered(std::string_view name) const;
    bool   hasGathered() const { return !gathered.empty(); }
    void   saveGathered(Serialize &fout) const;
    void   loadGathered(Serialize &fin);
    void   loadMarks(Serialize &fin);

    void   save(Serialize &fout);
    void   load(Serialize &fin);

    /// status of a topic, -1 if there is none (LOG_GetTopicStatus of the mods)
    int    status(std::string_view name) const;

    size_t questCount() const { return quests.size(); }
    auto   quest(size_t i) const -> const Quest& { return quests[i]; }


  private:
    Quest* find(std::string_view name);

    mutable std::vector<std::string> unread;
    mutable std::vector<std::string> marked;
    mutable std::vector<std::string> gathered;
    std::vector<Quest> quests;
  };
