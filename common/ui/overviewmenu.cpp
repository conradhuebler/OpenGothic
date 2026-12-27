#include "overviewmenu.h"

#include <Tempest/Log>
#include <Tempest/Application>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

#include "game/gamescript.h"
#include "game/questlog.h"
#include "game/questneeds.h"
#include "graphics/mesh/animation.h"
#include "graphics/mesh/skeleton.h"
#include "safearea.h"
#include "utils/feedback.h"
#include "utils/gthfont.h"
#include "utils/keycodec.h"
#include "utils/mouseutil.h"
#include "utils/string_frm.h"
#include "utils/uitext.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

namespace {

struct Category {
  const char* name;
  uint32_t    mask;
  };

const Category categories[] = {
  {"All",                0},
  {"Weapons",            ITM_CAT_NF|ITM_CAT_FF|ITM_CAT_MUN},
  {"Armor",              ITM_CAT_ARMOR},
  {"Magic",              uint32_t(ITM_CAT_MAGIC)|ITM_CAT_RUNE},
  {"Food",               ITM_CAT_FOOD},
  {"Potions",            ITM_CAT_POTION},
  {"Maps and documents", ITM_CAT_DOCS},
  {"Other",              ITM_CAT_NONE|ITM_CAT_LIGHT},
  };
constexpr size_t categoryCount = sizeof(categories)/sizeof(categories[0]);

const char* const tabTitle[] = {"Inventory", "Journal", "Character", "Crafting"};

const char* const questTabs[] = {"Running", "Solved", "Failed", "Notes"};
const char* const craftTabs[] = {"All", "Possible now", "Learned"};

std::string stationTitle(const std::string& station) {
  if(station=="MOBSI_POTIONALCHEMY")
    return std::string(UiText::tr("Alchemy table"));
  if(station=="MOBSI_MAKERUNE")
    return std::string(UiText::tr("Rune table"));
  if(station=="MOBSI_SMITHWEAPON")
    return std::string(UiText::tr("Forge"));
  // a station of a mod: its constant is all there is, in capitals
  std::string name = station.starts_with("MOBSI_") ? station.substr(6) : station;
  for(size_t i=1; i<name.size(); ++i)
    name[i] = name[i]=='_' ? ' ' : char(std::tolower(static_cast<unsigned char>(name[i])));
  return name;
  }

// "|" separated names of the skill levels of a talent
std::string levelName(std::string_view list, int level) {
  size_t at = 0;
  for(int i=0; i<level; ++i) {
    at = list.find('|',at);
    if(at==std::string_view::npos)
      return "";
    ++at;
    }
  return std::string(list.substr(at,list.find('|',at)-at));
  }

bool isEquipment(const Item& it) {
  const auto main  = ItmFlags(it.mainFlag());
  const auto flags = ItmFlags(it.handle().flags);
  return (main & (ITM_CAT_NF|ITM_CAT_FF|ITM_CAT_ARMOR)) || (flags & (ITM_SHIELD|ITM_RING|ITM_AMULET|ITM_BELT));
  }

}

OverviewMenu::OverviewMenu(const KeyCodec& key)
  :keycodec(key) {
  slot = Resources::loadTexture("INV_SLOT.TGA");
  selT = Resources::loadTexture("INV_SLOT_HIGHLIGHTED.TGA");
  selU = Resources::loadTexture("INV_SLOT_EQUIPPED.TGA");
  back = Resources::loadTexture("INV_BACK.TGA");
  menu = Resources::loadTexture("MENU_INGAME.TGA");

  setFocusPolicy(NoFocus);
  setCursorShape(CursorShape::Hidden);
  }

OverviewMenu::~OverviewMenu() {
  }

bool OverviewMenu::enabled() {
  return Gothic::settingsGetI("PATCHES","allView")!=0;
  }

void OverviewMenu::open(Npc& pl, Tab tab) {
  const bool wasActive = active;
  player = &pl;
  active = true;
  focus  = tab;
  for(auto& i:lists)
    i = List();
  itemSel    = 0;
  itemScroll = 0;
  scrollDelta = 0;
  if(!wasActive && Gothic::settingsGetI("PATCHES","allViewPause")!=0) {
    Gothic::inst().pushPause();
    paused = true;
    }
  findStations();
  refresh();
#if !defined(__MOBILE_PLATFORM__)
  setCursorShape(MouseUtil::isPointerEnabled() ? CursorShape::Custom : CursorShape::Hidden);
#endif
  Gothic::inst().emitGlobalSound("INV_OPEN");
  update();
  }

void OverviewMenu::close() {
  if(!active)
    return;
  active = false;
  hits.clear();
  renderer.reset(true);
  if(paused) {
    Gothic::inst().popPause();
    paused = false;
    }
  setCursorShape(CursorShape::Hidden);
  Gothic::inst().emitGlobalSound("INV_CLOSE");
  update();
  }

void OverviewMenu::tick() {
  if(!active || player==nullptr)
    return;
  if(player->isDown()) {
    close();
    return;
    }
  if(!paused && Application::tickCount()-refreshed>1000)
    refresh();
  }

void OverviewMenu::onWorldChanged() {
  close();
  player = nullptr;
  quests.clear();
  recipes.clear();
  stations.clear();
  }

void OverviewMenu::refresh() {
  if(player==nullptr)
    return;
  refreshed = Application::tickCount();
  refreshQuests();
  refreshCharacter();
  refreshCrafting();
  const size_t n = inventoryCount();
  itemSel = n==0 ? 0 : std::min(itemSel,n-1);
  update();
  }

auto OverviewMenu::categoryMask() const -> uint32_t {
  return categories[category%categoryCount].mask;
  }

