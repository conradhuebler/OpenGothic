#include <Tempest/SystemApi>
#include <cstdlib>
#include "game/compatibility/gapreport.h"
#include "mainwindow.h"
#include "utils/saveloadprofile.h"
#include "utils/memoryinfo.h"
#include "utils/feedback.h"

#include <Tempest/Except>
#include <Tempest/CpuTrace>
#include <Tempest/Painter>

#include <Tempest/Brush>
#include <Tempest/Pen>
#include <Tempest/Layout>
#include <Tempest/Application>
#include <Tempest/Log>
#include <Tempest/Pixmap>

#include "ui/damagenumbers.h"
#include "ui/dialogmenu.h"
#include "ui/menuroot.h"
#include "ui/stacklayout.h"
#include "ui/safearea.h"
#include "ui/videowidget.h"

#include "utils/mouseutil.h"
#include "utils/string_frm.h"
#include "world/triggers/abstracttrigger.h"
#include "world/objects/npc.h"
#include "game/serialize.h"
#include "game/globaleffects.h"
#include "utils/gthfont.h"
#include "utils/dbgpainter.h"

#include "commandline.h"
#include "gothic.h"
#include "utils/uitext.h"
#include "game/numberslots.h"
#include "game/property.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "game/definitions/musicdefinitions.h"
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>

using namespace Tempest;

MainWindow::MainWindow(Device& device)
  : Window(Maximized),device(device),swapchain(device,hwnd()),
    atlas(device),rootMenu(keycodec),inventory(keycodec),overview(keycodec),
    dialogs(inventory),document(keycodec),
    console(*this),
    player(dialogs,inventory)
#if defined(__MOBILE_PLATFORM__)
    ,mobileUi([this](TouchInput::Command cmd, bool pressed){ onTouchCommand(cmd,pressed); },
              [this](TouchInput::Command cmd, TouchInput::WheelPhase phase, Point pos){ return onTouchWheel(cmd,phase,pos); },
              [this](int steps){
                if(rootMenu.isActive() && !video.isActive()) rootMenu.adjustValue(steps);
                })
#endif
    {
  Gothic::inst().onSettingsChanged.bind(this,&MainWindow::onSettings);
  onSettings();
#if defined(__MOBILE_PLATFORM__)
  // Trading keeps the dialogue open underneath, so the trade window has to get the touches first
  auto dialogInFront=[this] { return dialogs.isActive() && inventory.isOpen()==InventoryMenu::State::Closed; };
  mobileUi.onTap=[this,dialogInFront](Point pos) {
    if(video.isActive()) {
      onTouchCommand(TouchInput::Command::Back,true);
      onTouchCommand(TouchInput::Command::Back,false);
      }
    else if(rootMenu.isActive()) {
      rootMenu.tapItem(pos-rootMenu.pos());
      }
    else if(chapter.isActive()) {
      onTouchCommand(TouchInput::Command::Back,true);
      onTouchCommand(TouchInput::Command::Back,false);
      }
    else if(document.isActive()) {
      if(!document.hasPageAt(pos-document.pos()))
        document.close();
      }
    else if(dialogInFront()) {
      if(!dialogs.tapChoice(pos-dialogs.pos())) {
        // Same as Back: skips the current line of dialogue
        onTouchCommand(TouchInput::Command::Back,true);
        onTouchCommand(TouchInput::Command::Back,false);
        }
      }
    else if(inventory.isActive() && !inventory.isWheelOpen() &&
            inventory.isOpen()!=InventoryMenu::State::LockPicking) {
      inventory.close();
      }
    };
  mobileUi.onItemTouch=[this,dialogInFront](TouchInput::ItemPhase phase, Point pos) {
    using Phase=TouchInput::ItemPhase;
    if(phase==Phase::Begin)
      return inventory.isActive() && !inventory.isWheelOpen() && !rootMenu.isActive() && !dialogInFront() &&
             inventory.touchBegin(pos-inventory.pos());
    switch(phase) {
      case Phase::Move: inventory.touchMove(pos-inventory.pos()); break;
      case Phase::Hold: inventory.touchHold(); break;
      case Phase::Tap:  inventory.touchEnd(true); break;
      default:          inventory.touchEnd(false); break;
      }
    return true;
    };
#endif
#if defined(__ANDROID__)
  mobileUi.onTouchStarted=[this] { setControllerInput(false); };
  mobileUi.onLayoutDone=[this](std::string_view layout) {
    Gothic::settingsSetS("GAME","touchLayout",layout);
    Gothic::flushSettings();
    setLayoutEditing(false);
    };
#endif
#if defined(OPENGOTHIC_GAMEPAD)
  if(!std::filesystem::exists("Gamepad.ini")) {
    std::ofstream file("Gamepad.ini");
    file<<GamepadBindings::defaults();
    if(!file) Log::e("Unable to create Gamepad.ini");
    }
  std::ifstream bindings("Gamepad.ini");
  if(bindings) {
    for(auto& error:controllerBindings.load(bindings)) Log::e("Gamepad.ini: ",error);
    }
#endif

  if(Gothic::inst().version().game==2)
    setWindowTitle("Gothic II"); else
    setWindowTitle("Gothic");
  // Test runs: a window rule of the desktop may put windows with this title out of the way
  if(std::getenv("OG_TEST_WINDOW")!=nullptr)
    setWindowTitle("OpenGothic-Test");

  if(!CommandLine::inst().isWindowMode()) {
    setFullscreen(true);
    } else {
    // A window that starts at its final size gets no resize event to make the cursor image
    updateCustomCursor();
    setCursorShape(CursorShape::Hidden);
    }

  //renderer.resetSwapchain();
  setupUi();

  barBack    = Resources::loadTexture("BAR_BACK.TGA");
  barHp      = Resources::loadTexture("BAR_HEALTH.TGA");
  barMisc    = Resources::loadTexture("BAR_MISC.TGA");
  barMana    = Resources::loadTexture("BAR_MANA.TGA");

  focusImg   = Resources::loadTexture("FOCUS_HIGHLIGHT.TGA");

  loadBox    = Resources::loadTexture("PROGRESS.TGA");
  loadVal    = Resources::loadTexture("PROGRESS_BAR.TGA");

  Gothic::inst().onStartGame   .bind(this,&MainWindow::startGame);
  Gothic::inst().onLoadGame    .bind(this,&MainWindow::loadGame);
  Gothic::inst().onSaveGame    .bind(this,&MainWindow::saveGame);

  Gothic::inst().onStartLoading.bind(this,&MainWindow::onStartLoading);
  Gothic::inst().onWorldLoaded .bind(this,&MainWindow::onWorldLoaded);
  Gothic::inst().onSessionExit .bind(this,&MainWindow::onSessionExit);

  Gothic::inst().onVideo       .bind(this,&MainWindow::onVideo);

  Gothic::inst().onBenchmarkFinished.bind(this,&MainWindow::onBenchmarkFinished);

  if(!Gothic::inst().defaultSave().empty()){
    Gothic::inst().load(Gothic::inst().defaultSave());
    rootMenu.popMenu();
    }
  else if(!CommandLine::inst().doStartMenu()) {
    startGame(Gothic::inst().defaultWorld());
    rootMenu.popMenu();
    }
  else {
    rootMenu.processMusicTheme();
    }

  funcKey[2] = Shortcut(*this,Event::M_NoModifier,Event::K_F2);
  funcKey[2].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F2>);

  funcKey[3] = Shortcut(*this,Event::M_NoModifier,Event::K_F3);
  funcKey[3].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F3>);

  funcKey[4] = Shortcut(*this,Event::M_NoModifier,Event::K_F4);
  funcKey[4].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F4>);

  funcKey[5] = Shortcut(*this,Event::M_NoModifier,Event::K_F5);
  funcKey[5].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F5>);

  funcKey[6] = Shortcut(*this,Event::M_NoModifier,Event::K_F6);
  funcKey[6].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F6>);

  funcKey[7] = Shortcut(*this,Event::M_NoModifier,Event::K_F7);
  funcKey[7].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F7>);

  funcKey[9] = Shortcut(*this,Event::M_NoModifier,Event::K_F9);
  funcKey[9].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F9>);

  funcKey[10] = Shortcut(*this,Event::M_NoModifier,Event::K_F10);
  funcKey[10].onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F10>);

  displayPos = Shortcut(*this,Event::M_Alt,Event::K_P);
  displayPos.onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_P>);

  // The usual desktop fullscreen toggle, same as F3
  altEnter = Shortcut(*this,Event::M_Alt,Event::K_Return);
  altEnter.onActivated.bind(this, &MainWindow::onMarvinKey<Event::K_F3>);
#if defined(OPENGOTHIC_GAMEPAD)
  // Controller menu actions can open modal dialogs, so dispatch them outside rendering.
  controllerTimer.timeout.bind(this,&MainWindow::tickGamepad);
  controllerTimer.start(1);
#endif
  }

MainWindow::~MainWindow() {
#if defined(OPENGOTHIC_GAMEPAD)
  controllerTimer.stop();
#endif
  GameMusic::inst().stopMusic();
  Gothic::inst().cancelLoading();
  device.waitIdle();
  takeWidget(&dialogs);
  takeWidget(&inventory);
  takeWidget(&overview);
  takeWidget(&chapter);
  takeWidget(&document);
  takeWidget(&video);
  takeWidget(&rootMenu);
#if defined(__MOBILE_PLATFORM__)
  takeWidget(&mobileUi);
#endif
  removeAllWidgets();
  // unload
  Gothic::inst().setGame(std::unique_ptr<GameSession>());
  }

float MainWindow::uiScale() const {
#if defined(__ANDROID__)
  // Fit Gothic's reference interface to the phone with room around its edges.
  return std::max(0.5f,0.85f*std::min(float(w())/640.f,float(h())/480.f));
#else
  return SystemApi::uiScale(hwnd());
#endif
  }

void MainWindow::setupUi() {
  setLayout(new StackLayout());
  addWidget(&document);
  addWidget(&dialogs);
  addWidget(&inventory);
  addWidget(&overview);
  overview.barsHeight = [this]() { return playerBarSize().h; };
  overview.paintBars  = [this](Painter& p, Npc& pl, const std::array<int,4>* after) { paintOverviewBars(p,pl,after); };
  addWidget(&chapter);
  addWidget(&video);
  addWidget(&rootMenu);
#if defined(__MOBILE_PLATFORM__)
  addWidget(&mobileUi);
#endif

  rootMenu.setMainMenu();

  Gothic::inst().onDialogPipe  .bind(&dialogs,&DialogMenu::openPipe);
  Gothic::inst().onDialogGuest .bind(&dialogs,&DialogMenu::addGuest);
  Gothic::inst().onDialogCameraReset.bind(this,&MainWindow::requestDialogCamera);
  Gothic::inst().onStopAllSounds.bind(&dialogs,&DialogMenu::stopSounds);
  Gothic::inst().onOpenTrade   .bind(&inventory,&InventoryMenu::trade);
  Gothic::inst().isNpcInDialogFn = std::bind(&DialogMenu::isNpcInDialog, &dialogs, std::placeholders::_1);

  Gothic::inst().onPrintScreen .bind(&dialogs,&DialogMenu::printScreen);
  Gothic::inst().onPrintFramed .bind(&dialogs,&DialogMenu::printScreenFramed);
  Gothic::inst().onPrint       .bind(&dialogs,&DialogMenu::print);

  Gothic::inst().onIntroChapter.bind(&chapter, &ChapterScreen::show);
  Gothic::inst().onShowDocument.bind(this,&MainWindow::showDocument);
  }

/// A letter or a recipe that the player reads from the inventory. The inventory of CoM stays on the screen over the page, so
/// with the mods of Ikarus it is closed, as the original engine does it for the documents.
void MainWindow::showDocument(const DocumentMenu::Show& doc) {
  auto* world = Gothic::inst().world();
  if(world!=nullptr && world->script().hasDma() && inventory.isOpen()==InventoryMenu::State::Equip)
    inventory.close();
  document.show(doc);
  }

// Reticle of free aiming without the textures of a mod: four short lines around a dot, amber on a character
void MainWindow::paintCrosshair(Painter& p, bool onCharacter) {
  const float scale = Gothic::interfaceScale(this);
  const int   t     = std::max(2,int(2.f*scale)), len = int(9.f*scale), gap = int(6.f*scale);
  const int   cx    = w()/2 - t/2, cy = h()/2 - t/2;
  const Rect  parts[] = {
    {cx,           cy,           t,   t  },
    {cx-gap-len,   cy,           len, t  },
    {cx+t+gap,     cy,           len, t  },
    {cx,           cy-gap-len,   t,   len},
    {cx,           cy+t+gap,     t,   len},
    };
  // a dark rim keeps it readable against snow and sky
  p.setBrush(Color(0.f,0.f,0.f,0.7f));
  for(auto& r:parts)
    p.drawRect(r.x-1,r.y-1,r.w+2,r.h+2);
  p.setBrush(onCharacter ? Color(1.f,0.7f,0.15f,1.f) : Color(0.9f,0.9f,0.9f,1.f));
  for(auto& r:parts)
    p.drawRect(r.x,r.y,r.w,r.h);
  p.setBrush(Color(1.0));
  }

void MainWindow::paintFreeAim(Painter& p, World& world) {
  auto pl = Gothic::inst().player();
  if(pl==nullptr || rootMenu.isActive() || inventory.isActive() || dialogs.isActive() || !world.script().freeAim())
    return;
  const auto bs = pl->bodyStateMasked();
  const auto ws = pl->weaponState();
  if((ws!=WeaponState::Bow && ws!=WeaponState::CBow) || (bs!=BS_AIMNEAR && bs!=BS_AIMFAR))
    return;

  const auto aim = world.freeAimPoint();
  if(!aim)
    return;
  if(!world.script().dmaFreeAim()) {
    paintCrosshair(p,aim->npc!=nullptr);
    // the circle the arrow can land in, it narrows with the talent
    if(auto camera = Gothic::inst().camera()) {
      Vec3 edge = aim->eye + aim->forward*1000.f + aim->right*(1000.f*world.freeAimSpread());
      camera->viewProj().project(edge);
      const float radius = std::abs(edge.x)*0.5f*float(w());
      if(radius>6.f) {
        const int dot   = std::max(2,int(2.f*Gothic::interfaceScale(this)));
        const int count = std::clamp(int(radius*0.4f),24,120);
        p.setBrush(Color(1.f,1.f,1.f,0.55f));
        for(int i=0; i<count; ++i) {
          const float at = 2.f*float(M_PI)*float(i)/float(count);
          p.drawRect(w()/2+int(std::cos(at)*radius)-dot/2, h()/2+int(std::sin(at)*radius)-dot/2, dot, dot);
          }
        p.setBrush(Color(1.0));
        }
      }
    return;
    }
  const int distance = std::clamp(int((aim->point-pl->centerPosition()).length()*100.f/5000.f), 0, 100);

  std::string texture;
  int         size  = 0;
  uint32_t    color = 0;
  if(!world.script().dmaFreeAimReticle(*pl,aim->npc,distance,texture,size,color))
    return;
  auto* img = texture.empty() ? nullptr : Resources::loadTexture(texture);
  if(img==nullptr)
    return;

  // the script gives 0..100 between half and the full size of the reticle
  int full = Gothic::settingsGetI("GFA","reticleSizePx");
  if(full<=0)
    full = 64;
  const int   px = int(float(full/2 + (full - full/2)*std::clamp(size,0,100)/100)*Gothic::interfaceScale(this));
  const Color tint(float((color>>16)&0xFF)/255.f, float((color>>8)&0xFF)/255.f,
                   float( color     &0xFF)/255.f, float((color>>24)&0xFF)/255.f);
  p.setBrush(Brush(*img,tint,Painter::Alpha));
  p.drawRect((w()-px)/2, (h()-px)/2, px, px, 0, 0, img->w(), img->h());
  p.setBrush(Color(1.0));
  }

