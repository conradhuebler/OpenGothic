#include "worldeditor.h"

#include <Tempest/Painter>
#include <Tempest/Log>
#include <Tempest/ListView>
#include <Tempest/Button>
#include <Tempest/Application>
#include <Tempest/Layout>
#include <Tempest/Panel>
#include <Tempest/Platform>

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/gametime.h"
#include "graphics/backdrop.h"
#include "ui/controls/filtermenu.h"
#include "ui/controls/searchline.h"
#include "ui/property/propertydelegate.h"
#include "ui/projectitemview.h"
#include "ui/vobtreeview.h"
#include "objects/worldedit.h"
#include "objects/rayquery.h"
#include "assets.h"
#include "editorwindow.h"
#include "resources.h"
#include "utils/fileext.h"
#include "editoroutput.h"
#include "restart.h"

#include <fstream>
#include <unordered_set>

#include <zenkit/vobs/Misc.hh>
#include <zenkit/vobs/MovableObject.hh>

using namespace Tempest;

struct WorldEditor::ViewportLayout final : public Layout {
  void applyLayout() override {
    const int pad        = owner()->style().metrics().margin;
    const int width      = owner()->w();
    const int height     = owner()->h();
    const int buttonSize = owner()->style().metrics().buttonSize;

    const int sideHeight = 3 * buttonSize;
    if(count()>0)
      at(0)->setGeometry(pad, pad, width - 2 * pad, buttonSize);
    if(count()>1)
      at(1)->setGeometry(pad, std::max(pad, (height - sideHeight) / 2), buttonSize, sideHeight);
    }
  };

struct WorldEditor::VobFocusButton final : public Button {
  public:
    Signal<void()> onDoubleClick;

  protected:
    void mouseDoubleClickEvent(MouseEvent& e) override {
      onDoubleClick();
      Button::mouseDownEvent(e);
      }
  };

struct WorldEditor::ViewportSettingsButton final : public Button {
  void paintEvent(PaintEvent& e) override {
    {
      Painter p(e);
      const auto& colors = Assets::inst().colors;
      p.setBrush(state().moveOver ? colors.highlight : colors.workspace);
      p.drawRect(0, 0, w(), h());
      p.setBrush(state().pressed ? colors.workspaceD : colors.panel);
      p.drawRect(1, 1, w()-2, h()-2);
    }
    Button::paintEvent(e);
    }
  };

struct WorldEditor::VobClassFilterButton final : Button {
  explicit VobClassFilterButton(VobTreeView& tree) : tree(tree) {
    setButtonType(T_ToolButton);
    setIcon(Assets::inst().ic.filterList);
    onClick.bind(this, &VobClassFilterButton::showFilters);
    }

  private:
    void showFilters() {
      FilterMenu menu(tree);
      menu.show(*this);
      setButtonType(tree.hasClassFilters() ? T_PushButton : T_ToolButton);
      }

    VobTreeView& tree;
  };

void WorldEditor::Anim::start(Vec3 from, Vec3 to, uint64_t now) {
  this->from = from;
  this->to   = to;
  started    = now;
  active     = true;
  }

bool WorldEditor::Anim::tick(Camera& camera, uint64_t now) {
  if(!active)
    return false;

  constexpr uint64_t duration = 500;
  const float        t        = float(std::min(now-started, duration))/float(duration);
  const float        eased    = t*t*(3.f-2.f*t);
  camera.setPosition(from+(to-from)*eased);
  active = t<1.f;
  return true;
  }

struct WorldEditor::Gizmo {
  static constexpr float TMax = 1e30f;

  Gizmo(Vec3 origin):origin(origin) {}

  Vec3 origin;

  struct HitResult {
    float hitT = TMax;
    int   axis = -1;
    };

  static void handleHit(HitResult& hit, float t, int axis) {
    if(t >= hit.hitT)
      return;
    // hit.norm = n;
    hit.hitT = t;
    hit.axis = axis;
    }

  static float sign(float x) {
    if(x>0.f)
      return +1.f;
    if(x<0.f)
      return -1.f;
    return 0.f;
    }

  static float dot(Vec2 a, Vec2 b) { return Vec2::dotProduct(a,b); }

  static float dot(Vec3 a, Vec3 b) { return Vec3::dotProduct(a,b); }

  static float dot2(Vec3 d) { return Vec3::dotProduct(d,d); }

  static bool cylIntersect(HitResult& hit, int axis, Vec3 ro, Vec3 rd, Vec3 a, Vec3 b, float ra) {
    Vec3  ba = b  - a;
    Vec3  oc = ro - a;

    float baba = Vec3::dotProduct(ba,ba);
    float bard = Vec3::dotProduct(ba,rd);
    float baoc = Vec3::dotProduct(ba,oc);
    float k2   = baba            - bard*bard;
    float k1   = baba*Vec3::dotProduct(oc,rd) - baoc*bard;
    float k0   = baba*Vec3::dotProduct(oc,oc) - baoc*baoc - ra*ra*baba;
    float h    = k1*k1 - k2*k0;

    if( h<0.0 )
      return false;//no intersection
    h = std::sqrt(h);
    float t = (-k1-h)/k2;
    // body
    float y = baoc + t*bard;
    if( y>0.0 && y<baba ) {
      handleHit(hit, t, axis);
      return true;
      }

    // caps
    t = ( ((y<0.0) ? 0.0 : baba) - baoc)/bard;
    if(abs(k1+k2*t) < h) {
      handleHit(hit, t, axis);
      return true;
      }

    return false; //no intersection
    }

  static bool sphereIntersect(HitResult& hit, int axis, Vec3 ro, Vec3 rd, Vec3 center, float radius) {
    Vec3 oc = ro - center;

    float b = dot(oc, rd);
    float c = dot(oc, oc) - radius * radius;

    float h = b*b - c;

    if(h < 0.0)
      return false;

    h = sqrt(h);

    float t = -b - h;

    // Camera is inside sphere: use far intersection.
    if(t < 0.0)
      t = -b + h;

    if(t < 0.0)
      return false;

    handleHit(hit, t, axis);
    return true;
    }

  static bool coneIntersect(HitResult& hit, int axis, Vec3 ro, Vec3 rd, Vec3 pa, Vec3 pb, float ra, float rb) {
    Vec3  ba = pb - pa;
    Vec3  oa = ro - pa;
    Vec3  ob = ro - pb;
    float m0 = Vec3::dotProduct(ba,ba);
    float m1 = Vec3::dotProduct(oa,ba);
    float m2 = Vec3::dotProduct(rd,ba);
    float m3 = Vec3::dotProduct(rd,oa);
    float m5 = Vec3::dotProduct(oa,oa);
    float m9 = Vec3::dotProduct(ob,ba);

    // caps
    if(m1 < 0.0) {
      if(dot2(oa*m2-rd*m1) < (ra*ra*m2*m2)) {
        // delayed division
        handleHit(hit, -m1/m2, axis);
        return true;
        }
      }
    else if(m9 > 0.0) {
      float t = -m9/m2;                     // NOTE delayed division
      if(dot2(ob+rd*t) < (rb*rb)) {
        handleHit(hit, t, axis);
        return true;
        }
      }

    // body
    float rr = ra - rb;
    float hy = m0 + rr*rr;
    float k2 = m0*m0    - m2*m2*hy;
    float k1 = m0*m0*m3 - m1*m2*hy + m0*ra*(rr*m2*1.0        );
    float k0 = m0*m0*m5 - m1*m1*hy + m0*ra*(rr*m1*2.0 - m0*ra);
    float h  = k1*k1 - k2*k0;
    if(h < 0.0)
      return false; //no intersection
    float t = (-k1-sqrt(h))/k2;
    float y = m1 + t*m2;
    if(y < 0.0 || y > m0)
      return false; //no intersection
    handleHit(hit, t, axis);
    return true;
    }

  static void arrowIntersect(HitResult& hit, int axis, Vec3 ro, Vec3 rd, Vec3 origin, float scale) {
    Vec3 off0 = Vec3(0), off1 = Vec3(0), off2 = Vec3(0);
    if(axis==0) {
      off0.x = scale*10;
      off1.x = scale*160;
      off2.x = scale*200;
      }
    else if(axis==1) {
      off0.y = scale*10;
      off1.y = scale*160;
      off2.y = scale*200;
      }
    else if(axis==2) {
      off0.z = scale*10;
      off1.z = scale*160;
      off2.z = scale*200;
      }

    cylIntersect (hit, axis, ro, rd, origin, origin + off1, 4.0 * scale);
    coneIntersect(hit, axis, ro, rd, origin + off1, origin + off2, 10.0 * scale, 0);
    }

