#include "game/inventory.h"
#include "game/property.h"
#include <Tempest/Point>
#include <Tempest/Rect>
#include "world/objects/interactive.h"
#include "patchhud.h"

#include <Tempest/TextCodec>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>

#include "game/questlog.h"
#include "utils/dbgpainter.h"
#include "utils/gthfont.h"
#include "utils/string_frm.h"
#include "utils/uitext.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "commandline.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static int stats(std::string_view name) {
  return Gothic::settingsGetI("SAIS",name);
  }

// SAIS keeps the deaths per mod: <name of the mod's ini>_HeroDiedCount
static std::string deathsKey() {
  auto name = TextCodec::toUtf8(std::u16string(CommandLine::inst().modPath()));
  if(const auto dir = name.find_last_of("/\\"); dir!=std::string::npos)
    name.erase(0,dir+1);
  if(const auto ext = name.rfind('.'); ext!=std::string::npos)
    name.resize(ext);
  if(name.empty())
    name = "GOTHIC2";
  for(auto& c:name)
    c = char(std::toupper(uint8_t(c)));
  return name+"_HeroDiedCount";
  }

static std::string twoDigits(uint64_t v) {
  return std::string(string_frm(v<10 ? "0" : "",v));
  }

static std::string clockText(World& world) {
  std::string ret;
  if(stats("ShowClock")!=0) {
    const auto time = world.time();
    ret = std::string(UiText::tr("Day ")) + std::to_string(time.day()+1) + " - " +
          twoDigits(uint64_t(time.hour())) + ":" + twoDigits(uint64_t(time.minute()));
    }
  if(stats("ShowPlaytime")!=0) {
    const auto sec = world.tickCount()/1000;
    ret += (ret.empty() ? "" : " ") + std::string(UiText::tr("Playtime - ")) +
           twoDigits(sec/3600) + ":" + twoDigits(sec/60%60) + ":" + twoDigits(sec%60);
    }
  return ret;
  }

static std::string activeQuest(const QuestLog& log) {
  // the journal lists the last one first
  for(size_t i=log.questCount(); i>0; --i) {
    auto& q = log.quest(i-1);
    if(q.section==QuestLog::Mission && q.status==QuestLog::Status::Running)
      return q.name;
    }
  return "";
  }

void PatchHud::addAmmo(World& world, const Npc& pl) {
  const int show = stats("ShowAmmo"), type = stats("ShowAmmoType");
  if(show==0)
    return;
  const bool g1 = Gothic::inst().version().game==1;
  auto       ws = pl.weaponState();
  auto add = [&](const char* icon, std::string_view cls, bool inHand) {
    if(!inHand && show!=2)
      return;
    const size_t id  = world.script().findSymbolIndex(cls);
    auto*        itm = id==size_t(-1) ? nullptr : const_cast<Inventory&>(pl.inventory()).getItem(id);
    if(itm!=nullptr && itm->count()>0)
      rows.push_back({icon,std::string(itm->displayName())+": ",std::to_string(itm->count())});
    };
  if(type!=1)
    add("SAIS_ARROW.TGA",g1 ? "ITAMARROW" : "ITRW_ARROW",ws==WeaponState::Bow);
  if(type!=0)
    add("SAIS_BOLT.TGA", g1 ? "ITAMBOLT"  : "ITRW_BOLT", ws==WeaponState::CBow);
  }

void PatchHud::addMagic(Npc& pl) {
  const int  show = stats("ShowMagic");
  const bool mage = pl.weaponState()==WeaponState::Mage;
  if(show==0 || (show==1 && !mage))
    return;
  const auto  slot = pl.inventory().currentSpellSlot();
  const auto* itm  = mage && slot!=Item::NSLOT ? pl.inventory().currentSpell(uint8_t(slot-3)) : nullptr;
  if(itm!=nullptr) {
    lastSpell = itm->description();
    std::string text = lastSpell;
    if(itm->isMulti()) {
      text      += string_frm(": ",int(itm->count()));
      lastSpell += ": 0";
      }
    rows.push_back({"SAIS_MAGIC.TGA","",text});
    }
  else if(!lastSpell.empty()) {
    rows.push_back({"SAIS_MAGIC.TGA","",lastSpell});
    }
  }