// The bar of a mod (green when poisoned), or the usual one
static const Texture2d* modBar(std::string_view name, const Texture2d* bar) {
  if(name.empty())
    return bar;
  auto* tex = Resources::loadTexture(name.find('.')==std::string_view::npos ? std::string(name)+".TGA" : std::string(name));
  return tex!=nullptr ? tex : bar;
  }

void MainWindow::paintEvent(PaintEvent& event) {
  Painter p(event);
  auto world = Gothic::inst().world();
  auto st    = Gothic::inst().checkLoading();
  const auto area = clientRect();

  if(!Gothic::inst().isInGame() && st==Gothic::LoadState::Idle && background.isEmpty()) {
    background = Resources::loadTextureUncached("STARTSCREEN.TGA");
    }

  if(world==nullptr && !background.isEmpty()) {
    p.setBrush(Color(0.0));
    p.drawRect(0,0,w(),h());

    if(st==Gothic::LoadState::Idle) {
      p.setBrush(Brush(background,Painter::NoBlend));
      p.drawRect(0,0,w(),h(),
                 0,0,background.w(),background.h());
      }
    }

  if(world!=nullptr) {
    world->globalFx()->scrBlend(p,Rect(0,0,w(),h()));
    }

  if(st!=Gothic::LoadState::Idle && st!=Gothic::LoadState::Finalize) {
    if(st==Gothic::LoadState::Saving) {
      drawSaving(p);
      } else {
      if(auto back = Gothic::inst().loadingBanner()) {
        p.setBrush(Brush(*back,Painter::NoBlend));
        p.drawRect(0,0,this->w(),this->h(),
                   0,0,back->w(),back->h());
        }
      if(loadBox!=nullptr && !loadBox->isEmpty()) {
        if(Gothic::inst().version().game==1) {
          int lw = int(area.w*0.5);
          int lh = int(area.h*0.05);
          drawLoading(p,SafeArea::center(w(),lw,margins().left,margins().right), area.y+int(area.h*0.75), lw, lh);
          } else {
          const float zoom = Gothic::interfaceZoom(this);
          const int   lw   = int(float(loadBox->w())*zoom), lh = int(float(loadBox->h())*zoom);
          drawLoading(p,area.x+int(area.w*0.92)-lw, area.y+int(area.h*0.12), lw,lh);
          }
        }
      }
    } else {
    if(world!=nullptr && world->view()){
      auto& camera = *Gothic::inst().camera();

      auto vp = camera.viewProj();
      p.setBrush(Color(1.0));

      drawMsg(p);
      // CoM hides the status of the player in a camera of a cutscene (OCGAME__UPDATEPLAYERSTATUS_REPLACECHECKINGGLOBALCUTSCENE)
      const bool inCamera = world->script().dmaCutsceneStatusHidden();
      world->script().dmaPlayerStatus(!inCamera && !Gothic::inst().isDesktop() && !dialogs.isActive() && !rootMenu.isActive());
      drawDmaOverlay(p);

      auto focus = world->validateFocus(player.focus());
      if(auto* pl = Gothic::inst().player())
        world->script().dmaFocus(*pl,focus);
      if(!inCamera) {
        paintFocus(p,focus,vp);
        paintFreeAim(p,*world);
        DamageNumbers::paint(p,vp,w(),h(),Gothic::interfaceScale(this));
        }

      if(auto pl = Gothic::inst().player(); pl!=nullptr && !inCamera){
        if (!Gothic::inst().isDesktop()) {
          auto& opt = Gothic::options();
          float hp  = float(pl->attribute(ATR_HITPOINTS))/float(pl->attribute(ATR_HITPOINTSMAX));
          float mp  = float(pl->attribute(ATR_MANA))     /float(pl->attribute(ATR_MANAMAX));

          bool showHealthBar = opt.showHealthBar;
          bool showManaBar   = (opt.showManaBar==2) || (opt.showManaBar==1 && (pl->weaponState()==WeaponState::Mage ||
                                                                       (inventory.isActive() && inventory.isOpen()!=InventoryMenu::State::LockPicking)));
          bool showSwimBar   = (opt.showSwimBar==2) || (opt.showSwimBar==1 && pl->isDive());

          bool centered = false;
#if defined(__ANDROID__)
          centered = Gothic::settingsGetI("GAME","centerPlayerBars")!=0;
#endif
          const int pad    = centered ? std::max(10,int(8*Gothic::interfaceScale(this))) : 10;
          const int row    = playerBarSize().h+pad;
          const int left   = std::max(pad,margins().left);
          const int right  = w()-std::max(pad,margins().right);
          int       barY   = h()-std::max(pad,margins().bottom);
          // the combined screen draws them itself, above its own shade
          if(overview.isActive())
            showHealthBar = showManaBar = showSwimBar = false;
          if(showHealthBar) {
            drawBar(p,modBar(world->script().dmaHealthBar(*pl),barHp), centered ? w()/2 : left, barY, hp,
                    (centered ? AlignHCenter : AlignLeft) | AlignBottom);
            if(centered) barY-=row;
            }
          if(showManaBar) {
            drawBar(p,modBar(world->script().dmaManaBar(),barMana), centered ? w()/2 : right, barY, mp,
                    (centered ? AlignHCenter : AlignRight) | AlignBottom);
            if(centered) barY-=row;
            }
          if(Gothic::settingsGetI("PATCHES","xpBar")!=0 && !inventory.isActive() && !overview.isActive())
            paintXpBar(p,*pl);
          paintPatches(p,*world,*pl,focus);
          paintBarValues(p,*pl,showHealthBar,showManaBar,centered);
          if(showSwimBar) {
            uint32_t gl = pl->guild();
            auto     v  = float(pl->world().script().guildVal().dive_time[gl]);
            if(v>0) {
              auto t = float(pl->diveTime())/1000.f;
              const float breath = (v-t)/v;
              drawBar(p,modBar(world->script().dmaSwimBar(int(breath*100.f)),barMisc),w()/2,barY, breath, AlignHCenter | AlignBottom);
              }
            }
          }
        }
      }
    }

  if(auto c = Gothic::inst().camera()) {
    DbgPainter dbg(p,c->viewProj(),w(),h());
    c->debugDraw(dbg);
    if(world!=nullptr) {
      world->marchPoints(dbg);
      world->marchInteractives(dbg);
      world->view()->dbgLights(dbg);
      world->marchCsCameras(dbg);
      }
    }

  renderer.dbgDraw(p);
  overview.showSlotBar(world!=nullptr && !rootMenu.isActive() && !dialogs.isActive() && !inventory.isActive() &&
                       !document.isActive() && !chapter.isActive() && !video.isActive() && !overview.isActive() ?
                       Gothic::inst().player() : nullptr);

  const float scale = Gothic::interfaceScale(this);
#if !defined(__ANDROID__)
  if(Gothic::inst().doFrate() && !Gothic::inst().isDesktop()) {
    char fpsT[64]={};
    std::snprintf(fpsT,sizeof(fpsT),"fps = %.2f",fps.get());

    auto& fnt = Resources::font(scale);
    fnt.drawText(p,std::max(5,margins().left),fnt.pixelSize()+std::max(5,margins().top),fpsT);
    }
#endif

  if(!Gothic::inst().isDesktop() && world!=nullptr) {
    if(Gothic::inst().doClock()) {
      auto hour = world->time().hour();
      auto min  = world->time().minute();
      auto& fnt = Resources::font(scale);
      string_frm clockT(int(hour),":",int(min));
      fnt.drawText(p,w()-fnt.textSize(clockT).w-std::max(5,margins().right),fnt.pixelSize()+std::max(5,margins().top),clockT);
      }

    auto c = Gothic::inst().camera();
    if(Gothic::inst().doVobBox() && c!=nullptr) {
      DbgPainter dbg(p,c->viewProj(),w(),h());
      world->drawVobBoxNpcNear(dbg);
      }

    if(Gothic::inst().doVobRays() && c!=nullptr) {
      DbgPainter dbg(p,c->viewProj(),w(),h());
      player.drawVobRay(dbg);
      }
    }

  if(auto wx = Gothic::inst().worldView()) {
    wx->dbgClusters(p, Vec2(float(w()), float(h())));
    }
  }

#if !defined(__MOBILE_PLATFORM__)
// Menu pointer: a slim arrow with a dark fill and a warm light border, in the colors of the inventory slots.
static Pixmap makeMenuCursor(float scale, int& hotspot) {
  struct P { float x, y; };
  // Drawn on a 32-unit grid and shown at 22 px, the size of a desktop arrow.
  const float k       = 22.f/32.f*scale;
  const P     shape[] = {{2,2},{2,21},{7,16.6f},{15.6f,16.6f}};
  const float border  = std::max(1.f, 1.3f*k);
  const int   size    = int(std::ceil(22.f*scale));

  P pts[std::size(shape)];
  for(size_t i=0; i<std::size(shape); ++i)
    pts[i] = {shape[i].x*k, shape[i].y*k};
  hotspot = int(pts[0].x);

  auto inside = [&](float x, float y) {
    bool in = false;
    for(size_t i=0, j=std::size(pts)-1; i<std::size(pts); j=i++)
      if((pts[i].y>y)!=(pts[j].y>y) && x<(pts[j].x-pts[i].x)*(y-pts[i].y)/(pts[j].y-pts[i].y)+pts[i].x)
        in = !in;
    return in;
    };
  auto edgeDist = [&](float x, float y) {
    float d = std::numeric_limits<float>::max();
    for(size_t i=0, j=std::size(pts)-1; i<std::size(pts); j=i++) {
      const float ex = pts[i].x-pts[j].x, ey = pts[i].y-pts[j].y;
      const float t  = std::clamp(((x-pts[j].x)*ex+(y-pts[j].y)*ey)/(ex*ex+ey*ey), 0.f, 1.f);
      d = std::min(d, std::hypot(x-pts[j].x-t*ex, y-pts[j].y-t*ey));
      }
    return d;
    };

  // 4x4 supersampling for smooth edges.
  constexpr int ss = 4;
  Pixmap  img(uint32_t(size), uint32_t(size), TextureFormat::RGBA8);
  auto*   px = reinterpret_cast<uint8_t*>(img.data());
  for(int y=0; y<size; ++y)
    for(int x=0; x<size; ++x) {
      float edge = 0, fill = 0;
      for(int sy=0; sy<ss; ++sy)
        for(int sx=0; sx<ss; ++sx) {
          const float fx = float(x)+(float(sx)+0.5f)/ss, fy = float(y)+(float(sy)+0.5f)/ss;
          if(edgeDist(fx,fy)<=border*0.5f)
            edge += 1;
          else if(inside(fx,fy))
            fill += 1;
          }
      const float cover = edge+fill;
      const float b     = cover>0 ? edge/cover : 0;
      auto* o = px + (y*size+x)*4;
      // Border #ffdfad over a solid #020202 fill.
      o[0] = uint8_t(std::lround(b*255.f + (1-b)*2.f));
      o[1] = uint8_t(std::lround(b*223.f + (1-b)*2.f));
      o[2] = uint8_t(std::lround(b*173.f + (1-b)*2.f));
      o[3] = uint8_t(std::lround(cover/float(ss*ss)*255.f));
      }
  return img;
  }
#endif

void MainWindow::updateCustomCursor() {
#if !defined(__MOBILE_PLATFORM__)
  if(const float scale = Gothic::interfaceScale(this); scale!=cursorScale) {
    cursorScale = scale;
    int hotspot = 0;
    const auto img = makeMenuCursor(scale,hotspot);
    SystemApi::setCustomCursor(img,hotspot,hotspot);
    }
#endif
  }

void MainWindow::resizeEvent(SizeEvent&) {
#if defined(__ANDROID__)
  framePacer.reset();
#endif
  for(auto& i:fence)
    i.wait();
  swapchain.reset();
  if(auto camera = Gothic::inst().camera())
    camera->setViewport(swapchain.w(),swapchain.h());

  if(SystemApi::isFullscreen(hwnd())) {
    setCursorPosition(Point(w()/2,h()/2));
    }

  updateCustomCursor();

  dMouse = Point();
  }

void MainWindow::metricsEvent(DisplayMetricsEvent& event) {
  const auto& margin = event.safeAreaMargins;
  setMargins(margin);
  document.setMargins(margin);
  dialogs.setMargins(margin);
  inventory.setMargins(margin);
  chapter.setMargins(margin);
  rootMenu.setMargins(margin);
#if defined(__MOBILE_PLATFORM__)
  mobileUi.setMargins(margin);
#endif
  update();
  }

void MainWindow::dmaKeyDown(int32_t code) {
  // the mods of Ikarus and LeGo hook the keys of the game (oCGame::HandleEvent), once for a press
  auto* w = Gothic::inst().world();
  if(w==nullptr || rootMenu.isActive() || video.isActive())
    return;
  if(code>0 && code<int32_t(dmaKeysDown.size()) && !dmaKeysDown[size_t(code)]) {
    dmaKeysDown[size_t(code)] = true;
    w->script().dmaKeyState(code,true);
    w->script().dmaKey(code);
    }
  }

void MainWindow::dmaKeyUp(int32_t code) {
  if(code<=0 || code>=int32_t(dmaKeysDown.size()))
    return;
  dmaKeysDown[size_t(code)] = false;
  if(auto* w = Gothic::inst().world())
    w->script().dmaKeyState(code,false);
  }

void MainWindow::mouseDownEvent(MouseEvent &event) {
  onDesktopInput();
  dmaKeyDown(KeyCodec::keyToScanCode(event.button));
  if(document.hasMap() && event.button==Event::ButtonLeft) {
    mapDrag = true;
    return;
    }
  if(event.button<sizeof(mouseP))
    mouseP[event.button]=true;
  auto act     = keycodec.tr(event);
  auto mapping = keycodec.mapping(event);
  flushReleases(releaseLatch.take(uint8_t(act)));
  player.onKeyPressed(act,KeyEvent::K_NoKey,mapping);
  if(event.button==Event::ButtonRight && Gothic::settingsGetI("PATCHES","quickLootMouse")!=0 &&
     !rootMenu.isActive() && !inventory.isActive() && !overview.isActive() && !dialogs.isActive())
    player.quickLoot();
  }

void MainWindow::mouseUpEvent(MouseEvent &event) {
  dmaKeyUp(KeyCodec::keyToScanCode(event.button));
  if(event.button==Event::ButtonLeft)
    mapDrag = false;
  auto act     = keycodec.tr(event);
  auto mapping = keycodec.mapping(event);
  releaseLatch.add({0x10000u+uint32_t(event.button),uint8_t(act),uint8_t(mapping)});
  if(event.button<sizeof(mouseP))
    mouseP[event.button]=false;
  }

void MainWindow::mouseDragEvent(MouseEvent &event) {
  processMouse(event,true);
  }

void MainWindow::mouseMoveEvent(MouseEvent &event) {
  // Gameplay keeps the pointer in the window also when windowed; menus and Alt+Tab release it
  processMouse(event,true);
  }

void MainWindow::onDesktopInput() {
#if defined(OPENGOTHIC_GAMEPAD) && !defined(__MOBILE_PLATFORM__)
  setControllerInput(false);
#endif
  }

void MainWindow::processMouse(MouseEvent& event, bool enable) {
  auto center = Point(w()/2,h()/2);
  // Widget focus stays set in the background, only an active window may take the pointer
  if(enable && event.pos()!=center && isActive()) {
    // The pointer is wherever the UI left it: the first move only brings it back to the center
    if(!mouseResync)
      dMouse += (event.pos()-center);
    mouseResync = false;
    setCursorPosition(center);
    }
  }