  bool rotationRingIntersect(HitResult& hit, int axis, Vec3 ro, Vec3 rd, float rIn, float rOut) {
    ro -= origin;
    if(axis == 0) {
      ro = Vec3(ro.z, ro.y, ro.x);
      rd = Vec3(rd.z, rd.y, rd.x);
      }
    else if(axis == 1) {
      ro = Vec3(ro.x, ro.z, ro.y);
      rd = Vec3(rd.x, rd.z, rd.y);
      }
    else {
      ro = ro;
      rd = rd;
      }

    float po  = 1.0;
    float Ra2 = 0.5*(rIn + rOut); Ra2*=Ra2;
    float ra2 = 0.5*(rIn - rOut); ra2*=ra2;

    float m = Vec3::dotProduct(ro, ro);
    float n = Vec3::dotProduct(ro, rd);
    float k = (m + Ra2 - ra2)/2.0;
    float k3 = n;
    float k2 = n*n - Ra2*dot(Vec2(rd.x,rd.y),Vec2(rd.x,rd.y)) + k;
    float k1 = n*k - Ra2*dot(Vec2(rd.x,rd.y),Vec2(ro.x,ro.y));
    float k0 = k*k - Ra2*dot(Vec2(ro.x,ro.y),Vec2(ro.x,ro.y));

    if(abs(k3*(k3*k3-k2)+k1) < 0.01) {
      po = -1.0;
      float tmp=k1; k1=k3; k3=tmp;
      k0 = 1.0/k0;
      k1 = k1*k0;
      k2 = k2*k0;
      k3 = k3*k0;
      }

    float c2 = k2*2.0 - 3.0*k3*k3;
    float c1 = k3*(k3*k3-k2)+k1;
    float c0 = k3*(k3*(c2+2.0*k2)-8.0*k1)+4.0*k0;
    c2 /= 3.0;
    c1 *= 2.0;
    c0 /= 3.0;
    float Q = c2*c2 + c0;
    float R = c2*c2*c2 - 3.0*c2*c0 + c1*c1;
    float h = R*R - Q*Q*Q;

    if( h>=0.0 ) {
      h = sqrt(h);
      float v = sign(R+h)*pow(abs(R+h),1.0/3.0); // cube root
      float u = sign(R-h)*pow(abs(R-h),1.0/3.0); // cube root
      Vec2 s = Vec2( (v+u)+4.0*c2, (v-u)*sqrt(3.0));
      float y = sqrt(0.5*(s.length()+s.x));
      float x = 0.5*s.y/y;
      float r = 2.0*c1/(x*x+y*y);
      float t1 =  x - r - k3; t1 = (po<0.0)?2.0/t1:t1;
      float t2 = -x - r - k3; t2 = (po<0.0)?2.0/t2:t2;
      float t = TMax;
      if( t1>0.0 ) t=t1;
      if( t2>0.0 ) t=std::min(t,t2);

      handleHit(hit, t, axis);
      return true;
      }

    float sQ = sqrt(Q);
    float w = sQ*cos( acos(-R/(sQ*Q)) / 3.0 );
    float d2 = -(w+c2);
    if( d2<0.0 )
      return false;
    float d1 = sqrt(d2);
    float h1 = sqrt(w - 2.0*c2 + c1/d1);
    float h2 = sqrt(w - 2.0*c2 - c1/d1);
    float t1 = -d1 - h1 - k3; t1 = (po<0.0)?2.0/t1:t1;
    float t2 = -d1 + h1 - k3; t2 = (po<0.0)?2.0/t2:t2;
    float t3 =  d1 - h2 - k3; t3 = (po<0.0)?2.0/t3:t3;
    float t4 =  d1 + h2 - k3; t4 = (po<0.0)?2.0/t4:t4;
    float t = TMax;
    if( t1>0.0 ) t=t1;
    if( t2>0.0 ) t=std::min(t,t2);
    if( t3>0.0 ) t=std::min(t,t3);
    if( t4>0.0 ) t=std::min(t,t4);

    handleHit(hit, t, axis);
    return true;
    }

  static float planeDistance(Vec3 src, Vec3 dir, Vec3 origin, int normal) {
    const float direction[] = {dir.x, dir.y, dir.z};
    const auto  delta       = origin - src;
    const float offset[]    = {delta.x, delta.y, delta.z};
    if(std::abs(direction[normal]) < 0.0001f)
      return 0.f;
    return offset[normal] / direction[normal];
    }

  static int intersectPos(const Matrix4x4& v, const Matrix4x4& vp, Vec2 pos, Vec3 origin) {
    auto vInv  = v;
    auto vpInv = vp;
    vInv.inverse();
    vpInv.inverse();

    Vec3 dst = {pos.x, pos.y, 1};
    vpInv.project(dst);

    Vec3 src = {};
    vInv.project(src);

    const Vec4  pos4  = vp * Vec4(origin.x, origin.y, origin.z, 1.0);
    const float scale = pos4.w/1000.0;
    if(scale <= 0.f)
      return -1;
    const auto dir = Vec3::normalize(dst-src);

    HitResult ret = {};
    ret.hitT = TMax;

    Gizmo giz{origin};
    for(int axis = 0; axis<3; ++axis) {
      giz.arrowIntersect(ret, axis, src, dir, origin, scale);
      }
    for(int plane = 0; plane < 3; ++plane) {
      const float t = planeDistance(src, dir, origin, (plane + 2) % 3);
      if(t <= 0.f || t >= ret.hitT)
        continue;

      const auto  local   = (src + t * dir - origin) / scale;
      const float coord[] = {local.x, local.y, local.z};
      const float u       = coord[plane];
      const float v       = coord[(plane + 1) % 3];
      if(32.f <= u && u <= 76.f && 32.f <= v && v <= 76.f)
        handleHit(ret, t, 3 + plane);
      }
    return ret.axis;
    }

  static int intersectRot(const Matrix4x4& v, const Matrix4x4& vp, Vec2 pos, Vec3 origin) {
    auto vInv  = v;
    auto vpInv = vp;
    vInv.inverse();
    vpInv.inverse();

    Vec3 dst = {pos.x, pos.y, 1};
    vpInv.project(dst);

    Vec3 src = {pos.x, pos.y, 0};
    vInv.project(src);

    const Vec4  pos4  = vp * Vec4(origin.x, origin.y, origin.z, 1.0);
    const float scale = pos4.w/1000.0;
    const auto  dir   = Vec3::normalize(dst-src);

    HitResult ret = {};
    ret.hitT = TMax;

    Gizmo giz{origin};
    for(int axis = 0; axis<3; ++axis) {
      giz.rotationRingIntersect(ret, axis, src, dir, 145.0 * scale, 155.0 * scale);
      }
    giz.sphereIntersect(ret, -1, src, dir, origin, 145.0 * scale);
    return ret.axis;
    }
  };


WorldEditor::WorldEditor() {
  setFocusPolicy(Tempest::ClickFocus);

  auto& top = addWidget(new Widget());
  top.setLayout(Horizontal);
  top.addWidget(new Widget());

  viewportSettingsButton = &top.addWidget(new ViewportSettingsButton());
  viewportSettingsButton->setIcon(Assets::inst().ic.settingsPhotoCamera);
  viewportSettingsButton->setButtonType(Button::T_FlatButton);
  viewportSettingsButton->setFocusPolicy(NoFocus);
  viewportSettingsButton->setSizePolicy(Fixed);
  viewportSettingsButton->setMaximumSize(Size(Application::style().metrics().buttonSize));
  viewportSettingsButton->onClick.bind(this, &WorldEditor::showViewportSettings);

  auto& side = addWidget(new Panel());
  side.setLayout(Vertical);
  side.setMargins(Margin(0));
  for(const auto* label : {"Move", "Rotate", "Scale"}) {
    auto& button = side.addWidget(new Button());
    button.setText(label);
    button.setButtonType(Button::T_ToolButton);
    button.setFocusPolicy(NoFocus);
    }
  side.setVisible(false);
  setLayout(new ViewportLayout());

#ifdef __OSX__
  onDelete = Shortcut(*this, Event::M_NoModifier, Event::K_Back);
#else
  onDelete = Shortcut(*this, Event::M_NoModifier, Event::K_Delete);
#endif
  onDelete.onActivated.bind(this, &WorldEditor::deleteVob);
  onDuplicate = Shortcut(*this, Event::M_Command, Event::K_D);
  onDuplicate.onActivated.bind(this, &WorldEditor::duplicateVob);

  timer.timeout.bind(this, &WorldEditor::tick);
  lastTimerTick = Application::tickCount();
  timer.start(16);
  renderer.setHudCallback(Renderer::HudStage::AfterWater, [this](auto& cmd) { drawLightsHud(cmd); });
  renderer.setHudCallback(Renderer::HudStage::AfterReflections, [this](auto& cmd) { drawGizmo(cmd); });
  EditorWindow::onUpdate3D.bind(this, &WorldEditor::update3d);
  }

