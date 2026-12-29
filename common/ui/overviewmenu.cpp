#include "overviewmenu.h"

#include <Tempest/Log>
#include <Tempest/Application>

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <set>

#include "game/gamescript.h"
#include "game/numberslots.h"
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

// how long the left button is held to eat or drink
constexpr uint64_t holdTime = 600;

// [PATCHES] logColor=RRGGBB, as the journal of the game colors quests with new entries
Color newEntryColor() {
  const auto hex = Gothic::settingsGetS("PATCHES","logColor");
  uint32_t   rgb = 0xFFC040;
  if(hex.size()!=6 || std::from_chars(hex.data(),hex.data()+hex.size(),rgb,16).ptr!=hex.data()+hex.size())
    rgb = 0xFFC040;
  return Color(float((rgb>>16)&0xFF)/255.f, float((rgb>>8)&0xFF)/255.f, float(rgb&0xFF)/255.f, 1.f);
  }

struct Category {
  const char* name;
  uint32_t    mask;
  };

const Category categories[] = {
  {"All",                0},
  {"New",                Inventory::CatRecent}, // what came in last, newest first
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
  barB = Resources::loadTexture("BAR_BACK.TGA");
  barF = Resources::loadTexture("BAR_MISC.TGA");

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
  if(!wasActive)
    if(auto* w = Gothic::inst().world())
      w->script().syncModJournal();
  if(!wasActive && Gothic::settingsGetI("PATCHES","allViewPause")!=0) {
    Gothic::inst().pushPause();
    paused = true;
    }
  preview = Preview();
  splits.clear();
  hold    = Press();
  putDown = Press();
  notice.clear();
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
  splits.clear();
  hold    = Press();
  putDown = Press();
  barTab  = T_Count;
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
  const uint64_t now = Application::tickCount();
  const float    k   = 1.f-std::exp(-float(std::min<uint64_t>(now-glided,100))/60.f);
  glided = now;
  for(auto& l:lists) {
    const float to = float(l.detailScroll);
    if(l.detailShown==to)
      continue;
    l.detailShown += (to-l.detailShown)*k;
    if(std::abs(to-l.detailShown)<1.f)
      l.detailShown = to;
    update();
    }
  if(hold.cls!=size_t(-1)) {
    const auto list = cells();
    if(hold.cell>=list.size() || list[hold.cell].it->clsId()!=hold.cls) {
      hold = Press();
      }
    else if(now-hold.since>=holdTime) {
      itemSel = hold.cell;
      actCls  = hold.cls;
      actPart = list[hold.cell].part;
      hold    = Press();
      useItem(Item::NSLOT);
      actCls  = size_t(-1);
      }
    update();
    }
  if(noticeUntil!=0 && now>noticeUntil) {
    noticeUntil = 0;
    notice.clear();
    update();
    }
  if(!paused && now-refreshed>1000)
    refresh();
  // while the world stands still nothing else asks for a new frame, and the doll would stay at the start of what it does
  if(paused && dollShown)
    update();
  }

void OverviewMenu::showSlotBar(Npc* pl) {
  if(pl!=nullptr && (!NumberSlots::enabled() || !pl->world().script().hasNumberSlots()))
    pl = nullptr;
  barPlayer = pl;
  }

void OverviewMenu::paintSlotCell(Painter& p, Npc& pl, int i, const Rect& r, bool front) {
  Item* it = NumberSlots::resolve(pl,i);
  if(!front) {
    p.setBrush(Color(0.f,0.f,0.f,0.45f));
    p.drawRect(r.x,r.y,r.w,r.h);
    if(slot!=nullptr) {
      p.setBrush(*slot);
      p.drawRect(r.x,r.y,r.w,r.h, 0,0,slot->w(),slot->h());
      }
    if(it!=nullptr)
      renderer.drawItem(r.x,r.y,r.w,r.h,*it);
    return;
    }
  auto& fnt = Resources::font(Gothic::interfaceScale(this)*0.9f);
  const char key[2] = {NumberSlots::digit(i),0};
  fnt.tinted(color(it!=nullptr ? Style::Head : Style::Dim)).drawText(p,r.x+3,r.y+fnt.pixelSize(),key);
  if(it!=nullptr && it->count()>1) {
    string_frm n(int(it->count()));
    fnt.drawText(p,r.x+r.w-fnt.textSize(n).w-3,r.y+r.h-3,n);
    }
  }

// only the keys that carry an item, small, above the bars at the bottom
void OverviewMenu::paintSlotBar(Painter& p, bool front) {
  if(barPlayer==nullptr)
    return;
  const float s    = Gothic::interfaceScale(this);
  const int   cell = int(34*s);
  std::vector<int> used;
  for(int i=0; i<NumberSlots::count; ++i)
    if(NumberSlots::resolve(*barPlayer,i)!=nullptr)
      used.push_back(i);
  if(used.empty())
    return;
  int       x = (w()-int(used.size())*cell)/2;
  const int y = h()-std::max(10,margins().bottom)-cell-int(20*s);
  for(int i:used) {
    paintSlotCell(p,*barPlayer,i,Rect(x,y,cell,cell),front);
    x += cell;
    }
  }

void OverviewMenu::onWorldChanged() {
  barPlayer = nullptr;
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
  refreshWanted();
  refreshQuests();
  refreshCharacter();
  refreshCrafting();
  const size_t n = cells().size();
  itemSel = n==0 ? 0 : std::min(itemSel,n-1);
  update();
  }

auto OverviewMenu::categoryMask() const -> uint32_t {
  return categories[category%categoryCount].mask;
  }