auto OverviewMenu::itemAt(size_t at) const -> Inventory::Iterator {
  auto it = player->inventory().iterator(Inventory::T_Inventory,categoryMask());
  for(size_t i=0; i<at && it.isValid(); ++i)
    ++it;
  return it;
  }

auto OverviewMenu::inventoryCount() const -> size_t {
  size_t n = 0;
  for(auto it=player->inventory().iterator(Inventory::T_Inventory,categoryMask()); it.isValid(); ++it)
    ++n;
  return n;
  }

void OverviewMenu::refreshQuests() {
  auto&       list = lists[T_Quests];
  const auto* log  = Gothic::inst().questLog();
  const int   keep = list.sel<list.rows.size() ? list.rows[list.sel].id : -1;
  list.rows.clear();
  quests.clear();
  if(log==nullptr)
    return;
  auto& script = player->world().script();
  // asked for here even if the journal does not show it: at least what was mentioned
  const int mode = std::max(Gothic::settingsGetI("PATCHES","questNeeds"),int(QuestNeeds::Mode::Mentioned));
  for(size_t i=log->questCount(); i>0; --i) {
    const auto& q    = log->quest(i-1);
    const bool  note = q.section==QuestLog::Section::Note;
    bool        take = false;
    switch(questTab) {
      case 0: take = !note && q.status==QuestLog::Status::Running; break;
      case 1: take = !note && q.status==QuestLog::Status::Success; break;
      case 2: take = !note && (q.status==QuestLog::Status::Failed || q.status==QuestLog::Status::Obsolete); break;
      case 3: take = note; break;
      }
    if(!take)
      continue;
    Quest entry;
    entry.id = i-1;
    if(questTab==0)
      entry.needs = script.questNeedsText(q,mode);
    Row r;
    r.text  = q.name;
    r.sub   = entry.needs;
    r.style = log->isUnread(q.name) ? Style::Head : Style::Normal;
    r.id    = int(quests.size());
    quests.push_back(std::move(entry));
    list.rows.push_back(std::move(r));
    }
  if(list.rows.empty()) {
    Row r;
    r.text  = std::string(UiText::tr("Nothing here"));
    r.style = Style::Dim;
    list.rows.push_back(std::move(r));
    }
  list.sel = 0;
  for(size_t i=0; i<list.rows.size(); ++i)
    if(list.rows[i].id==keep)
      list.sel = i;
  }

void OverviewMenu::refreshCharacter() {
  auto& list = lists[T_Character];
  list.rows.clear();
  auto& sc    = player->world().script();
  auto* gilds = sc.findSymbol("TXT_GUILDS");
  auto* tal   = sc.findSymbol("TXT_TALENTS");
  auto* talV  = sc.findSymbol("TXT_TALENTS_SKILLS");

  auto head = [&](std::string_view t) {
    list.rows.push_back({std::string(UiText::tr(t)),"","",Style::Head,-1});
    };
  auto value = [&](std::string_view name, std::string_view v, Style s=Style::Normal) {
    list.rows.push_back({std::string(name),"",std::string(v),s,int(list.rows.size())});
    };
  auto number = [&](std::string_view t, int v) {
    value(UiText::tr(t),string_frm(v));
    };
  auto pair = [&](std::string_view t, int v, int max) {
    value(UiText::tr(t),string_frm(v," / ",max));
    };

  if(gilds!=nullptr && player->guild()<gilds->count())
    value(player->displayName(),gilds->get_string(uint16_t(player->guild())),Style::Head);
  number("Level",           player->level());
  pair  ("Experience",      player->experience(),player->experienceNext());
  number("Learning points", player->learningPoints());

  head("Attributes");
  number("Strength",  player->attribute(ATR_STRENGTH));
  number("Dexterity", player->attribute(ATR_DEXTERITY));
  pair  ("Mana",      player->attribute(ATR_MANA),     player->attribute(ATR_MANAMAX));
  pair  ("Hit points",player->attribute(ATR_HITPOINTS),player->attribute(ATR_HITPOINTSMAX));

  head("Protection");
  number("Edged weapons",player->protection(PROT_EDGE));
  number("Blunt",       player->protection(PROT_BLUNT));
  number("Arrows",      player->protection(PROT_POINT));
  number("Fire",        player->protection(PROT_FIRE));
  number("Magic",       player->protection(PROT_MAGIC));

  if(tal==nullptr || talV==nullptr)
    return;
  head("Skills");
  const bool g2  = Gothic::inst().version().game==2;
  const int  max = g2 ? TALENT_MAX_G2 : TALENT_MAX_G1;
  for(uint16_t i=0; i<max && i<tal->count() && i<talV->count(); ++i) {
    const auto name = tal->get_string(i);
    if(name.empty())
      continue;
    const int skill = player->talentSkill(Talent(i));
    const int v     = g2 ? player->hitChance(Talent(i)) : player->talentValue(Talent(i));
    Row r;
    r.text  = name;
    if(skill>0 || v>0) {
      r.right = levelName(talV->get_string(i),skill);
      if(r.right=="-" || r.right=="0")
        r.right.clear();
      if(v>0)
        r.right += std::string(r.right.empty() ? "" : "  ") + std::string(string_frm(v,"%"));
      }
    r.style = (skill>0 || v>0) ? Style::Normal : Style::Dim;
    r.id    = int(list.rows.size());
    list.rows.push_back(std::move(r));
    }
  }

