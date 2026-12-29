#pragma once

#include <Tempest/Widget>
#include <Tempest/Painter>

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "graphics/inventoryrenderer.h"
#include "game/inventory.h"

class Npc;
class GthFont;
class KeyCodec;

/*
  [PATCHES] allView: inventory, quest log, character values and crafting on one screen, in the fonts and textures of the
  game. Off by default; the screens of the game stay as they are then.

  The screen only reads, except that an item of the inventory can be used, put on or off and put down, as in the
  inventory of the game. Splitting a stack in two cells is a view of this screen only.
  */
class OverviewMenu : public Tempest::Widget {
  public:
    enum Tab : uint8_t {
      T_Inventory,
      T_Quests,
      T_Character,
      T_Crafting,
      T_Count,
      };

    explicit OverviewMenu(const KeyCodec& key);
    ~OverviewMenu() override;

    static bool enabled();

    void open (Npc& pl, Tab tab);
    void close();
    // only while the game goes on behind the screen (allViewPause=0)
    void tick();
    bool isActive() const { return active; }
    // the bar of the number keys, shown in the game while nothing else is on the screen
    void showSlotBar(Npc* pl);
    bool hasContent() const { return active || barPlayer!=nullptr; }
    void onWorldChanged();
    // the bars of the game at the bottom of the screen; "after": hit points, maximum, mana, maximum once the chosen
    // item is used, null if that is not known
    std::function<int()>                                                        barsHeight;
    std::function<void(Tempest::Painter&, Npc&, const std::array<int,4>* after)> paintBars;
    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void paintNumOverlay(Tempest::PaintEvent& e);

    void keyDownEvent   (Tempest::KeyEvent&   e) override;
    void keyUpEvent     (Tempest::KeyEvent&   e) override;
    void mouseDownEvent (Tempest::MouseEvent& e) override;
    void mouseMoveEvent (Tempest::MouseEvent& e) override;
    void mouseWheelEvent(Tempest::MouseEvent& e) override;
    void mouseDragEvent (Tempest::MouseEvent& e) override;
    void mouseUpEvent   (Tempest::MouseEvent& e) override;

  protected:
    void paintEvent(Tempest::PaintEvent& e) override;

  private:
    // Title: a heading of the journal, in the headline font; New: a quest with entries not read yet
    enum class Style : uint8_t { Normal, Head, Dim, Hi, Good, Bad, Guess, Title, New };

    struct Row {
      std::string text;
      std::string sub;              // smaller line below, dim
      std::string right;            // right aligned on the first line
      Style       style    = Style::Normal;
      int         id       = -1;    // selectable if >=0
      int         box      = -1;    // a box to mark a quest before the text: 0 open, 1 marked
      std::string stamp    = {};    // small line above: when an entry of the journal was written
      bool        divider  = false; // gap with a rule above: entries of the journal
      };

    struct List {
      std::vector<Row> rows;
      size_t           sel    = 0;  // index of the row
      int              scroll = 0;  // first row shown
      // the text below the list scrolls by pixels and glides to where it was sent
      int              detailScroll = 0;      // where it goes
      float            detailShown  = 0;      // where it is
      int              detailMost   = 0;      // as of the last painted frame
      int              detailPage   = 0;
      bool             detailPlaced = false;  // false: a new text, to be put at its newest end
      void             resetDetail() { detailScroll = 0; detailShown = 0; detailPlaced = false; }
      };

    struct Hit {
      Tempest::Rect rect;
      Tab           tab;
      enum Kind : uint8_t { Title, Chip, Row, Cell, Detail, Area, Mark, Doll, Order, Bar } kind;
      int           id = 0;
      };

    void refresh();
    void refreshQuests();
    void refreshCharacter();
    void refreshCrafting();
    void refreshWanted();
    void toggleMark();
    void paintSlotBar(Tempest::Painter& p, bool front);
    void paintSlotCell(Tempest::Painter& p, Npc& pl, int slot, const Tempest::Rect& r, bool front);
    void findStations();