auto OverviewMenu::cells() const -> std::vector<Cell> {
  std::vector<Cell> ret;
  if(player==nullptr)
    return ret;
  for(auto it=player->inventory().iterator(Inventory::T_Inventory,categoryMask()); it.isValid(); ++it) {
    const size_t cls   = it->clsId();
    const size_t total = it.count();
    auto         split = splits.find(cls);
    if(split==splits.end() || it.isEquipped()) {
      ret.push_back({it,total,0});
      continue;
      }
    // the stack has changed: what is new joins the first part, what is gone leaves the part it was taken from
    auto&  parts = split->second;
    size_t sum   = 0;
    for(auto n:parts)
      sum += n;
    if(sum<total)
      parts[0] += total-sum;
    for(size_t gone = sum>total ? sum-total : 0; gone>0 && !parts.empty();) {
      const size_t at = (actCls==cls && actPart<parts.size() && parts[actPart]>0) ? actPart : parts.size()-1;
      const size_t n  = std::min(gone,parts[at]);
      parts[at] -= n;
      gone      -= n;
      if(parts[at]==0 && at+1==parts.size())
        parts.pop_back();
      else if(parts[at]==0)
        parts.erase(parts.begin()+ptrdiff_t(at));
      }
    if(parts.size()<2) {
      splits.erase(split);
      ret.push_back({it,total,0});
      continue;
      }
    for(size_t i=0; i<parts.size(); ++i)
      ret.push_back({it,parts[i],i});
    }
  return ret;
  }

void OverviewMenu::refreshWanted() {
  wanted.clear();
  const auto* log = Gothic::inst().questLog();
  if(log==nullptr || !log->hasMarks())
    return;
  std::vector<uint32_t> carried;
  for(auto it=player->inventory().iterator(Inventory::T_Inventory); it.isValid(); ++it) {
    // money is named everywhere and marks nothing
    if(it->isGold())
      continue;
    carried.push_back(uint32_t(it->clsId()));
    }
  auto& script = player->world().script();
  for(size_t i=0; i<log->questCount(); ++i) {
    const auto& q = log->quest(i);
    if(!log->isMarked(q.name))
      continue;
    for(auto& item:script.questItems(q,carried)) {
      auto& w = wanted[item.item];
      // what the scripts say counts over a guess
      if(w.quest.empty() || (w.guessed && !item.guessed)) {
        w.guessed = item.guessed;
        w.quest   = q.name;
        }
      w.count = std::max(w.count,int(item.count));
      }
    }
  }

void OverviewMenu::toggleMark() {
  auto&       l   = lists[T_Quests];
  const auto* log = Gothic::inst().questLog();
  if(log==nullptr || questTab!=0 || l.sel>=l.rows.size())
    return;
  const int id = l.rows[l.sel].id;
  if(id<0 || size_t(id)>=quests.size() || quests[size_t(id)].id>=log->questCount())
    return;
  log->toggleMark(log->quest(quests[size_t(id)].id).name);
  Feedback::play(Feedback::Effect::Confirm);
  refresh();
  }

void OverviewMenu::refreshQuests() {
  auto&       list = lists[T_Quests];
  const auto* log  = Gothic::inst().questLog();
  const bool  oldest = oldestFirst();
  std::string keep;
  if(log!=nullptr && list.sel<list.rows.size()) {
    const int id = list.rows[list.sel].id;
    if(id>=0 && size_t(id)<quests.size() && quests[size_t(id)].id<log->questCount())
      keep = log->quest(quests[size_t(id)].id).name;
    }
  list.rows.clear();
  quests.clear();
  if(log==nullptr)
    return;
  auto& script = player->world().script();
  // asked for here even if the journal does not show it: at least what was mentioned
  const int mode = std::max(Gothic::settingsGetI("PATCHES","questNeeds"),int(QuestNeeds::Mode::Mentioned));
  // newest first: by the last entry; topics without a recorded one (saves of before) follow in the order of the journal
  std::vector<size_t> order;
  for(size_t i=log->questCount(); i>0; --i)
    order.push_back(i-1);
  std::stable_sort(order.begin(),order.end(),[log](size_t a, size_t b){ return log->quest(a).activity>log->quest(b).activity; });
  if(oldest)
    std::reverse(order.begin(),order.end());
  for(size_t i:order) {
    const auto& q    = log->quest(i);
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
    entry.id = i;
    if(questTab==0)
      entry.needs = script.questNeedsText(q,mode);
    Row r;
    r.text  = q.name;
    r.sub   = entry.needs;
    r.style = log->isUnread(q.name) ? Style::New : Style::Normal;
    r.id    = int(quests.size());
    if(questTab==0)
      r.box = log->isMarked(q.name) ? 1 : 0;
    quests.push_back(std::move(entry));
    list.rows.push_back(std::move(r));
    }
  if(std::any_of(list.rows.begin(),list.rows.end(),[](const Row& r){ return r.style==Style::New; })) {
    // the quests with new entries stand at the newest end of the list
    auto part = std::stable_partition(list.rows.begin(),list.rows.end(),[oldest](const Row& r){ return (r.style==Style::New)!=oldest; });
    const ptrdiff_t at = part-list.rows.begin();
    Row head;
    head.style = Style::Title;
    if(part!=list.rows.begin() && part!=list.rows.end()) {
      head.text = std::string(UiText::tr(oldest ? "New entries" : "Older"));
      list.rows.insert(list.rows.begin()+at,head);
      }
    const bool onlyNew = list.rows.front().style==Style::New && list.rows.back().style==Style::New;
    head.text = std::string(UiText::tr(oldest && !onlyNew ? "Older" : "New entries"));
    list.rows.insert(list.rows.begin(),head);
    }
  if(list.rows.empty()) {
    Row r;
    r.text  = std::string(UiText::tr("Nothing here"));
    r.style = Style::Dim;
    list.rows.push_back(std::move(r));
    }
  // the newest quest is chosen at first
  list.sel = 0;
  bool found = false, chosen = false;
  for(size_t i=0; i<list.rows.size(); ++i) {
    const int id = list.rows[i].id;
    if(id<0)
      continue;
    // the first one from the top, or from the bottom if that is the newest end
    if(!found && (oldest || !chosen)) {
      list.sel = i;
      chosen   = true;
      }
    if(log->quest(quests[size_t(id)].id).name==keep) {
      list.sel = i;
      found    = true;
      }
    }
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
    bool forQuest = false;
    for(auto& [item,n]:r.product) {
      auto w = wanted.find(item);
      forQuest |= w!=wanted.end() && !w->second.guessed && int(player->itemCount(item))<w->second.count;
      }
    Row row;
    row.text  = r.name;
    row.id    = int(i);
    if(forQuest)
      row.right = std::string(UiText::tr("Quest"));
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
    case Style::Guess:return Color(0.65f,0.78f, 0.95f,1.f);
    case Style::New:  return newEntryColor();
    case Style::Title: {
      // copper red, or ivory where the chosen color of new entries is close to that
      const Color copper(0.87f,0.46f,0.30f,1.f), n = newEntryColor();
      const float d = std::abs(n.r()-copper.r())+std::abs(n.g()-copper.g())+std::abs(n.b()-copper.b());
      return d>0.4f ? copper : Color(0.93f,0.90f,0.80f,1.f);
      }
    case Style::Normal: break;
    }
  return Color(1.f,1.f,1.f,1.f);
  }

