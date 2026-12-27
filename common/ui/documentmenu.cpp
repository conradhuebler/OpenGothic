#include "documentmenu.h"
#include "generatedmap.h"
#include "safearea.h"

#include "world/objects/interactive.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "utils/gthfont.h"
#include "utils/keycodec.h"
#include "gothic.h"

#include <algorithm>

using namespace Tempest;

static bool scriptKey(int32_t key) {
  auto* world = Gothic::inst().world();
  return world!=nullptr && world->script().dmaDocumentKey(key);
  }

DocumentMenu::~DocumentMenu() = default;

DocumentMenu::DocumentMenu(const KeyCodec& key)
  :keycodec(key) {
  setFocusPolicy(NoFocus);
  cursor = Resources::loadTexture("U.TGA");
  }

bool DocumentMenu::PageMask::isOpaque(int x, int y) const {
  if(!valid || x<0 || y<0 || x>=w || y>=h)
    return false;
  const size_t bit = size_t(y)*size_t(w)+size_t(x);
  return (opaque[bit>>3] & (uint8_t(1)<<(bit&7)))!=0;
  }

void DocumentMenu::show(const DocumentMenu::Show &doc) {
  document = doc;
  pageMasks.clear();
  // as large as the screen can show it
  map = GeneratedMap::make(document, uint32_t(std::clamp(std::max(w(),h()), 1024, 2048)));
  std::fill(std::begin(panKeys), std::end(panKeys), false);
  pageMasks.reserve(document.pages.size());
  for(auto& i:document.pages) {
    if(map!=nullptr)
      break;
    PageMask mask;
    auto pm = Resources::loadTexturePixmap((i.flg&F_Backgr) ? i.img : document.img);
    if(!pm.isEmpty() && pm.w()>0 && pm.h()>0 && pm.format()==TextureFormat::RGBA8) {
      mask.w = int(pm.w());
      mask.h = int(pm.h());
      const size_t pixels = size_t(mask.w)*size_t(mask.h);
      mask.opaque.assign((pixels+7)/8,0);
      const auto* rgba = static_cast<const uint8_t*>(pm.data());
      for(size_t p=0;p<pixels;++p) {
        if(rgba[p*4+3]>=32)
          mask.opaque[p>>3] |= uint8_t(1)<<(p&7);
        }
      mask.valid = true;
      }
    pageMasks.push_back(std::move(mask));
    }
  active   = true;
  update();
  }

void DocumentMenu::close() {
  if(!active)
    return;
  active=false;
  map.reset();
  pageMasks.clear();
  scriptKey(KeyCodec::keyToScanCode(Event::K_ESCAPE)); // the script forgets its book

  if(auto pl = Gothic::inst().player())
    pl->setInteraction(nullptr);
  }

void DocumentMenu::keyDownEvent(KeyEvent &e) {
  if(!active){
    e.ignore();
    return;
    }

  if(map!=nullptr && e.key!=Event::K_ESCAPE) {
    const auto act = keycodec.tr(e);
    if(e.key==Event::K_PageUp) {
      zoomBy(1.5f);
      return;
      }
    if(e.key==Event::K_PageDown) {
      zoomBy(1.f/1.5f);
      return;
      }
    if(e.key==Event::K_Home) {
      map->showAll();
      update();
      return;
      }
    const bool dir[4] = {e.key==Event::K_Left  || act==KeyCodec::Left  || act==KeyCodec::RotateL,
                         e.key==Event::K_Right || act==KeyCodec::Right || act==KeyCodec::RotateR,
                         e.key==Event::K_Up    || act==KeyCodec::Forward,
                         e.key==Event::K_Down  || act==KeyCodec::Back};
    for(int i=0; i<4; ++i)
      if(dir[i]) {
        panKeys[i] = true;
        return;
        }
    }

  if(e.key!=Event::K_ESCAPE && keycodec.tr(e)!=KeyCodec::Inventory){
    if(!scriptKey(KeyCodec::keyToScanCode(e.key)))
      e.ignore();
    return;
    }
  close();
  }