// "Show Always Important Stats" (SAIS), a Ninja patch: rows of icon and value at the top left, or lines of text only
void PatchHud::paintStats(Painter& p, World& world, Npc& pl, bool inventory, const View& view) {
  const bool icons = stats("ShowSprite")!=0;
  // the patch means "show with the inventory" by HideWithInv, and has it for the plain text only
  if(inventory && (icons || stats("HideWithInv")==0))
    return;

  rows.clear();
  if(auto text = clockText(world); !text.empty())
    rows.push_back({"SAIS_CLOCK.TGA","",text});
  if(stats("ShowQuest")!=0 && Gothic::settingsGetI("PATCHES","orderedLog")!=0)
    rows.push_back({"SAIS_QUEST.TGA","Quest: ",activeQuest(world.script().questLog())});
  if(stats("ShowDeathCounter")!=0)
    rows.push_back({"SAIS_DEATH.TGA","Death Counter: ",
                    std::to_string(Gothic::settingsGetI("SAIS_DEATHCOUNTERS",deathsKey()))});
  if(stats("ShowLVL")!=0)
    rows.push_back({"SAIS_LVL.TGA","Level: ",std::to_string(pl.level())});
  if(stats("ShowLP")!=0)
    rows.push_back({"SAIS_LP.TGA","Learning Pts.: ",std::to_string(pl.learningPoints())});
  if(stats("ShowXP")!=0)
    rows.push_back({"SAIS_XP.TGA","XP to next Level: ",std::to_string(pl.experienceNext()-pl.experience())});
  if(const size_t gold = pl.inventory().goldCount(); stats("ShowCurrency")!=0 && gold>0)
    rows.push_back({"SAIS_GOLD.TGA",std::string(world.script().currencyName())+": ",std::to_string(gold)});
  addAmmo (world,pl);
  addMagic(pl);

  static const char* fonts[] = {"FONT_OLD_10_WHITE.TGA","FONT_OLD_22.TGA","FONT_OLD_20_WHITE.TGA"};
  const auto  font  = fonts[std::clamp(stats("FontType"),0,2)];
  auto&       fnt   = Resources::font(font,Resources::FontType::Normal,view.scale);
  const int   size  = int(32*view.scale);
  const int   step  = icons ? int(float(stats("SpriteLineSpace"))*view.scale) : fnt.pixelSize();
  const int   x     = view.left + int((icons ? 15 : 10)*view.scale);
  int         y     = view.top  + int((icons ?  5 : 10)*view.scale);
  for(auto& r:rows) {
    if(icons) {
      if(auto* tex = Resources::loadTexture(r.icon)) {
        p.setBrush(Brush(*tex,Painter::Alpha));
        p.drawRect(x,y,size,size, 0,0,tex->w(),tex->h());
        }
      fnt.drawText(p, x+size+int(8*view.scale), y+(size+fnt.pixelSize())/2, r.text);
      } else {
      fnt.drawText(p, x, y+fnt.pixelSize(), std::string(UiText::tr(r.label))+r.text);
      }
    y += step;
    }
  }

void PatchHud::countDeaths(const Npc* pl) {
  const bool dead = pl!=nullptr && pl->isDead();
  if(dead && !heroDead && Gothic::settingsGetI("PATCHES","stats")!=0) {
    const auto key = deathsKey();
    Gothic::settingsSetI("SAIS_DEATHCOUNTERS",key,Gothic::settingsGetI("SAIS_DEATHCOUNTERS",key)+1);
    Gothic::flushSettings();
    }
  heroDead = dead;
  }

bool PatchHud::resetDeaths() {
  if(Gothic::settingsGetI("PATCHES","stats")==0 || stats("ShowDeathCounter")==0)
    return false;
  Gothic::settingsSetI("SAIS_DEATHCOUNTERS",deathsKey(),0);
  Gothic::flushSettings();
  return true;
  }

std::string PatchHud::healthText(const Npc& npc) {
  return std::string(string_frm("HP: ",npc.attribute(ATR_HITPOINTS),"/",npc.attribute(ATR_HITPOINTSMAX)));
  }

std::string PatchHud::manaText(const Npc& npc) {
  return std::string(string_frm("MP: ",npc.attribute(ATR_MANA),"/",npc.attribute(ATR_MANAMAX)));
  }