auto OverviewMenu::detailRows(Tab tab) const -> std::vector<Row> {
  std::vector<Row> ret;
  const auto& list = lists[tab];
  if(tab==T_Inventory) {
    const auto grid = cells();
    auto& script = player->world().script();
    auto  missing = [&]() {
      bool head = false;
      for(auto& [id,w]:wanted) {
        const int have = int(player->itemCount(id));
        if(w.guessed || have>=w.count)
          continue;
        if(!head)
          ret.push_back({std::string(UiText::tr("Marked quests still need:")),"","",Style::Head,-1});
        head = true;
        ret.push_back({script.itemName(id),w.quest,std::string(string_frm(have,"/",w.count)),Style::Bad,-1});
        }
      };
    auto keys = [&]() {
      if(!NumberSlots::enabled())
        return;
      ret.push_back({std::string(UiText::tr("Number keys (1-0 puts the chosen item there):")),"","",Style::Head,-1});
      for(int i=0; i<NumberSlots::count; ++i)
        if(auto* k = NumberSlots::resolve(*player,i)) {
          const char d[2] = {NumberSlots::digit(i),0};
          ret.push_back({std::string(d)+"  "+std::string(k->description()),
                         std::string(UiText::tr("instead of: "))+NumberSlots::replaced(*player,i),"",Style::Normal,-1});
          }
      };
    if(itemSel>=grid.size()) {
      missing();
      keys();
      return ret;
      }
    auto& item = *grid[itemSel].it;
    ret.push_back({std::string(item.description()),"","",Style::Head,-1});
    for(size_t i=0; i<Item::MAX_UI_ROWS; ++i) {
      const auto    txt = item.uiText(i);
      const int32_t val = item.uiValue(i);
      if(!txt.empty())
        ret.push_back({std::string(txt),"",val!=0 ? std::string(string_frm(val)) : std::string(),Style::Normal,-1});
      }
    if(!item.checkCond(*player))
      ret.push_back({std::string(UiText::tr("Requirements not met")),"","",Style::Bad,-1});
    if(auto w = wanted.find(uint32_t(item.clsId())); w!=wanted.end()) {
      const int have = int(player->itemCount(item.clsId()));
      if(w->second.guessed)
        ret.push_back({std::string(UiText::tr("Perhaps for: "))+w->second.quest,
                       std::string(UiText::tr("Guessed: only the name stands in the journal.")),"",Style::Guess,-1});
      else
        ret.push_back({std::string(UiText::tr("For the quest: "))+w->second.quest,"",
                       std::string(string_frm(have,"/",w->second.count)),have>=w->second.count ? Style::Good : Style::Head,-1});
      }
    missing();
    keys();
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
    ret.push_back({q.name,"","",Style::Title,-1});
    auto needs = [&]() {
      if(log->isMarked(q.name)) {
        auto& script = player->world().script();
        std::vector<uint32_t> none;
        for(auto& i:script.questItems(q,none)) {
          const int have = int(player->itemCount(i.item));
          ret.push_back({script.itemName(i.item),"",std::string(string_frm(have,"/",i.count)),have>=i.count ? Style::Good : Style::Bad,-1});
          }
        }
      if(!quests[size_t(id)].needs.empty())
        ret.push_back({quests[size_t(id)].needs,"","",Style::Good,-1});
      };
    // the day counts as in the journal of the game
    auto entry = [&](size_t i) {
      Row r;
      r.text    = q.entry[i];
      r.divider = true;
      const auto when = q.stampOf(i);
      if(when.number!=0) {
        char clock[16] = {};
        std::snprintf(clock,sizeof(clock),", %d:%02d",int(when.time.hour()),int(when.time.minute()));
        r.stamp = std::string(UiText::tr("Day "))+std::to_string(when.time.day())+clock;
        }
      ret.push_back(std::move(r));
      };
    if(oldestFirst()) {
      for(size_t i=0; i<q.entry.size(); ++i)
        entry(i);
      const size_t at = ret.size();
      needs();
      if(at<ret.size())
        ret[at].divider = true;
      }
    else {
      needs();
      for(size_t i=q.entry.size(); i>0; --i)
        entry(i-1);
      }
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
    for(auto& [item,n]:r.product) {
      auto w = wanted.find(item);
      if(w!=wanted.end() && !w->second.guessed)
        ret.push_back({std::string(UiText::tr("For the quest: "))+w->second.quest,"",
                       std::string(string_frm(int(player->itemCount(item)),"/",w->second.count)),Style::Head,-1});
      }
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

auto OverviewMenu::rowFont(Style s) const -> const GthFont& {
  if(s==Style::Title)
    return Resources::font("font_old_20_white.tga",Resources::FontType::Normal,scale*0.75f);
  return Resources::font(scale);
  }

int OverviewMenu::rowHeight(const Row& r, int width) const {
  auto& fnt   = rowFont(r.style);
  if(r.box>=0)
    width -= fnt.pixelSize()+int(4*scale);
  auto& small = Resources::font(scale*0.9f);
  const int right = r.right.empty() ? 0 : fnt.textSize(r.right).w+fnt.pixelSize();
  int h = std::max(fnt.pixelSize(),fnt.textSize(std::max(1,width-right),r.text).h);
  if(r.divider)
    h += int(14*scale);
  if(!r.stamp.empty())
    h += small.pixelSize()+int(2*scale);
  if(!r.sub.empty())
    h += std::max(small.pixelSize(),small.textSize(std::max(1,width-int(8*scale)),r.sub).h);
  if(r.style==Style::Title)
    h += int(5*scale); // the rule under a heading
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
  if(r.divider) {
    p.setBrush(Color(0.94f,0.77f,0.45f,0.45f));
    p.drawRect(x+width/6,y+int(6*scale),width*2/3,std::max(1,int(scale)));
    y += int(14*scale);
    }
  if(!r.stamp.empty()) {
    const auto when = Resources::font(scale*0.9f).tinted(color(Style::Head));
    when.drawText(p,x,y+when.pixelSize(),r.stamp);
    y += when.pixelSize()+int(2*scale);
    }
  if(r.box>=0) {
    const int  s = Resources::font(scale).pixelSize();
    const Rect b(x,y+int(3*scale),s*3/4,s*3/4);
    const int  t = std::max(1,int(scale));
    p.setBrush(Color(0.94f,0.77f,0.45f,0.95f));
    p.drawRect(b.x,b.y,b.w,t);
    p.drawRect(b.x,b.y+b.h-t,b.w,t);
    p.drawRect(b.x,b.y,t,b.h);
    p.drawRect(b.x+b.w-t,b.y,t,b.h);
    if(r.box==1)
      p.drawRect(b.x+3*t,b.y+3*t,b.w-6*t,b.h-6*t);
    x     += s+int(4*scale);
    width -= s+int(4*scale);
    }
  const auto fnt   = rowFont(r.style).tinted(color(selected && r.style==Style::Normal ? Style::Hi : r.style));
  const auto small = Resources::font(scale*0.9f).tinted(color(Style::Dim));
  const int  right = r.right.empty() ? 0 : fnt.textSize(r.right).w+fnt.pixelSize();
  const int  textW = std::max(1,width-right);
  const int  textH = std::max(fnt.pixelSize(),fnt.textSize(textW,r.text).h);
  fnt.drawText(p,x,y+fnt.pixelSize(),textW,textH,r.text,AlignLeft);
  if(r.style==Style::Title) {
    const Color c = color(Style::Title);
    p.setBrush(Color(c.r(),c.g(),c.b(),0.6f));
    p.drawRect(x,y+textH+int(4*scale),width,std::max(1,int(scale)));
    }
  if(!r.right.empty())
    fnt.drawText(p,x+width-fnt.textSize(r.right).w,y+fnt.pixelSize(),r.right);
  if(!r.sub.empty()) {
    const int sw = std::max(1,width-int(8*scale));
    small.drawText(p,x+int(8*scale),y+textH+small.pixelSize(),sw,std::max(small.pixelSize(),small.textSize(sw,r.sub).h),r.sub,AlignLeft);
    }
  return h;
  }

void OverviewMenu::paintChips(Painter& p, Tab tab, Rect& area, const std::vector<std::string>& names, size_t current,
                              Hit::Kind kind) {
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
    hits.push_back({r,tab,kind,int(i)});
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
    if(l.rows[i].box>=0)
      hits.push_back({Rect(area.x,y,Resources::font(scale).pixelSize(),h),tab,Hit::Mark,int(i)});
    y += h;
    }
  auto& fnt = Resources::font(scale*0.9f);
  if(i<l.rows.size())
    fnt.tinted(color(Style::Head)).drawText(p,area.x+area.w-fnt.textSize("...").w,area.y+area.h,"...");
  if(l.scroll>0)
    fnt.tinted(color(Style::Head)).drawText(p,area.x+area.w-fnt.textSize("...").w,area.y,"...");
  }

void OverviewMenu::paintScrollBar(Painter& p, const Rect& r, float at, float shown, float total) {
  const int h = std::clamp(int(float(r.h)*shown/total),std::min(r.h,int(20*scale)),r.h);
  const int y = r.y+int(float(r.h-h)*std::clamp(at/std::max(1.f,total-shown),0.f,1.f));
  p.setBrush(Color(0.f,0.f,0.f,0.5f));
  p.drawRect(r.x,r.y,r.w,r.h);
  p.setBrush(Color(0.94f,0.77f,0.45f,0.9f));
  p.drawRect(r.x,y,r.w,h);
  }

void OverviewMenu::paintDetail(Painter& p, Tab tab, const Rect& a, const std::vector<Row>& rows) {
  Rect area = a;
  if(area.h<=0)
    return;
  p.setBrush(Color(0.55f,0.47f,0.32f,0.7f));
  p.drawRect(area.x,area.y-int(4*scale),area.w,std::max(1,int(scale)));
  hits.push_back({area,tab,Hit::Detail,0});
  auto&  l     = lists[tab];
  size_t first = 0;
  // the name of the quest stays where it is
  if(!rows.empty() && rows[0].style==Style::Title) {
    const int h = drawRow(p,rows[0],area.x,area.y,area.w,false);
    area.y += h;
    area.h -= h;
    first   = 1;
    }
  if(area.h<=0)
    return;
  const int line = std::max(1,Resources::font(scale).pixelSize());
  const int barW = std::max(4,int(6*scale));
  int width = area.w, total = 0;
  auto measure = [&]() {
    total = 0;
    for(size_t i=first; i<rows.size(); ++i)
      total += rowHeight(rows[i],width);
    };
  measure();
  if(total>area.h) {
    width -= barW+int(8*scale);
    measure();
    }
  l.detailMost = std::max(0,total-area.h);
  l.detailPage = std::max(line,area.h-line);
  if(!l.detailPlaced && !rows.empty()) {
    // opened at the newest end
    l.detailPlaced = true;
    l.detailScroll = (tab==T_Quests && oldestFirst()) ? l.detailMost : 0;
    l.detailShown  = float(l.detailScroll);
    }
  l.detailScroll = std::clamp(l.detailScroll,0,l.detailMost);
  l.detailShown  = std::clamp(l.detailShown,0.f,float(l.detailMost));
  p.pushState();
  p.setScissor(area.x,area.y,area.w,area.h);
  int y = area.y-int(l.detailShown);
  for(size_t i=first; i<rows.size() && y<area.y+area.h; ++i) {
    const int h = rowHeight(rows[i],width);
    if(y+h>area.y)
      drawRow(p,rows[i],area.x,y,width,false);
    y += h;
    }
  p.popState();
  if(l.detailMost>0) {
    const Rect bar(area.x+area.w-barW,area.y,barW,area.h);
    paintScrollBar(p,bar,l.detailShown,float(area.h),float(total));
    // easier to hit than to see
    hits.push_back({Rect(bar.x-barW,bar.y,bar.w+barW*2,bar.h),tab,Hit::Bar,0});
    }
  }

void OverviewMenu::scrollDetail(Tab tab, int pixels) {
  auto& l = lists[tab];
  l.detailScroll = std::clamp(l.detailScroll+pixels,0,l.detailMost);
  update();
  }

// the handle goes where the mouse is
void OverviewMenu::dragBar(int y) {
  if(barTab==T_Count || barRect.h<=0)
    return;
  auto&       l = lists[barTab];
  const float v = std::clamp(float(y-barRect.y)/float(barRect.h),0.f,1.f);
  l.detailScroll = int(v*float(l.detailMost)+0.5f);
  l.detailShown  = float(l.detailScroll);
  update();
  }

bool OverviewMenu::oldestFirst() {
  return Gothic::settingsGetI("PATCHES","journalOldestFirst")!=0;
  }

void OverviewMenu::setOrder(bool oldest) {
  if(oldest==oldestFirst())
    return;
  Gothic::settingsSetI("PATCHES","journalOldestFirst",oldest ? 1 : 0);
  Gothic::flushSettings();
  auto& l = lists[T_Quests];
  l.scroll = 0;
  l.resetDetail();
  refreshQuests();
  Feedback::play(Feedback::Effect::Navigate);
  update();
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
  const bool slots  = NumberSlots::enabled();
  const int  key    = slots ? std::min(area.w/NumberSlots::count,int(float(cell)*0.8f)) : 0;
  if(slots)
    area.h -= key+int(8*scale);
  gridRows = std::max(1,(area.h-detailH-int(8*scale))/cell);

  const auto   grid  = cells();
  const size_t count = grid.size();
  itemSel = count==0 ? 0 : std::min(itemSel,count-1);
  const int row = int(itemSel)/columns;
  if(row<itemScroll)
    itemScroll = row;
  if(row>=itemScroll+gridRows)
    itemScroll = row-gridRows+1;
  itemScroll = std::max(0,itemScroll);

  const int gx = area.x+(area.w-columns*cell)/2;
  size_t id = std::min(count,size_t(itemScroll*columns));
  for(int y=0; y<gridRows; ++y) {
    for(int x=0; x<columns; ++x) {
      const Rect r(gx+x*cell,area.y+y*cell,cell,cell);
      if(!front && slot!=nullptr) {
        p.setBrush(*slot);
        p.drawRect(r.x,r.y,r.w,r.h, 0,0,slot->w(),slot->h());
        }
      if(id>=count)
        continue;
      const auto& it = grid[id].it;
      if(!front) {
        if(id==itemSel && selT!=nullptr) {
          p.setBrush(*selT);
          p.drawRect(r.x,r.y,r.w,r.h, 0,0,selT->w(),selT->h());
          }
        if(it.isEquipped() && selU!=nullptr) {
          p.setBrush(*selU);
          p.drawRect(r.x,r.y,r.w,r.h, 0,0,selU->w(),selU->h());
          }
        if(auto w = wanted.find(uint32_t(it->clsId())); w!=wanted.end()) {
          // gold: the scripts of a marked quest ask for it; blue: only its name stands in the journal
          const Color c = w->second.guessed ? Color(0.45f,0.65f,0.95f,1.f) : Color(1.f,0.80f,0.25f,1.f);
          const int   t = std::max(2,int(2*scale));
          p.setBrush(Color(c.r(),c.g(),c.b(),0.22f));
          p.drawRect(r.x,r.y,r.w,r.h);
          p.setBrush(c);
          p.drawRect(r.x,r.y,r.w,t);
          p.drawRect(r.x,r.y+r.h-t,r.w,t);
          p.drawRect(r.x,r.y,t,r.h);
          p.drawRect(r.x+r.w-t,r.y,t,r.h);
          }
        renderer.drawItem(r.x,r.y,r.w,r.h,*it);
        hits.push_back({r,T_Inventory,Hit::Cell,int(id)});
        }
      else {
        if(grid[id].count>1) {
          string_frm n(int(grid[id].count));
          fnt.drawText(p,r.x+r.w-fnt.textSize(n).w-int(4*scale),r.y+r.h-int(4*scale),n);
          }
        if(auto w = wanted.find(uint32_t(it->clsId())); w!=wanted.end()) {
          auto&      small = Resources::font(scale*0.9f);
          const auto badge = w->second.guessed ? std::string("?") : std::string(string_frm(int(player->itemCount(it->clsId())),"/",w->second.count));
          const auto tint  = small.tinted(color(w->second.guessed ? Style::Guess : Style::Head));
          tint.drawText(p,r.x+r.w-small.textSize(badge).w-int(4*scale),r.y+small.pixelSize()+int(2*scale),badge);
          }
        if(it.slot()!=Item::NSLOT) {
          auto red = Resources::font(Resources::FontType::Red,scale);
          string_frm n(int(it.slot()));
          red.drawText(p,r.x+int(4*scale),r.y+r.h/2,n);
          }
        }
      ++id;
      }
    }
  if(front)
    paintCellMenu(p);
  int dy = area.y+gridRows*cell+int(8*scale);
  if(slots) {
    for(int i=0; i<NumberSlots::count; ++i)
      paintSlotCell(p,*player,i,Rect(area.x+(area.w-key*NumberSlots::count)/2+i*key,dy,key,key),front);
    dy += key+int(8*scale);
    }
  if(front)
    return;
  dy += int(4*scale);
  paintDetail(p,T_Inventory,Rect(area.x,dy,area.w,a.y+a.h-dy),detailRows(T_Inventory));
  }

// over the cell: the bar of a held left button, or the number of pieces to put down
void OverviewMenu::paintCellMenu(Painter& p) {
  if(hold.cls!=size_t(-1)) {
    const Rect& c = hold.rect;
    const int   h = std::max(6,int(9*scale));
    const Rect  r(c.x+2,c.y+c.h-h-2,c.w-4,h);
    const float v = std::min(1.f,float(Application::tickCount()-hold.since)/float(holdTime));
    if(barB!=nullptr) {
      p.setBrush(*barB);
      p.drawRect(r.x,r.y,r.w,r.h, 0,0,barB->w(),barB->h());
      } else {
      p.setBrush(Color(0.f,0.f,0.f,0.8f));
      p.drawRect(r.x,r.y,r.w,r.h);
      }
    const int in = std::max(1,h/5);
    const int w  = int(float(r.w-2*in)*v);
    if(barF!=nullptr) {
      p.setBrush(*barF);
      p.drawRect(r.x+in,r.y+in,w,r.h-2*in, 0,0,int(float(barF->w())*v),barF->h());
      } else {
      p.setBrush(Color(0.94f,0.77f,0.45f,1.f));
      p.drawRect(r.x+in,r.y+in,w,r.h-2*in);
      }
    }
  if(putDown.cls!=size_t(-1) && putDown.most>1) {
    auto&      fnt = Resources::font(scale);
    string_frm n(int(putDown.count)," / ",int(putDown.most));
    const int  w = std::max(putDown.rect.w,fnt.textSize(n).w+int(8*scale));
    const Rect r(putDown.rect.x+(putDown.rect.w-w)/2,putDown.rect.y+putDown.rect.h-fnt.pixelSize()-int(8*scale),
                 w,fnt.pixelSize()+int(8*scale));
    p.setBrush(Color(0.f,0.f,0.f,0.9f));
    p.drawRect(r.x,r.y,r.w,r.h);
    p.setBrush(Color(0.94f,0.77f,0.45f,0.95f));
    p.drawRect(r.x,r.y,r.w,std::max(1,int(scale)));
    p.drawRect(r.x,r.y+r.h-std::max(1,int(scale)),r.w,std::max(1,int(scale)));
    fnt.tinted(color(Style::Head)).drawText(p,r.x+(r.w-fnt.textSize(n).w)/2,r.y+fnt.pixelSize()+int(2*scale),n);
    }
  }

void OverviewMenu::paint(Painter& p, bool front) {
  scale = Gothic::interfaceScale(this);
  auto& fnt   = Resources::font(scale);
  auto& title = Resources::font("font_old_20_white.tga",Resources::FontType::Normal,scale);

  const int margin = int(10*scale);
  const int left   = std::max(margin,margins().left);
  const int right  = w()-std::max(margin,margins().right);
  const int top    = std::max(margin,margins().top);
  const int bars   = barsHeight ? barsHeight()+int(4*scale) : 0;
  const int bottom = h()-std::max(margin,margins().bottom)-bars;
  const int width  = right-left;

  const int count = std::clamp(width/std::max(1,fnt.pixelSize()*19),1,int(T_Count));
  first = std::clamp(first,std::max(0,int(focus)-count+1),std::min(int(focus),int(T_Count)-count));

  const int headH = title.pixelSize()+int(12*scale);
  const int helpH = Resources::font(scale*0.9f).pixelSize()+int(8*scale);

  if(!front) {
    hits.clear();
    dollShown = false;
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
      // beside the values if there is room, else above them
      const bool side = area.w>=fnt.pixelSize()*30;
      const Rect stage = side ? Rect(area.x,area.y,area.w*2/5,area.h) : Rect(area.x,area.y,area.w,area.h*9/20);
      p.setBrush(Color(0.f,0.f,0.f,0.35f));
      p.drawRect(stage.x,stage.y,stage.w,stage.h);
      renderer.drawDoll(stage.x,stage.y,stage.w,stage.h,*player,dollAngle,paused);
      dollShown = true;
      hits.push_back({stage,tab,Hit::Doll,0});
      const int gap = int(10*scale);
      paintList(p,tab,side ? Rect(stage.x+stage.w+gap,area.y,area.w-stage.w-gap,area.h)
                           : Rect(area.x,stage.y+stage.h+gap,area.w,area.h-stage.h-gap));
      continue;
      }
    std::vector<std::string> names;
    if(tab==T_Quests) {
      for(auto n:questTabs)
        names.emplace_back(UiText::tr(n));
      paintChips(p,tab,area,names,questTab);
      paintChips(p,tab,area,{std::string(UiText::tr("Newest first")),std::string(UiText::tr("Oldest first"))},
                 oldestFirst() ? 1 : 0,Hit::Order);
      }
    else {
      for(auto n:craftTabs)
        names.emplace_back(UiText::tr(n));
      paintChips(p,tab,area,names,craftTab);
      }
    int listH = area.h*11/20;
    if(tab==T_Quests) {
      // a short list leaves its room to the entries
      int need = 0;
      for(auto& r:lists[tab].rows)
        need += rowHeight(r,area.w);
      listH = std::min(need,area.h*2/5);
      }
    paintList(p,tab,Rect(area.x,area.y,area.w,listH));
    paintDetail(p,tab,Rect(area.x,area.y+listH+int(8*scale),area.w,area.h-listH-int(8*scale)),detailRows(tab));
    }

  if(!front && paintBars)
    paintBars(p,*player,usePreview());

  if(!front) {
    auto&      small = Resources::font(scale*0.9f);
    auto       hint  = UiText::tr("Left/Right: panel   Q/E: filter or turn   Up/Down: select   Enter: use or mark   PgUp/PgDn: read   Esc: close");
    if(focus==T_Quests)
      hint = UiText::tr("Left/Right: panel   Q/E: filter   R: order   Up/Down: quest   Enter: mark   PgUp/PgDn, Home/End: read   Esc: close");
    if(focus==T_Inventory)
      hint = UiText::tr("Hold: eat or drink   Click twice: put on   Right: take off or put down (wheel: how many)   X: split   Del: put down   Esc: close");
    if(!notice.empty())
      small.tinted(color(Style::Bad)).drawText(p,left,bottom-int(2*scale),notice);
    else
      small.tinted(color(Style::Dim)).drawText(p,left,bottom-int(2*scale),hint);
    }
  }