void OverviewMenu::findStations() {
  stations.clear();
  if(player==nullptr)
    return;
  auto& world  = player->world();
  auto& script = world.script();
  auto* skel   = Resources::loadSkeleton("HUMANS.MDS");
  if(skel==nullptr)
    return;

  std::set<std::pair<std::string,std::string>> seen;
  world.forEachMobsi([&](Interactive& mob) {
    const std::string scheme(mob.schemeName());
    const std::string with(mob.useWithItemName());
    if(scheme.empty() || with.empty() || !seen.insert({scheme,with}).second)
      return;
    const size_t input = script.findSymbolIndex(with);
    if(input==size_t(-1))
      return;

    // what the hand of the hero gets while he uses the station is written in his animations
    std::set<size_t> made;
    static const char* const at[] = {"", "_FRONT", "_BACK"};
    for(auto pos:at) {
      std::vector<std::string> names;
      names.push_back(std::string(string_frm("T_",scheme,pos,"_STAND_2_S0")));
      for(int i=0; i<4; ++i) {
        names.push_back(std::string(string_frm("S_",scheme,pos,"_S",i)));
        names.push_back(std::string(string_frm("T_",scheme,pos,"_S",i,"_2_STAND")));
        for(int r=0; r<4; ++r)
          if(r!=i)
            names.push_back(std::string(string_frm("T_",scheme,pos,"_S",i,"_2_S",r)));
        }
      for(int i=1; i<6; ++i)
        names.push_back(std::string(string_frm("T_",scheme,pos,"_RANDOM_",i)));
      for(auto& n:names) {
        auto* seq = skel->sequence(n);
        if(seq==nullptr || seq->data==nullptr)
          continue;
        for(auto& e:seq->data->events) {
          if(e.type!=zenkit::MdsEventType::ITEM_CREATE && e.type!=zenkit::MdsEventType::ITEM_EXCHANGE)
            continue;
          const size_t item = script.findSymbolIndex(e.item);
          Log::d("station ",scheme,": ",n," ",e.type==zenkit::MdsEventType::ITEM_EXCHANGE ? "exchange " : "create ",e.item);
          if(item!=size_t(-1) && item!=input && e.type==zenkit::MdsEventType::ITEM_EXCHANGE)
            made.insert(item);
          }
        }
      }
    if(made.empty())
      return;
    Recipe r;
    r.station  = std::string(mob.displayName());
    if(r.station.empty())
      r.station = scheme;
    r.fromAnim = true;
    r.needs    = {{uint32_t(input),1}};
    for(auto i:made)
      r.product.push_back({uint32_t(i),1});
    stations.push_back(std::move(r));
    });
  Log::i("recipes: ",stations.size()," station steps from the animations");
  }

void OverviewMenu::refreshCrafting() {
  auto& list = lists[T_Crafting];
  const int keep = list.sel<list.rows.size() ? list.rows[list.sel].id : -1;
  list.rows.clear();
  recipes.clear();
  auto& script = player->world().script();

  for(auto& r:script.craftRecipes()) {
    Recipe e;
    e.station = stationTitle(r.station);
    for(auto& i:r.product)
      e.product.push_back({i.item,i.count});
    for(auto& i:r.needs)
      e.needs.push_back({i.item,i.count});
    for(auto& i:r.talents)
      e.talents.push_back({i.symbol,i.index});
    recipes.push_back(std::move(e));
    }
  for(auto& r:stations) {
    bool dup = false;
    for(auto& e:recipes)
      dup |= (e.fromAnim && e.station==r.station && e.product==r.product && e.needs==r.needs);
    if(!dup)
      recipes.push_back(r);
    }
  for(auto& r:recipes) {
    std::set<std::string> named; // two kinds of one potion share their name
    for(auto& [item,n]:r.product) {
      std::string name = script.itemName(item);
      if(n>1)
        name += std::string(string_frm(" x",n));
      if(!named.insert(name).second)
        continue;
      if(!r.name.empty())
        r.name += ", ";
      r.name += name;
      }
    }
  std::stable_sort(recipes.begin(),recipes.end(),[](const Recipe& a, const Recipe& b){ return a.station<b.station; });

  std::string station;
  for(size_t i=0; i<recipes.size(); ++i) {
    auto& r = recipes[i];
    bool learned = true;
    for(auto& [sym,idx]:r.talents) {
      auto* s = script.findSymbol(sym);
      learned &= s!=nullptr && idx<s->count() && s->get_int(idx)!=0;
      }
    std::string missing;
    for(auto& [item,n]:r.needs) {
      const int have = int(player->itemCount(item));
      if(have>=n)
        continue;
      if(!missing.empty())
        missing += ", ";
      missing += script.itemName(item);
      if(n>1)
        missing += std::string(string_frm(" ",have,"/",n));
      }
    if(craftTab==1 && (!learned || !missing.empty()))
      continue;
    if(craftTab==2 && !learned)
      continue;
    if(station!=r.station) {
      station = r.station;
      list.rows.push_back({station,"","",Style::Head,-1});
      }
    Row row;
    row.text  = r.name;
    row.id    = int(i);
    if(!learned) {
      row.sub   = std::string(UiText::tr("Not learned yet"));
      row.style = Style::Dim;
      }
    else if(!missing.empty()) {
      row.sub   = std::string(UiText::tr("Missing: "))+missing;
      row.style = Style::Normal;
      }
    else {
      row.style = Style::Good;
      }
    list.rows.push_back(std::move(row));
    }
  if(list.rows.empty())
    list.rows.push_back({std::string(UiText::tr("Nothing here")),"","",Style::Dim,-1});
  list.sel = 0;
  for(size_t i=0; i<list.rows.size(); ++i) {
    if(list.rows[i].id<0)
      continue;
    if(list.sel==0 || list.rows[i].id==keep)
      list.sel = i;
    if(list.rows[i].id==keep)
      break;
    }
  }

