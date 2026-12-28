// [PATCHES] barterTrade: the trade screen as in Gothic I. Each side keeps the grid of its items and gets below it the
// grid of its offer; the balance stands between the two. An offer is a view (game/barter.h): nothing leaves an
// inventory before the exchange is confirmed, so closing the screen needs nothing to be undone.
#include "inventorymenu.h"

#include <Tempest/Application>
#include <Tempest/Painter>

#include <algorithm>

#include "game/gamescript.h"
#include "utils/feedback.h"
#include "utils/gthfont.h"
#include "utils/string_frm.h"
#include "utils/uitext.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static constexpr int sidePadding = 43;

void InventoryMenu::barterStart() {
  offer.clear();
  offerFocus      = false;
  offerLocal[0]   = PageLocal();
  offerLocal[1]   = PageLocal();
  tradeButton     = Rect();
  barterNoteUntil = 0;
  barterOn        = Gothic::settingsGetI("PATCHES","barterTrade")!=0;
  purseOn         = barterOn && Gothic::settingsGetI("PATCHES","traderPurse")!=0;
  shortAsked      = false;
  if(purseOn && trader!=nullptr)
    trader->openPurse();
  }

// The balance, with the change capped by the trader's purse
Barter::Result InventoryMenu::barterResult() const {
  if(!purseOn || trader==nullptr)
    return offer.result();
  return offer.result(std::max<int64_t>(0,trader->purseValue()-int64_t(offer.currency(Barter::Take))));
  }

// What an owner can put into the offer: what he wears or has in his hands stays with him
size_t InventoryMenu::barterOwned(Barter::Side s, size_t cls) const {
  auto* npc = barterOwner(s);
  if(npc==nullptr)
    return 0;
  auto* itm = const_cast<Inventory&>(npc->inventory()).getItem(cls);
  if(itm==nullptr)
    return 0;
  return itm->count()-std::min<size_t>(itm->count(),itm->equipCount());
  }

const Item* InventoryMenu::selectedItem() {
  if(offerFocus) {
    const auto  side  = barterSide();
    const auto& lines = offer.lines(side);
    auto*       npc   = barterOwner(side);
    if(npc==nullptr || offerLocal[side].sel>=lines.size())
      return nullptr;
    return const_cast<Inventory&>(npc->inventory()).getItem(lines[offerLocal[side].sel].cls);
    }
  auto it = gridSelection();
  return it.isValid() ? &*it : nullptr;
  }

size_t InventoryMenu::offerRows() const {
  const int reserved = hasSideInfo() ? 0 : infoHeight();
  const int height   = h()-gridTop()-reserved-std::max(20,margins().bottom);
  return height/std::max(1,slotSize().h)>=5 ? 2 : 1;
  }

int InventoryMenu::offerTop() const {
  return gridTop() + int(rowsCount())*slotSize().h + headerHeight();
  }

int InventoryMenu::gridLeft(Barter::Side s) const {
  if(s==Barter::Take)
    return std::max(sidePadding,margins().left);
  return w()-std::max(sidePadding,margins().right)-int(columsCount)*slotSize().w;
  }

// The sounds of the game for the barter: coins for coins and for a deal, the click of the inventory for goods. A held
// button moves piece after piece, which must not rattle
static void barterSound(bool coins) {
  static uint64_t next = 0;
  const uint64_t  now  = Application::tickCount();
  if(now<next)
    return;
  next = now+120;
  Gothic::inst().emitGlobalSound(coins ? "GELDBEUTEL" : "INV_CHANGE");
  }

void InventoryMenu::barterNotice(std::string_view text) {
  barterNote      = UiText::tr(text);
  barterNoteUntil = Application::tickCount()+2500;
  update();
  }

// The world goes on behind the screen: an offer never holds more than its owner still has
void InventoryMenu::barterCheck() {
  if(!isBarter() || player==nullptr || trader==nullptr)
    return;
  bool cut = false;
  for(auto side:{Barter::Give,Barter::Take})
    cut |= offer.clamp(side,[&](size_t cls){ return barterOwned(side,cls); });
  if(cut) {
    shortAsked = false;
    adjustScroll();
    update();
    }
  }