void MainWindow::tickMouse(uint64_t dt) {
  if(document.hasMap()) {
    // the mouse drags the map while its button is held, and does not turn the camera
    if(mapDrag)
      document.dragMap(dMouse);
    dMouse = Point();
    return;
    }
  if(rootMenu.isActive() || dialogs.isActive() || inventory.isActive() || overview.isActive()) {
    uiPointer = true;
    }
  else if(uiPointer) {
    // The pointer stays where the UI left it, a dialog that closes and opens again must not move it.
    // Mouse look starts with the next move instead.
    uiPointer   = false;
    dMouse      = Point();
    mouseResync = true;
    }

#if defined(OPENGOTHIC_GAMEPAD)
  if(controllerConnected) {
    dMouse = Point();
    return;
    }
#endif
  auto camera = Gothic::inst().camera();
  if(dialogs.hasContent() || Gothic::inst().isPause() || camera==nullptr || camera->isCutscene()) {
    dMouse = Point();
    return;
    }

  const bool enableMouse = Gothic::inst().settingsGetI("GAME","enableMouse");
  if(enableMouse==0) {
    dMouse = Point();
    return;
    }

  if(dMouse==Point()) {
#if !defined(__MOBILE_PLATFORM__)
    // Touch look never moves the mouse; mobile input paths track their own idle time.
    mouseLookIdle+=dt;
    if(mouseLookIdle>=SwimViewDelayMs && Gothic::settingsGetI("GAME","cameraSwimming")!=0)
      camera->easeToSwimView();
#endif
    return;
    }
  mouseLookIdle=0;

  const bool  camLookaroundInverse = Gothic::inst().settingsGetI("GAME","camLookaroundInverse");
  const float mouseSensitivity     = Gothic::inst().settingsGetF("GAME","mouseSensitivity")/MouseUtil::mouseSysSpeed();
  PointF dpScaled = PointF(float(dMouse.x)*mouseSensitivity,float(dMouse.y)*mouseSensitivity);
  dpScaled.x/=float(w());
  dpScaled.y/=float(h());
  if(camLookaroundInverse)
    dpScaled.y *= -1.f;

  static float mul = 270.f;
  dpScaled *= mul;

  static float psMax = 720.f;
  const float  dtF   = float(dt)/1000.f;
  dpScaled.x = std::clamp(dpScaled.x, -(psMax*dtF), psMax*dtF);
  dpScaled.y = std::clamp(dpScaled.y, -(psMax*dtF), psMax*dtF);

  // Log::d("mouse dMouse   = ", dMouse.x,   ", ", dMouse.y);
  // Log::d("mouse dpScaled = ", dpScaled.x, ", ", dpScaled.y);

  camera->onRotateMouse(PointF(dpScaled.y,-dpScaled.x));
  if(!inventory.isActive()) {
    player.onRotateMouse(-dpScaled.x, -dpScaled.y);
    }

  dMouse = Point();
  }


#if defined(__MOBILE_PLATFORM__)
// The game waits while the player arranges the touch buttons
void MainWindow::setLayoutEditing(bool enabled) {
  if(mobileUi.isLayoutEditing()==enabled)
    return;
  player.clearInput();
  mobileUi.setLayoutEditing(enabled);
  if(enabled)
    Gothic::inst().pushPause(); else
    Gothic::inst().popPause();
  }
#endif

void MainWindow::applySystemWheelSelection(size_t selected,bool touch) {
  const auto toggles=InventoryMenu::systemToggles(touch);
  if(selected>=toggles.size()) return;
  const auto& t=toggles[selected];
  if(t.section==nullptr) {
#if defined(__MOBILE_PLATFORM__)
    setLayoutEditing(true);
#endif
    return;
    }
  Gothic::settingsSetI(t.section,t.key,!Gothic::settingsGetI(t.section,t.key));
  Gothic::flushSettings();
  Feedback::play(Feedback::Effect::Confirm);
  }

#if defined(__MOBILE_PLATFORM__)
void MainWindow::releaseTouchStrafe() {
  if(!touchStrafe)
    return;
  player.onKeyReleased(*touchStrafe,KeyCodec::Mapping::Secondary);
  touchStrafe.reset();
  touchStrafeReleased=false;
  }

bool MainWindow::onTouchWheel(TouchInput::Command command, TouchInput::WheelPhase phase, Point pos) {
  if(phase==TouchInput::WheelPhase::Begin) Feedback::setGamepad(false);
  using Phase=TouchInput::WheelPhase;
  auto& gothic=Gothic::inst();
  auto pl=gothic.player();
  if(phase==Phase::Begin) {
    const auto camera=gothic.camera();
    if(pl==nullptr || gothic.isPause() || gothic.checkLoading()!=Gothic::LoadState::Idle ||
       camera==nullptr || camera->isCutscene() || pl->isDown() ||
       video.isActive() || rootMenu.isActive() || chapter.isActive() || document.isActive() ||
       dialogs.isActive() || inventory.isActive() || console.isActive() ||
       (command==TouchInput::Command::Inventory && sceneLocksUi())) {
      return false;
      }
    player.clearInput();
    touchHeldAction.reset();
    touchTapRelease.reset();
    touchMovementBlocked=true;
    const auto kind=command==TouchInput::Command::Back ? InventoryMenu::WheelKind::System :
                    (command==TouchInput::Command::Inventory ? InventoryMenu::WheelKind::Character : InventoryMenu::WheelKind::Equipment);
    inventory.openWheel(*pl,kind);
    if(!inventory.isWheelOpen()) return false;
    touchWheelOwned=true;
    inventory.beginTouchWheel(pos);
    return true;
    }
  if(!touchWheelOwned) return false;
  if(phase==Phase::Move) {
    if(inventory.isWheelOpen()) inventory.touchWheelMove(pos,Application::tickCount());
    return true;
    }
  const auto selected=inventory.isWheelOpen() ? inventory.wheelSelection() : size_t(-1);
  if(inventory.isWheelOpen()) inventory.close();
  touchWheelOwned=false;
  player.clearInput();
  touchMovementBlocked=true;
  if(phase!=Phase::Apply || selected==size_t(-1) || pl==nullptr || pl->isDown() || gothic.isPause() ||
     gothic.checkLoading()!=Gothic::LoadState::Idle || rootMenu.isActive() || video.isActive() ||
     chapter.isActive() || document.isActive() || dialogs.isActive() || console.isActive()) return true;
  if(command==TouchInput::Command::Weapon) {
    Feedback::play(Feedback::Effect::Confirm);
    applyEquipmentWheel(selected);
    }
  else if(command==TouchInput::Command::Back) {
    applySystemWheelSelection(selected,true);
    }
  else {
    onTouchCommand(selected==0 ? TouchInput::Command::Stats : TouchInput::Command::Journal,true);
    }
  return true;
  }

void MainWindow::onTouchCommand(TouchInput::Command command, bool pressed) {
  if(pressed) Feedback::setGamepad(false);
  Event::KeyType key = Event::K_NoKey;
  const bool uiActive = video.isActive() || rootMenu.isActive() || chapter.isActive() ||
                        document.isActive() || dialogs.isActive() || inventory.isActive() || overview.isActive();
  if(command==TouchInput::Command::Stats || command==TouchInput::Command::Journal) {
    auto& gothic = Gothic::inst();
    auto* pl     = gothic.player();
    auto* camera = gothic.camera();
    if(!pressed || uiActive || console.isActive() || pl==nullptr || pl->isDown() || gothic.isPause() ||
       gothic.checkLoading()!=Gothic::LoadState::Idle || camera==nullptr || camera->isCutscene() || sceneLocksUi()) {
      return;
      }
    const bool stats = command==TouchInput::Command::Stats;
    clearInput();
    touchHeldAction.reset();
    touchTapRelease.reset();
    touchMovementBlocked = true;
    rootMenu.setMenu(stats ? "MENU_STATUS" : "MENU_LOG",stats ? KeyCodec::Status : KeyCodec::Log);
    rootMenu.showVersion(false);
    rootMenu.setPlayer(*pl);
    return;
    }
  if(inventory.isOpen()==InventoryMenu::State::LockPicking && !rootMenu.isActive() && !dialogs.isActive()) {
    // Lock turns are interaction actions, not inventory navigation or remappable keyboard keys.
    if(pressed) {
      auto action=KeyCodec::Idle;
      if(command==TouchInput::Command::Left)
        action=KeyCodec::Left;
      else if(command==TouchInput::Command::Right)
        action=KeyCodec::Right;
      else if(command==TouchInput::Command::Back || command==TouchInput::Command::Down)
        action=KeyCodec::Back;
      if(action!=KeyCodec::Idle) {
        player.onKeyPressed(action,Event::K_NoKey,KeyCodec::Mapping::Secondary);
        // Picking is immediate; do not leave movement held when the chest opens or picking ends.
        player.releaseControllerKey(action,true);
        }
      }
    return;
    }
  if(command==TouchInput::Command::DeleteSave) {
    if(pressed && rootMenu.canRequestDeleteSave() && !video.isActive() && !chapter.isActive() &&
       !document.isActive() && !dialogs.isActive() && !inventory.isActive() && !console.isActive())
      rootMenu.requestDeleteSave("Accept (bottom-right): delete    Back (top-right): cancel");
    return;
    }
  if(command==TouchInput::Command::Keyboard) {
    if(pressed && rootMenu.isActive()) rootMenu.showCheatKeyboard();
    return;
    }
  if(command==TouchInput::Command::Console) {
    if(pressed && !uiActive && !console.isActive()) onMarvinKey<Event::K_F2>();
    return;
    }
  if(command==TouchInput::Command::QuickSave || command==TouchInput::Command::QuickLoad) {
    auto& gothic=Gothic::inst();
    const auto camera=gothic.camera();
    if(!pressed || uiActive || console.isActive() || gothic.isPause() || gothic.world()==nullptr ||
       gothic.checkLoading()!=Gothic::LoadState::Idle || camera==nullptr || camera->isCutscene() ||
       gothic.world()->isCutsceneLock() || !Gothic::settingsGetI("GAME","useQuickSaveKeys")) return;
    if(command==TouchInput::Command::QuickSave) {
      if(gothic.isInGameAndAlive()) gothic.quickSave();
      }
    else gothic.quickLoad();
    return;
    }
  if(command==TouchInput::Command::SneakOn || command==TouchInput::Command::SneakOff ||
     command==TouchInput::Command::FirstPerson || command==TouchInput::Command::LookBehind) {
    auto camera=Gothic::inst().camera();
    if(command==TouchInput::Command::LookBehind && !pressed) {
      player.releaseControllerKey(KeyCodec::LookBack,true);
      if(camera) camera->setLookBack(false);
      return;
      }
    auto pl=Gothic::inst().player();
    if(!pressed || uiActive || console.isActive() || Gothic::inst().isPause() || pl==nullptr || pl->isDown() ||
       pl->interactive()!=nullptr || camera==nullptr || camera->isCutscene() ||
       Gothic::inst().checkLoading()!=Gothic::LoadState::Idle) return;
    if(command==TouchInput::Command::FirstPerson) camera->setFirstPerson(!camera->isFirstPerson());
    else if(command==TouchInput::Command::LookBehind)
      player.onKeyPressed(KeyCodec::LookBack,Event::K_NoKey,KeyCodec::Mapping::Secondary);
    else player.setSneaking(command==TouchInput::Command::SneakOn);
    return;
    }
  if(command==TouchInput::Command::HealthPotion || command==TouchInput::Command::ManaPotion) {
    auto& gothic=Gothic::inst();
    auto pl=gothic.player();
    auto camera=gothic.camera();
    if(!pressed || uiActive || console.isActive() || gothic.isPause() || pl==nullptr || pl->isDown() ||
       camera==nullptr || camera->isCutscene() || gothic.checkLoading()!=Gothic::LoadState::Idle ||
       gothic.world()->isCutsceneLock()) return;
    if(command==TouchInput::Command::HealthPotion) gothic.world()->script().playerHotLameHeal(*pl);
    else gothic.world()->script().playerHotLamePotion(*pl);
    return;
    }
  if(command==TouchInput::Command::Bow) {
    // The bow key draws the bow or crossbow, or puts it away when it is drawn
    auto pl=Gothic::inst().player();
    if(!pressed)
      player.onKeyReleased(KeyCodec::WeaponBow,KeyCodec::Mapping::Secondary);
    else if(!uiActive && !Gothic::inst().isPause() && pl!=nullptr && !pl->isDown())
      player.onKeyPressed(KeyCodec::WeaponBow,Event::K_NoKey,KeyCodec::Mapping::Secondary);
    return;
    }
  if(command==TouchInput::Command::StrafeLeft || command==TouchInput::Command::StrafeRight) {
    // Held like the strafe keys, on the secondary mapping so a keyboard keeps its own
    const auto action=command==TouchInput::Command::StrafeLeft ? KeyCodec::Left : KeyCodec::Right;
    auto pl=Gothic::inst().player();
    if(!pressed) {
      if(touchStrafe!=action)
        return;
      touchStrafeReleased=true;
      if(Application::tickCount()>=touchStrafeUntil)
        releaseTouchStrafe();
      return;
      }
    if(!uiActive && !Gothic::inst().isPause() && pl!=nullptr && !pl->isDown()) {
      releaseTouchStrafe();
      player.onKeyPressed(action,Event::K_NoKey,KeyCodec::Mapping::Secondary);
      touchStrafe         = action;
      touchStrafeUntil    = Application::tickCount()+TouchStrafeTapMs;
      touchStrafeReleased = false;
      }
    return;
    }
  if(command==TouchInput::Command::Block) {
    if(!pressed)
      player.controllerCombat(1,false);
    else if(!uiActive && !Gothic::inst().isPause() && !player.isClassicCombat())
      player.controllerCombat(1,true);
    return;
    }
  if(command==TouchInput::Command::LockTarget) {
    if(pressed && !uiActive && !Gothic::inst().isPause())
      player.toggleTargetLock();
    return;
    }
  if(command==TouchInput::Command::TapAccept) {
    if(pressed && !uiActive && !Gothic::inst().isPause()) {
      const auto pl=Gothic::inst().player();
      if(pl!=nullptr && (pl->weaponState()==WeaponState::Bow || pl->weaponState()==WeaponState::CBow)) {
        player.controllerCombat(0,true);
        player.controllerCombat(0,false);
        return;
        }
      KeyEvent event(Event::K_LControl,Event::M_NoModifier,Event::KeyDown);
      touchTapRelease = KeyCodec::ActionMapping{keycodec.tr(event),keycodec.mapping(event)};
      keyDownEvent(event);
      }
    return;
    }
  if(command==TouchInput::Command::Accept && !uiActive && !Gothic::inst().isPause()) {
    const auto pl=Gothic::inst().player();
    if(pl!=nullptr && (pl->weaponState()==WeaponState::Bow || pl->weaponState()==WeaponState::CBow)) {
      player.controllerCombat(0,pressed);
      return;
      }
    }
  if(command==TouchInput::Command::Accept && !pressed && touchHeldAction) {
    const auto pl=Gothic::inst().player();
    // A short unarmed tap can press and release between ticks; let interaction consume it first.
    if(!uiActive && pl!=nullptr && pl->weaponState()==WeaponState::NoWeapon)
      touchTapRelease=touchHeldAction;
    else
      player.onKeyReleased(touchHeldAction->action,touchHeldAction->mapping);
    touchHeldAction.reset();
    return;
    }
  if(command==TouchInput::Command::Accept && !uiActive) {
    // A suppressed hold must not release an action owned by another input device.
    if(!pressed) return;
    const auto pl=Gothic::inst().player();
    const auto ws=pl!=nullptr ? pl->weaponState() : WeaponState::NoWeapon;
    if(!player.isClassicCombat() && (ws==WeaponState::Fist || ws==WeaponState::W1H || ws==WeaponState::W2H) &&
       player.focus().npc==nullptr)
      return;
    }
  // Swimming uses analog movement and never turns stick directions into combat keys.
  if(auto pl=Gothic::inst().player(); !uiActive && command<=TouchInput::Command::Right &&
     pl!=nullptr && (pl->isSwim() || pl->isDive()))
    return;
  // Locked movement uses the analog stick, except for classic ACTION + direction attacks.
  if(!uiActive && command<=TouchInput::Command::Right && player.lockedTarget()!=nullptr &&
     !(player.isClassicCombat() && player.isPressed(KeyCodec::ActionGeneric)))
    return;
  // A direction held while closing a menu must return to neutral before moving the player.
  if(!uiActive && touchMovementBlocked && pressed && command<=TouchInput::Command::Right)
    return;
  if(uiActive && !inventory.isActive() && (command==TouchInput::Command::Left || command==TouchInput::Command::Right)) {
    if(pressed) controllerUiKey(command==TouchInput::Command::Right ? Event::K_Right : Event::K_Left,false,true);
    return;
    }
  switch(command) {
    case TouchInput::Command::Up:        key = Event::K_Up;       break;
    case TouchInput::Command::Down:      key = Event::K_Down;     break;
    case TouchInput::Command::Left:      key = Event::K_Left;     break;
    case TouchInput::Command::Right:     key = Event::K_Right;    break;
    case TouchInput::Command::Accept:    key = uiActive ? Event::K_Return : Event::K_LControl; break;
    case TouchInput::Command::Back:      key = Event::K_ESCAPE;   break;
    case TouchInput::Command::Jump:      key = Event::K_LAlt;     break;
    case TouchInput::Command::Weapon:    key = Event::K_Space;    break;
    case TouchInput::Command::Inventory: key = Event::K_Tab;      break;
    case TouchInput::Command::LockTarget:
    case TouchInput::Command::SneakOn:
    case TouchInput::Command::SneakOff:
    case TouchInput::Command::FirstPerson:
    case TouchInput::Command::LookBehind:
    case TouchInput::Command::QuickSave:
    case TouchInput::Command::QuickLoad:
    case TouchInput::Command::DeleteSave:
    case TouchInput::Command::Keyboard:
    case TouchInput::Command::Console:
    case TouchInput::Command::HealthPotion:
    case TouchInput::Command::ManaPotion:
    case TouchInput::Command::Bow:
    case TouchInput::Command::Stats:
    case TouchInput::Command::Journal:
    case TouchInput::Command::StrafeLeft:
    case TouchInput::Command::StrafeRight:
    case TouchInput::Command::Block:
    case TouchInput::Command::TapAccept: return;
    }
  KeyEvent event(key,Event::M_NoModifier,pressed ? Event::KeyDown : Event::KeyUp);
  if(command==TouchInput::Command::Jump && !pressed && !uiActive && keycodec.tr(event)==KeyCodec::Jump) {
    // Match gamepad Jump: consume a short tap before releasing it after the movement tick.
    player.releaseControllerKey(KeyCodec::Jump);
    return;
    }
  if(command==TouchInput::Command::Accept && pressed && !uiActive)
    touchHeldAction = KeyCodec::ActionMapping{keycodec.tr(event),keycodec.mapping(event)};
  if(pressed)
    keyDownEvent(event); else
    keyUpEvent(event);
  }