auto OverviewMenu::color(Style s) const -> Color {
  switch(s) {
    case Style::Head: return Color(1.f, 0.85f, 0.3f, 1.f);
    case Style::Dim:  return Color(0.76f,0.72f, 0.63f,1.f);
    case Style::Hi:   return Color(1.f, 0.95f, 0.75f,1.f);
    case Style::Good: return Color(0.70f,0.95f, 0.55f,1.f);
    case Style::Bad:  return Color(0.95f,0.55f, 0.45f,1.f);
    case Style::Normal: break;
    }
  return Color(1.f,1.f,1.f,1.f);
  }

auto OverviewMenu::detailRows(Tab tab) const -> std::vector<Row> {
  std::vector<Row> ret;
  const auto& list = lists[tab];
  if(tab==T_Inventory) {
    auto it = itemAt(itemSel);
    if(!it.isValid())
      return ret;
    auto& item = *it;
    ret.push_back({std::string(item.description()),"","",Style::Head,-1});
    for(size_t i=0; i<Item::MAX_UI_ROWS; ++i) {
      const auto    txt = item.uiText(i);
      const int32_t val = item.uiValue(i);
      if(!txt.empty())
        ret.push_back({std::string(txt),"",val!=0 ? std::string(string_frm(val)) : std::string(),Style::Normal,-1});
      }
    if(!item.checkCond(*player))
      ret.push_back({std::string(UiText::tr("Requirements not met")),"","",Style::Bad,-1});
    return ret;
    }
  if(list.sel>=list.rows.size() || list.rows[list.sel].id<0)
    return ret;
  const int id = list.rows[list.sel].id;
  if(tab==T_Quests) {
    const auto* log = Gothic::inst().questLog();
    if(log==nullptr || size_t(id)>=quests.size() || quests[size_t(id)].id>=log->questCount())
      return ret;
    const auto& q = log->quest(quests[size_t(id)].id);
    if(!quests[size_t(id)].needs.empty())
      ret.push_back({quests[size_t(id)].needs,"","",Style::Good,-1});
    for(size_t i=q.entry.size(); i>0; --i)
      ret.push_back({q.entry[i-1],"","",Style::Normal,-1});
    }
  else if(tab==T_Crafting && size_t(id)<recipes.size()) {
    const auto& r      = recipes[size_t(id)];
    auto&       script = player->world().script();
    ret.push_back({r.name,"","",Style::Head,-1});
    ret.push_back({r.station,"","",Style::Dim,-1});
    for(auto& [item,n]:r.needs) {
      const int have = int(player->itemCount(item));
      ret.push_back({script.itemName(item),"",std::string(string_frm(have,"/",n)),have>=n ? Style::Good : Style::Bad,-1});
      }
    bool learned = true;
    for(auto& [sym,idx]:r.talents) {
      auto* s = script.findSymbol(sym);
      learned &= s!=nullptr && idx<s->count() && s->get_int(idx)!=0;
      }
    if(!r.talents.empty())
      ret.push_back({std::string(UiText::tr(learned ? "Learned" : "Not learned yet")),"","",learned ? Style::Good : Style::Bad,-1});
    ret.push_back({std::string(UiText::tr(r.fromAnim ? "A step of the work at this station." : "Made at this station; here only shown.")),
                   "","",Style::Dim,-1});
    }
  return ret;
  }

// ---- drawing ----

void OverviewMenu::paintBox(Painter& p, const Rect& r, bool active) {
  p.setBrush(Color(0.f,0.f,0.f,0.78f));
  p.drawRect(r.x,r.y,r.w,r.h);
  if(back!=nullptr) {
    p.setBrush(*back);
    p.drawRect(r.x,r.y,r.w,r.h, 0,0,back->w(),back->h());
    }
  const int t = std::max(1,int(scale*(active ? 2.f : 1.f)));
  p.setBrush(active ? Color(0.94f,0.77f,0.45f,0.95f) : Color(0.55f,0.47f,0.32f,0.7f));
  p.drawRect(r.x,r.y,r.w,t);
  p.drawRect(r.x,r.y+r.h-t,r.w,t);
  p.drawRect(r.x,r.y,t,r.h);
  p.drawRect(r.x+r.w-t,r.y,t,r.h);
  }

int OverviewMenu::rowHeight(const Row& r, int width) const {
  auto& fnt   = Resources::font(scale);
  auto& small = Resources::font(scale*0.9f);
  const int right = r.right.empty() ? 0 : fnt.textSize(r.right).w+fnt.pixelSize();
  int h = std::max(fnt.pixelSize(),fnt.textSize(std::max(1,width-right),r.text).h);
  if(!r.sub.empty())
    h += std::max(small.pixelSize(),small.textSize(std::max(1,width-int(8*scale)),r.sub).h);
  return h+std::max(2,int(3*scale));
  }

