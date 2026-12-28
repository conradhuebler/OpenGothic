#pragma once

#include <Tempest/Widget>
#include <Tempest/Texture2d>
#include <Tempest/Timer>

#include "graphics/inventoryrenderer.h"
#include "game/barter.h"
#include "game/inventory.h"
#include "game/quickslots.h"

class Npc;
class Item;
class Inventory;
class Interactive;
class World;
class KeyCodec;

class InventoryMenu : public Tempest::Widget {
  public:
    InventoryMenu(const KeyCodec& key);
    ~InventoryMenu();

    enum class State:uint8_t {
      Closed=0,
      Equip,
      Chest,
      Trade,
      Ransack,
      LockPicking
      };

    enum class LootMode:uint8_t {
      Normal=0,
      Stack,
      Ten,
      Hundred
      };

    enum class DrawPass:uint8_t {
      Back,
      Front
      };

    enum class WheelKind:uint8_t {
      Equipment,
      Character,
      System
      };

    // An entry without a section is an action, not a setting
    struct SystemToggle {
      const char* section;
      const char* key;
      const char* on;
      const char* off;
      };
    static auto systemToggles(bool touch) -> std::vector<SystemToggle>;

    void  close();
    void  open(Npc& pl);
    void  trade(Npc& pl,Npc& tr);
    bool  ransack(Npc& pl,Npc& tr);
    void  open(Npc& pl,Interactive& chest);
    State isOpen() const;
    // Feed of what quick loot has taken: the icons float to the left side of the screen
    void  addLoot(size_t item, size_t count);
    bool  hasLoot() const { return !loot.empty(); }
    bool  isActive() const;
    void  onWorldChanged();

    void  tick(uint64_t dt);
    void  draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void  paintNumOverlay(Tempest::PaintEvent& e);
    void  controllerAction(int action, bool repeat=false);
    // Touch: tap a cell to select it and tap it again to use it; hold a consumable or document to pin it to the equipment wheel.
    bool  touchBegin(Tempest::Point pos);
    void  touchHold();
    void  touchMove(Tempest::Point pos);
    void  touchEnd(bool tap);
    void  openWheel(Npc& pl, WheelKind kind=WheelKind::Equipment);
    void  openQuickWheel(Npc& pl, size_t slot);
    bool  isWheelOpen() const { return wheelActive; }
    WheelKind currentWheelKind() const { return wheelKind; }
    void  wheelMove(float x, float y, uint64_t now);
    void  wheelPage(int direction);
    size_t wheelSelection() const;
    void  setWheelPageHint(std::string hint) { wheelPageHint=std::move(hint); }
    void  beginTouchWheel(Tempest::Point origin);
    void  touchWheelMove(Tempest::Point pos, uint64_t now);

    void  keyDownEvent  (Tempest::KeyEvent&   e) override;
    void  keyRepeatEvent(Tempest::KeyEvent&   e) override;
    void  keyUpEvent    (Tempest::KeyEvent&   e) override;

  protected:
    void  paintEvent     (Tempest::PaintEvent& e) override;

    void  mouseDownEvent (Tempest::MouseEvent& event) override;
    void  mouseUpEvent   (Tempest::MouseEvent& event) override;
    void  mouseMoveEvent (Tempest::MouseEvent& event) override;
    void  mouseWheelEvent(Tempest::MouseEvent& event) override;

  private:
    struct Page;
    struct InvPage;
    struct TradePage;
    struct RansackPage;
    struct BarterPage;

    struct PageLocal final {
      size_t                  sel    = 0;
      size_t                  scroll = 0;
      };

    const KeyCodec&           keycodec;

    const Tempest::Texture2d* tex =nullptr;
    const Tempest::Texture2d* slot=nullptr;
    const Tempest::Texture2d* selT=nullptr;
    const Tempest::Texture2d* selU=nullptr;

    State                     state      =State::Closed;
    Npc*                      player     =nullptr;
    Npc*                      trader     =nullptr;
    Interactive*              chest      =nullptr;

    std::unique_ptr<Page>     pageOth, pagePl;
    PageLocal                 pageLocal[2];

    // Tabs that filter the items: those of the mod (Archolos), or ours with the patch "advInventory"
    struct Category {
      std::string name;
      uint32_t    mask = 0;
      };
    std::vector<Category>     categories;
    std::vector<Tempest::Rect> tabs;
    size_t                    category = 0;
    uint32_t                  otherCatMask = 0;
    const uint32_t&           otherMask();
    uint32_t                  catMask  = 0;
    void                      buildCategories(Npc& pl);
    void                      setCategory(size_t id);
    void                      drawTabs(Tempest::Painter& p, int right, int y);
    // Text the names of the shown items have to contain, in lower case
    std::string               search;
    bool                      searchInput = false;
    Tempest::Rect             searchTab;
    void                      setSearch(std::string text, bool input);
    bool                      searchKey(Tempest::KeyEvent& e);

    uint8_t                   page       =0;

