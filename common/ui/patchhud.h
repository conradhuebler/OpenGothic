#pragma once

#include <Tempest/Painter>

#include <string>
#include <vector>

class Focus;
class Npc;
class World;

// Displays of the Spine patches, rebuilt here. The switches are in [PATCHES] of Gothic.ini, the details stay in the
// sections the patches use themselves, so the settings of an existing installation apply.
class PatchHud final {
  public:
    struct View {
      int   w     = 0;
      int   h     = 0;
      int   left  = 0;
      int   top   = 0;
      int   right = 0;
      float scale = 1.f;
      };

    void        paintStats(Tempest::Painter& p, World& world, Npc& pl, bool inventory, const View& view);
    void        countDeaths(const Npc* pl);
    static bool resetDeaths();

    static std::string healthText(const Npc& npc);
    static std::string manaText  (const Npc& npc);
    static std::string focusText (World& world, Npc& npc);

  private:
    struct Row {
      const char* icon = nullptr;
      std::string label;
      std::string text;
      };

    void        addAmmo (World& world, const Npc& pl);
    void        addMagic(Npc& pl);

    std::vector<Row> rows;
    std::string      lastSpell;
    bool             heroDead = false;
  };