    void paint      (Tempest::Painter& p, bool front);
    void paintInventory(Tempest::Painter& p, const Tempest::Rect& area, bool front);
    void paintList  (Tempest::Painter& p, Tab tab, const Tempest::Rect& area);
    void paintDetail(Tempest::Painter& p, Tab tab, const Tempest::Rect& area, const std::vector<Row>& rows);
    void paintChips (Tempest::Painter& p, Tab tab, Tempest::Rect& area, const std::vector<std::string>& names, size_t current,
                     Hit::Kind kind = Hit::Chip);
    void paintScrollBar(Tempest::Painter& p, const Tempest::Rect& r, float at, float shown, float total);
    void scrollDetail(Tab tab, int pixels);
    void dragBar    (int y);
    // [PATCHES] journalOldestFirst: the order of quests and of their entries
    static bool oldestFirst();
    void setOrder   (bool oldest);
    void paintBox   (Tempest::Painter& p, const Tempest::Rect& r, bool focus);
    int  rowHeight  (const Row& r, int width) const;
    auto rowFont    (Style s) const -> const GthFont&;
    int  drawRow    (Tempest::Painter& p, const Row& r, int x, int y, int width, bool selected);
    auto color      (Style s) const -> Tempest::Color;
    auto detailRows (Tab tab) const -> std::vector<Row>;

    void setFocus   (Tab t);
    void setSub     (Tab t, int delta, bool absolute=false);
    void move       (int dx, int dy);
    void moveList   (List& l, int delta);
    void activate   ();
    void useItem    (uint8_t slotHint);
    void dropItems  (size_t cell, size_t count);
    void takeOff    (size_t cell);
    void toggleSplit(size_t cell);
    void say        (std::string_view text);
    void paintCellMenu(Tempest::Painter& p);
    auto usePreview () -> const std::array<int,4>*;

    bool canUseItems() const;
    // one cell of the grid: an entry of the inventory, or a part of one that was split
    struct Cell {
      Inventory::Iterator it;
      size_t              count = 0;
      size_t              part  = 0;
      };
    auto cells() const -> std::vector<Cell>;
    auto categoryMask() const -> uint32_t;

    const KeyCodec&   keycodec;
    InventoryRenderer renderer;
    Npc*              player = nullptr;
    Npc*              barPlayer = nullptr;
    bool              active = false;
    bool              paused = false;
    bool              dollShown = false;    // on the last painted frame
    uint64_t          refreshed = 0;

    Tab               focus  = T_Inventory;
    int               first  = 0;           // first panel shown
    float             scale  = 1.f;
    size_t            itemSel    = 0;
    int               itemScroll = 0;
    int               columns    = 1;
    int               gridRows   = 1;
    size_t            category   = 0;
    size_t            questTab   = 0;
    size_t            craftTab   = 0;
    int               scrollDelta = 0;

    std::array<List,T_Count> lists;
    std::vector<Hit>         hits;

    // what marked quests are about, by item
    struct Wanted {
      int         count   = 0;     // 0 if only guessed
      bool        guessed = false;
      std::string quest;
      };
    std::map<uint32_t,Wanted> wanted;

    // parts of split stacks by item; forgotten when the screen closes
    mutable std::map<size_t,std::vector<size_t>> splits;
    size_t                    actCls  = size_t(-1); // the part that is being used or put down
    size_t                    actPart = 0;

    // left button held on food or a potion; right button held on a stack, the wheel says how many
    struct Press {
      size_t        cls   = size_t(-1);
      size_t        cell  = 0;
      size_t        count = 1;
      size_t        most  = 1;
      uint64_t      since = 0;
      Tempest::Rect rect;
      };
    Press                     hold, putDown;
    std::string               notice;
    uint64_t                  noticeUntil = 0;

    float                     dollAngle = 180.f;

    struct Preview {
      size_t             cls   = size_t(-1);
      std::array<int,4>  now   = {};
      std::array<int,4>  after = {};
      bool               known = false;
      };
    Preview                   preview;
    int                       dragX     = -1;
    Tab                       barTab    = T_Count;  // the scroll bar held by the mouse
    Tempest::Rect             barRect;
    uint64_t                  glided    = 0;

    struct Quest {
      size_t      id = 0;
      std::string needs;
      };
    std::vector<Quest>       quests;

    struct Recipe {
      std::string                             station;
      std::string                             name;
      std::vector<std::pair<uint32_t,int>>    needs;
      std::vector<std::pair<uint32_t,int>>    product;
      std::vector<std::pair<uint32_t,uint16_t>> talents;
      bool                                    fromAnim = false;
      };
    std::vector<Recipe>      recipes;
    std::vector<Recipe>      stations; // from the mobs of the world and their animations

    const Tempest::Texture2d* slot = nullptr;
    const Tempest::Texture2d* selT = nullptr;
    const Tempest::Texture2d* selU = nullptr;
    const Tempest::Texture2d* back = nullptr;
    const Tempest::Texture2d* menu = nullptr;
    const Tempest::Texture2d* barB = nullptr;
    const Tempest::Texture2d* barF = nullptr;
  };