#endif

void MainWindow::onSettings() {
#if defined(__MOBILE_PLATFORM__)
  mobileUi.setDebugOverlay(Gothic::settingsGetI("DEBUG", "touchControls")!=0);
  mobileUi.setButtonStyle(Gothic::settingsGetI("GAME", "touchLabels")!=0,
                          std::clamp(Gothic::settingsGetF("GAME", "touchOpacity"),0.f,1.f));
  if(!mobileUi.isLayoutEditing())
    mobileUi.setLayout(Gothic::settingsGetS("GAME", "touchLayout"));
#if defined(__ANDROID__)
  if(controllerConnected) mobileUi.setDebugOverlay(false);
#endif
#endif
#if defined(__ANDROID__)
  const auto displayMode = Gothic::settingsGetS("VIDEO", "displayMode");
  const bool requestHdr = displayMode!="sdr" &&
      device.properties().hasAttachFormat(TextureFormat::RGBA16F) &&
      device.properties().hasSamplerFormat(TextureFormat::RGBA16F);
  if(requestHdr!=hdrRequested) {
    device.waitIdle();
    swapchain.setHdr(requestHdr);
    hdrRequested = requestHdr;
    }
#endif
  CpuTrace::setEnabled(Gothic::settingsGetI("DEBUG", "cpuProfile")!=0);
  Feedback::setEnabled(Gothic::settingsGetI("GAME", "vibration")!=0);
  const bool gpuProfiling = Gothic::settingsGetI("DEBUG", "gpuProfile")!=0;
  if(profileGpu!=gpuProfiling) {
    profileGpu = gpuProfiling;
    gpuProfileFrames = 0;
    gpuProfileAttempts = 0;
    gpuProfileLog.close();
    if(profileGpu) {
      gpuProfileLog.clear();
      gpuProfileLog.open("gpu-profile.csv",std::ios::trunc);
      gpuProfileLog.imbue(std::locale::classic());
      gpuProfileLog << "frame,pass,milliseconds\n" << std::fixed << std::setprecision(6);
      gpuProfileLog.flush();
      if(!gpuProfileLog)
        Log::e("Unable to open gpu-profile.csv; GPU profiling disabled");
      }
    }
  const bool enabled = Gothic::settingsGetI("GAME", "showFps")!=0;
  if(showFps!=enabled) {
    showFps = enabled;
    fpsOverlayUpdated = 0;
    update();
    }
  const auto zMaxFps = Gothic::settingsFpsLimit();
  maxFps = uint32_t(std::max(0,zMaxFps));
  }

void MainWindow::mouseWheelEvent(MouseEvent &event) {
  // Windows can scroll an inactive window under the pointer
  if(!isActive())
    return;
  if(document.hasMap()) {
    document.zoomMap(event.delta);
    return;
    }
  if(auto camera = Gothic::inst().camera())
    camera->changeZoom(event.delta);
  }

// [PATCHES] sprintLeftShift: sprinting on the left shift key, and what the game has there, walking, on the right one.
// For the game only, menus and text see the keys as they are
static void swapShifts(KeyEvent& e) {
  if(Gothic::settingsGetI("PATCHES","sprint")==0 || Gothic::settingsGetI("PATCHES","sprintLeftShift")==0)
    return;
  auto& key = const_cast<Event::KeyType&>(e.key); // the event is ours, the field is only closed to widgets
  if(key==Event::K_LShift)
    key = Event::K_RShift;
  else if(key==Event::K_RShift)
    key = Event::K_LShift;
  }

// false if the key is not taken: nothing on it, or something else than the game has the keyboard
bool MainWindow::useNumberSlot(int slot) {
  auto* pl = Gothic::inst().player();
  if(pl==nullptr || Gothic::inst().isPause() || Gothic::inst().checkLoading()!=Gothic::LoadState::Idle ||
     rootMenu.isActive() || video.isActive() || chapter.isActive() || document.isActive() ||
     (dialogs.isActive() && !(player.drawsInTalk() && dialogs.isTalking())) ||
     inventory.isActive() || overview.isActive() || console.isActive() || sceneLocksUi())
    return false;
  player.cancelWalkTo();
  Item* it = NumberSlots::resolve(*pl,slot);
  if(it==nullptr)
    return false;
  if(slotKey!=Event::K_NoKey) // held: the key repeats
    return true;
  if(pl->isDown() || pl->isInAir() || pl->isSlide() || pl->interactive()!=nullptr || pl->world().isControlled(*pl) ||
     pl->bodyStateMasked()==BS_UNCONSCIOUS || pl->bodyStateMasked()==BS_LIE)
    return true;

  const size_t cls    = it->clsId();
  const auto   flags  = ItmFlags(it->mainFlag());
  const bool   weapon = (flags & (ITM_CAT_NF|ITM_CAT_FF))!=0;
  const bool   spell  = it->isSpellOrRune();
  if(dialogs.isActive()) {
    // [PATCHES] drawInTalk: in a talk only weapons and spells, the key of a potion or of food does nothing
    if((!weapon && !spell) || !player.canDrawInTalk(*pl) || !pl->isAiQueueTalkOnly())
      return true;
    pl->stopDlgGestures();
    }
  if(spell) {
    // drawn as the game draws it, from a spell slot
    if(!it->isEquipped())
      pl->useItem(cls);
    auto* ready = pl->getItem(cls);
    if(ready!=nullptr && ready->isEquipped() && ready->slot()>=3 && ready->slot()<=10)
      slotAction = KeyCodec::Action(KeyCodec::WeaponMage3+(ready->slot()-3));
    }
  else if(weapon && it->isEquipped()) {
    slotAction = (flags & ITM_CAT_NF) ? KeyCodec::WeaponMele : KeyCodec::WeaponBow;
    }
  else {
    // one press does it all, as the keys of the game do: what is in the hand is put away at once, not over a second
    // press, and a weapon that had to be put on first is drawn
    if(pl->weaponState()!=WeaponState::NoWeapon) {
      pl->stopAnim("");
      pl->closeWeapon(true);
      }
    pl->useItem(cls);
    auto* ready = pl->getItem(cls);
    if(weapon && ready!=nullptr && ready->isEquipped())
      slotAction = (flags & ITM_CAT_NF) ? KeyCodec::WeaponMele : KeyCodec::WeaponBow;
    }
  if(slotAction!=KeyCodec::Idle)
    player.onKeyPressed(slotAction,Event::K_NoKey,KeyCodec::Mapping::Primary);
  return true;
  }

void MainWindow::keyDownEvent(KeyEvent &event) {
  onDesktopInput();
  // [PATCHES] numberSlots: a filled slot takes its key before the game and the hooks of mods see it
  if(const int slot = NumberSlots::slotOf(event.key); slot>=0 && NumberSlots::enabled() && useNumberSlot(slot)) {
    slotKey = event.key;
    event.accept();
    return;
    }
  if(!dialogs.wantsText())
    dmaKeyDown(KeyCodec::keyToScanCode(event.key));
  if(event.key==Event::K_ESCAPE) {
    auto* w = Gothic::inst().world();
    escClosesScriptMap = w!=nullptr && !rootMenu.isActive() && w->script().isScriptMapOpen();
    }

  if(video.isActive()){
    event.accept();
    video.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&video;
      return;
      }
    }

  if(rootMenu.isActive()) {
    event.accept();
    rootMenu.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&rootMenu;
      return;
      }
    }

  if(chapter.isActive()){
    event.accept();
    chapter.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&chapter;
      return;
      }
    }

  if(document.isActive()){
    event.accept();
    document.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&document;
      return;
      }
    }

  if(dialogs.isActive()){
    event.accept();
    dialogs.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&dialogs;
      return;
      }
    }

  if(inventory.isActive()){
    event.accept();
    inventory.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&inventory;
      return;
      }
    }
  if(overview.isActive()){
    event.accept();
    overview.keyDownEvent(event);
    if(event.isAccepted()){
      uiKeyUp=&overview;
      return;
      }
    }
  uiKeyUp=nullptr;

  swapShifts(event);
  auto act     = keycodec.tr(event);
  auto mapping = keycodec.mapping(event);
#if defined(__ANDROID__)
  if(event.key==Event::K_Return)
    act = KeyCodec::ActionGeneric;
#endif
  if(event.key==Event::K_RShift && Gothic::settingsGetI("PATCHES","sprint")!=0) {
    player.setSprint(true);
    event.accept();
    return;
    }
  // auto repeat: the key is still held, nothing is pressed anew
  if(event.key!=Event::K_NoKey && releaseLatch.cancel(uint32_t(event.key),uint8_t(act))) {
    event.accept();
    return;
    }
  flushReleases(releaseLatch.take(uint8_t(act)));
  if(event.key==Event::K_G)
    player.quickLoot();
  if(event.key==Event::K_R && (event.modifier & Event::M_Ctrl) && (event.modifier & Event::M_Alt) && PatchHud::resetDeaths()) {
    event.accept();
    return;
    }
  if(event.key==Event::K_Y && act==KeyCodec::Idle && Gothic::settingsGetI("PATCHES","speedFreak")!=0) {
    // Ninja patch SpeedFreak (Spine 535): a key lets the game run faster, with its message and its default of three
    if(auto g = Gothic::inst().gameSession()) {
      const int  mul = std::max(1,Gothic::settingsGetI("PATCHES","speedFreakMultiplier"));
      const bool on  = g->timeMultiplyer()!=float(mul);
      g->setTimeMultiplyer(on ? float(mul) : 1.f);
      Gothic::inst().onPrint(on ? std::string_view(string_frm("SOUTHPARK (x",mul,")")) : "SOUTHPARK off");
      }
    }
  player.onKeyPressed(act,event.key,mapping);

  // no picture of a world that is not there yet: screenshoot() returns an empty image
  if(event.key==Event::K_F11 && Gothic::inst().worldView()!=nullptr && Gothic::inst().camera()!=nullptr) {
    auto tex = renderer.screenshoot(cmdId, Size(int(swapchain.w()),int(swapchain.h())));
    auto pm  = device.readPixels(textureCast<const Texture2d&>(tex));
    // by date and time, so that the next picture does not take the place of this one
    const std::time_t now = std::time(nullptr);
    std::tm           tm  = {};
#if defined(_WIN32)
    localtime_s(&tm,&now);
#else
    localtime_r(&now,&tm);
#endif
    char stamp[64] = "screenshot";
    std::strftime(stamp,sizeof(stamp),"screenshot_%Y-%m-%d_%H-%M-%S",&tm);
    std::string name = std::string(stamp)+".png";
    for(int i=2; std::filesystem::exists(name); ++i)
      name = std::string(stamp)+"_"+std::to_string(i)+".png";
    pm.save(name.c_str());
    Gothic::inst().onPrint(name);
    }
  event.accept();
  }

void MainWindow::keyRepeatEvent(KeyEvent& event) {
  if(uiKeyUp==&video){
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&rootMenu){
    rootMenu.keyRepeatEvent(event);
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&chapter){
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&document){
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&dialogs){
    dialogs.keyRepeatEvent(event);
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&overview && overview.isActive()){
    const auto act = keycodec.tr(event);
    if(act==KeyCodec::Forward || act==KeyCodec::Back || act==KeyCodec::Left || act==KeyCodec::Right ||
       event.key==Event::K_Up || event.key==Event::K_Down)
      overview.keyDownEvent(event);
    }
  if(uiKeyUp==&inventory){
    inventory.keyRepeatEvent(event);
    if(event.isAccepted())
      return;
    }
  }