    // [PATCHES] barterTrade: inventorymenu_barter.cpp. Both sides have the grid of their items (page) and, below it,
    // the grid of their offer; "offerFocus" says that the selection of the current page is in the offer
    bool                      barterOn   = false;
    bool                      purseOn    = false; // [PATCHES] traderPurse
    bool                      shortAsked = false; // the trader cannot pay all of it, a second confirmation takes less
    bool                      offerFocus = false;
    Barter                    offer;
    PageLocal                 offerLocal[2]; // by Barter::Side
    Tempest::Rect             tradeButton;
    std::string_view          barterNote;
    uint64_t                  barterNoteUntil = 0;
    bool                      isBarter() const { return state==State::Trade && barterOn; }
    Barter::Side              barterSide() const { return page==0 ? Barter::Take : Barter::Give; }
    Npc*                      barterOwner(Barter::Side s) const { return s==Barter::Give ? player : trader; }
    size_t                    barterOwned(Barter::Side s, size_t cls) const;
    Barter::Result            barterResult() const;
    const Item*               selectedItem();
    Inventory::Iterator       gridSelection(); // in the grid of the current side
    size_t                    gridSize();
    size_t                    offerRows() const;
    int                       offerTop() const;
    int                       gridLeft(Barter::Side s) const;
    void                      barterStart();
    void                      barterNotice(std::string_view text);
    void                      barterCheck();
    void                      barterConfirm();
    void                      barterMove(size_t count);
    bool                      barterKey(Tempest::KeyEvent& e);
    bool                      barterSelectOffer(Tempest::Point pos);
    bool                      barterNavigate(int dx, int dy);
    void                      barterAdjustScroll();
    void                      drawOffers(Tempest::Painter& p, DrawPass pass);
    void                      drawBalance(Tempest::Painter& p);
    Tempest::Rect             balanceRect() const;

    Tempest::Timer            takeTimer;
    size_t                    takeCount  =0;
    size_t                    controllerDropItem = size_t(-1);
    size_t                    controllerDropCell = size_t(-1);
    LootMode                  lootMode   =LootMode::Normal;
    InventoryRenderer         renderer;
    struct Loot {
      size_t   item  = 0;
      size_t   count = 0;
      uint64_t born  = 0;
      };
    std::vector<Loot>         loot;
    void                      paintLoot(Tempest::PaintEvent& e);

    size_t                    columsCount = 5;
    float                     scale       = 1;
    // What the large picture shows, and since when it turns
    size_t                    previewItem  = size_t(-1);
    const Page*               previewPage  = nullptr;
    uint64_t                  previewSince = 0;
    int32_t                   scrollDelta = 0;
    bool                      wheelActive = false;
    WheelKind                 wheelKind = WheelKind::Equipment;
    bool                      wheelTouch = false;
    Tempest::Point             wheelTouchOrigin;
    int                       wheelHoverPage = 0;
    uint64_t                  wheelHoverSince = 0;
    bool                      wheelPageArmed = true;
    bool                      wheelCentered = true;
    size_t                    wheelPageId = 0;
    int                       wheelSelected = -1;
    std::vector<size_t>        wheelItems;
    std::string               wheelPageHint;
    QuickSlots::Kind          wheelFilter = QuickSlots::Kind::Empty;
    size_t                    assignmentItem = size_t(-1);
    size_t                    assignmentCell = size_t(-1);
    int                       assignmentDirection = -1;
    bool                      touchWasSelected = false;
    bool                      touchHeld = false;
    int                       touchStartY = 0;
    size_t                    touchStartScroll = 0;
    const char*               pinLabel = nullptr;
    uint64_t                  assignmentUntil = 0;
    void                      drawWheel(Tempest::Painter& p, DrawPass pass);
    size_t                    wheelPageSize() const;
    void                      selectWheelSector(int selected, uint64_t now);
    size_t                    wheelSectorCount() const;
    struct WheelLayout {
      Tempest::Point center;
      int cell;
      float radius;
      float outer;
      int footer;
      };
    WheelLayout               wheelLayout() const;

    size_t                    rowsCount() const;

    Tempest::Size             slotSize() const;
    // Size and columns as set, as far as they fit on the screen; true if anything changed
    bool                      updateLayout();
    int                       tabsWidth() const;
    Tempest::Rect             previewRect() const;
    int                       headerHeight() const;
    int                       infoHeight() const;
    bool                      hasSideInfo() const;
    int                       headerTop() const;
    int                       gridTop() const;
    Tempest::Rect             infoRect() const;
    size_t                    pagesCount() const;

    const Page&               activePage();
    PageLocal&                activePageSel();
    bool                      selectCellAt(Tempest::Point pos);

    void          processMove(Tempest::KeyEvent& e);
    void          moveLeft(bool usePage);
    void          moveRight(bool usePage);
    void          moveUp();
    void          moveDown();

    void          onItemAction(uint8_t slotHint);
    void          onTakeStuff();
    void          adjustScroll();
    void          drawAll   (Tempest::Painter& p, Npc& player, DrawPass pass);
    void          drawItems (Tempest::Painter& p, DrawPass pass, const Page &inv, const PageLocal &sel, int x, int y, int wcount, int hcount);
    void          drawSlot  (Tempest::Painter& p, DrawPass pass, const Inventory::Iterator& it,
                             const Page& page, const PageLocal &sel, int x, int y, size_t id);
    void          drawGold  (Tempest::Painter& p, Npc &player, int x, int y);
    void          drawHeader(Tempest::Painter& p, std::string_view title, int x, int y);
    void          drawInfo  (Tempest::Painter& p);
  };
