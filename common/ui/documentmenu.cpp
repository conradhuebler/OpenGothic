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

  if(e.key!=Event::K_ESCAPE && keycodec.tr(e)!=KeyCodec::Inventory){
    if(!scriptKey(KeyCodec::keyToScanCode(e.key)))
      e.ignore();
    return;
    }
  close();
  }

void DocumentMenu::keyUpEvent(KeyEvent&) {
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
  const float k  = std::min(float(aw)*0.94f/float(map->w()), float(ah)*0.94f/float(map->h()));
  const int   mw = int(k*float(map->w())), mh = int(k*float(map->h()));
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
    p.setBrush(*map);
    p.drawRect(r.x,r.y,r.w,r.h, 0,0,map->w(),map->h());
    if(pl!=nullptr) {
      auto  pos = pl->position();
      float wx  = (pos.x-float(document.wbounds.x))/float(document.wbounds.w);
      float wy  = (pos.z-float(document.wbounds.y))/float(document.wbounds.h);
      // a hero outside the town is not on the map of it
      if(wx>=0.f && wx<=1.f && wy>=0.f && wy<=1.f)
        paintCursor(p, wx, wy, r);
      }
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
      paintCursor(p, wx, wy, Rect(x,y,w,h));
      }
    x+=w;
    }
  }

void DocumentMenu::paintCursor(Painter& p, float wx, float wy, const Rect& page) {
  auto pl = Gothic::inst().player();
  if(cursor==nullptr || pl==nullptr)
    return;
  p.setBrush(*cursor);
  int cx = page.x+int(wx*float(page.w));
  int cy = page.y+int(wy*float(page.h));

  p.pushState();
  p.translate(cx,cy);
  p.rotate(-pl->rotation()-90);
  const float zoom = Gothic::interfaceZoom(this);
  const int   cw   = int(float(cursor->w())*zoom), ch = int(float(cursor->h())*zoom);
  p.drawRect(-cw/2,-ch/2,cw,ch, 0,0,cursor->w(),cursor->h());
  p.popState();
  }