void DocumentMenu::keyUpEvent(KeyEvent& e) {
  // any of the keys of a direction may have been released, the others set it again with their repeat
  const auto act = keycodec.tr(e);
  if(e.key==Event::K_Left  || act==KeyCodec::Left  || act==KeyCodec::RotateL)
    panKeys[0] = false;
  if(e.key==Event::K_Right || act==KeyCodec::Right || act==KeyCodec::RotateR)
    panKeys[1] = false;
  if(e.key==Event::K_Up    || act==KeyCodec::Forward)
    panKeys[2] = false;
  if(e.key==Event::K_Down  || act==KeyCodec::Back)
    panKeys[3] = false;
  }

bool DocumentMenu::heroOnMap(float& u, float& v) const {
  auto pl = Gothic::inst().player();
  if(pl==nullptr || document.wbounds.w==0 || document.wbounds.h==0)
    return false;
  const auto pos = pl->position();
  u = (pos.x-float(document.wbounds.x))/float(document.wbounds.w);
  v = (pos.z-float(document.wbounds.y))/float(document.wbounds.h);
  return true;
  }

void DocumentMenu::zoomBy(float factor) {
  float u = -1, v = -1;
  heroOnMap(u,v);
  map->zoom(factor,u,v);
  update();
  }

void DocumentMenu::zoomMap(int wheel) {
  if(map!=nullptr && wheel!=0)
    zoomBy(wheel>0 ? 1.25f : 0.8f);
  }

void DocumentMenu::dragMap(Point by) {
  if(map==nullptr || by==Point())
    return;
  const Rect r = mapRect();
  // the picture goes with the hand
  map->pan(-float(by.x)/float(std::max(r.w,1)), -float(by.y)/float(std::max(r.h,1)));
  update();
  }

void DocumentMenu::tick(uint64_t dt) {
  if(map==nullptr || !active)
    return;
  const float step = 0.9f*float(std::min<uint64_t>(dt,50))/1000.f; // of what is in view, each second
  const float dx   = float(panKeys[1]) - float(panKeys[0]);
  const float dy   = float(panKeys[3]) - float(panKeys[2]);
  if(dx!=0.f || dy!=0.f) {
    map->pan(dx*step, dy*step);
    update();
    }
  if(map->poll())
    update();
  }

void DocumentMenu::computeLayout(float& scale, float& k, int& x, int& y) const {
  float mw = 0, mh = 0;
  for(auto& i:document.pages) {
    auto back = Resources::loadTexture((i.flg&F_Backgr) ? i.img : document.img);
    if(!back)
      continue;
    mw += float(back->w());
    mh = std::max(mh,float(back->h()));
    }

  // a single page is squeezed to the width below, a book has to fit as a whole
  const float fitW = document.pages.size()>1 ? mw : std::min(mw,800.f+float(document.margins.xMargin()));
  scale = Gothic::interfaceScale(this,Size(int(fitW),int(mh)));
  mw *= scale;
  mh *= scale;

  float maxW = float(800.f+float(document.margins.xMargin()))*scale;
  if(document.pages.size()>1) {
    // The margins of a book are made for pages of their full width, a squeezed one leaves a column of a word or two
    maxW = std::max(maxW,float(w()-margins().xMargin()));
    }
  k = std::min(1.f,maxW/std::max(mw,1.f));
  x = SafeArea::center(w(),int(k*mw),margins().left,margins().right);
  y = SafeArea::center(h(),int(mh),margins().top,margins().bottom);
  }

Rect DocumentMenu::mapRect() const {
  const int   aw = std::max(w()-margins().xMargin(), 1);
  const int   ah = std::max(h()-margins().yMargin(), 1);
  const Size  s  = map->size();
  const float k  = std::min(float(aw)*0.94f/float(s.w), float(ah)*0.94f/float(s.h));
  const int   mw = int(k*float(s.w)), mh = int(k*float(s.h));
  return Rect(SafeArea::center(w(),mw,margins().left,margins().right),
              SafeArea::center(h(),mh,margins().top,margins().bottom), mw, mh);
  }