void MainWindow::keyUpEvent(KeyEvent &event) {
  if(slotKey!=Event::K_NoKey && event.key==slotKey) {
    if(slotAction!=KeyCodec::Idle)
      player.onKeyReleased(slotAction,KeyCodec::Mapping::Primary);
    slotKey    = Event::K_NoKey;
    slotAction = KeyCodec::Idle;
    event.accept();
    return;
    }
  dmaKeyUp(KeyCodec::keyToScanCode(event.key));
  if(event.key==(Gothic::settingsGetI("PATCHES","sprintLeftShift")!=0 ? Event::K_LShift : Event::K_RShift))
    player.setSprint(false);
  if(uiKeyUp==&video){
    video.keyUpEvent(event);
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&rootMenu){
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&chapter){
    chapter.keyUpEvent(event);
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&document){
    document.keyUpEvent(event);
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&dialogs){
    dialogs.keyUpEvent(event);
    if(event.isAccepted())
      return;
    }
  if(uiKeyUp==&overview){
    uiKeyUp=nullptr;
    return;
    }
  if(uiKeyUp==&inventory){
    inventory.keyUpEvent(event);
    if(event.isAccepted())
      return;
    }


  swapShifts(event);
  auto act     = keycodec.tr(event);
  auto mapping = keycodec.mapping(event);
#if defined(__ANDROID__)
  if(event.key==Event::K_Return && uiKeyUp==nullptr)
    act = KeyCodec::ActionGeneric;
#endif

  if(sceneLocksUi() && (act==KeyCodec::Escape || act==KeyCodec::Log || act==KeyCodec::Status || act==KeyCodec::Inventory)) {
    clearInput();
    return;
    }

  if(act==KeyCodec::Escape && escClosesScriptMap) {
    // CoM takes Esc out of the key buffer of the engine: it closes the map instead of opening the menu
    escClosesScriptMap = false;
    if(auto* w = Gothic::inst().world())
      w->script().closeScriptMap();
    clearInput();
    return;
    }

  // [PATCHES] allView: one screen for the three keys
  if((act==KeyCodec::Inventory || act==KeyCodec::Status || act==KeyCodec::Log) && OverviewMenu::enabled() &&
     !dialogs.isActive() && !inventory.isActive() && !rootMenu.isActive()) {
    auto pl = Gothic::inst().player();
    if(pl!=nullptr && !pl->isDown()) {
      overview.open(*pl, act==KeyCodec::Inventory ? OverviewMenu::T_Inventory :
                         (act==KeyCodec::Status ? OverviewMenu::T_Character : OverviewMenu::T_Quests));
      clearInput();
      releaseLatch.add({uint32_t(event.key),uint8_t(act),uint8_t(mapping)});
      return;
      }
    }

  std::string_view menuEv;
  if(act==KeyCodec::Escape)
    menuEv = Gothic::inst().menuMain();
  else if(act==KeyCodec::Log)
    menuEv = "MENU_LOG";
  else if(act==KeyCodec::Status)
    menuEv = "MENU_STATUS";

  if(!menuEv.empty()) {
    rootMenu.setMenu(menuEv,act);
    rootMenu.showVersion(act==KeyCodec::Escape);
    if(auto pl = Gothic::inst().player())
      rootMenu.setPlayer(*pl);
    clearInput();
    }
  else if(act==KeyCodec::Inventory && !dialogs.isActive()) {
    if(inventory.isActive()) {
      inventory.close();
      } else {
      auto pl = Gothic::inst().player();
      if(pl!=nullptr)
        inventory.open(*pl);
      }
    clearInput();
    }
  releaseLatch.add({uint32_t(event.key),uint8_t(act),uint8_t(mapping)});
  }

void MainWindow::flushReleases(const std::vector<ReleaseLatch::Release>& releases) {
  for(auto& r:releases)
    player.onKeyReleased(KeyCodec::Action(r.action),KeyCodec::Mapping(r.mapping));
  }

void MainWindow::focusEvent(FocusEvent &event) {
#if defined(__ANDROID__)
  framePacer.reset();
#endif
#if defined(OPENGOTHIC_GAMEPAD)
  controllerFocused=event.in;
  if(!event.in) {
    resumeAnalogAfterSave=false;
    clearInput();
    controllerBindings.reset(controllerButtons);
    if(inventory.isWheelOpen()) inventory.close();
    wheelHeldMask=0;
    }
#endif
  if(!event.in)
    return;
  dMouse = Point();
  setCursorPosition(Point(w()/2,h()/2));
  }

void MainWindow::paintFocus(Painter& p, const Focus& focus, const Matrix4x4& vp) {
  if(!focus || dialogs.isActive())
    return;

  const float scale = Gothic::interfaceScale(this);
  auto        world = Gothic::inst().world();
  auto        pl    = world==nullptr ? nullptr : world->player();
  if(pl==nullptr)
    return;

  auto pw  = 1.f;
  auto pos = focus.displayPosition();
  vp.project(pos.x,pos.y,pos.z,pw);

  if(pw<=0.f)
    return;

  pos /= pw;

  int   ix  = int((0.5f*pos.x+0.5f)*float(w()));
  int   iy  = int((0.5f*pos.y+0.5f)*float(h()));
  auto& fnt = Resources::font(scale);

  const bool locked=focus.npc!=nullptr && player.lockedTarget()==focus.npc;
  // [PATCHES] ownedHint: what the action key would steal says so before it is pressed
  bool owned = false;
  if(Gothic::settingsGetI("PATCHES","ownedHint")!=0) {
    if(focus.item!=nullptr)
      owned = Property::isOwned(*pl,*focus.item);
    else if(focus.interactive!=nullptr && focus.interactive->isContainer() &&
            focus.interactive->inventory().iterator(Inventory::T_Ransack).isValid())
      owned = Property::isOwned(*pl,*focus.interactive);
    }
  string_frm name(focus.displayName(),locked?" (locked)":"",owned?UiText::tr(" (owned)"):std::string_view());
  auto tsize = fnt.textSize(name);
  ix-=tsize.w/2;
  if(iy<tsize.h)
    iy = tsize.h;
  if(iy>h())
    iy = h();
  if(uint32_t c=0; focus.npc!=nullptr && !focus.npc->isDead() && world->script().dmaFocusColor(*pl,*focus.npc,c)) {
    const Color tint(float((c>>16)&0xFF)/255.f, float((c>>8)&0xFF)/255.f, float(c&0xFF)/255.f, 1.f);
    fnt.tinted(tint).drawText(p,ix,iy,name);
    }
  else if(owned) {
    fnt.tinted(Color(1.f,0.35f,0.3f,1.f)).drawText(p,ix,iy,name);
    }
  else {
    fnt.drawText(p,ix,iy,name);
    }

  if(focus.npc!=nullptr && !focus.npc->isDead() &&
     !(focus.npc->handle().aivar[15]!=0 && world->script().dmaHidesPartyFocus())) {   // CoM: no bar for the companions
    float hp = float(focus.npc->attribute(ATR_HITPOINTS))/float(focus.npc->attribute(ATR_HITPOINTSMAX));
    drawBar(p,modBar(world->script().dmaFocusBar(*focus.npc),barHp), w()/2,std::max(10,margins().top), hp, AlignHCenter|AlignTop);
    }

  const int foc = Gothic::settingsGetI("GAME","highlightMeleeFocus");
  if(focus.npc!=nullptr  &&
     (foc==1 || foc==3) &&
     player.isPressed(KeyCodec::ActionGeneric) &&
     pl->weaponState()!=WeaponState::NoWeapon &&
     pl->weaponState()!=WeaponState::Fist) {
    auto tr = vp;
    tr.mul(focus.npc->transform());

    const auto b    = focus.npc->bounds();
    const auto bbox = b.bbox; //focus.npc->bBox();

    Vec3 bx[] = {
      {bbox[0].x, bbox[0].y, bbox[0].z},
      {bbox[1].x, bbox[0].y, bbox[0].z},
      {bbox[1].x, bbox[1].y, bbox[0].z},
      {bbox[0].x, bbox[1].y, bbox[0].z},
      {bbox[0].x, bbox[0].y, bbox[1].z},
      {bbox[1].x, bbox[0].y, bbox[1].z},
      {bbox[1].x, bbox[1].y, bbox[1].z},
      {bbox[0].x, bbox[1].y, bbox[1].z},
      };

    int min[2]={ix,iy-20}, max[2]={ix,iy-20};
    for(int i=0; i<8; ++i) {
      tr.project(bx[i]);
      int x = int((bx[i].x*0.5f+0.5f)*float(w()));
      int y = int((bx[i].y*0.5f+0.5f)*float(h()));
      min[0] = std::min(x,min[0]);
      min[1] = std::min(y,min[1]);
      max[0] = std::max(x,max[0]);
      max[1] = std::max(y,max[1]);
      }

    paintFocus(p,Rect(min[0],min[1],max[0]-min[0],max[1]-min[1]));
    }

  // focusImg
  /*
  if(auto pl = focus.interactive){
    pl->marchInteractives(p,vp,w(),h());
    }*/
  }

void MainWindow::paintFocus(Painter& p, Rect rect) {
  if(focusImg==nullptr)
    return;
  const int w2 = focusImg->w();
  const int h2 = focusImg->h();
  const int w  = w2/2;
  const int h  = h2/2;

  if(rect.w<w) {
    int dw = w-rect.w;
    rect.x -= dw/2;
    rect.w += dw;
    }
  if(rect.h<h) {
    int dh = h-rect.h;
    rect.y -= dh/2;
    rect.h += dh;
    }

  p.setBrush(Brush(*focusImg,Painter::Add));
  p.drawRect(rect.x,         rect.y,         w,h, 0,0, w, h);
  p.drawRect(rect.x+rect.w-w,rect.y,         w,h, w,0, w2,h);
  p.drawRect(rect.x,         rect.y+rect.h-h,w,h, 0,h, w, h2);
  p.drawRect(rect.x+rect.w-w,rect.y+rect.h-h,w,h, w,h, w2,h2);
  }

Size MainWindow::playerBarSize() const {
  if(barBack==nullptr)
    return Size();
  const float scale = Gothic::interfaceScale(this);
  const float width = 200.f*scale*float(std::min(w(),800))/800.f;
  const float height = float(barBack->h())*width/float(std::max(barBack->w(),1));
  return Size(int(width),int(height));
  }

// Level, learning points and the way to the next level, at the top right ("Union XP Bar" of the Spine patches)
void MainWindow::paintXpBar(Painter& p, const Npc& pl) {
  const float scale = Gothic::interfaceScale(this);
  auto&       fnt   = Resources::font(scale);
  const int   exp   = pl.experience(), next = pl.experienceNext(), level = pl.level();
  // Gothic 2: the next level is at (level+2)*(level+1)*250 experience
  int         prev  = (level+1)*level*250;
  if(prev>=next)
    prev = 0;
  const float v     = float(exp-prev)/float(std::max(1,next-prev));

  const int   pad   = std::max(10, margins().right);
  const int   top   = std::max(10, margins().top) + fnt.pixelSize()*2;
  drawBar(p,barMisc, w()-pad, top, v, AlignRight | AlignTop);

  string_frm txt("LVL ",level,"  LP ",pl.learningPoints(),"  XP ",exp," / ",next);
  fnt.drawText(p, w()-pad-fnt.textSize(txt).w, top-fnt.pixelSize()/4, txt);
  }

// The displays of the Spine patches, see PatchHud
void MainWindow::paintPatches(Painter& p, World& world, Npc& pl, const Focus& focus) {
  patchHud.countDeaths(&pl);
  if(rootMenu.isActive())
    return;

  PatchHud::View view;
  view.w     = w();
  view.h     = h();
  view.left  = margins().left;
  view.top   = margins().top;
  view.right = margins().right;
  view.scale = Gothic::interfaceScale(this);

  auto* camera = Gothic::inst().camera();
  if(player.isPressed(KeyCodec::LocateItems) && camera!=nullptr && Gothic::settingsGetI("PATCHES","itemLocator")!=0)
    PatchHud::paintItemLocator(p,world,pl,camera->viewProj(),view);

  // [PATCHES] darkSight: while sneaking, a bar says how far a human would see the hero, full as by day
  if(const int dark = Gothic::settingsGetI("PATCHES","darkSight");
     dark>0 && bool(pl.walkMode() & WalkBit::WM_Sneak) && !inventory.isActive() && !dialogs.isActive()) {
    const float lit = pl.lightExposure();
    const float v   = Visibility::sightFactor(lit, lit, Visibility::Eyes::Human, true, float(dark)*0.01f);
    drawBar(p,barMisc, w()/2, h()-std::max(10,margins().bottom)-playerBarSize().h*3, v, AlignHCenter | AlignBottom);
    }

  if(Gothic::settingsGetI("PATCHES","compass")!=0 && !inventory.isActive() && !overview.isActive() && !dialogs.isActive()) {
    auto       right = view;
    const int  text  = Resources::font(view.scale).pixelSize();
    // below the experience bar and the clock, which have the corner already
    if(Gothic::settingsGetI("PATCHES","xpBar")!=0)
      right.top = std::max(10,view.top)+text*2+playerBarSize().h;
    else if(Gothic::inst().doClock())
      right.top += 5+text;
    PatchHud::paintCompass(p,pl,right);
    }

  if(Gothic::settingsGetI("PATCHES","stats")!=0 && !overview.isActive()) {
    auto  left = view;
    auto& fnt  = Resources::font(view.scale);
    if(Gothic::inst().doFrate())
      left.top += 5+fnt.pixelSize();
    patchHud.paintStats(p,world,pl,inventory.isActive(),left);

    if(focus.npc!=nullptr && !focus.npc->isDead() && !dialogs.isActive()) {
      // beside the bar: below it are the messages of the scripts
      const auto bar = playerBarSize();
      const auto txt = PatchHud::focusText(world,*focus.npc);
      fnt.drawText(p,w()/2+bar.w/2+int(8*view.scale),std::max(10,margins().top)+(bar.h+fnt.pixelSize())/2,txt);
      }
    }
  }

// Hit points and mana as numbers beside their bars (SAIS)
void MainWindow::paintBarValues(Painter& p, const Npc& pl, bool health, bool mana, bool centered) {
  const int show = Gothic::settingsGetI("SAIS","ShowHpMp");
  if(show==0 || Gothic::settingsGetI("PATCHES","stats")==0 || rootMenu.isActive() || centered)
    return;
  const float scale = Gothic::interfaceScale(this);
  auto&       fnt   = Resources::font(scale);
  const auto  bar   = playerBarSize();
  const int   gap   = bar.w+int(8*scale);
  const int   y     = h()-std::max(10,margins().bottom)-(bar.h-fnt.pixelSize())/2;
  if(health && (show==1 || show==3))
    fnt.drawText(p,std::max(10,margins().left)+gap,y,PatchHud::healthText(pl));
  if(mana && (show==2 || show==3)) {
    const auto txt = PatchHud::manaText(pl);
    fnt.drawText(p,w()-std::max(10,margins().right)-gap-fnt.textSize(txt).w,y,txt);
    }
  }

void MainWindow::drawBar(Painter &p, const Tempest::Texture2d* bar, int x, int y, float v, AlignFlag flg) {
  if(barBack==nullptr || bar==nullptr)
    return;
  const float scale   = Gothic::interfaceScale(this);
  const float destW   = 200.f*scale*float(std::min(w(),800))/800.f;
  const float k       = float(destW)/float(std::max(barBack->w(),1));
  const float destH   = float(barBack->h())*k;
  const float destHin = float(destH)*24.f/32.f;
  //const float destHin = 20;//float(destH)*24.f/32.f;

  v = std::max(0.f,std::min(v,1.f));
  if(flg & AlignRight)
    x-=int(destW);
  else if(flg & AlignHCenter)
    x = SafeArea::position(x-int(destW)/2,int(destW),margins().left,w()-margins().right);

  if(flg & AlignBottom)
    y-=int(destH);

  p.setBrush(*barBack);
  p.drawRect(x,y,int(destW),int(destH), 0,0,barBack->w(),barBack->h());

  int   dy = int(0.5f*(destH-destHin));
  float pd = 9.f*k;
  p.setBrush(*bar);
  p.drawRect(x+int(pd),y+dy,int(float(destW-pd*2)*v),int(destHin),
             0,0,bar->w(),bar->h());
  }