WorldEditor::~WorldEditor() {
  EditorWindow::onUpdate3D.ubind(this, &WorldEditor::update3d);
  }

std::string_view WorldEditor::title() const {
  return "";
  }

void WorldEditor::preload(ProjectItem&) const {
  }

bool WorldEditor::load(ProjectItem& it) {
  try {
    level = it.get<WorldEdit>();
    cameraAnim = Anim();

    camera.setMarvinMode(Camera::M_Free);
    camera.setPosition(Vec3(0,500,0));
    camera.setSpin(PointF(0));
    camera.setAngles(camera.spin());

    vobTree->setWorld(*level);
    setStatus("");

    if(const char* file = std::getenv("OG_SPACER_SCRIPT")) {
      std::ifstream in(file);
      for(std::string line; std::getline(in, line);)
        if(!line.empty() && line[0]!='#')
          script.push_back(line);
      scriptPos  = 0;
      scriptWait = 0;
      // started anew for another level: the script goes on where it was
      if(const char* pos = std::getenv("OG_SPACER_SCRIPT_POS"))
        scriptPos = size_t(std::atoll(pos));
      }
    resume();

    return true;
    }
  catch(...) {
    Tempest::Log::e("unable to load landscape mesh");
    return false;
    }
  }

void WorldEditor::focusVobSearch() {
  if(vobSearch==nullptr)
    return;

  vobSearch->setFocus(true);
  vobSearch->setSelection(0, vobSearch->text().size());
  vobSearch->update();
  }

BaseEditor::BaseTool* WorldEditor::createToolpanel(ToolWindow::Tool tool) {
  if(tool==ToolWindow::T_VobTree) {
    auto ctrl = new BaseTool();
    ctrl->setLayout(Vertical);

    auto& toolbar = ctrl->addWidget(new Widget());
    toolbar.setLayout(Horizontal);
    toolbar.setSizePolicy(Preferred, Fixed);

    vobSearch = &toolbar.addWidget(new SearchLine("Search (Ctrl+L)"));
    vobSearch->setSizePolicy(Expanding, Preferred);

    const auto& icons  = Assets::inst().ic;
    const int   size   = toolbar.style().metrics().buttonSize;
    const int   height = std::max(size, vobSearch->sizeHint().h);
    toolbar.setMinimumSize(0, height);

    auto& focus = toolbar.addWidget(new VobFocusButton());
    focus.setButtonType(Button::T_ToolButton);
    focus.setMinimumSize(size, 0);
    focus.setSizePolicy(Fixed, Preferred);
    focus.setIcon(icons.target);

    vobTree = &ctrl->addWidget(new VobTreeView());
    vobTree->setSizePolicy(Preferred, Expanding);

    auto& classFilter = toolbar.addWidget(new VobClassFilterButton(*vobTree), 0);
    classFilter.setMinimumSize(size, 0);
    classFilter.setSizePolicy(Fixed, Preferred);

    vobTree->onVobSelected.bind(this, &WorldEditor::selectVob);
    vobTree->onVobDoubleClicked.bind(this, &WorldEditor::focusCameraOnVob);
    vobSearch->onTextChanged.bind(vobTree, &VobTreeView::setFilter);
    focus.onClick.bind(vobTree, &VobTreeView::revealSelection);
    focus.onDoubleClick.bind(this, &WorldEditor::focusCameraOnVob);
    return ctrl;
    }
  if(tool==ToolWindow::T_VobProp) {
    auto ctrl = new BaseTool();
    auto& list     = ctrl->addWidget(new Tempest::ListView());
    auto& delegate = *list.setDelegate(new PropertyDelegate());
    ctrl->setLayout(Vertical);
    delegate.onChanged = [this](std::unique_ptr<Command::Action<WorldEdit>>& cmd, bool commit) {
      setVobProperty(cmd, commit);
      };

    propertyDelegate = &delegate;
    return ctrl;
    }
  return nullptr;
  }

void WorldEditor::undo() {
  timeline.undo(*level);
  landChanged();
  vobTree->updateView();
  if(selVob!=nullptr && !level->isValidVob(selVob)) {
    selectVob(nullptr);
    return;
    }
  propertyDelegate->update();
  update();
  }

void WorldEditor::redo() {
  timeline.redo(*level);
  landChanged();
  vobTree->updateView();
  if(selVob!=nullptr && !level->isValidVob(selVob)) {
    selectVob(nullptr);
    return;
    }
  propertyDelegate->update();
  update();
  }

bool WorldEditor::hasUnsavedChanges() const {
  return timeline.hasUnsavedChanges();
  }

void WorldEditor::processKeyboard(Tempest::KeyEvent& e) {
  const bool dw = e.type()==KeyEvent::KeyDown;
  if(e.key==KeyEvent::K_W)
    ctrl[KeyCodec::Forward] = dw;
  if(e.key==KeyEvent::K_A)
    ctrl[KeyCodec::Left] = dw;
  if(e.key==KeyEvent::K_S)
    ctrl[KeyCodec::Back] = dw;
  if(e.key==KeyEvent::K_D)
    ctrl[KeyCodec::Right] = dw;
  if(e.key==KeyEvent::K_LShift || e.key==KeyEvent::K_RShift)
    map.shift = dw;
  }

void WorldEditor::keyDownEvent(Tempest::KeyEvent& e) {
  processKeyboard(e);
  update();
  }

void WorldEditor::keyUpEvent(Tempest::KeyEvent& e) {
  processKeyboard(e);
  if(state==State::T_Idle && level!=nullptr && worldsKey(e)) {
    setStatus("");
    update();
    return;
    }
  if(state==State::T_Idle && level!=nullptr && e.key==KeyEvent::K_K) {
    mapShow(!map.on);
    return;
    }
  if(map.on && level!=nullptr) {
    // the map has its own keys and those of the land tools; the others belong to the view
    if(!mapKey(e))
      landKey(e);
    setStatus("");
    update();
    return;
    }
  if(state==State::T_Idle && level!=nullptr && landKey(e)) {
    setStatus("");
    update();
    return;
    }
  if(state==State::T_Idle && level!=nullptr) {
    if(e.key==KeyEvent::K_M) {
      showMarkers = !showMarkers;
      }
    else if(e.key==KeyEvent::K_C) {
      connectWay();
      }
    else if(e.key==KeyEvent::K_F) {
      insertPoint(false, mouseHit());
      }
    else if(e.key==KeyEvent::K_P) {
      insertPoint(true, mouseHit());
      }
    }
  if(e.key==KeyEvent::K_1) {
    gizmoMode = GizmoMode::Drag;
    }
  else if(e.key==KeyEvent::K_2) {
    gizmoMode = GizmoMode::Rotate;
    }
  else if(e.key==KeyEvent::K_3) {
    gizmoMode = GizmoMode::Scale;
    }
  update();
  }