void InventoryMenu::barterMove(size_t count) {
  const auto side = barterSide();
  if(player==nullptr || trader==nullptr || count==0)
    return;

  if(offerFocus) {
    const auto&  lines = offer.lines(side);
    const size_t id    = offerLocal[side].sel;
    if(id>=lines.size())
      return;
    const size_t cls = lines[id].cls;
    const auto* back = const_cast<Inventory&>(barterOwner(side)->inventory()).getItem(cls);
    offer.remove(side,cls,count);
    shortAsked = false;
    barterSound(back!=nullptr && back->isGold());
    if(offer.offered(side,cls)==0) {
      // a held button must not go on with the item that moves up into this place
      takeTimer.stop();
      takeCount = 0;
      }
    adjustScroll();
    update();
    return;
    }

  auto it = gridSelection();
  if(!it.isValid())
    return;
  const size_t cls = it->clsId();
  auto*        itm = const_cast<Inventory&>(barterOwner(side)->inventory()).getItem(cls);
  if(itm==nullptr)
    return;

  std::string_view refused;
  if(it.isEquipped())
    refused = "Take it off first.";
  else if(side==Barter::Give && itm->isMission())
    refused = "Quest items stay with you.";
  // mods of Ikarus and LeGo (CoM) keep the important items, as when they are sold one by one
  else if(side==Barter::Give && !itm->isGold() && player->world().script().dmaSellItem(*player,*itm))
    refused = "Not for trade.";
  if(!refused.empty()) {
    takeTimer.stop();
    takeCount = 0;
    barterNotice(refused);
    return;
    }

  const bool    gold  = itm->isGold();
  const int64_t price = gold ? 1 : (side==Barter::Give ? itm->sellCost() : itm->cost());
  offer.add(side,cls,count,barterOwned(side,cls),price,gold);
  shortAsked = false;
  barterSound(gold);
  adjustScroll();
  update();
  }

void InventoryMenu::barterConfirm() {
  if(!isBarter() || player==nullptr || trader==nullptr || offer.empty())
    return;
  takeTimer.stop();
  takeCount = 0;

  bool cut = false;
  for(auto side:{Barter::Give,Barter::Take})
    cut |= offer.clamp(side,[&](size_t cls){ return barterOwned(side,cls); });
  const auto r = barterResult();
  if(cut) {
    shortAsked = false;
    barterNotice("Something is gone, look again.");
    }
  else if(!r.ok()) {
    // The quick way to buy: the first confirmation lays the missing currency on the offer, the second one trades
    auto& script = player->world().script();
    auto* gold   = script.goldId();
    if(gold==nullptr || offer.topUp(gold->index(),barterOwned(Barter::Give,gold->index()))==0)
      script.printCannotBuyError(*player);
    else {
      Feedback::play(Feedback::Effect::Confirm);
      barterSound(true);
      }
    }
  else if(r.unpaid>0 && r.change==0 && offer.lines(Barter::Take).empty()) {
    // nothing would come back at all
    barterNotice("He has no money left.");
    }
  else if(r.unpaid>0 && !shortAsked) {
    shortAsked = true;
    barterNotice("Again: he pays less.");
    }
  else if(player->barter(*trader,offer,purseOn)) {
    shortAsked = false;
    offer.clear();
    offerFocus = false;
    Feedback::play(Feedback::Effect::Confirm);
    // the screen stays open: the purse, not the sound of closing it
    Gothic::inst().emitGlobalSound("GELDBEUTEL");
    }
  adjustScroll();
  update();
  }

bool InventoryMenu::barterKey(KeyEvent& e) {
  if(!isBarter() || e.key!=KeyEvent::K_Return)
    return false;
  barterConfirm();
  return true;
  }

bool InventoryMenu::barterSelectOffer(Point pos) {
  if(!isBarter())
    return false;
  const auto cell = slotSize();
  const int  y0   = offerTop();
  const int  rows = int(offerRows());
  if(cell.w<=0 || cell.h<=0 || pos.y<y0 || pos.y>=y0+rows*cell.h)
    return false;
  for(auto side:{Barter::Take,Barter::Give}) {
    const int x0 = gridLeft(side);
    if(pos.x<x0 || pos.x>=x0+int(columsCount)*cell.w)
      continue;
    const size_t id = (offerLocal[side].scroll+size_t((pos.y-y0)/cell.h))*columsCount + size_t((pos.x-x0)/cell.w);
    if(id>=offer.lines(side).size())
      return false;
    const uint8_t pg = side==Barter::Take ? 0 : 1;
    if(page!=pg || !offerFocus || offerLocal[side].sel!=id)
      Feedback::play(Feedback::Effect::Navigate);
    page                 = pg;
    offerFocus           = true;
    offerLocal[side].sel = id;
    update();
    return true;
    }
  return false;
  }