std::string PatchHud::focusText(World& world, Npc& npc) {
  std::string ret;
  if(stats("ShowHpEnemy")!=0)
    ret = healthText(npc);
  if(stats("ShowNpcPickPocket")!=0) {
    auto* sym = world.script().getVm().find_symbol_by_name("AIV_PLAYERHASPICKEDMYPOCKET");
    const int id = sym!=nullptr && sym->type()==zenkit::DaedalusDataType::INT ? sym->get_int() : -1;
    if(id>=0 && size_t(id)<std::size(npc.handle().aivar) && npc.handle().aivar[id]!=0)
      ret += (ret.empty() ? "" : "  ") + std::string(UiText::tr("Already robbed"));
    }
  return ret;
  }

// Color of the item's category; false if the category is switched off in the ini
static bool locatorColor(uint32_t mainFlag, Color& color) {
  struct Category {
    uint32_t         mask;
    std::string_view key;
    uint32_t         rgb;
    };
  static const Category categories[] = {
    {ITM_CAT_NF|ITM_CAT_FF|ITM_CAT_MUN,"combat",0xFF3030},
    {ITM_CAT_ARMOR,                    "armor", 0xFF8030},
    {ITM_CAT_RUNE,                     "rune",  0x8080FF},
    {ITM_CAT_MAGIC,                    "magic", 0xFFD020},
    {ITM_CAT_FOOD,                     "food",  0x40E040},
    {ITM_CAT_POTION,                   "potion",0x00CCFF},
    {ITM_CAT_DOCS,                     "docs",  0xFFFF99},
    };
  static const Category other = {0,"other",0xD0D0D0};

  const Category* cat = &other;
  for(auto& i:categories)
    if((mainFlag & i.mask)!=0) {
      cat = &i;
      break;
      }

  const auto sec = Gothic::settingsGetI("ITEMLOCATOR","useItemMapColors")!=0 && Gothic::settingsHas("ITEMMAP",cat->key)
                   ? "ITEMMAP" : "ITEMLOCATOR";
  const auto txt = Gothic::settingsGetS(sec,cat->key);
  if(txt=="0" || txt=="FALSE")
    return false;
  uint32_t rgb = cat->rgb, val = 0;
  if(txt.size()==7 && std::from_chars(txt.data()+1,txt.data()+7,val,16).ptr==txt.data()+7)
    rgb = val;
  color = Color(float((rgb>>16)&0xFF)/255.f, float((rgb>>8)&0xFF)/255.f, float(rgb&0xFF)/255.f, 1.f);
  return true;
  }

namespace {
struct Marker {
  float       dist  = 0;
  Vec3        at;                 // the middle of it
  Matrix4x4   tr;                 // where its box stands, for the frame
  const Vec3* box   = nullptr;
  std::string name;
  Color       color;
  bool        owned = false;
  bool        loot  = false;      // a body or a chest
  };
}