// The bars below the combined screen, with what the chosen food or potion would add
void MainWindow::paintOverviewBars(Painter& p, Npc& pl, const std::array<int,4>* after) {
  auto* world = Gothic::inst().world();
  if(world==nullptr || barBack==nullptr)
    return;
  const float scale = Gothic::interfaceScale(this);
  auto&       fnt   = Resources::font(scale);
  const auto  size  = playerBarSize();
  const float pad   = 9.f*float(size.w)/float(std::max(barBack->w(),1));
  const int   inner = int(float(size.w)-pad*2);
  const int   innerH= size.h*3/4;
  const int   y     = h()-std::max(10,margins().bottom);
  const int   left  = std::max(10,margins().left);
  const int   right = w()-std::max(10,margins().right);

  for(int i=0; i<2; ++i) {
    const bool health = (i==0);
    const auto* tex   = health ? modBar(world->script().dmaHealthBar(pl),barHp) : modBar(world->script().dmaManaBar(),barMana);
    if(tex==nullptr)
      continue;
    const int v    = pl.attribute(health ? ATR_HITPOINTS    : ATR_MANA);
    const int vMax = pl.attribute(health ? ATR_HITPOINTSMAX : ATR_MANAMAX);
    const int to   = after!=nullptr ? (*after)[size_t(i*2)]   : v;
    const int toMax= after!=nullptr ? (*after)[size_t(i*2+1)] : vMax;
    // a potion that raises the maximum: the bar stands for the new one
    const int full = std::max(1,std::max(vMax,toMax));
    const int x    = health ? left : right-size.w;

    drawBar(p,tex,x,y,float(v)/float(full),AlignLeft | AlignBottom);
    if(to>v) {
      const int x0 = x+int(pad)+int(float(inner)*std::clamp(float(v) /float(full),0.f,1.f));
      const int x1 = x+int(pad)+int(float(inner)*std::clamp(float(to)/float(full),0.f,1.f));
      const int yb = y-size.h+(size.h-innerH)/2;
      p.setBrush(Brush(*tex,Color(1.f,1.f,1.f,0.5f)));
      p.drawRect(x0,yb,x1-x0,innerH, 0,0,tex->w(),tex->h());
      p.setBrush(Brush(Color(1.f,1.f,1.f,0.25f),Painter::Alpha));
      p.drawRect(x0,yb,x1-x0,innerH);
      }

    string_frm txt(v,"/",vMax);
    std::string s = std::string(std::string_view(txt));
    if(to!=v)
      s += "  " + std::string(to>v ? "+" : "") + std::to_string(to-v);
    if(toMax!=vMax)
      s += "  (max " + std::string(toMax>vMax ? "+" : "") + std::to_string(toMax-vMax) + ")";
    const int gap = int(8*scale);
    const int tx  = health ? x+size.w+gap : x-gap-fnt.textSize(s).w;
    fnt.drawText(p,tx,y-(size.h-fnt.pixelSize())/2,s);
    }
  p.setBrush(Color(1.f));
  }

void MainWindow::drawMsg(Tempest::Painter& p) {
  if(barBack==nullptr)
    return;
  const float scale   = Gothic::interfaceScale(this);
  const float destW   = 200.f*scale*float(std::min(w(),800))/800.f;
  const float k       = float(destW)/float(std::max(barBack->w(),1));
  const float destH   = float(barBack->h())*k;

  const int y = std::max(10,margins().top) + int(destH) + 10;
  dialogs.drawMsg(p, y);
  }

/// The views and the texts that the scripts of Ikarus and LeGo put on the screen (bars, messages, windows of the mods)
void MainWindow::drawDmaOverlay(Tempest::Painter& p) {
  auto* world = Gothic::inst().world();
  if(world==nullptr || !world->script().hasDma())
    return;

  dmaOverlay.clear();
  world->script().dmaOverlay(dmaOverlay,w(),h());
  if(dmaOverlay.empty())
    return;

  const float sx    = float(w())/8192.f;
  const float sy    = float(h())/8192.f;
  const float scale = std::min(float(w())/800.f,float(h())/600.f);

  auto brushColor = [](uint32_t c) {
    return Color(float((c>>16)&0xFF)/255.f, float((c>>8)&0xFF)/255.f, float(c&0xFF)/255.f, float((c>>24)&0xFF)/255.f);
    };

  for(auto& it:dmaOverlay) {
    const auto color = brushColor(it.color);
    if(color.a()<=0.01f)
      continue;
    if(it.kind==GameScript::DmaOverlayItem::Triangle) {
      if(const auto* tex = Resources::loadTexture(it.name)) {
        const auto blend = it.blend==1 ? Painter::NoBlend : it.blend==3 ? Painter::Add : Painter::Alpha;
        p.setBrush(Brush(*tex,color,blend));
        const auto& a = it.vertices[0];
        const auto& b = it.vertices[1];
        const auto& c = it.vertices[2];
        const float tw = float(tex->w()), th = float(tex->h());
        p.drawTriangle(a.x*sx,a.y*sy,a.u*tw,a.v*th,
                       b.x*sx,b.y*sy,b.u*tw,b.v*th,
                       c.x*sx,c.y*sy,c.u*tw,c.v*th);
        }
      } else if(it.kind==GameScript::DmaOverlayItem::Image) {
      const int x = int(it.x*sx), y = int(it.y*sy), iw = int(it.w*sx), ih = int(it.h*sy);
      if(iw<=0 || ih<=0)
        continue;
      if(it.name=="DEFAULT.TGA") {
        p.setBrush(color);
        p.drawRect(x,y,iw,ih);
        continue;
        }
      if(const Tempest::Texture2d* tex = Resources::loadTexture(it.name)) {
        p.setBrush(Brush(*tex,color));
        p.drawRect(x,y,iw,ih,0,0,tex->w(),tex->h());
        }
      } else {
      const auto fnt = Resources::font(it.font,Resources::FontType::Normal,scale).tinted(color);
      fnt.drawText(p,int(it.x*sx),int(it.y*sy)+fnt.pixelSize(),it.name);
      }
    }
  p.setBrush(Color(1.0));
  }

void MainWindow::drawProgress(Painter &p, int x, int y, int w, int h, float v) {
  if(v<0.1f)
    v=0.1f;
  p.setBrush(*loadBox);
  p.drawRect(x,y,w,h, 0,0,loadBox->w(),loadBox->h());

  int paddL = int((float(w)*75.f)/float(loadBox->w()));
  int paddT = int((float(h)*10.f)/float(loadBox->h()));

  if(Gothic::inst().version().game==1) {
    paddL = int((float(w)*30.f)/float(loadBox->w()));
    paddT = int((float(h)* 5.f)/float(loadBox->h()));
    }

  p.setBrush(*loadVal);
  p.drawRect(x+paddL,y+paddT,int(float(w-2*paddL)*v),h-2*paddT,
             0,0,loadVal->w(),loadVal->h());
  }

void MainWindow::drawLoading(Painter &p, int x, int y, int w, int h) {
  float v = float(Gothic::inst().loadingProgress())/100.f;
  drawProgress(p,x,y,w,h,v);
  }

void MainWindow::drawSaving(Painter &p) {
  if(auto back = Gothic::inst().loadingBanner()) {
    p.setBrush(Brush(*back,Painter::NoBlend));
    p.drawRect(0,0,this->w(),this->h(),
               0,0,back->w(),back->h());
    }

  if(saveback==nullptr)
    saveback = Resources::loadTexture("SAVING.TGA");
  if(saveback==nullptr)
    return;

  const float scale = Gothic::interfaceScale(this);
  int         szX   = Gothic::options().saveGameImageSize.w;
  int         szY   = Gothic::options().saveGameImageSize.h;

  if(szX<=460 || szY<=300) {
    // way too small otherwise
    szX = 460;
    szY = 300;
    }
  szX = int(float(szX)*scale);
  szY = int(float(szY)*scale);
  drawSaving(p,*saveback,szX,szY,scale);
  }

void MainWindow::drawSaving(Painter& p, const Tempest::Texture2d& back, int sw, int sh, float scale) {
  const int x = SafeArea::center(w(),sw,margins().left,margins().right);
  const int y = SafeArea::center(h(),sh,margins().top,margins().bottom);

  // SAVING.TGA is semi-transparent image with the idea to accomulate alpha over time
  // ... for loop for now
  p.setBrush(back);
  for(int i=0;i<10;++i) {
    p.drawRect(x,y,sw,sh, 0,0,back.w(),back.h());
    }

  float v = float(Gothic::inst().loadingProgress())/100.f;
  drawProgress(p, x+int(100.f*scale), y+sh-int(75.f*scale), sw-2*int(100.f*scale), int(40.f*scale), v);
  }

void MainWindow::isDialogClosed(bool& ret) {
  ret = !(dialogs.isActive() || document.isActive());
  }

template<Tempest::KeyEvent::KeyType k>
void MainWindow::onMarvinKey() {
  switch(k) {
    case Event::K_F2:
      if(Gothic::inst().isMarvinEnabled()) {
        console.resize(w(),h());
        console.setFocus(true);
        console.exec();
        }
      break;
    case Event::K_F3:
      setFullscreen(!SystemApi::isFullscreen(hwnd()));
      break;
    case Event::K_F4:
      if(Gothic::inst().isMarvinEnabled()) {
        auto camera = Gothic::inst().camera();
        auto pl = Gothic::inst().player();
        if(camera!=nullptr && pl!=nullptr) {
          camera->setMarvinMode(Camera::M_Normal);
          camera->reset(pl);
          }
        }
      break;
    case Event::K_F5: {
      const bool useQuickSaveKeys = Gothic::settingsGetI("GAME", "useQuickSaveKeys")!=0;
#ifdef NDEBUG
      const bool debug = false;
#else
      const bool debug = true;
#endif
      if(!debug && Gothic::inst().isMarvinEnabled() && !dialogs.isActive()) {
        if(auto camera = Gothic::inst().camera()) {
          camera->setMarvinMode(Camera::M_Freeze);
          }
        }
      else if(Gothic::inst().isInGameAndAlive() && !Gothic::inst().isPause() && useQuickSaveKeys) {
        Gothic::inst().quickSave();
        }
      break;
      }

    case Event::K_F6:
      if(Gothic::inst().isMarvinEnabled() && !dialogs.isActive()) {
        auto camera = Gothic::inst().camera();
        auto pl     = Gothic::inst().player();
        auto inter  = pl!=nullptr ? pl->interactive() : nullptr;
        if(camera!=nullptr && inter==nullptr)
          camera->setMarvinMode(Camera::M_Free);
        }
      break;
    case Event::K_F7:
      if(Gothic::inst().isMarvinEnabled() && !dialogs.isActive()) {
        if(auto camera = Gothic::inst().camera()) {
          camera->setMarvinMode(Camera::M_Pinned);
          }
        }
      break;
    case Event::K_F8:
      //player.marvinF8();
      break;

    case Event::K_F9: {
      const bool useQuickSaveKeys = Gothic::settingsGetI("GAME", "useQuickSaveKeys")!=0;
      if(Gothic::inst().isMarvinEnabled()) {
        if(runtimeMode==R_Normal)
          runtimeMode = R_Suspended; else
          runtimeMode = R_Normal;
        }
      else if(!Gothic::inst().isPause() && useQuickSaveKeys) {
        Gothic::inst().quickLoad();
        }
      break;
      }
    case Event::K_F10:
      if(runtimeMode==R_Suspended)
        runtimeMode = R_Step;
      break;
    case Event::K_P:
      if(Gothic::inst().isMarvinEnabled()) {
        if(auto p = Gothic::inst().player()) {
          auto pos = p->position();
          string_frm buf("Position: ", pos.x,'/',pos.y,'/',pos.z);
          Gothic::inst().onPrint(buf);
          }
        }
      break;
    }
  }

uint64_t MainWindow::tick() {
  Gothic::inst().finishSave();
  if(auto* w = Gothic::inst().world()) {
    // a script (CoM, fistfight) closes the inventory of the player
    if(w->script().dmaTakeInventoryClose()) {
      if(inventory.isActive())
        inventory.close();
      overview.close();
      }
    }
  auto time = Application::tickCount();
  auto dt   = time-lastTick;
  // NOTE: limit to ~200 FPS in game logic to avoid math issues
  if(dt<5)
    return 0;
  lastTick  = time;
  // the game may be killed: do not keep the gaps for the end
  if(time-lastGapFlush>10000) {
    lastGapFlush = time;
    GapReport::flush();
    }
  if(memoryTrimAt!=0 && time>=memoryTrimAt && Gothic::inst().checkLoading()==Gothic::LoadState::Idle) {
    memoryTrimAt = 0;
    const auto before = memoryInfo();
    const auto start  = Application::tickCount();
    releaseFreeMemory();
    Log::i("Memory after settling:",memoryInfo()," (before handing back free memory:",before,", took ms=",Application::tickCount()-start,")");
    }

  auto st = Gothic::inst().checkLoading();
  if(st==Gothic::LoadState::Finalize || st==Gothic::LoadState::FailedLoad || st==Gothic::LoadState::FailedSave) {
    Gothic::inst().finishLoading();
    // the system often closes the game for memory right after a load, before the first status line (saves end here too)
    if(const auto before = memoryInfo(); !before.empty() && st==Gothic::LoadState::Finalize) {
      releaseFreeMemory();
      Log::i("Memory after load or save:",memoryInfo()," (before handing back free memory:",before,")");
      memoryTrimAt = time+20000;
      }
    if(st==Gothic::LoadState::FailedLoad) {
      rootMenu.setMainMenu();
      Gothic::inst().onPrint("unable to load savegame file");
      }
    if(st==Gothic::LoadState::FailedSave)
      Gothic::inst().onPrint("unable to write savegame file");
    if(st!=Gothic::LoadState::Finalize)
      return 0;
    }
  else if(st!=Gothic::LoadState::Idle) {
    if(st==Gothic::LoadState::Loading)
      GameMusic::inst().setMusic(GameMusic::SysLoading); else
      rootMenu.processMusicTheme();
    return 0;
    }

  video.tick();
  if(video.isActive()) {
    flushReleases();
    return 0;
    }

  // the combined screen holds the game and still has a button to watch
  overview.tick();

  if(Gothic::inst().isPause()) {
    flushReleases();
    return 0;
    }

  if(dt>50)
    dt=50;

  if(runtimeMode==R_Step) {
    runtimeMode = R_Suspended;
    dt = 1000/60; //60 fps
    }
  else if(runtimeMode==R_Suspended) {
    auto camera = Gothic::inst().camera();
    if(camera!=nullptr && camera->isFree()) {
      tickMouse(dt);
      }
    update();
    return 0;
    }

  dialogs.tick(dt);
  document.tick(dt);
  inventory.tick(dt);
  Gothic::inst().tick(dt);
  if(dialogs.isActive() || document.isActive())
    overview.close();
  const bool uiActive = rootMenu.isActive() || chapter.isActive() || document.isActive() ||
                        dialogs.isActive() || inventory.isActive() || overview.isActive() || console.isActive();
  player.tickFocus(!uiActive);

  if(dialogs.isActive())
    ;//clearInput();
  if(document.isActive()) {
    // Scripted item use may open a document while still iterating the inventory.
    // Close it here, after that call returns and before drawing the document.
    if(inventory.isActive()) inventory.close();
    clearInput();
    }
  tickMouse(dt);
  player.tickMove(dt);
  flushReleases();
#if defined(__MOBILE_PLATFORM__)
  // A quick gesture tap must survive one simulation tick before releasing the action.
  if(touchTapRelease) {
    player.onKeyReleased(touchTapRelease->action,touchTapRelease->mapping);
    touchTapRelease.reset();
    }
  if(touchStrafeReleased && Application::tickCount()>=touchStrafeUntil)
    releaseTouchStrafe();
#endif
  update();
  return dt;
  }