void WorldEditor::mouseDownEvent(Tempest::MouseEvent& e) {
  worlds.lastDown = Application::tickCount();
  worlds.lastAt   = e.pos();
  if(level!=nullptr && worldsPress(e)) {
    update();
    return;
    }
  if(map.on && level!=nullptr) {
    mapPress(e);
    update();
    return;
    }
  cameraAnim = Anim();
  mpos       = e.pos();
  mouse      = e.pos();
  state      = State::T_Idle;

  if(e.button==Tempest::Event::ButtonLeft && land.on && level!=nullptr) {
    landPress(mpos);
    }
  else if(e.button==Tempest::Event::ButtonLeft) {
    const int giz = gizmoQuery(mpos);
    if(0<=giz && giz<6 && gizmoMode==GizmoMode::Drag) {
      const auto drag = State(uint32_t(State::T_DragX) + giz);
      if(dragVob(mpos, *selVob, drag, true))
        state = drag;
      }
    else if(0<=giz && giz<3 && gizmoMode==GizmoMode::Rotate) {
      state = State(uint32_t(State::T_RotX) + giz);
      rotateVob(mpos, *selVob, state, true);
      }
    else {
      if(auto vob = pickMarker(mpos))
        selectVob(vob);
      else if(auto vob = rayQuery(mpos).vob())
        selectVob(vob);
      }
    }
  else if(e.button==Tempest::Event::ButtonRight) {
    state = State::T_WASD;
    }

  update();
  }

void WorldEditor::mouseUpEvent(Tempest::MouseEvent& e) {
  if(map.on && level!=nullptr) {
    mapRelease(e);
    return;
    }
  if(land.pressed)
    landRelease(e.pos());
  state = State::T_Idle;
  update();
  }

void WorldEditor::mouseDragEvent(Tempest::MouseEvent& e) {
  if(map.on && level!=nullptr) {
    mapDrag(e);
    return;
    }
  const auto dp = (e.pos()-mpos);
  mpos  = e.pos();
  mouse = e.pos();

  if(land.pressed) {
    landDrag(mpos);
    }
  else if(state==State::T_WASD) {
    PointF dpScaled = PointF(dp.x, dp.y);
    dpScaled.x/=float(w());
    dpScaled.y/=float(h());

    static float mul = 270.f;
    dpScaled *= mul;

    auto rot = camera.spin() + PointF(dpScaled.y,-dpScaled.x);
    camera.setSpin(rot);
    camera.setAngles(camera.spin());
    update();
    }
  else if(State::T_DragX <= state && state <= State::T_DragZX) {
    if(selVob!=nullptr && selVob->get()!=nullptr) {
      dragVob(mpos, *selVob, state);
      }
    }
  else if(state==State::T_RotX || state==State::T_RotY || state==State::T_RotZ) {
    if(selVob!=nullptr && selVob->get()!=nullptr) {
      rotateVob(mpos, *selVob, state);
      }
    }
  }

void WorldEditor::mouseMoveEvent(Tempest::MouseEvent& e) {
  mouse = e.pos();
  if(map.on && level!=nullptr) {
    map.pointer = e.pos();
    setStatus("");
    return;
    }
  BaseEditor::mouseMoveEvent(e);
  }

void WorldEditor::mouseWheelEvent(Tempest::MouseEvent& e) {
  if(worlds.open && level!=nullptr && e.delta!=0 && worldsPanel(worldsRows().size()).contains(e.pos())) {
    worlds.scroll = std::max(0, worlds.scroll + (e.delta>0 ? -3 : 3));
    update();
    return;
    }
  if(map.on && level!=nullptr && e.delta!=0) {
    mapZoom(e.delta>0 ? 1.f/1.25f : 1.25f, e.pos());
    return;
    }
  e.ignore();
  }

void WorldEditor::moveDropOver(DropOverEvent& ev) {
  if(auto itm = dynamic_cast<ProjectItemView*>(&ev.drop())) {
    const auto type = itm->it.type();
    if(type==ProjectItem::T_StaticMesh || type==ProjectItem::T_AnimMesh) {
      auto name = std::string(itm->it.name());
      FileExt::exchangeExt(name, "MRM", "3DS");

      const auto query = rayQuery(ev.pos());

      if(type==ProjectItem::T_AnimMesh) {
        auto vob  = std::make_shared<zenkit::VInteractiveObject>();
        vob->type = zenkit::VirtualObjectType::oCMobInter;
        insertVob = std::make_unique<WorldEdit::Vob>(std::move(vob));
        } else {
        insertVob = std::make_unique<WorldEdit::Vob>();
        }
      insertVob->setVisual(*level, name);
      insertVob->setCollision(*level, false);
      insertVob->setPosition(query.hitPos());

      ev.accept();
      ev.setUiVisible(false);
      update();
      }
    if(itm->it.type()==ProjectItem::T_ScriptItem) {
      const auto query = rayQuery(ev.pos());

      auto vob = std::make_shared<zenkit::VItem>();
      vob->type     = zenkit::VirtualObjectType::oCItem;
      vob->instance = itm->it.name();
      vob->vob_name = itm->it.name();

      insertVob.reset(new WorldEdit::Vob(vob));
      insertVob->setVisual(*level, "");
      insertVob->setCollision(*level, false);
      insertVob->setPosition(query.hitPos());

      ev.accept();
      ev.setUiVisible(false);
      update();
      }
    if(itm->it.type()==ProjectItem::T_LightPreset) {
      const auto query = rayQuery(ev.pos());

      auto vob = std::make_shared<zenkit::VLight>();
      if(auto p = itm->it.get<zenkit::LightPreset>()) {
        static_cast<zenkit::LightPreset&>(*vob) = *p;
        }
      vob->type     = zenkit::VirtualObjectType::zCVobLight;
      vob->vob_name = itm->it.name();

      insertVob.reset(new WorldEdit::Vob(vob));
      insertVob->setVisual(*level, "");
      insertVob->setCollision(*level, false);
      insertVob->setPosition(query.hitPos());

      ev.accept();
      ev.setUiVisible(false);
      update();
      }
    if(itm->it.type()==ProjectItem::T_Texture) {
      if(insertVob==nullptr) {
        auto name = std::string(itm->it.name());
        if(name.ends_with("-C.TEX")) {
          name.resize(name.size() - 6);
          name += ".TGA";
          }

        auto decal = std::make_shared<zenkit::VisualDecal>();
        decal->name         = name;
        decal->type         = zenkit::VisualType::DECAL;
        decal->dimension    = zenkit::Vec2(50.f, 50.f); // half-extents in centimeters
        decal->two_sided    = true;
        decal->alpha_func   = zenkit::AlphaFunction::BLEND;
        decal->alpha_weight = 255;

        auto vob = std::make_shared<zenkit::VirtualObject>();
        vob->type        = zenkit::VirtualObjectType::zCVob;
        vob->visual_name = name;
        vob->visual      = std::move(decal);
        vob->show_visual = true;
        vob->cd_static   = false;
        vob->cd_dynamic  = false;

        insertVob = std::make_unique<WorldEdit::Vob>(std::move(vob));
        insertVob->setCollision(*level, false);
        }
      placeDecal(rayQuery(ev.pos()));

      ev.accept();
      ev.setUiVisible(false);
      update();
      }
    }
  }

void WorldEditor::moveDropLeave(DropOverEvent& ev) {
  ev.setUiVisible(true);
  insertVob.reset();
  update();
  }

void WorldEditor::dropDone(DropOverEvent& ev) {
  const auto query = rayQuery(ev.pos());

  const auto& visual = (*insertVob)->visual;
  if(visual!=nullptr && visual->type==zenkit::VisualType::DECAL) {
    placeDecal(query);
    } else {
    insertVob->setCollision(*level, true);
    insertVob->setPosition(query.hitPos());
    }

  auto vob = insertVob.get();
  timeline.push(*level, new CmdNewVob(insertVob.release()));
  vobTree->updateView();
  invalidateTab();
  selectVob(vob);
  }

void WorldEditor::paintEvent(PaintEvent& e) {
  Painter p(e);
  if(map.on && level!=nullptr) {
    drawMap(p);
    drawWorlds(p);
    return;
    }
  p.setBrush(textureCast<Texture2d&>(sceneImage));
  p.drawRect(0, 0, w(), h(),
             0, 0, sceneImage.w(), sceneImage.h());
  if(level==nullptr)
    return;
  if(showMarkers)
    drawMarkers(p);
  drawLand(p);

  auto font = Assets::inst().fntSmall;
  p.setFont(font);
  const int th = font.textSize(status).h;
  p.setBrush(Color(0, 0, 0, 0.55f));
  p.drawRect(0, h()-th-10, w(), th+10);
  p.setBrush(Color(1, 1, 1, 1));
  p.drawText(8, h()-6, status);
  drawWorlds(p);
  }