int OverviewMenu::drawRow(Painter& p, const Row& r, int x, int y, int width, bool selected) {
  const int h = rowHeight(r,width);
  if(selected) {
    // a warm glow with a line above and below, as the chosen row of the dialogs and wheels
    const Rect mark(x-int(5*scale),y,width+int(10*scale),h);
    const int  t = std::max(1,int(scale));
    p.setBrush(Color(0.94f,0.77f,0.45f,0.17f));
    p.drawRect(mark.x,mark.y,mark.w,mark.h);
    p.setBrush(Color(0.94f,0.77f,0.45f,0.7f));
    p.drawRect(mark.x,mark.y,mark.w,t);
    p.drawRect(mark.x,mark.y+mark.h-t,mark.w,t);
    }
  const auto fnt   = Resources::font(scale).tinted(color(selected && r.style==Style::Normal ? Style::Hi : r.style));
  const auto small = Resources::font(scale*0.9f).tinted(color(Style::Dim));
  const int  right = r.right.empty() ? 0 : fnt.textSize(r.right).w+fnt.pixelSize();
  const int  textW = std::max(1,width-right);
  const int  textH = std::max(fnt.pixelSize(),fnt.textSize(textW,r.text).h);
  fnt.drawText(p,x,y+fnt.pixelSize(),textW,textH,r.text,AlignLeft);
  if(!r.right.empty())
    fnt.drawText(p,x+width-fnt.textSize(r.right).w,y+fnt.pixelSize(),r.right);
  if(!r.sub.empty()) {
    const int sw = std::max(1,width-int(8*scale));
    small.drawText(p,x+int(8*scale),y+textH+small.pixelSize(),sw,std::max(small.pixelSize(),small.textSize(sw,r.sub).h),r.sub,AlignLeft);
    }
  return h;
  }

void OverviewMenu::paintChips(Painter& p, Tab tab, Rect& area, const std::vector<std::string>& names, size_t current) {
  auto&     fnt  = Resources::font(scale*0.9f);
  const int padd = int(6*scale);
  const int h    = fnt.pixelSize()+padd;
  int       x    = area.x;
  int       y    = area.y;
  for(size_t i=0; i<names.size(); ++i) {
    const int w = fnt.textSize(names[i]).w+padd*2;
    if(x+w>area.x+area.w && x>area.x) {
      x  = area.x;
      y += h+2;
      }
    const Rect r(x,y,w,h);
    if(slot!=nullptr) {
      p.setBrush(*slot);
      p.drawRect(r.x,r.y,r.w,r.h, 0,0,slot->w(),slot->h());
      }
    if(i==current && selT!=nullptr) {
      p.setBrush(*selT);
      p.drawRect(r.x,r.y,r.w,r.h, 0,0,selT->w(),selT->h());
      }
    fnt.tinted(color(i==current ? Style::Head : Style::Normal)).drawText(p,x+padd,y+fnt.pixelSize()+padd/4,names[i]);
    hits.push_back({r,tab,Hit::Chip,int(i)});
    x += w+2;
    }
  const int used = y+h+padd-area.y;
  area.y += used;
  area.h -= used;
  }

void OverviewMenu::paintList(Painter& p, Tab tab, const Rect& area) {
  auto& l = lists[tab];
  if(l.rows.empty() || area.h<=0)
    return;
  if(tab==T_Character) {
    int y = 0, last = int(l.rows.size());
    while(last>0 && y+rowHeight(l.rows[size_t(last-1)],area.w)<=area.h) {
      --last;
      y += rowHeight(l.rows[size_t(last)],area.w);
      }
    l.scroll = std::min(l.scroll,last);
    l.sel    = size_t(l.scroll);
    }
  l.sel    = std::min(l.sel,l.rows.size()-1);
  l.scroll = std::clamp(l.scroll,0,int(l.rows.size())-1);
  if(int(l.sel)<l.scroll)
    l.scroll = int(l.sel);
  // a header above the first selectable row stays on screen
  if(l.scroll>0 && int(l.sel)==l.scroll && l.rows[size_t(l.scroll-1)].id<0)
    --l.scroll;
  for(;;) {
    int y = 0;
    for(size_t i=size_t(l.scroll); i<=l.sel; ++i)
      y += rowHeight(l.rows[i],area.w);
    if(y<=area.h || l.scroll>=int(l.sel))
      break;
    ++l.scroll;
    }
  int y = area.y;
  size_t i = size_t(l.scroll);
  for(; i<l.rows.size(); ++i) {
    const int h = rowHeight(l.rows[i],area.w);
    if(y+h>area.y+area.h)
      break;
    const bool sel = i==l.sel && l.rows[i].id>=0 && tab!=T_Character;
    drawRow(p,l.rows[i],area.x,y,area.w,sel && focus==tab);
    hits.push_back({Rect(area.x,y,area.w,h),tab,Hit::Row,int(i)});
    y += h;
    }
  auto& fnt = Resources::font(scale*0.9f);
  if(i<l.rows.size())
    fnt.tinted(color(Style::Head)).drawText(p,area.x+area.w-fnt.textSize("...").w,area.y+area.h,"...");
  if(l.scroll>0)
    fnt.tinted(color(Style::Head)).drawText(p,area.x+area.w-fnt.textSize("...").w,area.y,"...");
  }

void OverviewMenu::paintDetail(Painter& p, Tab tab, const Rect& area, const std::vector<Row>& rows) {
  if(area.h<=0)
    return;
  p.setBrush(Color(0.55f,0.47f,0.32f,0.7f));
  p.drawRect(area.x,area.y-int(4*scale),area.w,std::max(1,int(scale)));
  hits.push_back({area,tab,Hit::Detail,0});
  auto& l = lists[tab];
  l.detailScroll = std::clamp(l.detailScroll,0,std::max(0,int(rows.size())-1));
  // long texts scroll line by line, clipped at the border
  p.pushState();
  p.setScissor(area.x,area.y,area.w,area.h);
  int y = area.y;
  auto&     fnt  = Resources::font(scale);
  const int line = std::max(1,fnt.pixelSize());
  int total = 0;
  for(auto& r:rows)
    total += rowHeight(r,area.w);
  const int most = std::max(0,(total-area.h+line-1)/line);
  l.detailScroll = std::clamp(l.detailScroll,0,most);
  y -= l.detailScroll*line;
  for(auto& r:rows)
    y += drawRow(p,r,area.x,y,area.w,false);
  p.popState();
  if(l.detailScroll<most)
    fnt.tinted(color(Style::Head)).drawText(p,area.x+area.w-fnt.textSize("...").w,area.y+area.h,"...");
  }