// Down from the last row of a grid leads into its offer, up from the first row of the offer back again
bool InventoryMenu::barterNavigate(int dx, int dy) {
  if(!isBarter())
    return false;
  const auto side = barterSide();
  if(!offerFocus) {
    if(dy<=0 || offer.lines(side).empty())
      return false;
    const size_t size = gridSize();
    const size_t sel  = activePageSel().sel;
    if(size>0 && sel/columsCount!=(size-1)/columsCount)
      return false;
    offerFocus           = true;
    offerLocal[side].sel = std::min(sel%columsCount,offer.lines(side).size()-1);
    Feedback::play(Feedback::Effect::Navigate);
    return true;
    }

  auto&        sel = offerLocal[side].sel;
  const size_t n   = offer.lines(side).size();
  const size_t old = sel;
  const auto   pg  = page;
  if(dy<0) {
    if(sel>=columsCount)
      sel -= columsCount; else
      offerFocus = false;
    }
  else if(dy>0) {
    if(sel+columsCount<n)
      sel += columsCount;
    }
  else if(dx<0) {
    if(sel%columsCount==0 && page>0) {
      page       = 0;
      offerFocus = !offer.lines(Barter::Take).empty();
      }
    else if(sel>0)
      --sel;
    }
  else {
    if((sel%columsCount+1==columsCount || sel+1>=n) && page==0) {
      page       = 1;
      offerFocus = !offer.lines(Barter::Give).empty();
      }
    else if(sel+1<n)
      ++sel;
    }
  if(sel!=old || pg!=page || !offerFocus)
    Feedback::play(Feedback::Effect::Navigate);
  return true;
  }

void InventoryMenu::barterAdjustScroll() {
  if(!isBarter()) {
    offerFocus = false;
    return;
    }
  const size_t rows = offerRows();
  for(auto side:{Barter::Give,Barter::Take}) {
    auto&        s = offerLocal[side];
    const size_t n = offer.lines(side).size();
    s.sel    = std::min(s.sel, std::max<size_t>(n,1)-1);
    const size_t row = s.sel/std::max<size_t>(columsCount,1);
    s.scroll = std::min(s.scroll,row);
    if(row>=s.scroll+rows)
      s.scroll = row+1-rows;
    }
  if(offerFocus && offer.lines(barterSide()).empty())
    offerFocus = false;
  }

void InventoryMenu::drawOffers(Painter& p, DrawPass pass) {
  if(!slot)
    return;
  const auto cell = slotSize();
  const int  y0   = offerTop();
  const int  rows = int(offerRows());
  const int  cols = int(columsCount);

  for(auto side:{Barter::Take,Barter::Give}) {
    const int   x0    = gridLeft(side);
    const auto& lines = offer.lines(side);
    auto*       npc   = barterOwner(side);
    if(npc==nullptr)
      continue;

    if(pass==DrawPass::Back) {
      string_frm title(UiText::tr(side==Barter::Give ? "Offered" : "Wanted"),": ",int(offer.value(side)));
      drawHeader(p,title,x0,y0-headerHeight());
      if(tex!=nullptr) {
        p.setBrush(*tex);
        p.drawRect(x0,y0,cell.w*cols,cell.h*rows, 0,0,tex->w(),tex->h());
        }
      }

    size_t id = offerLocal[side].scroll*columsCount;
    for(int i=0; i<rows; ++i) {
      for(int r=0; r<cols; ++r, ++id) {
        const int x = x0 + r*cell.w;
        const int y = y0 + i*cell.h;
        const Item* itm = id<lines.size() ? const_cast<Inventory&>(npc->inventory()).getItem(lines[id].cls) : nullptr;
        if(pass==DrawPass::Back) {
          p.setBrush(*slot);
          p.drawRect(x,y,cell.w,cell.h, 0,0,slot->w(),slot->h());
          const bool selected = offerFocus && side==barterSide() && id==offerLocal[side].sel;
          if(selected && itm!=nullptr) {
            p.setBrush(*selT);
            p.drawRect(x,y,cell.w,cell.h, 0,0,selT->w(),selT->h());
            }
          if(itm!=nullptr) {
            const int dsz = selected ? 5 : 0;
            renderer.drawItem(x-dsz,y-dsz,cell.w+2*dsz,cell.h+2*dsz,*itm);
            }
          }
        else if(itm!=nullptr && lines[id].count>1) {
          auto       fnt = Resources::font(scale);
          string_frm vint(int(lines[id].count));
          fnt.drawText(p,x+cell.w-fnt.textSize(vint).w-10,y+cell.h-10,vint);
          }
        }
      }
    }
  }