// "Item Locator", a Ninja patch with the item colors of ItemMap by mud-freak (szapp): marks the items nearby
void PatchHud::paintItemLocator(Painter& p, World& world, const Npc& pl, const Matrix4x4& vp, const View& view) {
  static const auto nofocus = 1 << 23; // ITEM_NFOCUS: in use by an npc
  enum Style { Dot, Named, Frame, Ring };

  const float radius   = std::max(1.f,Gothic::settingsGetF("PATCHES","locatorRange"))*100.f;
  const int   style    = Gothic::settingsGetI("PATCHES","locatorStyle");
  const float size     = std::clamp(Gothic::settingsGetF("PATCHES","locatorSize"),25.f,400.f)/100.f;
  const float alpha    = std::clamp(Gothic::settingsGetF("PATCHES","locatorOpacity"),10.f,100.f)/100.f;
  const bool  byOwner  = Gothic::settingsGetI("PATCHES","locatorColors")!=0;
  const float base     = std::max(view.scale,float(view.h)/900.f);
  const int   half     = std::max(3,int(8.f*base*size));
  const int   line     = std::max(2,half/4);

  static const Color freeColor (0.3f,1.f, 0.3f);
  static const Color ownedColor(1.f, 0.15f,0.15f);
  static const Color questColor(1.f, 0.8f, 0.f);

  std::vector<Marker> marks;
  world.detectItem(pl.position(),radius,[&](Item& it) {
    Color kind;
    if((it.itemFlag() & nofocus)!=0 || !locatorColor(uint32_t(it.mainFlag()),kind))
      return;
    Marker m;
    m.at    = it.midPosition();
    m.tr    = it.transform();
    m.box   = it.bBox();
    m.owned = Property::isOwned(pl,it);
    m.name  = it.displayName();
    if(it.count()>1)
      m.name += " (" + std::to_string(it.count()) + ")";
    m.color = !byOwner ? kind : m.owned ? ownedColor : it.isMission() ? questColor : freeColor;
    marks.push_back(std::move(m));
    });

  if(Gothic::settingsGetI("PATCHES","itemLocatorLoot")!=0) {
    // bodies and chests, white and brown by kind
    world.detectNpc(pl.position(),radius,[&](Npc& npc) {
      if(!npc.isDead() || !npc.inventory().iterator(Inventory::T_Ransack).isValid() || world.script().dmaIsUnlootable(npc))
        return;
      Marker m;
      m.at    = npc.position()+Vec3(0,40,0);
      m.name  = npc.displayName();
      m.color = byOwner ? freeColor : Color(1.f,1.f,1.f);
      m.loot  = true;
      marks.push_back(std::move(m));
      });
    world.detectMob(pl.position(),radius,[&](Interactive& mob) {
      if(!mob.isContainer() || !mob.inventory().iterator(Inventory::T_Ransack).isValid())
        return;
      Marker m;
      m.at    = mob.position()+Vec3(0,50,0);
      m.name  = mob.displayName();
      m.owned = Property::isOwned(pl,mob);
      m.color = byOwner ? (m.owned ? ownedColor : freeColor) : Color(0.8f,0.5f,0.1f);
      m.loot  = true;
      marks.push_back(std::move(m));
      });
    }

  for(auto& m:marks)
    m.dist = (m.at-pl.position()).quadLength();
  std::sort(marks.begin(),marks.end(),[](const Marker& a, const Marker& b) { return a.dist<b.dist; });

  auto toScreen = [&](Vec3 v, Point& out) {
    float w = 1;
    vp.project(v.x,v.y,v.z,w);
    if(w<0.001f)
      return false;
    out.x = int((v.x/w+1.f)*0.5f*float(view.w));
    out.y = int((v.y/w+1.f)*0.5f*float(view.h));
    return true;
    };
  auto fill = [&](const Color& c, int x, int y, int w, int h) {
    p.setBrush(Brush(c,Painter::Alpha));
    p.drawRect(x,y,w,h);
    };
  const Color shade(0.f,0.f,0.f,0.75f*alpha);
  // a square on its corner for what is free, standing square for property, bigger for a body or a chest
  auto dot = [&](const Point& at, const Color& color, bool owned, int h) {
    p.pushState();
    p.translate(at.x,at.y);
    if(!owned)
      p.rotate(45.f);
    const int o = h+std::max(2,h/4);
    fill(shade,-o,-o,2*o,2*o);
    fill(color,-h,-h,2*h,2*h);
    p.popState();
    };

  auto& fnt = Resources::font(base*std::sqrt(size));
  std::vector<Rect> taken;
  // the farthest first, so what is near lies on top
  for(auto i=marks.rbegin(); i!=marks.rend(); ++i) {
    auto& m     = *i;
    Color color = Color(m.color.r(),m.color.g(),m.color.b(),alpha);
    const int h = m.loot ? half*3/2 : half;
    Point at;
    if(!toScreen(m.at,at))
      continue;
    if(at.x<0 || at.y<0 || at.x>=view.w || at.y>=view.h)
      continue;
    if(style==Ring) {
      DbgPainter dbg(p,vp,view.w,view.h);
      dbg.setPen(Pen(color,Painter::Alpha,std::max(1.f,view.scale)));
      const float r = Gothic::settingsGetF("ITEMLOCATOR","sphereSize")*size*(m.loot ? 2.f : 1.f);
      static const int segments = 24;
      for(int s=0; s<segments; ++s) {
        const float a0 = float(2*M_PI)*float(s)/float(segments), a1 = float(2*M_PI)*float(s+1)/float(segments);
        const float c0 = std::cos(a0)*r, s0 = std::sin(a0)*r;
        const float c1 = std::cos(a1)*r, s1 = std::sin(a1)*r;
        dbg.drawLine(m.at+Vec3(c0,s0,0),m.at+Vec3(c1,s1,0));
        dbg.drawLine(m.at+Vec3(c0,0,s0),m.at+Vec3(c1,0,s1));
        dbg.drawLine(m.at+Vec3(0,c0,s0),m.at+Vec3(0,c1,s1));
        }
      }
    else if(style==Frame) {
      // the frame around what it looks like on the screen, no smaller than the point would be
      Point min(at.x-h,at.y-h), max(at.x+h,at.y+h);
      if(m.box!=nullptr) {
        for(int c=0; c<8; ++c) {
          Vec3 v((c&1) ? m.box[1].x : m.box[0].x, (c&2) ? m.box[1].y : m.box[0].y, (c&4) ? m.box[1].z : m.box[0].z);
          m.tr.project(v);
          Point s;
          if(!toScreen(v,s))
            continue;
          min = Point(std::min(min.x,s.x),std::min(min.y,s.y));
          max = Point(std::max(max.x,s.x),std::max(max.y,s.y));
          }
        }
      auto frame = [&](const Color& c, int grow, int t) {
        const int x = min.x-grow, y = min.y-grow, w = max.x-min.x+2*grow, hg = max.y-min.y+2*grow;
        fill(c,x,y,w,t);
        fill(c,x,y+hg-t,w,t);
        fill(c,x,y+t,t,hg-2*t);
        fill(c,x+w-t,y+t,t,hg-2*t);
        };
      frame(shade,line+1,line+2);
      frame(color,line,line);
      if(m.owned)
        dot(at,color,true,std::max(2,h/2));
      }
    else {
      dot(at,color,m.owned,h);
      }
    }

  if(style!=Named)
    return;
  // names, the nearest first: one that finds no free place is left out, its mark stays
  int shown = 0;
  for(auto& m:marks) {
    Point at;
    if(shown>=40 || !toScreen(m.at,at) || at.x<0 || at.y<0 || at.x>=view.w || at.y>=view.h)
      continue;
    std::string name = m.name;
    if(m.owned)
      name += UiText::tr(" (owned)");
    const auto ts = fnt.textSize(name);
    Rect r(at.x-ts.w/2-4, at.y-half*2-ts.h-4, ts.w+8, ts.h+4);
    bool free = false;
    for(int step=0; step<5 && !free; ++step) {
      free = true;
      for(auto& t:taken)
        if(r.x<t.x+t.w && t.x<r.x+r.w && r.y<t.y+t.h && t.y<r.y+r.h) {
          free = false;
          r.y  = t.y-r.h-1;
          break;
          }
      }
    if(!free || r.y<0)
      continue;
    taken.push_back(r);
    ++shown;
    fill(Color(0.f,0.f,0.f,0.55f*alpha),r.x,r.y,r.w,r.h);
    fnt.tinted(Color(m.color.r(),m.color.g(),m.color.b(),alpha)).drawText(p,r.x+4,r.y+r.h-4,name);
    }
  }

// "Compass", a Ninja patch by mud-freak (szapp), graphics by Feuerbarde. The needle points north, up is where the hero looks.
void PatchHud::paintCompass(Painter& p, const Npc& pl, const View& view) {
  auto* back   = Resources::loadTexture("PATCH_COMPASS_BACK.TGA");
  auto* needle = Resources::loadTexture("PATCH_COMPASS_NEEDLE.TGA");
  if(back==nullptr || needle==nullptr)
    return;
  const int size = int(float(Gothic::settingsGetI("COMPASS","pixelSize"))*view.scale);
  const int pad  = int(15*view.scale);

  p.pushState();
  p.translate(view.w-view.right-pad-size/2, view.top+pad+size/2);
  p.setBrush(Brush(*back,Painter::Alpha));
  p.drawRect(-size/2,-size/2,size,size, 0,0,back->w(),back->h());
  // the hero looks along (cos,sin) of his rotation in x and z, north is +z
  const float rot = pl.rotationRad();
  p.rotate(-std::atan2(std::cos(rot),std::sin(rot))*180.f/float(M_PI));
  p.setBrush(Brush(*needle,Painter::Alpha));
  p.drawRect(-size/2,-size/2,size,size, 0,0,needle->w(),needle->h());
  p.popState();
  }