struct WorldEditor::Marker {
  WorldEdit::Vob* vob;
  Vec3            pos;
  };

bool WorldEditor::hasMarker(const WorldEdit::Vob& v) {
  if(v.kind()==WorldEdit::Vob::WayPoint)
    return true;
  if(v.kind()!=WorldEdit::Vob::Object || v.get()==nullptr)
    return false;
  // what has no shape of its own: free points, start points, sounds, triggers, zones
  const auto& vob = *v.get();
  if(vob.type==zenkit::VirtualObjectType::zCVobLight || vob.type==zenkit::VirtualObjectType::zCVobLevelCompo ||
     vob.type==zenkit::VirtualObjectType::oCItem)
    return false;
  return vob.visual==nullptr || vob.visual->name.empty() || !vob.show_visual;
  }

void WorldEditor::collectMarkers(WorldEdit::Vob& v, std::vector<Marker>& out) const {
  static const float range = 6000;
  // way points are a layer that may be hidden (worldswitch.cpp)
  if(hasMarker(v) && (map.data.showWays || v.kind()!=WorldEdit::Vob::WayPoint || &v==selVob)) {
    const auto pos = v.position();
    if((pos-camera.originLwc()).quadLength()<range*range || &v==selVob)
      out.push_back({&v, pos});
    }
  for(size_t i=0; i<v.size(); ++i)
    collectMarkers(v[i], out);
  }

static bool toScreen(const Matrix4x4& vp, Vec3 pos, Size size, Point& out) {
  const Vec4 p = vp * Vec4(pos.x, pos.y, pos.z, 1.f);
  if(p.w<=1.f)
    return false;
  out.x = int((p.x/p.w*0.5f+0.5f)*float(size.w));
  out.y = int((p.y/p.w*0.5f+0.5f)*float(size.h));
  return true;
  }

WorldEdit::Vob* WorldEditor::pickMarker(Tempest::Point mpos) {
  if(!showMarkers || level==nullptr)
    return nullptr;
  std::vector<Marker> markers;
  collectMarkers(level->root(), markers);

  WorldEdit::Vob* ret  = nullptr;
  int             best = 12*12;
  for(auto& m:markers) {
    Point at;
    if(!toScreen(camera.viewProj(), m.pos, size(), at))
      continue;
    const int d = (at.x-mpos.x)*(at.x-mpos.x) + (at.y-mpos.y)*(at.y-mpos.y);
    if(d<best) {
      best = d;
      ret  = m.vob;
      }
    }
  return ret;
  }

void WorldEditor::drawMarkers(Painter& p) {
  std::vector<Marker> markers;
  collectMarkers(level->root(), markers);

  const auto vp  = camera.viewProj();
  const auto cam = camera.originLwc();

  // ways first, the points go on top
  std::unordered_set<const WorldEdit::Vob*> near;
  for(auto& m:markers)
    if(m.vob->kind()==WorldEdit::Vob::WayPoint)
      near.insert(m.vob);
  p.setPen(Pen(Color(0.3f, 0.7f, 1.f, 0.9f), PaintDevice::Alpha, 2.f));
  for(auto& [a,b]:level->ways()) {
    if(near.count(a)==0 || near.count(b)==0 || !map.data.showWays)
      continue;
    Point pa, pb;
    if(toScreen(vp, a->position(), size(), pa) && toScreen(vp, b->position(), size(), pb))
      p.drawLine(pa, pb);
    }

  auto font = Assets::inst().fntSmall;
  p.setFont(font);
  for(auto& m:markers) {
    Point at;
    if(!toScreen(vp, m.pos, size(), at))
      continue;
    if(at.x<-50 || at.y<-50 || at.x>w()+50 || at.y>h()+50)
      continue;
    const auto type = m.vob->get()->type;
    Color      cl   = Color(0.75f, 0.75f, 0.75f, 1.f);
    if(m.vob->kind()==WorldEdit::Vob::WayPoint)
      cl = Color(0.3f, 0.7f, 1.f, 1.f);
    else if(type==zenkit::VirtualObjectType::zCVobSpot)
      cl = Color(0.3f, 1.f, 0.4f, 1.f);
    else if(type==zenkit::VirtualObjectType::zCVobStartpoint)
      cl = Color(1.f, 0.9f, 0.2f, 1.f);
    const bool sel = m.vob==selVob;
    const int  sz  = sel ? 6 : 4;
    p.setBrush(Color(0, 0, 0, 1));
    p.drawRect(at.x-sz-1, at.y-sz-1, 2*sz+2, 2*sz+2);
    p.setBrush(sel ? Color(1.f, 0.5f, 0.1f, 1.f) : cl);
    p.drawRect(at.x-sz, at.y-sz, 2*sz, 2*sz);

    static const float nameRange = 2000;
    const auto&        name      = m.vob->get()->vob_name;
    if(!name.empty() && (sel || (m.pos-cam).quadLength()<nameRange*nameRange)) {
      p.setBrush(Color(0, 0, 0, 1));
      p.drawText(at.x+sz+5, at.y+5, name);
      p.setBrush(cl);
      p.drawText(at.x+sz+4, at.y+4, name);
      }
    }
  }

void WorldEditor::setStatus(std::string_view text) {
  if(!text.empty()) {
    status = text;
    update();
    return;
    }
  if(map.on) {
    status = mapStatus();
    }
  else if(land.on) {
    status = landStatus();
    }
  else if(selVob!=nullptr && selVob->get()!=nullptr) {
    const auto pos = selVob->position();
    char buf[64] = {};
    std::snprintf(buf, sizeof(buf), "  (%.0f, %.0f, %.0f)", pos.x, pos.y, pos.z);
    const auto& vob = *selVob->get();
    status = (vob.vob_name.empty() && vob.visual!=nullptr ? vob.visual->name : vob.vob_name) + buf;
    } else {
    status = "RMB+WASD fly | LMB select | 1 move 2 rotate | Del | Ctrl+D copy | F free point | P way point | "
             "C connect way points | M markers | T land | K map | G worlds and layers | X 3D view of the lands | Ctrl+S save | Ctrl+Z/Y";
    }
  update();
  }

void WorldEditor::save() {
  if(level==nullptr)
    return;
  try {
    const auto file = EditorOutput::save(*level);
    timeline.setSaveMarker();
    invalidateTab();
    Log::i("saved: ", file.string());
    setStatus("saved: " + file.string());
    }
  catch(const std::exception& e) {
    Log::e("not saved: ", e.what());
    setStatus(std::string("NOT SAVED: ") + e.what());
    }
  }

Vec3 WorldEditor::mouseHit() {
  return rayQuery(mouse).hitPos();
  }

void WorldEditor::duplicateVob() {
  if(level==nullptr || selVob==nullptr || selVob->get()==nullptr || selVob->kind()==WorldEdit::Vob::WayGroup)
    return;
  auto* parent = level->parentOf(selVob);
  if(parent==nullptr)
    return;
  std::unique_ptr<WorldEdit::Vob> copy;
  try {
    copy = selVob->clone();
    }
  catch(const std::exception& e) {
    setStatus(std::string("not copied: ") + e.what());
    return;
    }
  auto& vob = const_cast<zenkit::VirtualObject&>(*copy->get());
  // the copy stands a step aside, or it could not be told from the original
  copy->setPosition(selVob->position() + Vec3(100, 0, 0));
  if(selVob->kind()==WorldEdit::Vob::WayPoint || vob.type==zenkit::VirtualObjectType::zCVobSpot)
    vob.vob_name = level->uniqueName(vob.vob_name);

  auto ptr = copy.get();
  timeline.push(*level, new CmdNewVob(copy.release(), parent));
  vobTree->updateView();
  invalidateTab();
  selectVob(ptr);
  }

void WorldEditor::connectWay() {
  if(selVob==nullptr || prevWay==nullptr || selVob==prevWay || selVob->kind()!=WorldEdit::Vob::WayPoint ||
     !level->isValidVob(prevWay)) {
    setStatus("connect: select one way point, then the other, then C");
    return;
    }
  const bool connected = !level->hasWay(selVob, prevWay);
  timeline.push(*level, new CmdSetWay(selVob, prevWay, connected));
  invalidateTab();
  setStatus(std::string(connected ? "way added: " : "way removed: ") + prevWay->get()->vob_name + " - " +
            selVob->get()->vob_name);
  }