// Between the two grids at the top, left of the tabs
Rect InventoryMenu::balanceRect() const {
  const int gap   = int(10*scale);
  const int left  = gridLeft(Barter::Take)+int(columsCount)*slotSize().w+gap;
  const int right = gridLeft(Barter::Give)-tabsWidth()-gap;
  const int width = std::max(0,std::min(right-left,int(360*scale)));
  const int line  = Resources::font(scale).pixelSize();
  // two more lines with a purse: what he has, and what he cannot pay
  return Rect((left+right-width)/2,headerTop(),width,line*(purseOn ? 8 : 6)+gap*2);
  }

void InventoryMenu::drawBalance(Painter& p) {
  tradeButton = Rect();
  if(player==nullptr || trader==nullptr)
    return;
  const auto  rect = balanceRect();
  auto&       fnt  = Resources::font(scale);
  const auto  hi   = fnt.tinted(Color(1.f,0.85f,0.3f,1.f));
  const int   line = fnt.pixelSize();
  const int   gap  = int(10*scale);
  const auto  r    = barterResult();

  if(tex!=nullptr) {
    p.setBrush(*tex);
    p.drawRect(rect.x,rect.y,rect.w,rect.h, 0,0,tex->w(),tex->h());
    }

  int  y    = rect.y+gap+line;
  auto text = [&](const GthFont& f, std::string_view label, int64_t value) {
    string_frm val{int(value)};
    f.drawText(p,rect.x+gap,y,label);
    f.drawText(p,rect.x+rect.w-gap-f.textSize(val).w,y,val);
    y += line;
    };
  text(fnt,UiText::tr("You give"),r.give);
  text(fnt,UiText::tr("You get"), r.take);
  if(purseOn)
    text(fnt,UiText::tr("His purse"),trader->purseValue());
  if(r.missing>0)
    text(hi,UiText::tr("Missing"),r.missing);
  else if(r.change>0 || r.unpaid>0)
    text(hi,UiText::tr("Change"),r.change);
  else if(r.pay>0)
    text(hi,UiText::tr("You pay"),int64_t(r.pay));
  else
    y += line;
  if(purseOn) {
    if(r.unpaid>0)
      text(hi,UiText::tr("He cannot pay"),r.unpaid); else
      y += line;
    }

  auto*      goldId  = player->world().script().goldId();
  const bool canFill = r.missing>0 && goldId!=nullptr &&
                       int64_t(barterOwned(Barter::Give,goldId->index()))-int64_t(offer.offered(Barter::Give,goldId->index()))>=r.missing;
  const bool active  = !offer.empty() && (r.ok() || canFill);
  tradeButton = Rect(rect.x+gap,y-line/2,rect.w-2*gap,line*2);
  if(slot!=nullptr) {
    p.setBrush(*slot);
    p.drawRect(tradeButton.x,tradeButton.y,tradeButton.w,tradeButton.h, 0,0,slot->w(),slot->h());
    }
  if(active && selT!=nullptr) {
    p.setBrush(*selT);
    p.drawRect(tradeButton.x,tradeButton.y,tradeButton.w,tradeButton.h, 0,0,selT->w(),selT->h());
    }
  const auto label = UiText::tr(canFill ? "Add (Enter)" : "Trade (Enter)");
  (active ? hi : fnt).drawText(p,tradeButton.x+(tradeButton.w-fnt.textSize(label).w)/2,tradeButton.y+line+line/4,label);
  y = tradeButton.y+tradeButton.h+line;

  if(Application::tickCount()<barterNoteUntil)
    hi.drawText(p,rect.x+gap,y,barterNote);
  }