void OverviewMenu::paintEvent(PaintEvent& e) {
  renderer.reset();
  if(!active || player==nullptr) {
    if(barPlayer!=nullptr) {
      Painter p(e);
      paintSlotBar(p,false);
      }
    return;
    }
  Painter p(e);
  paint(p,false);
  }

void OverviewMenu::paintNumOverlay(PaintEvent& e) {
  if(!active || player==nullptr) {
    if(barPlayer!=nullptr) {
      Painter p(e);
      paintSlotBar(p,true);
      }
    return;
    }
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
      lists[T_Inventory].resetDetail();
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
  hold    = Press();
  putDown = Press();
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
    l.sel = size_t(at);
    l.resetDetail();
    Feedback::play(Feedback::Effect::Navigate);
    }
  }

void OverviewMenu::move(int dx, int dy) {
  if(focus==T_Inventory) {
    const int count = int(cells().size());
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
      lists[T_Inventory].resetDetail();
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

auto OverviewMenu::usePreview() -> const std::array<int,4>* {
  if(focus!=T_Inventory)
    return nullptr;
  const auto grid = cells();
  if(itemSel>=grid.size() || !Inventory::isConsumable(*grid[itemSel].it))
    return nullptr;
  const auto& it = grid[itemSel].it;
  Npc& pl = *player;
  const std::array<int,4> now = {pl.attribute(ATR_HITPOINTS),pl.attribute(ATR_HITPOINTSMAX),
                                 pl.attribute(ATR_MANA),     pl.attribute(ATR_MANAMAX)};
  if(preview.cls!=it->clsId() || preview.now!=now) {
    preview.cls   = it->clsId();
    preview.now   = now;
    auto* item    = pl.getItem(it->clsId());
    preview.known = item!=nullptr && pl.world().script().itemUsePreview(pl,*item,preview.after);
    }
  return preview.known ? &preview.after : nullptr;
  }

// like InventoryMenu: what is put on is put on at once. Food, potions and things to open are used with the screen open (the
// doll of the character view does it while the world stands still); everything else is used with the screen closed
void OverviewMenu::useItem(uint8_t slotHint) {
  const auto grid = cells();
  if(itemSel>=grid.size() || !canUseItems())
    return;
  const auto&  it    = grid[itemSel].it;
  const size_t cls   = it->clsId();
  const bool   equip = isEquipment(*it) || it->isSpellOrRune();
  const bool   on    = it.isEquipped();
  Feedback::play(Feedback::Effect::Confirm);
  Npc& pl = *player;
  const bool consumable = !equip && Inventory::isConsumable(*it);
  const bool opened = !equip && !consumable && Inventory::isOpenable(*it) && pl.world().script().itemUseStaysHere(*it);
  if((consumable || opened) && paused) {
    const std::string scheme   = std::string(it->handle().scheme_name);
    const std::string visual   = it->handle().visual;
    const int32_t     material = it->handle().material;
    if(pl.consumeItem(cls)) {
      renderer.dollUse(pl,scheme,visual,material);
      refresh();
      return;
      }
    }
  if(pl.weaponState()!=WeaponState::NoWeapon) {
    pl.stopAnim("");
    pl.closeWeapon(false);
    }
  // a thing to open that could not be opened here goes the old way
  if(!equip && !consumable && !(opened && !paused))
    close();
  if(on && slotHint==Item::NSLOT)
    pl.unequipItem(cls); else
    pl.useItem(cls,slotHint,false);
  if(active)
    refresh();
  }

void OverviewMenu::say(std::string_view text) {
  notice      = std::string(UiText::tr(text));
  noticeUntil = Application::tickCount()+2500;
  update();
  }

void OverviewMenu::takeOff(size_t cell) {
  const auto grid = cells();
  if(cell>=grid.size() || !grid[cell].it.isEquipped())
    return;
  if(!canUseItems()) {
    say("Not possible right now");
    return;
    }
  const Item&  item = *grid[cell].it;
  const size_t cls  = item.clsId();
  Npc& pl = *player;
  if(pl.weaponState()!=WeaponState::NoWeapon) {
    pl.stopAnim("");
    pl.closeWeapon(false);
    }
  Feedback::play(Feedback::Effect::Confirm);
  pl.unequipItem(cls);
  refresh();
  }

// one item of the game at the feet of the hero, as the inventory of the game does it; quest items stay with him
void OverviewMenu::dropItems(size_t cell, size_t count) {
  const auto grid = cells();
  if(cell>=grid.size() || grid[cell].it.isEquipped() || count==0)
    return;
  const Item& item = *grid[cell].it;
  if(item.isMission()) {
    say("A quest item: it stays with you");
    return;
    }
  if(!canUseItems()) {
    say("Not possible right now");
    return;
    }
  const size_t cls = item.clsId();
  Npc& pl = *player;
  if(pl.weaponState()!=WeaponState::NoWeapon) {
    pl.stopAnim("");
    pl.closeWeapon(false);
    }
  const size_t before = pl.itemCount(cls);
  actCls  = cls;
  actPart = grid[cell].part;
  pl.dropItem(cls,std::min(count,grid[cell].count));
  if(pl.itemCount(cls)==before)
    say("Not possible right now"); else
    Feedback::play(Feedback::Effect::Confirm);
  refresh();
  actCls = size_t(-1);
  }

// a stack in two halves, or all its parts together again
void OverviewMenu::toggleSplit(size_t cell) {
  const auto grid = cells();
  if(cell>=grid.size() || grid[cell].it.isEquipped())
    return;
  const size_t cls = grid[cell].it->clsId();
  if(splits.erase(cls)==0) {
    const size_t n = grid[cell].count;
    if(n<2)
      return;
    splits[cls] = {n-n/2,n/2};
    }
  // stay on the first cell of the stack
  const auto next = cells();
  for(size_t i=0; i<next.size(); ++i)
    if(next[i].it->clsId()==cls && !next[i].it.isEquipped()) {
      itemSel = i;
      break;
      }
  Feedback::play(Feedback::Effect::Confirm);
  refresh();
  }

void OverviewMenu::activate() {
  if(focus==T_Inventory)
    useItem(Item::NSLOT);
  else if(focus==T_Quests)
    toggleMark();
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
  if(focus==T_Inventory && e.key==KeyEvent::K_Delete) {
    const auto grid = cells();
    if(itemSel<grid.size()) {
      if(grid[itemSel].it.isEquipped())
        takeOff(itemSel); else
        dropItems(itemSel,(e.modifier & Event::M_Shift) ? grid[itemSel].count : 1);
      }
    }
  else if(focus==T_Inventory && e.key==KeyEvent::K_X)
    toggleSplit(itemSel);
  else if(e.key==KeyEvent::K_Tab)
    setFocus(Tab((int(focus)+((e.modifier & Event::M_Shift) ? int(T_Count)-1 : 1))%int(T_Count)));
  else if(e.key==KeyEvent::K_Q || e.key==KeyEvent::K_E) {
    const int dir = e.key==KeyEvent::K_E ? 1 : -1;
    if(focus==T_Character)
      dollAngle += float(dir*30); else
      setSub(focus,dir);
    }
  else if(e.key==KeyEvent::K_Space)
    activate();
  else if(e.key==KeyEvent::K_PageUp || e.key==KeyEvent::K_PageDown)
    scrollDetail(focus,(e.key==KeyEvent::K_PageDown ? 1 : -1)*lists[focus].detailPage);
  else if(e.key==KeyEvent::K_Home || e.key==KeyEvent::K_End)
    scrollDetail(focus,(e.key==KeyEvent::K_End ? 1 : -1)*lists[focus].detailMost);
  else if(e.key==KeyEvent::K_R && focus==T_Quests)
    setOrder(!oldestFirst());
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
  else if(focus==T_Inventory && NumberSlots::enabled() && NumberSlots::slotOf(e.key)>=0) {
    const auto grid = cells();
    if(itemSel<grid.size()) {
      NumberSlots::toggle(*player,NumberSlots::slotOf(e.key),*grid[itemSel].it);
      lists[T_Inventory].resetDetail();
      Feedback::play(Feedback::Effect::Confirm);
      }
    }
  else if(focus==T_Inventory && ((KeyEvent::K_3<=e.key && e.key<=KeyEvent::K_9) || e.key==KeyEvent::K_0)) {
    const auto grid = cells();
    if(itemSel<grid.size() && grid[itemSel].it->isSpellOrRune())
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
  if(e.button==MouseEvent::ButtonRight || e.button==MouseEvent::ButtonMid) {
    hold = Press();
    const Hit* at = nullptr;
    for(size_t i=hits.size(); i>0 && at==nullptr; --i)
      if(hits[i-1].rect.contains(e.pos()))
        at = &hits[i-1];
    if(at!=nullptr && at->tab==T_Inventory && at->kind==Hit::Cell) {
      const size_t cell = size_t(at->id);
      const Rect   rect = at->rect;
      const auto   grid = cells();
      setFocus(T_Inventory);
      if(cell<grid.size()) {
        itemSel = cell;
        lists[T_Inventory].resetDetail();
        if(e.button==MouseEvent::ButtonMid)
          toggleSplit(cell);
        else if(grid[cell].it.isEquipped())
          takeOff(cell);
        else {
          // put down when the button is let go; the wheel says how many
          putDown = {size_t(grid[cell].it->clsId()),cell,1,grid[cell].count,0,rect};
          }
        }
      }
    else if(e.button==MouseEvent::ButtonRight && (at==nullptr || at->tab!=T_Inventory)) {
      close();
      }
    update();
    return;
    }
  if(e.button!=MouseEvent::ButtonLeft)
    return;
  putDown = Press();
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
      case Hit::Order:
        setOrder(h.id!=0);
        break;
      case Hit::Bar:
        barTab  = h.tab;
        barRect = h.rect;
        dragBar(e.pos().y);
        break;
      case Hit::Row:
        if(h.tab!=T_Character && size_t(h.id)<lists[h.tab].rows.size() && lists[h.tab].rows[size_t(h.id)].id>=0) {
          if(lists[h.tab].sel!=size_t(h.id))
            lists[h.tab].resetDetail();
          lists[h.tab].sel = size_t(h.id);
          }
        break;
      case Hit::Mark:
        lists[h.tab].sel = size_t(h.id);
        toggleMark();
        break;
      case Hit::Doll:
        dragX = e.pos().x;
        break;
      case Hit::Cell: {
        // food and potions are taken by holding the button, the rest is put on by a second click
        const bool again = itemSel==size_t(h.id);
        const auto grid  = cells();
        itemSel = size_t(h.id);
        lists[T_Inventory].resetDetail();
        if(size_t(h.id)>=grid.size())
          break;
        const Item& item = *grid[size_t(h.id)].it;
        if(Inventory::isConsumable(item) && !isEquipment(item) && !item.isSpellOrRune()) {
          hold = {size_t(item.clsId()),size_t(h.id),1,1,Application::tickCount(),h.rect};
          Feedback::play(Feedback::Effect::Navigate);
          }
        else if(again) {
          useItem(Item::NSLOT);
          }
        break;
        }
      default:
        break;
      }
    break;
    }
  update();
  }

void OverviewMenu::mouseDragEvent(MouseEvent& e) {
  if(!active)
    return;
  // moved off the cell: let go of it
  if(hold.cls!=size_t(-1) && !hold.rect.contains(e.pos())) {
    hold = Press();
    update();
    }
  dragBar(e.pos().y);
  if(dragX<0)
    return;
  dollAngle += float(e.pos().x-dragX)*0.5f;
  dragX      = e.pos().x;
  update();
  }

void OverviewMenu::mouseUpEvent(MouseEvent& e) {
  dragX  = -1;
  barTab = T_Count;
  if(e.button==MouseEvent::ButtonLeft)
    hold = Press();
  if(e.button==MouseEvent::ButtonRight && putDown.cls!=size_t(-1)) {
    const Press p = putDown;
    putDown = Press();
    const auto grid = cells();
    if(active && p.rect.contains(e.pos()) && p.cell<grid.size() && grid[p.cell].it->clsId()==p.cls)
      dropItems(p.cell,p.count);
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
  if(putDown.cls!=size_t(-1)) {
    putDown.count = size_t(std::clamp(int(putDown.count)+steps,1,int(putDown.most)));
    update();
    return;
    }
  hold = Press();
  for(size_t i=hits.size(); i>0; --i) {
    const Hit h = hits[i-1];
    if(!h.rect.contains(e.pos()) || h.kind==Hit::Chip || h.kind==Hit::Order || h.kind==Hit::Title)
      continue;
    auto& l = lists[h.tab];
    if(h.kind==Hit::Detail || h.kind==Hit::Bar)
      scrollDetail(h.tab,-steps*3*std::max(1,Resources::font(scale).pixelSize()));
    else if(h.tab==T_Inventory) {
      for(int r=0; r<std::abs(steps); ++r) {
        const int next = int(itemSel)+(steps>0 ? -columns : columns);
        if(next>=0 && next<int(cells().size()))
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