void WorldEditor::insertPoint(bool wayPoint, Vec3 pos, std::string_view name) {
  WorldEdit::Vob* parent = nullptr;
  std::unique_ptr<WorldEdit::Vob> vob;
  if(wayPoint) {
    if(selVob!=nullptr && selVob->kind()==WorldEdit::Vob::WayPoint) {
      // goes on from the selected point: same properties, next name, joined by a way
      vob = selVob->clone();
      } else {
      auto v = std::make_shared<zenkit::VirtualObject>();
      v->type        = zenkit::VirtualObjectType::zCVob;
      v->vob_name    = "WP_NEW";
      v->show_visual = false;
      vob = std::make_unique<WorldEdit::Vob>(v);
      vob->markWayPoint();
      }
    parent = level->wayNet();
    } else {
    // the class written into the level comes from the C++ class, not from the type field
    std::shared_ptr<zenkit::VirtualObject> v = std::make_shared<zenkit::VSpot>();
    v->type        = zenkit::VirtualObjectType::zCVobSpot;
    v->vob_name    = "FP_NEW";
    v->show_visual = false;
    vob = std::make_unique<WorldEdit::Vob>(v);
    }
  auto& obj = const_cast<zenkit::VirtualObject&>(*vob->get());
  obj.vob_name = name.empty() ? level->uniqueName(obj.vob_name) : std::string(name);
  obj.cd_static  = false;
  obj.cd_dynamic = false;
  // points stand at hip height in the levels of the game, not on the ground
  vob->setPosition(pos + Vec3(0, wayPoint ? 100.f : 20.f, 0));

  auto ptr  = vob.get();
  auto from = (wayPoint && selVob!=nullptr && selVob->kind()==WorldEdit::Vob::WayPoint) ? selVob : nullptr;
  timeline.push(*level, new CmdNewVob(vob.release(), parent));
  if(from!=nullptr)
    timeline.push(*level, new CmdSetWay(from, ptr, true));
  vobTree->updateView();
  invalidateTab();
  selectVob(ptr);
  }

WorldEdit::Vob* WorldEditor::findByName(WorldEdit::Vob& node, std::string_view name) {
  if(node.get()!=nullptr && node.get()->vob_name==name)
    return &node;
  for(size_t i=0; i<node.size(); ++i)
    if(auto v = findByName(node[i], name))
      return v;
  return nullptr;
  }

static void nearestVob(WorldEdit::Vob& node, Vec3 at, WorldEdit::Vob*& best, float& dist) {
  if(node.get()!=nullptr && node.kind()==WorldEdit::Vob::Object && node.get()->visual!=nullptr) {
    const float d = (node.position()-at).quadLength();
    if(d<dist) {
      dist = d;
      best = &node;
      }
    }
  for(size_t i=0; i<node.size(); ++i)
    nearestVob(node[i], at, best, dist);
  }

static size_t countVobs(const WorldEdit::Vob& node) {
  size_t n = 1;
  for(size_t i=0; i<node.size(); ++i)
    n += countVobs(node[i]);
  return n;
  }

void WorldEditor::scriptTick() {
  if(scriptPos>=script.size() || level==nullptr || Restart::isPending())
    return;
  update(); // frames keep coming while a script runs
  const auto now = Application::tickCount();
  if(now<scriptWait || EditorWindow::isShotPending())
    return;
  const auto line = script[scriptPos++];
  Log::i("script: ", line);
  try {
    scriptCommand(line);
    }
  catch(const std::exception& e) {
    Log::e("script: ", e.what());
    }
  }