void MainWindow::updateAnimation(uint64_t dt) {
  Gothic::inst().updateAnimation(dt);
  }

/// The inventory, the menu, the log: a scene of a mod without a dialog does not let the player open them (for at most two minutes,
/// so that a scene that has hung does not hold him for ever)
bool MainWindow::sceneLocksUi() const {
  if(auto* world = Gothic::inst().world(); world!=nullptr && world->script().dmaCutsceneMenuBlocked())
    return true;
  return sceneLockTime>0 && sceneLockTime<120000;
  }

void MainWindow::requestDialogCamera() {
  dialogCameraReset = true;
  }

void MainWindow::tickCamera(uint64_t dt) {
  {
  auto* w = Gothic::inst().world();
  if(w!=nullptr && w->script().hasDma() && w->isCutsceneLock() && !dialogs.isActive())
    sceneLockTime += dt; else
    sceneLockTime = 0;
  }
  auto pcamera = Gothic::inst().camera();
  auto pl      = Gothic::inst().player();
  if(pcamera==nullptr)
    return;

  auto&      camera       = *pcamera;
  if(dialogCameraReset && !camera.isCutscene()) {
    dialogCameraReset = false;
    auto* world = Gothic::inst().world();
    if(dialogs.isActive() && !camera.isFree() && world!=nullptr && !world->script().dmaDialogCameraOff()) {
      camera.setMode(Camera::Dialog);
      dialogs.dialogCamera(camera);
      }
    }
  const auto ws           = pl!=nullptr ? pl->weaponState() : WeaponState::NoWeapon;
  const bool meleeFocus   = (ws==WeaponState::Fist ||
                             ws==WeaponState::W1H  ||
                             ws==WeaponState::W2H);
  auto       pos          = pl!=nullptr ? pl->cameraBone(camera.isFirstPerson()) : Vec3();

  if(!camera.isCutscene() && !camera.isFree()) {
    if(dialogs.isActive() && !dialogs.isMobsiDialog()) {
      dialogs.dialogCamera(camera);
      }
    else if(inventory.isActive()) {
      camera.setTarget(pos);
      }
#if defined(OPENGOTHIC_GAMEPAD)
    // Target lock smooths camera yaw toward the hero's facing instead of snapping between targets.
    else if(player.lockedTarget()!=nullptr && pl!=nullptr && pl->interactive()==nullptr && !pl->isDown() &&
            !camera.isFirstPerson() && !pl->isSwim() && !pl->isDive()) {
      camera.setTarget(pos);
      }
#endif
    else if(pl!=nullptr && (pl->isSwim() || pl->isDive()) &&
            (player.isControllerSwimming() || Gothic::settingsGetI("GAME","cameraSwimming")!=0)) {
      // The swimmer steers from the camera, so following the swimmer back would feed into itself.
      camera.setTarget(pos);
      }
    else if(player.focus().npc!=nullptr && meleeFocus && pl!=nullptr) {
      auto spin = camera.spin();
      spin.y = pl->rotation();
      camera.setSpin(spin);
      camera.setTarget(pos);
      }
    else if(pl!=nullptr && !camera.isFree()) {
      auto spin = camera.spin();
      if(pl->interactive()==nullptr && !pl->isDown())
        spin.y = pl->rotation();
      if(pl->isDive() && !camera.isMarvin())
        spin.x = -pl->rotationY();
      camera.setSpin(spin);
      camera.setTarget(pos);
      }
    }

  if(dt==0)
    return;
  if(photo!=nullptr) {
    const auto name = photo->tick(dt);
    if(!name.empty() && Gothic::inst().worldView()!=nullptr) {
      auto tex = renderer.screenshoot(cmdId, Size(int(swapchain.w()),int(swapchain.h())));
      auto pm  = device.readPixels(textureCast<const Texture2d&>(tex));
      pm.save(name.c_str());
      Log::i("OG_PHOTO: ",name);
      }
    if(const auto save = photo->takeLoad(); !save.empty()) {
      Log::i("OG_PHOTO: load ",save);
      loadGame(save);
      return;
      }
    if(photo->isDone())
      Tempest::SystemApi::exit();
    if(photo->holdsCamera())
      return;
    }
  if(camera.isToggleEnabled() && !camera.isCutscene())
    camera.setMode(solveCameraMode());
  if(startCameraPending && pl!=nullptr) {
    // After the mode switch, which resets the angles; gameplay keeps the camera behind the player, so the player turns
    startCameraPending = false;
    const float* cam = CommandLine::inst().startCamera();
    pl->setDirection(pl->rotation()+cam[1]);
    camera.setSpin(PointF(cam[0], pl->rotation()));
    camera.setZoom(cam[2]);
    }
  camera.tick(dt);
  }

Camera::Mode MainWindow::solveCameraMode() const {
  const auto camera = Gothic::inst().camera();
  if(camera!=nullptr && camera->isFree())
    return Camera::Normal;

  if(dialogs.isActive()) {
    // CoM turns the camera of the dialog off in the scenes with cameras of their own
    auto* w = Gothic::inst().world();
    if(w==nullptr || !w->script().dmaDialogCameraOff())
      return Camera::Dialog;
    }

  if(camera!=nullptr && camera->isFirstPerson())
    return Camera::FirstPerson;

  if((inventory.isOpen()==InventoryMenu::State::Equip ||
      inventory.isOpen()==InventoryMenu::State::Ransack)
#if defined(OPENGOTHIC_GAMEPAD)
     && !inventory.isWheelOpen()
#endif
     )
    return Camera::Inventory;

  if(auto pl=Gothic::inst().player()) {
    if(pl->interactive()!=nullptr)
      return Camera::Mobsi;
    }

  if(auto pl = Gothic::inst().player()) {
    if(pl->isDead())
      return Camera::Death;
    if(pl->isDive())
      return Camera::Dive;
    if(pl->isSwim())
      return Camera::Swim;
    if(pl->isFallingDeep())
      return Camera::Fall;
    bool g2 = Gothic::inst().version().game==2;
    switch(pl->weaponState()){
      case WeaponState::Fist:
      case WeaponState::W1H:
      case WeaponState::W2H:
        return Camera::Melee;
      case WeaponState::Bow:
      case WeaponState::CBow:
        return g2 ? Camera::Ranged : Camera::Normal;
      case WeaponState::Mage:
        return g2 ? Camera::Ranged : Camera::Melee;
      case WeaponState::NoWeapon:
        return Camera::Normal;
      }
    }

  return Camera::Normal;
  }

void MainWindow::startGame(std::string_view slot) {
  // before the old game is dropped: the scripts of the mod choose the picture
  const std::string banner = Gothic::loadingBannerName(Gothic::inst().world()!=nullptr ? &Gothic::inst().world()->script() : nullptr,"LOADING.TGA");
  // gothic.emitGlobalSound(gothic.loadSoundFx("NEWGAME"));

  if(Gothic::inst().checkLoading()==Gothic::LoadState::Idle){
    setGameImpl(nullptr);
    }

  Gothic::inst().startLoad(banner,[slot=std::string(slot)](std::unique_ptr<GameSession>&& game){
    game = nullptr; // clear world-memory now
    std::unique_ptr<GameSession> w(new GameSession(slot));
    return w;
    });

  background = Texture2d();
  update();
  }

void MainWindow::loadGame(std::string_view slot) {
  // before the old game is dropped: the scripts of the mod choose the picture
  const std::string banner = Gothic::loadingBannerName(Gothic::inst().world()!=nullptr ? &Gothic::inst().world()->script() : nullptr,"LOADING.TGA");
  if(auto* w = Gothic::inst().world(); w!=nullptr && w->script().dmaLoadDisabled()) {
    Log::i("The scripts of the mod do not allow loading now (ENABLELOADGAME)");
    return;
    }
  Gothic::inst().finishSave(true);
  SaveLoadProfile::begin("load/request-to-ready");
  SaveLoadProfile::Timer time("load/main-thread-preparation");
  if(Gothic::inst().checkLoading()==Gothic::LoadState::Idle) {
    setGameImpl(nullptr);
    }

  Gothic::inst().setBenchmarkMode(Benchmark::None);
  Gothic::inst().startLoad(banner,[slot=std::string(slot)](std::unique_ptr<GameSession>&& game){
    SaveLoadProfile::Timer time("load/worker-total");
    game = nullptr; // clear world-memory now
    time.step("load/old-session-destruction");
    Tempest::RFile file(slot);
    Serialize      s(file);
    time.step("load/archive-open");
    std::unique_ptr<GameSession> w(new GameSession(s));
    return w;
    });

  background = Texture2d();
  update();
  }

void MainWindow::saveGame(std::string_view slot, std::string_view name) {
  if(Gothic::inst().isSavePending()) {
    Gothic::inst().onPrint("A save is still being written.");
    return;
    }
  if(!Gothic::inst().isInGameAndAlive())
    return;
  if(dialogs.isActive()) {
    Log::i("No save: a dialog is open");
    return;
    }
  if(auto w = Gothic::inst().world(); w!=nullptr && w->currentCs()!=nullptr) {
    Log::i("No save: a camera scene runs");
    Gothic::inst().onPrint(UiText::tr("Saving is not possible right now."));
    return;
    }
  if(Gothic::inst().modForbidsSaving()) {
    // CoM does not let the player save in its scenes and in some of its fights
    Log::i("The scripts of the mod do not allow saving now (ENABLESAVEGAME)");
    Gothic::inst().onPrint(UiText::tr("Saving is not possible right now."));
    return;
    }

  player.dropTelekinesisItem();

  SaveLoadProfile::Timer time("save/main-thread-preparation");
  SaveLoadProfile::begin("save/request-to-ready");
  auto tex  = renderer.screenshoot(cmdId, Size(int(swapchain.w()),int(swapchain.h())));
  time.step("save/screenshot-acquire");
  auto lres = Attachment();

  static int32_t kThumbW = 800;
  const  int32_t kThumbH = tex.w()>0 ? int32_t((tex.h() * kThumbW) / tex.w()) : 0;
  if(kThumbW>0 && kThumbH>0 && kThumbW<tex.w() && kThumbH<tex.h()) {
    lres = device.attachment(Tempest::TextureFormat::RGBA8, uint32_t(kThumbW), uint32_t(kThumbH));
    }

  if(!lres.isEmpty()) {
    // reduce size of the save entry preview screenshot for faster save & load
    CommandBuffer cmd;
    {
    auto enc = cmd.startEncoding(device);
    enc.setDebugMarker("Downscale screenhoot");
    enc.setFramebuffer({{lres, Vec4(), Tempest::Preserve}});
    enc.setPushData(IVec2(lres.w(), lres.h()));
    enc.setBinding(0, tex, Sampler::nearest());
    enc.setPipeline(Shaders::inst().downscale);
    enc.draw(nullptr, 0, 3);
    }
    auto sync = device.submit(cmd);
    sync.wait();
    }

  auto& thumb = lres.isEmpty() ? tex : lres;
  time.step("save/thumbnail-downscale-and-wait");
  auto  pm    = device.readPixels(textureCast<const Texture2d&>(thumb));
  time.step("save/thumbnail-readback");

  Gothic::inst().startSave(std::move(textureCast<Texture2d&>(tex)), std::string(slot), std::string(name), std::move(pm));

  update();
  }

void MainWindow::onVideo(std::string_view fname) {
  if(Gothic::inst().isBenchmarkMode())
    return;
  video.pushVideo(fname);
  }

void MainWindow::onStartLoading() {
#if defined(__ANDROID__)
  framePacer.reset();
#endif
#if defined(OPENGOTHIC_GAMEPAD)
  resumeAnalogAfterSave=Gothic::inst().checkLoading()==Gothic::LoadState::Saving &&
                        controllerFocused && !rootMenu.isActive() && !inventory.isActive() &&
                        !document.isActive() && !dialogs.isActive();
#endif
  player   .clearInput();
  inventory.onWorldChanged();
  overview .onWorldChanged();
  dialogs  .onWorldChanged();
  }

void MainWindow::onWorldLoaded() {
  SaveLoadProfile::Timer time("finish/main-thread-total");
  if(!std::string_view(SaveLoadProfile::operation).starts_with("save/")) {
    framesAfterLoad = 4;
    afterLoadSince  = Application::tickCount();
    }
#if defined(__ANDROID__)
  framePacer.reset();
#endif
  dMouse = Point();

  if(Gothic::inst().isBenchmarkMode()) {
    if(auto world = Gothic::inst().world()) {
      const TriggerEvent evt("TIMEDEMO","",world->tickCount(),TriggerEvent::T_Trigger);
      world->execTriggerEvent(evt);
      }
    benchmark.clear();
    }

  player   .clearInput();
  inventory.onWorldChanged();
  overview .onWorldChanged();
  dialogs  .onWorldChanged();

  device.waitIdle();
  time.step("finish/reset-input-and-gpu-wait");
  for(auto& c:commands)
    c = device.commandBuffer();

  if(auto c = Gothic::inst().camera())
    c->setViewport(uint32_t(w()),uint32_t(h()));

  renderer.onWorldChanged();
  time.step("finish/command-buffers-and-renderer-reset");

  if(auto pl = Gothic::inst().player())
    rootMenu.setPlayer(*pl);

  if(auto pl = Gothic::inst().player())
    pl->multSpeed(1.f);
  startCameraPending = CommandLine::inst().startCamera()!=nullptr;
  // Only the first world: later loads and level changes keep their own time
  if(const int32_t t = CommandLine::inst().startTime(); t>=0 && !startTimeApplied) {
    startTimeApplied = true;
    if(auto world = Gothic::inst().world())
      world->setDayTime(t/60, t%60);
    }
  lastTick = Application::tickCount();
  player.clearFocus();
#if defined(OPENGOTHIC_GAMEPAD)
  if(resumeAnalogAfterSave && controllerFocused && !controllerDisconnectPending) {
    // Resample the current sticks/fingers; never replay a saved axis after its release.
    controllerAxesBlocked=false;
#if defined(__MOBILE_PLATFORM__)
    touchMovementBlocked=false;
#endif
    controllerBindings.reset(controllerButtons);
    }
  resumeAnalogAfterSave=false;
#endif
  }

void MainWindow::onSessionExit() {
  rootMenu.setMainMenu();
  }

void MainWindow::onBenchmarkFinished() {
  if(benchmark.numFrames==0)
    return;

  double fps  = benchmark.fpsSum/double(benchmark.numFrames);
  double low1 = 0;
  size_t num1 = 0;
  for(size_t i=0; i<benchmark.low1procent.size(); ++i) {
    auto v = benchmark.low1procent[i];
    if(v<=0)
      continue;
    low1 += 1000.0/double(v);
    num1 += 1;
    }
  low1 = num1>0 ? low1/double(num1) : 0.0;
  benchmark.clear();

  string_frm str("Benchmark: low 1% = ", low1, " fps = ", fps);
  Log::i(str.c_str());
  console.printLine(str);

  if(Gothic::inst().isBenchmarkModeCi()) {
    Log::i("Exiting benchmark");
    Tempest::SystemApi::exit();
    return;
    }

  console.setFocus(true);
  console.exec();
  }

void MainWindow::setGameImpl(std::unique_ptr<GameSession> &&w) {
  // clear pointers to outdated game-state
  inventory.onWorldChanged();
  overview .onWorldChanged();
  dialogs  .onWorldChanged();
  Gothic::inst().setGame(std::move(w));
  }

void MainWindow::clearInput() {
  player.clearInput();
  std::memset(mouseP,0,sizeof(mouseP));
  }

void MainWindow::setFullscreen(bool fs) {
  SystemApi::setAsFullscreen(hwnd(),fs);
  // Gameplay captures the mouse, so only menus and other widgets show the pointer
  setCursorShape(CursorShape::Hidden);
  }