void OverviewMenu::paintInventory(Painter& p, const Rect& a, bool front) {
  Rect area = a;
  auto& fnt = Resources::font(scale);
  if(!front) {
    std::vector<std::string> names;
    for(auto& c:categories)
      names.emplace_back(UiText::tr(c.name));
    paintChips(p,T_Inventory,area,names,category);

    auto* w = Gothic::inst().world();
    auto  currency = w!=nullptr ? w->script().currencyName() : std::string_view();
    string_frm gold(currency.empty() ? std::string_view("Gold") : currency,": ",int(player->inventory().goldCount()));
    fnt.tinted(color(Style::Head)).drawText(p,area.x,area.y+fnt.pixelSize(),gold);
    area.y += fnt.pixelSize()+int(8*scale);
    area.h -= fnt.pixelSize()+int(8*scale);
    }
  else {
    // the same layout as behind: chips and gold line first
    auto&     small = Resources::font(scale*0.9f);
    const int padd  = int(6*scale);
    const int h     = small.pixelSize()+padd;
    int x = area.x, y = area.y;
    for(auto& c:categories) {
      const int w = small.textSize(UiText::tr(c.name)).w+padd*2;
      if(x+w>area.x+area.w && x>area.x) {
        x  = area.x;
        y += h+2;
        }
      x += w+2;
      }
    const int used = y+h+padd-area.y + fnt.pixelSize()+int(8*scale);
    area.y += used;
    area.h -= used;
    }

  const float zoom = float(std::clamp(Gothic::settingsGetI("PATCHES","inventoryScale"),70,200))/100.f;
  const int   cell = std::max(24,int(float(Gothic::options().inventoryCellSize)*scale*zoom*0.85f));
  columns  = std::max(1,area.w/cell);
  // the description below takes its share
  const int detailH = std::min(area.h/2,fnt.pixelSize()*11);
  gridRows = std::max(1,(area.h-detailH-int(8*scale))/cell);

  const size_t count = inventoryCount();
  itemSel = count==0 ? 0 : std::min(itemSel,count-1);
  const int row = int(itemSel)/columns;
  if(row<itemScroll)
    itemScroll = row;
  if(row>=itemScroll+gridRows)
    itemScroll = row-gridRows+1;
  itemScroll = std::max(0,itemScroll);

  const int gx = area.x+(area.w-columns*cell)/2;
  auto it = player->inventory().iterator(Inventory::T_Inventory,categoryMask());
  size_t id = 0;
  for(; it.isValid() && id<size_t(itemScroll*columns); ++it)
    ++id;
  for(int y=0; y<gridRows; ++y) {
    for(int x=0; x<columns; ++x) {
      const Rect r(gx+x*cell,area.y+y*cell,cell,cell);
      if(!front && slot!=nullptr) {
        p.setBrush(*slot);
        p.drawRect(r.x,r.y,r.w,r.h, 0,0,slot->w(),slot->h());
        }
      if(!it.isValid())
        continue;
      if(!front) {
        if(id==itemSel && selT!=nullptr) {
          p.setBrush(*selT);
          p.drawRect(r.x,r.y,r.w,r.h, 0,0,selT->w(),selT->h());
          }
        if(it.isEquipped() && selU!=nullptr) {
          p.setBrush(*selU);
          p.drawRect(r.x,r.y,r.w,r.h, 0,0,selU->w(),selU->h());
          }
        renderer.drawItem(r.x,r.y,r.w,r.h,*it);
        hits.push_back({r,T_Inventory,Hit::Cell,int(id)});
        }
      else {
        if(it.count()>1) {
          string_frm n(int(it.count()));
          fnt.drawText(p,r.x+r.w-fnt.textSize(n).w-int(4*scale),r.y+r.h-int(4*scale),n);
          }
        if(it.slot()!=Item::NSLOT) {
          auto red = Resources::font(Resources::FontType::Red,scale);
          string_frm n(int(it.slot()));
          red.drawText(p,r.x+int(4*scale),r.y+r.h/2,n);
          }
        }
      ++it;
      ++id;
      }
    }
  if(front)
    return;
  const int dy = area.y+gridRows*cell+int(12*scale);
  paintDetail(p,T_Inventory,Rect(area.x,dy,area.w,a.y+a.h-dy),detailRows(T_Inventory));
  }