void WorldEditor::scriptCommand(std::string_view line) {
  std::vector<std::string> arg;
  for(size_t start = 0; start<line.size();) {
    size_t end = std::min(line.find(' ', start), line.size());
    if(end>start)
      arg.emplace_back(line.substr(start, end-start));
    start = end+1;
    }
  if(arg.empty())
    return;
  auto num = [&arg](size_t i) { return i<arg.size() ? float(std::atof(arg[i].c_str())) : 0.f; };
  const auto& cmd = arg[0];
  if(cmd=="wait") {
    scriptWait = Application::tickCount() + uint64_t(num(1));
    }
  else if(worldsScript(arg)) {
    }
  else if(mapScript(arg)) {
    }
  else if(landScript(arg)) {
    }
  else if(cmd=="cam") {
    cameraAnim = Anim();
    camera.setPosition(Vec3(num(1), num(2), num(3)));
    camera.setSpin(PointF(num(4), num(5)));
    camera.setAngles(camera.spin());
    }
  else if(cmd=="look" && arg.size()>1) {
    // stands back from the named object and looks at it
    if(auto v = findByName(level->root(), arg[1])) {
      const float dist = arg.size()>2 ? num(2) : 600.f;
      camera.setSpin(PointF(25.f, num(3)));
      camera.setAngles(camera.spin());
      // back along the view the camera really has, as the double click in the object tree does
      auto inverseView = camera.view();
      inverseView.inverse();
      Vec3 from(0.f);
      Vec3 forward(0.f, 0.f, 1.f);
      inverseView.project(from);
      inverseView.project(forward);
      forward = Vec3::normalize(forward-from);
      camera.setPosition(v->position()-forward*dist);
      } else {
      Log::e("script: no object named ", arg[1]);
      }
    }
  else if(cmd=="select" && arg.size()>1) {
    auto v = findByName(level->root(), arg[1]);
    if(v==nullptr)
      Log::e("script: no object named ", arg[1]);
    selectVob(v);
    }
  else if(cmd=="selectat") {
    // the object nearest to a place, for the many that have no name of their own
    WorldEdit::Vob* best = nullptr;
    float           dist = 300*300;
    nearestVob(level->root(), Vec3(num(1), num(2), num(3)), best, dist);
    if(best==nullptr)
      Log::e("script: no object there");
    selectVob(best);
    }
  else if(cmd=="move" && selVob!=nullptr) {
    timeline.push(*level, new CmdMoveVob(selVob, selVob->position()+Vec3(num(1), num(2), num(3))));
    }
  else if(cmd=="turn" && selVob!=nullptr) {
    auto rot = selVob->rotation();
    auto r   = Matrix4x4(rot[0][0], rot[0][1], rot[0][2], 0,
                         rot[1][0], rot[1][1], rot[1][2], 0,
                         rot[2][0], rot[2][1], rot[2][2], 0,
                         0, 0, 0, 1);
    auto mat = Matrix4x4::mkIdentity();
    mat.rotateOY(num(1));
    r.mul(mat);
    auto rt = zenkit::Mat3(r[0][0], r[0][1], r[0][2],
                           r[1][0], r[1][1], r[1][2],
                           r[2][0], r[2][1], r[2][2]);
    timeline.push(*level, new CmdRotateVob(selVob, rt.transpose()));
    }
  else if(cmd=="copy") {
    duplicateVob();
    }
  else if(cmd=="delete") {
    deleteVob();
    }
  else if(cmd=="connect") {
    connectWay();
    }
  else if(cmd=="freepoint" || cmd=="waypoint") {
    insertPoint(cmd=="waypoint", Vec3(num(2), num(3), num(4)) - Vec3(0, cmd=="waypoint" ? 100.f : 20.f, 0),
                arg.size()>1 ? arg[1] : "");
    }
  else if(cmd=="mouse") {
    MouseEvent e(int(num(1)), int(num(2)));
    mouseMoveEvent(e);
    }
  else if(cmd=="click" || (cmd=="clickon" && arg.size()>1)) {
    // the handlers the real mouse reaches, without touching the pointer of the desktop
    Point at(int(num(1)), int(num(2)));
    if(cmd=="clickon") {
      auto v = findByName(level->root(), arg[1]);
      if(v==nullptr || !toScreen(camera.viewProj(), v->position(), size(), at)) {
        Log::e("script: not on screen: ", arg[1]);
        return;
        }
      }
    Log::i("script: click at ", at.x, " ", at.y);
    MouseEvent move(at.x, at.y);
    mouseMoveEvent(move);
    MouseEvent down(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDownEvent(down);
    MouseEvent up(at.x, at.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
    mouseUpEvent(up);
    }
  else if(cmd=="gizmodrag" && selVob!=nullptr) {
    // presses on an arrow of the move tool and pulls along it: gizmodrag <axis 0..2> <pixels>
    const int   axis   = int(num(1));
    const auto  origin = selVob->position();
    const Vec4  clip   = camera.viewProj() * Vec4(origin.x, origin.y, origin.z, 1.f);
    const float scale  = clip.w/1000.f;
    Vec3        dir    = Vec3(axis==0 ? 1.f : 0.f, axis==1 ? 1.f : 0.f, axis==2 ? 1.f : 0.f);
    Point       a, b;
    if(!toScreen(camera.viewProj(), origin+dir*(100.f*scale), size(), a) ||
       !toScreen(camera.viewProj(), origin+dir*(190.f*scale), size(), b)) {
      Log::e("script: tool not on screen");
      return;
      }
    const float len = std::sqrt(float((b.x-a.x)*(b.x-a.x) + (b.y-a.y)*(b.y-a.y)));
    if(len<1.f) {
      Log::e("script: arrow points at the camera");
      return;
      }
    MouseEvent down(a.x, a.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseDown);
    mouseDownEvent(down);
    Log::i("script: pressed at ", a.x, " ", a.y, ", tool ", state>=State::T_DragX && state<=State::T_DragZ ? "taken" : "missed");
    for(int i=1; i<=5; ++i) {
      const float k = num(2)*float(i)/5.f/len;
      MouseEvent drag(a.x+int(float(b.x-a.x)*k), a.y+int(float(b.y-a.y)*k), Event::ButtonLeft, Event::M_NoModifier, 0, 0,
                      Event::MouseDrag);
      mouseDragEvent(drag);
      }
    MouseEvent up(a.x, a.y, Event::ButtonLeft, Event::M_NoModifier, 0, 0, Event::MouseUp);
    mouseUpEvent(up);
    }
  else if(cmd=="key" && arg.size()>1) {
    static const std::pair<const char*,Event::KeyType> keys[] = {
      {"F", Event::K_F}, {"P", Event::K_P}, {"C", Event::K_C}, {"M", Event::K_M}, {"1", Event::K_1}, {"2", Event::K_2},
      };
    for(auto& [name,key]:keys) {
      if(arg[1]!=name)
        continue;
      KeyEvent down(key, Event::M_NoModifier, Event::KeyDown);
      keyDownEvent(down);
      KeyEvent up(key, Event::M_NoModifier, Event::KeyUp);
      keyUpEvent(up);
      }
    }
  else if(cmd=="undo") {
    undo();
    }
  else if(cmd=="redo") {
    redo();
    }
  else if(cmd=="save") {
    save();
    }
  else if(cmd=="info") {
    size_t ways = 0;
    for(auto& [a,b]:level->ways())
      if(level->isValidVob(a) && level->isValidVob(b))
        ++ways;
    Log::i("script: info objects=", countVobs(level->root())-2-level->wayNet()->size(), " waypoints=",
           level->wayNet()->size(), " ways=", ways, " unsaved=", hasUnsavedChanges() ? 1 : 0, " selected=",
           selVob!=nullptr && selVob->get()!=nullptr ? status : std::string("-"));
    }
  else if(cmd=="shot" && arg.size()>1) {
    EditorWindow::requestShot(arg[1]);
    }
  else if(cmd=="quit") {
    SystemApi::exit();
    }
  else {
    Log::e("script: unknown or not applicable: ", line);
    }
  propertyDelegate->update();
  vobTree->updateView();
  setStatus("");
  update();
  }

void WorldEditor::resizeEvent(SizeEvent& e) {
  camera.setViewport(uint32_t(w()),uint32_t(h()));
  }

void WorldEditor::update3d(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t cmdId) {
  if(size().isEmpty() || level==nullptr)
    return;

  auto& device = Resources::device();
  if(sceneImage.size()!=size()) {
    Resources::recycle(std::move(sceneImage));
    sceneImage = device.attachment(TextureFormat::RGBA8, size());
    update();
    }

  Widget* wx = this;
  while(wx!=nullptr) {
    if(!wx->isVisible())
      return;
    wx = wx->owner();
    }

  if(!hasFocus() && !needToUpdate())
    return;

  bool view = true;
  if(map.on) {
    // the map hides the view; it is drawn only as long as the far lands need it: they are built from its drawing
    auto* far = level->backdrop();
    view = far!=nullptr && (far->isStale() || far->isBuilding() || far->builds()==0);
    }
  if(view) {
    const auto minutes  = int32_t(std::round(std::clamp(viewportSettings.timeOfDay, 0.f, 24.f) * 60.f)) % (24 * 60);
    const auto gameTime = gtime(minutes / 60, minutes % 60);
    renderer.draw(sceneImage, cmd, cmdId, level->view(), camera, gameTime, viewportTicks);
    }
  if(map.on && map.data.stacked)
    map3dDraw(cmd);
  }

void WorldEditor::tickCamera(uint64_t dt) {
  if(ctrl[KeyCodec::Forward]) {
    camera.moveForward(dt);
    update();
    }
  if(ctrl[KeyCodec::Left]) {
    camera.moveLeft(dt);
    update();
    }
  if(ctrl[KeyCodec::Back]) {
    camera.moveBack(dt);
    update();
    }
  if(ctrl[KeyCodec::Right]) {
    camera.moveRight(dt);
    update();
    }
  camera.tick(dt);
  }

void WorldEditor::focusCameraOnVob() {
  if(selVob==nullptr || selVob->get()==nullptr || w()<=0 || h()<=0)
    return;

  auto inverseView = camera.view();
  inverseView.inverse();

  Vec3 from(0.f);
  Vec3 forward(0.f, 0.f, 1.f);
  inverseView.project(from);
  inverseView.project(forward);
  forward = Vec3::normalize(forward-from);

  static float focusDistance = 700.f;
  cameraAnim.start(from, selVob->position()-forward*focusDistance, Application::tickCount());
  }

void WorldEditor::tick() {
  if(level!=nullptr)
    level->tickLand();
  if(map.on)
    mapTick();
  else if(level!=nullptr && isLayerHidden())
    mapTick(false); // the tools ask the map what is hidden
  scriptTick();
  const auto now = Application::tickCount();
  if(viewportSettings.animationEnabled && level!=nullptr) {
    viewportTicks += now - lastTimerTick;
    update();
    }
  lastTimerTick = now;

  if(cameraAnim.tick(camera, now)) {
    update();
    return;
    }

  if(state==State::T_WASD) {
    tickCamera(16);
    }
  }

void WorldEditor::showViewportSettings() {
  ViewportSettingsMenu menu(*viewportSettingsButton, renderer, viewportSettings);
  menu.show();
  }

int WorldEditor::gizmoQuery(Tempest::Point mpos) const {
  if(selVob!=nullptr && selVob->get()!=nullptr) {
    Tempest::Vec2 pos = {mpos.x/float(w()), mpos.y/float(h())};
    pos = 2.f*pos - 1.f;

    const auto origin = selVob->get()->position;
    if(gizmoMode == GizmoMode::Drag) {
      const int axi = Gizmo::intersectPos(camera.view(), camera.viewProj(),
                                          pos, Vec3(origin.x, origin.y, origin.z));
      return axi;
      }
    else if(gizmoMode == GizmoMode::Rotate) {
      const int axi = Gizmo::intersectRot(camera.view(), camera.viewProj(),
                                          pos, Vec3(origin.x, origin.y, origin.z));
      return axi;
      }
    }
  return -1;
  }

auto WorldEditor::rayQuery(Tempest::Point mpos) -> RayQuery {
  RayQuery query(camera.view(), camera.viewProj(), mpos, size());
  query.proceed(*level);
  return query;
  }

void WorldEditor::placeDecal(const RayQuery& query) {
  const auto normal = query.surfaceNormal();
  if(normal.quadLength()==0.f) {
    insertVob->setRotation(zenkit::Mat3::identity());
    insertVob->setPosition(query.hitPos());
    return;
    }

  const auto point = query.surfacePos();
  auto       pos   = point + Vec3::normalize(normal)*0.2f;
  auto       z     = Vec3::normalize(normal);
  if(z.y<0.f) {
    z = point - camera.originLwc();
    z.y = 0.f;
    z = z.quadLength()>0.0001f ? Vec3::normalize(z) : Vec3(0.f, 0.f, 1.f);

    const auto& decal = static_cast<const zenkit::VisualDecal&>(*(*insertVob)->visual);
    pos.y -= decal.dimension.y;
    }

  const auto up = std::abs(z.y)<0.99f ? Vec3(0.f, 1.f, 0.f) : Vec3(0.f, 0.f, -1.f);
  const auto x  = Vec3::normalize(Vec3::crossProduct(up, z));
  const auto y  = Vec3::crossProduct(z, x);
  insertVob->setRotation(zenkit::Mat3({x.x, x.y, x.z}, {y.x, y.y, y.z}, {z.x, z.y, z.z}));
  insertVob->setPosition(pos);
  }

uint32_t WorldEditor::dragAxes(State st) {
  if(st < State::T_DragX || st > State::T_DragZX)
    return 0;

  const uint32_t masks[] = {0b001, 0b010, 0b100, 0b011, 0b110, 0b101};
  return masks[uint32_t(st) - uint32_t(State::T_DragX)];
  }

bool WorldEditor::dragVob(Tempest::Point mpos, WorldEdit::Vob& vob, State st, bool init) {
  Tempest::Vec2 pos = {mpos.x/float(w()), mpos.y/float(h())};
  pos = 2.f*pos - 1.f;

  auto vInv  = camera.view();
  auto vpInv = camera.viewProj();
  vInv.inverse();
  vpInv.inverse();

  Vec3 dst = {pos.x, pos.y, 1};
  vpInv.project(dst);

  Vec3 src = {};
  vInv.project(src);

  const auto dir  = Vec3::normalize(dst-src);
  const auto orig = vob.position();
  const int  axis = int(st) - int(State::T_DragX);
  const bool planar = st >= State::T_DragXY;
  int normal = (axis + 2) % 3;
  if(!planar) {
    float facing[] = {std::abs(dir.x), std::abs(dir.y), std::abs(dir.z)};
    facing[axis] = -1.f;
    normal = int(std::max_element(facing, facing + 3) - facing);
    }

  const float t = Gizmo::planeDistance(src, dir, orig, normal);
  if(t <= 0.f)
    return false;

  const auto hit = src + t * dir;
  const auto mask = dragAxes(st);
  auto vpos = Vec3((mask & 1) ? hit.x : orig.x,
                   (mask & 2) ? hit.y : orig.y,
                   (mask & 4) ? hit.z : orig.z);

  if(init) {
    gizmoState.pos0 = vpos - orig;
    return true;
    }
  vpos = (vpos - gizmoState.pos0);
  timeline.push(*level, new CmdMoveVob(&vob, vpos), false);
  invalidateTab();
  update();
  return true;
  }

void WorldEditor::rotateVob(Tempest::Point mpos, WorldEdit::Vob& vob, State st, bool init) {
  Tempest::Vec2 pos = {mpos.x/float(w()), mpos.y/float(h())};
  pos = 2.f*pos - 1.f;

  auto vInv  = camera.view();
  auto vpInv = camera.viewProj();
  vInv.inverse();
  vpInv.inverse();

  Vec3 dst = {pos.x, pos.y, 1};
  vpInv.project(dst);

  Vec3 src = {pos.x, pos.y, 0};
  vInv.project(src);

  Vec3 dir  = Vec3::normalize(dst-src);
  auto orig = selVob->position();
  auto ang  = Vec3();

  if(state==State::T_RotX) {
    float t   = (orig.x - src.x)/dir.x;
    Vec3  hit = src + t*dir;
    Vec3  dt  = hit - orig;
    ang.x = float(std::atan2(dt.y, dt.z));
    }
  else if(state==State::T_RotY) {
    float t   = (orig.y - src.y)/dir.y;
    Vec3  hit = src + t*dir;
    Vec3  dt  = hit - orig;
    ang.y = -float(std::atan2(dt.x, dt.z));
    }
  else if(state==State::T_RotZ) {
    float t   = (orig.z - src.z)/dir.z;
    Vec3  hit = src + t*dir;
    Vec3  dt  = hit - orig;
    ang.z = float(std::atan2(dt.x, dt.y));
    }

  if(init) {
    auto rot = vob.rotation();
    gizmoState.rot0 = Matrix4x4(rot[0][0], rot[0][1], rot[0][2], 0,
                                rot[1][0], rot[1][1], rot[1][2], 0,
                                rot[2][0], rot[2][1], rot[2][2], 0,
                                0, 0, 0, 1);
    gizmoState.ang0 = ang;
    return;
    }

  auto angle = ang - gizmoState.ang0;
  auto mat   = Tempest::Matrix4x4::mkIdentity();
  if(state==State::T_RotX) {
    mat.rotateOX(angle.x*float(180.0/M_PI));
    }
  else if(state==State::T_RotY) {
    mat.rotateOY(angle.y*float(180.0/M_PI));
    }
  else if(state==State::T_RotZ) {
    mat.rotateOZ(angle.z*float(180.0/M_PI));
    }

  auto r = gizmoState.rot0;
  r.mul(mat);

  auto rt = zenkit::Mat3(r[0][0], r[0][1], r[0][2],
                         r[1][0], r[1][1], r[1][2],
                         r[2][0], r[2][1], r[2][2]);
  timeline.push(*level, new CmdRotateVob(&vob, rt.transpose()), false);
  invalidateTab();
  update();
  }

void WorldEditor::deleteVob() {
  if(land.on) {
    landApply(true);
    return;
    }
  if(selVob!=nullptr && selVob->kind()!=WorldEdit::Vob::WayGroup) {
    timeline.push(*level, new CmdDeleteVob(selVob));
    invalidateTab();
    vobTree->updateView();
    selectVob(nullptr);
    update();
    }
  }

void WorldEditor::selectVob(WorldEdit::Vob* vob) {
  if(selVob!=vob)
    cameraAnim = Anim();
  if(selVob!=vob && selVob!=nullptr && selVob->kind()==WorldEdit::Vob::WayPoint)
    prevWay = selVob;
  selVob = vob;
  setStatus("");
  vobTree->setVob(selVob);
  propertyDelegate->setVob(selVob);
  update();
  }

void WorldEditor::setVobProperty(std::unique_ptr<Command::Action<WorldEdit>>& cmd, bool commit) {
  timeline.push(*level, cmd.release(), commit);
  if(commit) {
    vobTree->updateView();
    propertyDelegate->updateView();
    }
  invalidateTab();
  update();
  }

void WorldEditor::drawGizmo(Encoder<CommandBuffer>& cmd) const {
  if(selVob==nullptr || selVob->get()==nullptr || gizmoMode==GizmoMode::Scale)
    return;

  const auto origin = selVob->position();
  const bool drag   = gizmoMode==GizmoMode::Drag;

  if(drag)
    drawGizmoGuide(cmd, origin);

  const auto& wview = level->view();
  cmd.setDebugMarker("Hud-Gizmo");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, renderer.depthBuffer());
  cmd.setPipeline(Assets::inst().gizmoPipeline);
  cmd.setPushData(origin);
  cmd.draw(nullptr, 0, 36, drag ? 0 : 7, drag ? 7 : 3);
  }

void WorldEditor::drawGizmoGuide(Encoder<CommandBuffer>& cmd, Vec3 origin) const {
  const uint32_t axes = dragAxes(state);
  if(axes == 0)
    return;

  struct Push {
    Vec3     origin;
    uint32_t axes;
    } push = {origin, axes};

  cmd.setDebugMarker("Hud-GizmoGuide");
  cmd.setBinding(0, level->view().sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, renderer.depthBuffer());
  cmd.setPipeline(Assets::inst().gizmoGuide);
  cmd.setPushData(push);
  cmd.draw(nullptr, 0, 2, 0, std::popcount(axes));
  }

void WorldEditor::drawLightsHud(Encoder<CommandBuffer>& cmd) const {
  const auto& wview  = level->view();
  const auto& lights = wview.lights();
  const auto& assets = Assets::inst();
  cmd.setDebugMarker("Hud-Lights");
  cmd.setBinding(0, wview.sceneGlobals().uboGlobal[SceneGlobals::V_Main]);
  cmd.setBinding(1, lights.lightsSsbo());
  cmd.setBinding(2, assets.im.pointLight);
  cmd.setPipeline(assets.lightImposter);
  cmd.draw(nullptr, 0, 6, 0, lights.size());
  }
