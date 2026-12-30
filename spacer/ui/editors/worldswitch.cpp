// Other worlds of the game or mod opened from within the editor, the lands of the map shown or hidden one by one, and
// the stacked view (docs/welteditor.md, "Welt wechseln, Ebenen, gestapelte Ansicht"). Part of WorldEditor.
#include "worldeditor.h"

#include <Tempest/Application>
#include <Tempest/Log>
#include <Tempest/Painter>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "ui/dialogs/questionbox.h"
#include "objects/worldedit.h"
#include "utils/fileext.h"
#include "assets.h"
#include "editoroutput.h"
#include "resources.h"
#include "restart.h"

using namespace Tempest;

static const int RowHeight  = 18;
static const int PanelWidth = 360;

static std::string upperOf(std::string_view text) {
  std::string ret(text);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

// `worlds`: only what lies in a folder WORLDS, where the levels are; presets of lights and fires are .ZEN files too
static void levelsOf(const zenkit::VfsNode& node, bool inWorlds, bool worlds, std::vector<std::string>& out) {
  for(auto& i:node.children()) {
    if(i.type()==zenkit::VfsNodeType::DIRECTORY)
      levelsOf(i, inWorlds || upperOf(i.name())=="WORLDS", worlds, out);
    else if(FileExt::hasExt(i.name(),"ZEN") && (inWorlds || !worlds))
      out.push_back(upperOf(i.name()));
    }
  }

static bool isEdited(const std::string& zen) {
  // a level or its far lands were saved into the output folder
  std::error_code ec;
  const auto      worlds = EditorOutput::root()/"_work"/"Data"/"Worlds";
  const auto      stem   = zen.substr(0, zen.rfind('.'));
  return std::filesystem::exists(worlds/zen, ec) || std::filesystem::exists(worlds/(stem+".FARLANDS"), ec);
  }

auto WorldEditor::worldsRows() const -> std::vector<WorldsRow> {
  std::vector<WorldsRow> ret;
  auto&                  d   = map.data;
  const auto             own = upperOf(level->name());
  auto add = [&ret](WorldsRow::Kind kind, std::string text, bool checked = false, std::string zen = "", bool canSolo = false) {
    WorldsRow r;
    r.kind    = kind;
    r.text    = std::move(text);
    r.zen     = std::move(zen);
    r.checked = checked;
    r.canSolo = canSolo;
    ret.push_back(std::move(r));
    };
  add(WorldsRow::Title, "WORLDS: a click opens one (G closes this list)");
  for(auto& i:worlds.levels) {
    std::string text = i;
    if(i==own)
      text += "  - open";
    for(auto& n:level->neighbours())
      if(upperOf(n.zen)==i)
        text += "  - neighbour";
    if(isEdited(i))
      text += "  - edited";
    add(WorldsRow::World, text, i==own, i);
    }
  add(WorldsRow::Title, "LAYERS: a click shows or hides, for the eye only");
  add(WorldsRow::Own, "level " + own + " (map)", d.showOwn, "", true);
  for(auto& n:level->neighbours()) {
    const bool hidden = std::find(worlds.hidden.begin(), worlds.hidden.end(), n.zen)!=worlds.hidden.end();
    add(WorldsRow::Neighbour, "neighbour " + n.zen + " (map)", !hidden, n.zen, true);
    }
  add(WorldsRow::Near, "near land of the barrier (map and view)", d.showNear);
  add(WorldsRow::Wall, "wall of the barrier (map)", d.showWall);
  add(WorldsRow::Far, "far lands as drawn (map and view)", d.showFar);
  add(WorldsRow::Sea, "sea and water (map)", d.showSea);
  add(WorldsRow::Ways, "ways and way points (map and view)", d.showWays);
  add(WorldsRow::Stripes, "stripes where two lands lie (map)", d.showStripes);
  add(WorldsRow::All, "show all");
  add(WorldsRow::Stack, "3D view: the lands one above the other (X; V and B set the spacing)", d.stacked);
  return ret;
  }

auto WorldEditor::worldsButton() const -> Rect {
  const int pad  = style().metrics().margin;
  const int size = style().metrics().buttonSize;
  return Rect(w()-2*pad-size-190, pad, 190, std::max(22, size));
  }

auto WorldEditor::worldsPanel(size_t rows) const -> Rect {
  const auto b    = worldsButton();
  const int  most = std::max(4, (h()-b.y-b.h-80)/RowHeight);
  return Rect(b.x+b.w-PanelWidth, b.y+b.h+2, PanelWidth, int(std::min<size_t>(rows, size_t(most)))*RowHeight+8);
  }

void WorldEditor::worldsShow(bool on) {
  worlds.open = on;
  if(on && worlds.levels.empty()) {
    // every level of the game and of the mounted mods, as the mod starter lists them
    levelsOf(Resources::vdfsIndex().root(), false, true, worlds.levels);
    if(worlds.levels.empty())
      levelsOf(Resources::vdfsIndex().root(), false, false, worlds.levels);
    std::sort(worlds.levels.begin(), worlds.levels.end());
    worlds.levels.erase(std::unique(worlds.levels.begin(), worlds.levels.end()), worlds.levels.end());
    std::erase(worlds.levels, "LIGHTPRESETS.ZEN");
    }
  update();
  }

bool WorldEditor::worldsPress(MouseEvent& e) {
  if(e.button!=Event::ButtonLeft)
    return false;
  if(worldsButton().contains(e.pos())) {
    worldsShow(!worlds.open);
    return true;
    }
  if(!worlds.open)
    return false;
  const auto rows  = worldsRows();
  const auto panel = worldsPanel(rows.size());
  if(!panel.contains(e.pos()))
    return false;
  const int    shown = (panel.h-8)/RowHeight;
  worlds.scroll      = std::clamp(worlds.scroll, 0, std::max(0, int(rows.size())-shown));
  const size_t row   = size_t((e.y-panel.y-4)/RowHeight + worlds.scroll);
  if(e.y>=panel.y+4 && row<rows.size()) {
    worlds.cursor = int(row);
    worldsAct(rows[row], rows[row].canSolo && e.x>panel.x+panel.w-48);
    }
  return true;
  }

bool WorldEditor::worldsKey(KeyEvent& e) {
  if(e.key==KeyEvent::K_G) {
    worldsShow(!worlds.open);
    return true;
    }
  if(e.key==KeyEvent::K_X) {
    stackShow(!(map.on && map.data.stacked));
    return true;
    }
  if(map.on && map.data.stacked && (e.key==KeyEvent::K_V || e.key==KeyEvent::K_B)) {
    map.data.spacing = std::clamp(e.key==KeyEvent::K_V ? std::max(map.data.spacing, 4000.f)*1.25f : map.data.spacing/1.25f, 0.f, 400000.f);
    if(map.data.spacing<4000.f)
      map.data.spacing = 0;
    worlds.spaced   = true;
    map3.linesDirty = true;
    if(!map3.fitted)
      map3dFit();
    return true;
    }
  if(!worlds.open)
    return false;
  const auto rows = worldsRows();
  auto step = [&](int by) {
    int at = worlds.cursor;
    for(size_t i=0; i<rows.size(); ++i) {
      at = (at+by+int(rows.size()))%int(rows.size());
      if(rows[size_t(at)].kind!=WorldsRow::Title)
        break;
      }
    worlds.cursor = at;
    const int shown = (worldsPanel(rows.size()).h-8)/RowHeight;
    worlds.scroll = std::clamp(worlds.scroll, std::max(0, at-shown+1), at);
    };
  switch(e.key) {
    case KeyEvent::K_Up:
      step(-1);
      return true;
    case KeyEvent::K_Down:
      step(1);
      return true;
    case KeyEvent::K_Return:
      if(worlds.cursor>=0 && size_t(worlds.cursor)<rows.size())
        worldsAct(rows[size_t(worlds.cursor)], false);
      return true;
    case KeyEvent::K_ESCAPE:
      worldsShow(false);
      return true;
    default:
      return false;
    }
  }

void WorldEditor::worldsAct(const WorldsRow& row, bool solo) {
  auto& d = map.data;
  auto toggle = [this](const std::string& zen) {
    if(auto at = std::find(worlds.hidden.begin(), worlds.hidden.end(), zen); at!=worlds.hidden.end())
      worlds.hidden.erase(at); else
      worlds.hidden.push_back(zen);
    };
  if(solo) {
    // of the lands only this one: the level or one neighbour
    d.showOwn = row.kind==WorldsRow::Own;
    worlds.hidden.clear();
    for(auto& n:level->neighbours())
      if(row.kind!=WorldsRow::Neighbour || n.zen!=row.zen)
        worlds.hidden.push_back(n.zen);
    layersChanged();
    return;
    }
  switch(row.kind) {
    case WorldsRow::Title:
      return;
    case WorldsRow::World:
      switchWorld(row.zen);
      return;
    case WorldsRow::Stack:
      stackShow(!(map.on && d.stacked));
      return;
    case WorldsRow::Own:       d.showOwn     = !d.showOwn;     break;
    case WorldsRow::Neighbour: toggle(row.zen);                break;
    case WorldsRow::Near:      d.showNear    = !d.showNear;    break;
    case WorldsRow::Wall:      d.showWall    = !d.showWall;    break;
    case WorldsRow::Far:       d.showFar     = !d.showFar;     break;
    case WorldsRow::Sea:       d.showSea     = !d.showSea;     break;
    case WorldsRow::Ways:      d.showWays    = !d.showWays;    break;
    case WorldsRow::Stripes:   d.showStripes = !d.showStripes; break;
    case WorldsRow::All:
      d.showOwn = d.showNear = d.showWall = d.showFar = d.showSea = d.showWays = d.showStripes = d.showAround = true;
      worlds.hidden.clear();
      break;
    }
  layersChanged();
  }

// Hiding is for the eye: the level, its file of the far lands and what the game shows stay as they are
void WorldEditor::layersChanged() {
  auto& d = map.data;
  for(auto& n:d.around)
    n.hidden = std::find(worlds.hidden.begin(), worlds.hidden.end(), n.zen)!=worlds.hidden.end();
  renderer.setFarLandsHidden(!d.showFar);
  level->setNearShown(d.showNear);
  layersPrune();
  map.dirty = true;
  setStatus("");
  update();
  }

bool WorldEditor::isLayerHidden() const {
  return !map.data.showNear || !map.data.showFar || !worlds.hidden.empty();
  }

// A cell of far or near land may be chosen: what is drawn there is not hidden. While a land is hidden and the map has
// not yet read what it needs to tell, nothing of the far lands is chosen
bool WorldEditor::isFarCellShown(uint64_t cell) const {
  if(!isLayerHidden())
    return true;
  auto&       d = map.data;
  const float x = (float(LandEdit::keyX(cell))+0.5f)*LandEdit::Cell, z = (float(LandEdit::keyZ(cell))+0.5f)*LandEdit::Cell;
  if(!worlds.hidden.empty()) {
    if(d.around.size()!=level->neighbours().size())
      return false;
    for(auto& n:d.around)
      if(n.grid==nullptr)
        return false;
    }
  if(d.showNear!=d.showFar && d.near==nullptr && d.far==nullptr)
    return false;
  const bool near = d.near!=nullptr && d.near->isLand(d.near->at(x,z));
  return d.isFarShown(x, z, near);
  }

void WorldEditor::layersPrune() {
  const size_t before = land.selOwn.size()+land.selFar.size();
  if(!map.data.showOwn)
    land.selOwn.clear();
  if(isLayerHidden())
    std::erase_if(land.selFar, [this](uint64_t c) { return !isFarCellShown(c); });
  if(before!=land.selOwn.size()+land.selFar.size())
    landOutlines();
  }

void WorldEditor::stackShow(bool on) {
  if(on && !map.on)
    mapShow(true);
  if(on)
    map3dEnter(); else
    map3dLeave();
  }

void WorldEditor::mouseDoubleClickEvent(MouseEvent& e) {
  const auto    now  = Application::tickCount();
  const Point   last = worlds.lastAt;
  const bool    same = now-worlds.lastDown<500 && std::abs(e.x-last.x)+std::abs(e.y-last.y)<6;
  const bool    onUi = worldsButton().contains(e.pos()) || (worlds.open && worldsPanel(worldsRows().size()).contains(e.pos()));
  if(map.on && level!=nullptr && e.button==Event::ButtonLeft && same && !onUi) {
    // on land of a neighbour that is not land of the level too: that level is opened
    float     x = 0, z = 0;
    const int plate = mapPlace(e.pos(), x, z);
    int       k     = -1;
    if(map.data.stacked) {
      k = plate>=2 ? plate-2 : -1;
      } else {
      const auto spot = map.data.what(x, z);
      k = spot.own ? -1 : spot.neighbour;
      }
    if(k>=0 && size_t(k)<map.data.around.size()) {
      if(!map.data.stacked && land.tool==LandTool::Click) {
        // the first click chose a piece there: let go of it again
        mapPress(e);
        map.drag = MapState::Drag::None;
        }
      auto& n = map.data.around[size_t(k)];
      float at[2] = {};
      n.toOwn(x, z, at[0], at[1]);
      const std::string zen = n.zen;
      switchWorld(zen, at);
      return;
      }
    }
  mouseDownEvent(e);
  }

void WorldEditor::switchWorld(std::string zen, const float* at, char answer) {
  if(level==nullptr || Restart::isPending())
    return;
  zen = upperOf(zen);
  const auto own = upperOf(level->name());
  if(zen==own) {
    setStatus(own + " is the level that is open");
    return;
    }
  if(Resources::vdfsIndex().find(zen)==nullptr) {
    Log::e("switch: no such level: ", zen);
    setStatus("no such level: " + zen);
    return;
    }
  if(hasUnsavedChanges()) {
    auto ret = QuestionBox::Cancel;
    if(answer=='s')
      ret = QuestionBox::Yes;
    else if(answer=='d')
      ret = QuestionBox::No;
    else if(answer!='c')
      ret = QuestionBox::ask("Save changes to " + own + " before " + zen + " is opened?",
                             QuestionBox::Yes|QuestionBox::No|QuestionBox::Cancel);
    if(ret==QuestionBox::Yes) {
      save();
      if(hasUnsavedChanges()) {
        // the reason stands in the line below
        Log::e("switch: not saved, ", own, " stays open");
        return;
        }
      }
    else if(ret==QuestionBox::No) {
      Log::i("switch: the unsaved changes to ", own, " are discarded");
      }
    else {
      Log::i("switch: cancelled, ", own, " stays open with its unsaved changes");
      setStatus("not switched: " + own + " stays open with its unsaved changes");
      return;
      }
    }
  // what the view shows after the start
  auto& d = map.data;
  char  buf[256] = {};
  int   layers   = (d.showNear ? 1 : 0) | (d.showWall ? 2 : 0) | (d.showFar ? 4 : 0) | (d.showSea ? 8 : 0) | (d.showWays ? 16 : 0) |
                   (d.showStripes ? 32 : 0);
  std::snprintf(buf, sizeof(buf), "map=%d stack=%d spacing=%.0f layers=%d at=%d x=%.1f z=%.1f scale=%.3f list=%d", map.on ? 1 : 0,
                d.stacked ? 1 : 0, double(d.spacing), layers, at!=nullptr ? 1 : 0, double(at!=nullptr ? at[0] : 0.f),
                double(at!=nullptr ? at[1] : 0.f), double(map.view.scale), worlds.open ? 1 : 0);
  Restart::request(zen, buf, scriptPos);
  }

// After a start for another level (switchWorld): the map open as it was, with the place that was clicked in its middle
void WorldEditor::resume() {
  // once: a level opened later in another tab starts as usual
  static bool done = false;
  const char* text = std::getenv("OG_SPACER_RESUME");
  if(done || text==nullptr || text[0]=='\0' || level==nullptr)
    return;
  done = true;
  int   on = 0, stack = 0, layers = 63, at = 0, list = 0;
  float spacing = 40000.f, x = 0, z = 0, scale = 1000.f;
  if(std::sscanf(text, "map=%d stack=%d spacing=%f layers=%d at=%d x=%f z=%f scale=%f list=%d", &on, &stack, &spacing, &layers, &at, &x, &z,
                 &scale, &list)<8)
    return;
  Log::i("switch: opened ", level->name(), ", view as before: ", text);
  auto& d = map.data;
  d.showNear    = (layers&1)!=0;
  d.showWall    = (layers&2)!=0;
  d.showFar     = (layers&4)!=0;
  d.showSea     = (layers&8)!=0;
  d.showWays    = (layers&16)!=0;
  d.showStripes = (layers&32)!=0;
  d.spacing     = std::clamp(spacing, 0.f, 400000.f);
  worlds.spaced = stack!=0;
  renderer.setFarLandsHidden(!d.showFar);
  level->setNearShown(d.showNear);
  if(at!=0) {
    // the fly view stands over the same place
    const auto  hit = landPick(Vec3(x, 200000.f, z), Vec3(x, -200000.f, z));
    const float y   = hit.hit ? hit.pos.y : 0.f;
    camera.setPosition(Vec3(x, y+2500.f, z-2500.f));
    camera.setSpin(PointF(40.f, 0.f));
    camera.setAngles(camera.spin());
    }
  if(on!=0) {
    mapShow(true);
    d.stacked      = stack!=0;
    map3.fitted    = false;
    map3.meshDirty = true;
    if(at!=0 && !d.stacked) {
      map.view.x     = x;
      map.view.z     = z;
      map.view.scale = std::clamp(scale, 5.f, 20000.f);
      map.fitted     = true;
      }
    }
  if(list!=0)
    worldsShow(true);
  }

void WorldEditor::drawWorlds(Painter& p) {
  if(level==nullptr)
    return;
  auto font = Assets::inst().fntSmall;
  p.setFont(font);
  const auto b = worldsButton();
  p.setBrush(Color(0, 0, 0, 0.7f));
  p.drawRect(b.x, b.y, b.w, b.h);
  p.setBrush(worlds.open ? Color(1.f, 0.9f, 0.2f, 1.f) : Color(1, 1, 1, 1));
  p.drawText(b.x+8, b.y+b.h/2+5, "Worlds and layers (G)");
  if(!worlds.open)
    return;

  const auto rows  = worldsRows();
  const auto panel = worldsPanel(rows.size());
  const int  shown = (panel.h-8)/RowHeight;
  worlds.scroll    = std::clamp(worlds.scroll, 0, std::max(0, int(rows.size())-shown));
  p.setBrush(Color(0, 0, 0, 0.8f));
  p.drawRect(panel.x, panel.y, panel.w, panel.h);
  for(int i=0; i<shown && size_t(i+worlds.scroll)<rows.size(); ++i) {
    const auto& r = rows[size_t(i+worlds.scroll)];
    const int   y = panel.y+4+i*RowHeight;
    if(i+worlds.scroll==worlds.cursor) {
      p.setBrush(Color(1, 1, 1, 0.15f));
      p.drawRect(panel.x, y, panel.w, RowHeight);
      }
    int x = panel.x+8;
    if(r.kind==WorldsRow::Title) {
      p.setBrush(Color(0.7f, 0.85f, 1.f, 1.f));
      }
    else if(r.kind==WorldsRow::World) {
      p.setBrush(r.checked ? Color(1.f, 0.9f, 0.2f, 1.f) : Color(1, 1, 1, 1));
      x += 14;
      }
    else if(r.kind==WorldsRow::All) {
      p.setBrush(Color(1, 1, 1, 1));
      x += 14;
      }
    else {
      // a box, filled while the layer is shown
      p.setBrush(Color(1, 1, 1, 1));
      p.drawRect(x, y+4, 10, 10);
      p.setBrush(r.checked ? Color(0.3f, 0.9f, 0.4f, 1.f) : Color(0.1f, 0.1f, 0.1f, 1.f));
      p.drawRect(x+1, y+5, 8, 8);
      p.setBrush(r.checked ? Color(1, 1, 1, 1) : Color(0.6f, 0.6f, 0.6f, 1.f));
      x += 14;
      }
    p.drawText(x, y+RowHeight-4, r.text);
    if(r.canSolo) {
      p.setBrush(Color(0.7f, 0.85f, 1.f, 1.f));
      p.drawText(panel.x+panel.w-40, y+RowHeight-4, "only");
      }
    }
  if(int(rows.size())>shown) {
    // more than fits: the wheel moves the list
    const int bar = std::max(12, panel.h*shown/int(rows.size()));
    p.setBrush(Color(1, 1, 1, 0.5f));
    p.drawRect(panel.x+panel.w-3, panel.y+(panel.h-bar)*worlds.scroll/std::max(1, int(rows.size())-shown), 3, bar);
    }
  }

bool WorldEditor::worldsScript(const std::vector<std::string>& arg) {
  const auto& cmd = arg[0];
  auto click = [this](Point at) {
    MouseEvent down(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDownEvent(down);
    if(Restart::isPending())
      return;
    MouseEvent up(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
    mouseUpEvent(up);
    };
  auto key = [this](Event::KeyType k) {
    KeyEvent down(k, Event::M_NoModifier, Event::KeyDown);
    keyDownEvent(down);
    KeyEvent up(k, Event::M_NoModifier, Event::KeyUp);
    keyUpEvent(up);
    };
  if(cmd=="switch" && arg.size()>1) {
    // switch <LEVEL.ZEN> [save|discard|cancel]: without the last word unsaved changes are asked about
    switchWorld(arg[1], nullptr, arg.size()>2 ? arg[2][0] : '\0');
    }
  else if(cmd=="answer" && arg.size()>1) {
    // the question that is open: yes saves, no discards
    const auto r = arg[1]=="yes" ? QuestionBox::Yes : (arg[1]=="no" ? QuestionBox::No : QuestionBox::Cancel);
    if(!QuestionBox::answer(r))
      Log::e("script: no question is open");
    }
  else if(cmd=="worldsbutton") {
    // the button in the view, through the handler of the mouse
    const auto b = worldsButton();
    click(Point(b.x+b.w/2, b.y+b.h/2));
    }
  else if(cmd=="worldskey" && arg.size()>1) {
    static const std::pair<const char*,Event::KeyType> keys[] = {
      {"G", Event::K_G}, {"X", Event::K_X}, {"V", Event::K_V}, {"B", Event::K_B}, {"Up", Event::K_Up}, {"Down", Event::K_Down},
      {"Enter", Event::K_Return}, {"Esc", Event::K_ESCAPE},
      };
    for(auto& [name,k]:keys)
      if(arg[1]==name)
        key(k);
    }
  else if((cmd=="worldsrow" || cmd=="worldsonly") && arg.size()>1) {
    // a click on the row that begins with this text (without the box), through the handler of the mouse; "worldsonly"
    // on its word "only"
    std::string text = arg[1];
    for(size_t i=2; i<arg.size(); ++i)
      text += " " + arg[i];
    if(!worlds.open)
      worldsShow(true);
    const auto rows  = worldsRows();
    const auto panel = worldsPanel(rows.size());
    const int  shown = (panel.h-8)/RowHeight;
    for(size_t i=0; i<rows.size(); ++i) {
      if(rows[i].kind==WorldsRow::Title || rows[i].text.rfind(text,0)!=0)
        continue;
      worlds.scroll = std::clamp(worlds.scroll, std::max(0, int(i)-shown+1), int(i));
      click(Point(cmd=="worldsonly" ? panel.x+panel.w-20 : panel.x+40, panel.y+4+(int(i)-worlds.scroll)*RowHeight+RowHeight/2));
      return true;
      }
    Log::e("script: no such row: ", text);
    }
  else if(cmd=="worldsinfo") {
    if(worlds.levels.empty()) {
      worldsShow(true);
      worldsShow(false);
      }
    auto&       d = map.data;
    std::string all, hidden;
    for(auto& i:worlds.levels)
      all += " " + i + (isEdited(i) ? "(edited)" : "");
    for(auto& i:worlds.hidden)
      hidden += " " + i;
    Log::i("script: worldsinfo open=", level->name(), " list=", worlds.open ? 1 : 0, " map=", map.on ? 1 : 0, " stacked=", d.stacked ? 1 : 0,
           " spacing=", d.spacing, " unsaved=", hasUnsavedChanges() ? 1 : 0, " levels:", all);
    Log::i("script:   layers level=", d.showOwn ? 1 : 0, " barrier=", d.showNear ? 1 : 0, " wall=", d.showWall ? 1 : 0, " far=",
           d.showFar ? 1 : 0, " sea=", d.showSea ? 1 : 0, " ways=", d.showWays ? 1 : 0, " stripes=", d.showStripes ? 1 : 0, " hidden:",
           hidden.empty() ? std::string(" -") : hidden);
    }
  else {
    return false;
    }
  return true;
  }