void OverviewMenu::paint(Painter& p, bool front) {
  scale = Gothic::interfaceScale(this);
  auto& fnt   = Resources::font(scale);
  auto& title = Resources::font("font_old_20_white.tga",Resources::FontType::Normal,scale);

  const int margin = int(10*scale);
  const int left   = std::max(margin,margins().left);
  const int right  = w()-std::max(margin,margins().right);
  const int top    = std::max(margin,margins().top);
  const int bottom = h()-std::max(margin,margins().bottom);
  const int width  = right-left;

  const int count = std::clamp(width/std::max(1,fnt.pixelSize()*19),1,int(T_Count));
  first = std::clamp(first,std::max(0,int(focus)-count+1),std::min(int(focus),int(T_Count)-count));

  const int headH = title.pixelSize()+int(12*scale);
  const int helpH = Resources::font(scale*0.9f).pixelSize()+int(8*scale);

  if(!front) {
    hits.clear();
    p.setBrush(Color(0.f,0.f,0.f,0.55f));
    p.drawRect(0,0,w(),h());

    const int tw = width/int(T_Count);
    for(int i=0; i<int(T_Count); ++i) {
      const Rect r(left+i*tw,top,tw-int(4*scale),headH);
      const bool shown = i>=first && i<first+count;
      paintBox(p,r,i==int(focus));
      const auto name = UiText::tr(tabTitle[i]);
      const auto f    = title.tinted(color(i==int(focus) ? Style::Head : (shown ? Style::Normal : Style::Dim)));
      f.drawText(p,r.x+(r.w-f.textSize(name).w)/2,r.y+(r.h+f.pixelSize())/2-int(2*scale),name);
      hits.push_back({r,Tab(i),Hit::Title,i});
      }
    }

  const int py = top+headH+margin;
  const int ph = bottom-helpH-py;
  const int pw = (width-(count-1)*margin)/count;
  const int in = int(12*scale);
  for(int i=0; i<count; ++i) {
    const Tab  tab = Tab(first+i);
    const Rect box(left+i*(pw+margin),py,pw,ph);
    Rect area(box.x+in,box.y+in,box.w-2*in,box.h-2*in);
    if(tab==T_Inventory) {
      if(!front) {
        paintBox(p,box,focus==tab);
        hits.push_back({box,tab,Hit::Area,0});
        }
      paintInventory(p,area,front);
      continue;
      }
    if(front)
      continue;
    paintBox(p,box,focus==tab);
    hits.push_back({box,tab,Hit::Area,0});
    if(tab==T_Character) {
      paintList(p,tab,area);
      continue;
      }
    std::vector<std::string> names;
    if(tab==T_Quests) {
      for(auto n:questTabs)
        names.emplace_back(UiText::tr(n));
      paintChips(p,tab,area,names,questTab);
      }
    else {
      for(auto n:craftTabs)
        names.emplace_back(UiText::tr(n));
      paintChips(p,tab,area,names,craftTab);
      }
    const int listH = area.h*11/20;
    paintList(p,tab,Rect(area.x,area.y,area.w,listH));
    paintDetail(p,tab,Rect(area.x,area.y+listH+int(8*scale),area.w,area.h-listH-int(8*scale)),detailRows(tab));
    }

  if(!front) {
    auto&      small = Resources::font(scale*0.9f);
    const auto hint  = UiText::tr("Left/Right: next panel   Q/E: filter   Up/Down: select   Enter: use   PgUp/PgDn: read   Esc: close");
    small.tinted(color(Style::Dim)).drawText(p,left,bottom-int(2*scale),hint);
    }
  }

void OverviewMenu::paintEvent(PaintEvent& e) {
  renderer.reset();
  if(!active || player==nullptr)
    return;
  Painter p(e);
  paint(p,false);
  }

void OverviewMenu::paintNumOverlay(PaintEvent& e) {
  if(!active || player==nullptr)
    return;
  Painter p(e);
  paint(p,true);
  }

void OverviewMenu::draw(Tempest::Encoder<CommandBuffer>& cmd) {
  renderer.draw(cmd);
  }

// ---- input ----

void OverviewMenu::setFocus(Tab t) {
  if(t==focus)
    return;
  focus = t;
  Feedback::play(Feedback::Effect::Navigate);
  update();
  }

void OverviewMenu::setSub(Tab t, int delta, bool absolute) {
  auto step = [&](size_t& v, size_t n) {
    v = absolute ? size_t(delta)%n : (v+size_t(int(n)+delta))%n;
    };
  switch(t) {
    case T_Inventory:
      step(category,categoryCount);
      itemSel    = 0;
      itemScroll = 0;
      lists[T_Inventory].detailScroll = 0;
      break;
    case T_Quests:
      step(questTab,4);
      lists[t] = List();
      refreshQuests();
      break;
    case T_Crafting:
      step(craftTab,3);
      lists[t] = List();
      refreshCrafting();
      break;
    default:
      return;
    }
  Feedback::play(Feedback::Effect::Navigate);
  update();
  }

void OverviewMenu::moveList(List& l, int delta) {
  if(l.rows.empty())
    return;
  if(focus==T_Character) {
    l.scroll = std::clamp(l.scroll+delta,0,int(l.rows.size())-1);
    l.sel    = size_t(l.scroll);
    return;
    }
  int at = int(l.sel);
  for(int i=at+delta; i>=0 && i<int(l.rows.size()); i+=delta)
    if(l.rows[size_t(i)].id>=0) {
      at = i;
      break;
      }
  if(at!=int(l.sel)) {
    l.sel          = size_t(at);
    l.detailScroll = 0;
    Feedback::play(Feedback::Effect::Navigate);
    }
  }

void OverviewMenu::move(int dx, int dy) {
  if(focus==T_Inventory) {
    const int count = int(inventoryCount());
    const int col   = columns>0 ? int(itemSel)%columns : 0;
    if(dx<0 && col==0)
      return;
    if(dx>0 && (col==columns-1 || int(itemSel)+1>=count)) {
      setFocus(T_Quests);
      return;
      }
    const int next = int(itemSel)+dx+dy*columns;
    if(next>=0 && next<count && next!=int(itemSel)) {
      itemSel = size_t(next);
      lists[T_Inventory].detailScroll = 0;
      Feedback::play(Feedback::Effect::Navigate);
      }
    }
  else if(dx!=0) {
    setFocus(Tab(std::clamp(int(focus)+dx,0,int(T_Count)-1)));
    }
  else {
    moveList(lists[focus],dy);
    }
  update();
  }

bool OverviewMenu::canUseItems() const {
  auto& pl = *player;
  return !(pl.world().isControlled(pl) || pl.isDown() || pl.isMonster() || pl.isInAir() || pl.isSlide() ||
           pl.interactive()!=nullptr || pl.bodyStateMasked()==BS_UNCONSCIOUS || pl.bodyStateMasked()==BS_LIE);
  }