bool DocumentMenu::hasPageAt(Point pos) const {
  if(!active)
    return false;
  if(map!=nullptr)
    return mapRect().contains(pos);

  float scale = 0, k = 0;
  int   x = 0, y = 0;
  computeLayout(scale,k,x,y);

  for(size_t idx=0;idx<document.pages.size();++idx) {
    auto& i    = document.pages[idx];
    auto  back = Resources::loadTexture((i.flg&F_Backgr) ? i.img : document.img);
    if(!back)
      continue;
    const int pw = int(k*scale*float(back->w()));
    const int ph = int(  scale*float(back->h()));
    if(Rect(x,y,pw,ph).contains(pos)) {
      if(idx>=pageMasks.size() || !pageMasks[idx].valid)
        return true;
      const int tx = int(int64_t(pos.x-x)*pageMasks[idx].w/std::max(pw,1));
      const int ty = int(int64_t(pos.y-y)*pageMasks[idx].h/std::max(ph,1));
      if(pageMasks[idx].isOpaque(tx,ty))
        return true;
      }
    x += pw;
    }
  return false;
  }

void DocumentMenu::paintEvent(PaintEvent &e) {
  if(!active)
    return;

  float scale = 0, k = 0;
  int   x = 0, y = 0;
  computeLayout(scale,k,x,y);
  auto  pl = Gothic::inst().player();

  Painter p(e);
  if(map!=nullptr) {
    const Rect r = mapRect();
    map->paint(p,r);
    float u = 0, v = 0;
    Point at;
    // a hero outside the town is not on the map of it
    if(heroOnMap(u,v) && map->onScreen(u,v,r,at))
      paintCursor(p,at);
    return;
    }
  for(auto& i:document.pages) {
    const GthFont* fnt = nullptr;
    if(i.flg&F_Font)
      fnt = &Resources::font(i.font, Resources::FontType::Normal, scale); else
      fnt = &Resources::font(document.font, Resources::FontType::Normal, scale);
    if(fnt==nullptr)
      fnt = &Resources::font(scale);
    auto back = Resources::loadTexture((i.flg&F_Backgr) ? i.img : document.img);
    if(!back)
      continue;

    const int w = int(k*scale*float(back->w()));
    const int h = int(  scale*float(back->h()));

    p.setBrush(*back);
    p.drawRect(x,y,w,h,
               0,0,back->w(),back->h());

    p.setBrush(Color(0.04f,0.04f,0.04f,1));

    int  textY = 0;
    auto print = [&](std::string_view text, Margin mgr) {
      mgr.left   = int(float(mgr.left)  *scale);
      mgr.right  = int(float(mgr.right) *scale);
      mgr.top    = std::max(textY,int(float(mgr.top)*scale));
      mgr.bottom = int(float(mgr.bottom)*scale);
      fnt->drawText(p,x+mgr.left,
                    y+mgr.top+fnt->pixelSize(),
                    w - mgr.xMargin(),
                    h - mgr.yMargin(),
                    text, Tempest::AlignLeft);
      return mgr.top + fnt->textSize(w-mgr.xMargin(),text).h;
      };
    for(auto& t:i.printed)
      textY = print(t.text,t.margins);
    print(i.text,(i.flg&F_Margin) ? i.margins : document.margins);

    if(document.showPlayer && pl!=nullptr) {
      auto  pos = pl->position();
      float wx  = (pos.x-float(document.wbounds.x))/float(document.wbounds.w);
      float wy  = (pos.z-float(document.wbounds.y))/float(document.wbounds.h);
      paintCursor(p, Point(x+int(wx*float(w)), y+int(wy*float(h))));
      }
    x+=w;
    }
  }

void DocumentMenu::paintCursor(Painter& p, Point at) {
  auto pl = Gothic::inst().player();
  if(cursor==nullptr || pl==nullptr)
    return;
  p.setBrush(*cursor);
  p.pushState();
  p.translate(at.x,at.y);
  p.rotate(-pl->rotation()-90);
  const float zoom = Gothic::interfaceZoom(this);
  const int   cw   = int(float(cursor->w())*zoom), ch = int(float(cursor->h())*zoom);
  p.drawRect(-cw/2,-ch/2,cw,ch, 0,0,cursor->w(),cursor->h());
  p.popState();
  }