void MainWindow::render(){
  using Clock = std::chrono::steady_clock;
  using Milliseconds = std::chrono::duration<double,std::milli>;
  CpuTrace frameTrace("OpenGothic::frame");
  try {
    static uint64_t time=Application::tickCount();

    static bool once=true;
    if(once) {
      // CoM starts its own menu track instead of the startup theme
      if(!Gothic::musicDef().hasRecordedMusic())
        Gothic::inst().emitGlobalSoundWav("GAMESTART.WAV");
      once=false;
      }

#if defined(__MOBILE_PLATFORM__)
    // Pause while another application has focus, the same way an open menu pauses the game.
    // Desktop keeps running in the background and only ignores input. Android pauses audio from its activity lifecycle.
    if(const bool pause = !isActive() && !Gothic::inst().isBenchmarkModeCi(); pause!=focusPaused) {
      focusPaused = pause;
      if(pause)
        Gothic::inst().pushPause(); else
        Gothic::inst().popPause();
      }
#endif

    if(T_UNLIKELY(Gothic::inst().isBenchmarkModeCi())) {
      const auto st = Gothic::inst().checkLoading();
      if(st==Gothic::LoadState::Loading) {
        // skip loading frames in benchmark-ci mode, for sake of easier tooling
        return;
        }
      }

    const bool menuFrame = !Gothic::inst().isInGame() && !video.isActive();
    const uint32_t targetFps = menuFrame ? (maxFps==0 ? 60 : std::min(maxFps,60u)) : maxFps;
    framePacer.setFrameRate(Gothic::inst().isBenchmarkModeCi() ? 0 : targetFps);
#if defined(__ANDROID__)
    const bool waitForFrame = targetFps >= 30;
    if(waitForFrame) {
      // Polling in 1 ms steps overshoots the deadline on most frames.
      framePacer.wait();
      }
#else
    constexpr bool waitForFrame = false;
#endif
    if(!waitForFrame && !framePacer.ready()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      return;
      }

    const bool reportFrame = Gothic::inst().isInGame() && !Gothic::inst().isPause() &&
                             Gothic::inst().checkLoading()==Gothic::LoadState::Idle && !video.isActive();
    if(!reportFrame) {
      statusSince = 0;
      statusTimings = {};
      }
    auto phaseStart = Clock::now();
    // the frames after a load are timed in parts: they build what is built on first use
    auto afterLoad = [this]() { return framesAfterLoad>0 && Gothic::inst().checkLoading()==Gothic::LoadState::Idle; };
    static double afterLoadMs[5] = {};

    /*
      Note: game update goes first
      once player position is updated, animation bones(cameraBone in particular) can be updated
      lastly - camera position
      */
    // A frame that is retried (GPU busy, no image yet) must not advance the game again
    if(!frameSimulated) {
      frameSimulated = true;
      uint64_t dt;
      {
      CpuTrace trace("OpenGothic::simulation");
      dt = tick();
      Gothic::inst().tickGlobalSounds();
      }
      if(afterLoad())
        afterLoadMs[0] += Milliseconds(Clock::now()-phaseStart).count();
      {
      CpuTrace trace("OpenGothic::animation");
      updateAnimation(dt);
      }
      {
      CpuTrace trace("OpenGothic::camera");
      tickCamera(dt);
      }
      if(reportFrame)
        statusTimings.simulation.add(Milliseconds(Clock::now()-phaseStart).count());
      if(afterLoad())
        afterLoadMs[1] += Milliseconds(Clock::now()-phaseStart).count();
      }

    auto& sync = fence[cmdId];
    bool ready;
    {
    CpuTrace trace("OpenGothic::frame fence");
    // sleep in the driver until the GPU is done, at most a moment so input is still read
    ready = sync.wait(1);
    }
    if(!ready) {
      framePacer.reset();
      if(reportFrame)
        ++statusTimings.skipped;
      CpuTrace trace("OpenGothic::skipped frame");
      // GPU rendering is not done, pass to next frame
      return;
      }
    CommandBuffer& cmd = commands[cmdId];
    const auto acquireStart = Clock::now();
    // A lost swapchain must not consume a sample or finish a recording that will never be submitted.
#if defined(__APPLE__)
    auto* output = &swapchain.acquire();
#else
    auto* output = swapchain.tryAcquire();
    if(output==nullptr) {
      // A missed acquisition must not consume the next frame's rate-limit slot.
      framePacer.reset();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      return;
      }
#endif
    const auto acquireTime = Clock::now()-acquireStart;
    // Only for a frame that is drawn and submitted: emptying a slot twice without a submit in between would free
    // what was recycled after the frame that is still on its way
    Resources::resetRecycled(cmdId);

    {
    CpuTrace trace("OpenGothic::UI");
    bool refreshFps = false;
    if(showFps && Application::tickCount()-fpsOverlayUpdated >= 1000) {
      // The average of the last second, since per-frame values are too jumpy to read
      const auto now = Application::tickCount();
      const auto value = fpsOverlayUpdated==0 ? fps.get() : double(fpsOverlayFrames)*1000.0/double(now-fpsOverlayUpdated);
      std::snprintf(fpsText,sizeof(fpsText),"%.0f FPS",value);
      fpsOverlayUpdated = now;
      fpsOverlayFrames  = 0;
      refreshFps        = true;
      }
    if(video.isActive()) {
      video.paint(device,cmdId);
      uiLayer.clear();
      PaintEvent p(uiLayer,atlas,this->w(),this->h());
      video.paintEvent(p);
      }
    else if(needToUpdate() || refreshFps || Gothic::inst().checkLoading()!=Gothic::LoadState::Idle) {
      updateCustomCursor(); // the size of the interface may have changed
      const float fpsDensity = std::max(uiScale(),1.f)*Gothic::interfaceZoom(this);
      const int fpsMargin = int(16.f*fpsDensity);
      const auto& fpsFont = Resources::font(fpsDensity);
#if defined(__MOBILE_PLATFORM__)
      const auto overlaySafeArea=safeArea();
      mobileUi.setSafeEdges(overlaySafeArea.x+fpsMargin,overlaySafeArea.x+overlaySafeArea.w);
#endif
#if defined(__ANDROID__)
      // Reserve three digits so ordinary FPS changes do not shift the debug legend.
      const int fpsWidth = std::max(fpsFont.textSize("999 FPS").w,fpsFont.textSize(fpsText).w);
      mobileUi.setDebugSafeArea(overlaySafeArea);
      mobileUi.setDebugLeftInset(showFps ? fpsMargin+fpsWidth : 0);
#endif
      dispatchPaintEvent(uiLayer,atlas);

      numOverlay.clear();
      PaintEvent p(numOverlay,atlas,this->w(),this->h());
      inventory.paintNumOverlay(p);
      overview.paintNumOverlay(p);
      // what the game reports (+5 mana and the like) is drawn under the windows: said again on top of the inventory
      if((inventory.isActive() || overview.isActive()) && Gothic::inst().world()!=nullptr) {
        Painter painter(p);
        painter.setBrush(Color(1.0));
        drawMsg(painter);
        dialogs.paintScreenTexts(painter);
        }
#if defined(__ANDROID__)
      paintControllerOverlay(p,showFps ? fpsMargin+fpsFont.pixelSize() : 0);
      const Point fpsOrigin = {overlaySafeArea.x, overlaySafeArea.y};
#else
      const Point fpsOrigin = {};
#endif
      if(showFps) {
        // Draw above menus and scale the padding with the interface.
        Painter painter(p);
        fpsFont.drawText(painter,fpsOrigin.x+fpsMargin,fpsOrigin.y+fpsMargin+fpsFont.pixelSize(),fpsText);
        }
      }
    uiMesh [cmdId].update(device,uiLayer);
    numMesh[cmdId].update(device,numOverlay);
    }

    // This slot's normal submission fence has completed above.
    // Read timestamps before startEncoding resets the previous recording.
    const auto timings = cmd.gpuTimings();
    if(reportFrame && !timings.empty()) {
      double gpuMs = 0;
      for(const auto& timing:timings) {
        gpuMs += timing.milliseconds;
        statusTimings.addPass(timing.name,timing.milliseconds);
        }
      statusTimings.gpu.add(gpuMs);
      }
    if(profileGpu && gpuProfileLog.is_open() && gpuProfileFrames<600) {
      if(!timings.empty()) {
        for(const auto& timing:timings) {
          gpuProfileLog << gpuProfileFrames << ",\"";
          for(char c:timing.name) {
            if(c=='\"')
              gpuProfileLog << '\"';
            gpuProfileLog << c;
            }
          gpuProfileLog << "\"," << timing.milliseconds << '\n';
          }
        ++gpuProfileFrames;
        if(gpuProfileFrames%120==0)
          gpuProfileLog.flush();
        }
      if(gpuProfileFrames==600 || gpuProfileAttempts>=1200) {
        gpuProfileLog.close();
        Log::i("GPU profile complete: ",gpuProfileFrames," frames in gpu-profile.csv");
        }
      }
    const bool captureGpu = profileGpu && gpuProfileLog.is_open() && bool(gpuProfileLog) &&
                            gpuProfileFrames<600 && gpuProfileAttempts<1200 &&
                            Gothic::inst().isInGame() &&
                            Gothic::inst().checkLoading()==Gothic::LoadState::Idle && !video.isActive();
    if(captureGpu)
      ++gpuProfileAttempts;
    // Sparse report samples reuse the normal fence and never wait for timestamp results.
    const bool reportGpu = reportFrame && statusFrames%120==0;
    phaseStart = Clock::now();
    {
    CpuTrace trace("OpenGothic::record");
    auto enc = cmd.startEncoding(device,captureGpu || reportGpu);
    renderer.setDialogFocus(dialogs.speakerPositions());
    renderer.draw(*output,enc,cmdId,uiMesh[cmdId],numMesh[cmdId],inventory,overview,video,
                  swapchain.hdrMaxLuminance());
    if(Gothic::inst().isMarvinEnabled()) {
      renderer.drawDbgCounters(enc);
      }
    }
    if(reportFrame)
      statusTimings.record.add(Milliseconds(Clock::now()-phaseStart+acquireTime).count());
    if(afterLoad())
      afterLoadMs[2] += Milliseconds(Clock::now()-phaseStart).count();
    phaseStart = Clock::now();
    {
    CpuTrace trace("OpenGothic::submit");
    sync = device.submit(cmd);
    }
    if(reportFrame)
      statusTimings.submit.add(Milliseconds(Clock::now()-phaseStart).count());
    if(afterLoad())
      afterLoadMs[3] += Milliseconds(Clock::now()-phaseStart).count();
    phaseStart = Clock::now();
    {
    CpuTrace trace("OpenGothic::present");
    device.present(swapchain);
    }
    if(reportFrame)
      statusTimings.present.add(Milliseconds(Clock::now()-phaseStart).count());
    if(afterLoad())
      afterLoadMs[4] += Milliseconds(Clock::now()-phaseStart).count();
    cmdId = (cmdId+1u)%Resources::MaxFramesInFlight;
    frameSimulated = false;

    if(framesAfterLoad>0 && Gothic::inst().checkLoading()==Gothic::LoadState::Idle) {
      --framesAfterLoad;
      if(framesAfterLoad==3 || framesAfterLoad==0) {
        // "simulation" is part of "simulation-animation-camera"
        Log::i("load: ", framesAfterLoad==0 ? "first-4-frames " : "first-frame ", Application::tickCount()-afterLoadSince, " ms",
               " (simulation ",afterLoadMs[0]," simulation-animation-camera ",afterLoadMs[1]," record ",afterLoadMs[2],
               " submit ",afterLoadMs[3]," present ",afterLoadMs[4],")");
        if(framesAfterLoad==0)
          std::fill(std::begin(afterLoadMs),std::end(afterLoadMs),0.0);
        }
      }

    auto t = Application::tickCount();
    fps.push(t-time);
    ++fpsOverlayFrames;
    logStatus(t,t-time);
    if(Gothic::inst().isBenchmarkMode() && Gothic::inst().world()!=nullptr && Gothic::inst().world()->currentCs()!=nullptr)
      benchmark.push(t-time);
    time = t;
    }
  catch(const Tempest::SwapchainSuboptimal&) {
    framePacer.reset();
    Log::e("swapchain is outdated - reset renderer");
    device.waitIdle();
    swapchain.reset();
    }
  }

void MainWindow::logStatus(uint64_t now, uint64_t frameTime) {
  // Short sessions still need a useful sample without logging every frame.
  if(!Gothic::inst().isInGame() || Gothic::inst().isPause() ||
     Gothic::inst().checkLoading()!=Gothic::LoadState::Idle || video.isActive()) {
    statusSince = 0;
    statusTimings = {};
    return;
    }
  if(statusSince==0) {
    statusSince    = now;
    statusFrames   = 0;
    statusMaxFrame = 0;
    return;
    }
  ++statusFrames;
  statusMaxFrame = std::max(statusMaxFrame,frameTime);
  if(now-statusSince<10000)
    return;
  Log::i("Status: fps=",uint64_t(statusFrames)*1000/(now-statusSince)," worst frame ms=",statusMaxFrame,
         " output=",w(),"x",h(),
         " FPS preference=",Gothic::settingsFpsLimit(),memoryInfo());
  Log::i("Frame timings: wall averages ms simulation=",statusTimings.simulation.average(),
         " record/acquire=",statusTimings.record.average()," submit=",statusTimings.submit.average(),
         " present=",statusTimings.present.average()," simulation samples=",statusTimings.simulation.count,
         " rendered samples=",statusTimings.record.count," skipped GPU-busy attempts=",statusTimings.skipped);
  if(statusTimings.gpu.count>0) {
    Log::i("Frame timings: GPU marker intervals average ms=",statusTimings.gpu.average()," samples=",statusTimings.gpu.count);
    auto passes = statusTimings.passes;
    std::sort(passes.begin(),passes.end(),[](const FrameTimings::Pass& a, const FrameTimings::Pass& b){
      return a.time.totalMs>b.time.totalMs;
      });
    // Log lines are cut at 256 characters
    std::string line;
    for(size_t i=0; i<passes.size() && i<12; ++i) {
      char ms[32];
      std::snprintf(ms,sizeof(ms),"=%.2f",passes[i].time.totalMs/double(statusTimings.gpu.count));
      line += (line.empty() ? "" : ", ") + passes[i].name + ms;
      if(line.size()>150 || i+1==passes.size() || i+1==12) {
        Log::i("Frame timings: slowest GPU passes ms per frame ",line);
        line.clear();
        }
      }
    } else {
    Log::i("Frame timings: GPU timestamps unavailable");
    }
  renderer.logSettings();
  statusSince = 0;
  statusTimings = {};
  }

double MainWindow::Fps::get() const {
  uint64_t sum=0,num=0;
  for(auto& i:dt)
    if(i>0) {
      sum+=i;
      num++;
      }
  if(num==0 || sum==0)
    return 60;
  uint64_t fps = (1000*100*num)/sum;
  return double(fps)/100.0;
  }

void MainWindow::Fps::push(uint64_t t) {
  for(size_t i=9;i>0;--i)
    dt[i]=dt[i-1];
  dt[0]=t;
  }

void MainWindow::BenchmarkData::push(uint64_t t) {
  fpsSum += t>0 ? (1000.0/double((t))) : 60.0;
  numFrames++;
  auto at = std::lower_bound(low1procent.begin(), low1procent.end(), t, std::greater<uint64_t>());
  low1procent.insert(at, t);
  low1procent.resize(std::min(low1procent.size(), (numFrames+99)/100));
  }

void MainWindow::BenchmarkData::clear() {
  low1procent.reserve(128);
  low1procent.clear();
  numFrames = 0;
  fpsSum = 0;
  }