// like InventoryMenu: what is put on is put on at once; the rest is used with the screen closed
void OverviewMenu::useItem(uint8_t slotHint) {
  auto it = itemAt(itemSel);
  if(!it.isValid() || !canUseItems())
    return;
  const size_t cls   = it->clsId();
  const bool   equip = isEquipment(*it) || it->isSpellOrRune();
  const bool   on    = it.isEquipped();
  Feedback::play(Feedback::Effect::Confirm);
  Npc& pl = *player;
  if(pl.weaponState()!=WeaponState::NoWeapon) {
    pl.stopAnim("");
    pl.closeWeapon(false);
    }
  if(!equip)
    close();
  if(on && slotHint==Item::NSLOT)
    pl.unequipItem(cls); else
    pl.useItem(cls,slotHint,false);
  if(active)
    refresh();
  }

void OverviewMenu::activate() {
  if(focus==T_Inventory)
    useItem(Item::NSLOT);
  }

void OverviewMenu::keyDownEvent(KeyEvent& e) {
  if(!active) {
    e.ignore();
    return;
    }
  const auto act = keycodec.tr(e);
  if(e.key==KeyEvent::K_ESCAPE) {
    close();
    return;
    }
  if(act==KeyCodec::Inventory || act==KeyCodec::Status || act==KeyCodec::Log) {
    const Tab tab = act==KeyCodec::Inventory ? T_Inventory : (act==KeyCodec::Status ? T_Character : T_Quests);
    if(tab==focus)
      close(); else
      setFocus(tab);
    return;
    }
  if(e.key==KeyEvent::K_Tab)
    setFocus(Tab((int(focus)+((e.modifier & Event::M_Shift) ? int(T_Count)-1 : 1))%int(T_Count)));
  else if(e.key==KeyEvent::K_Q)
    setSub(focus,-1);
  else if(e.key==KeyEvent::K_E)
    setSub(focus,1);
  else if(e.key==KeyEvent::K_PageUp || e.key==KeyEvent::K_PageDown) {
    lists[focus].detailScroll += e.key==KeyEvent::K_PageDown ? 4 : -4;
    update();
    }
  else if(act==KeyCodec::Forward || e.key==KeyEvent::K_Up)
    move(0,-1);
  else if(act==KeyCodec::Back || e.key==KeyEvent::K_Down)
    move(0,1);
  else if(act==KeyCodec::Left || act==KeyCodec::RotateL || e.key==KeyEvent::K_Left)
    move(-1,0);
  else if(act==KeyCodec::Right || act==KeyCodec::RotateR || e.key==KeyEvent::K_Right)
    move(1,0);
  else if(act==KeyCodec::ActionGeneric || e.key==KeyEvent::K_Return)
    activate();
  else if(focus==T_Inventory && ((KeyEvent::K_3<=e.key && e.key<=KeyEvent::K_9) || e.key==KeyEvent::K_0)) {
    auto it = itemAt(itemSel);
    if(it.isValid() && it->isSpellOrRune())
      useItem(e.key==KeyEvent::K_0 ? 10 : uint8_t(e.key-KeyEvent::K_0));
    }
  update();
  }

void OverviewMenu::keyUpEvent(KeyEvent&) {
  }

void OverviewMenu::mouseDownEvent(MouseEvent& e) {
  if(!active) {
    e.ignore();
    return;
    }
  if(e.button==MouseEvent::ButtonRight) {
    close();
    return;
    }
  if(e.button!=MouseEvent::ButtonLeft)
    return;
  // later hits lie above earlier ones
  for(size_t i=hits.size(); i>0; --i) {
    const Hit h = hits[i-1];
    if(!h.rect.contains(e.pos()))
      continue;
    setFocus(h.tab);
    switch(h.kind) {
      case Hit::Chip:
        setSub(h.tab,h.id,true);
        break;
      case Hit::Row:
        if(h.tab!=T_Character && size_t(h.id)<lists[h.tab].rows.size() && lists[h.tab].rows[size_t(h.id)].id>=0) {
          lists[h.tab].sel          = size_t(h.id);
          lists[h.tab].detailScroll = 0;
          }
        break;
      case Hit::Cell:
        if(itemSel==size_t(h.id))
          useItem(Item::NSLOT); else
          itemSel = size_t(h.id);
        lists[T_Inventory].detailScroll = 0;
        break;
      default:
        break;
      }
    break;
    }
  update();
  }

void OverviewMenu::mouseMoveEvent(MouseEvent& e) {
  // accepted while open, so that the game does not turn the moves into looking around
  if(!active)
    e.ignore();
  }

void OverviewMenu::mouseWheelEvent(MouseEvent& e) {
  if(!active) {
    e.ignore();
    return;
    }
  scrollDelta += e.delta;
  const int steps = scrollDelta/120;
  scrollDelta %= 120;
  if(steps==0)
    return;
  for(size_t i=hits.size(); i>0; --i) {
    const Hit h = hits[i-1];
    if(!h.rect.contains(e.pos()) || h.kind==Hit::Chip || h.kind==Hit::Title)
      continue;
    auto& l = lists[h.tab];
    if(h.kind==Hit::Detail)
      l.detailScroll -= steps;
    else if(h.tab==T_Inventory) {
      for(int r=0; r<std::abs(steps); ++r) {
        const int next = int(itemSel)+(steps>0 ? -columns : columns);
        if(next>=0 && next<int(inventoryCount()))
          itemSel = size_t(next);
        }
      }
    else {
      const Tab before = focus;
      focus = h.tab;
      for(int r=0; r<std::abs(steps); ++r)
        moveList(l,steps>0 ? -1 : 1);
      focus = before;
      }
    break;
    }
  update();
  }
