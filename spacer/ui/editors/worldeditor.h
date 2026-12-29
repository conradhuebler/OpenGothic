#pragma once

#include <Tempest/Fence>
#include <Tempest/Shortcut>
#include <Tempest/Texture2d>

#include <future>
#include <unordered_map>

#include "ui/editors/baseeditor.h"
#include "ui/dragdrop.h"
#include "ui/dialogs/viewportsettingsmenu.h"

#include "graphics/renderer.h"
#include "objects/worldedit.h"
#include "objects/landmap.h"
#include "utils/keycodec.h"
#include "command.h"
#include "camera.h"

class WorldEdit;
class PropertyDelegate;
class VobTreeView;
class SearchLine;

class Variant;
class RayQuery;

class WorldEditor: public BaseEditor,
                   public DropReciver {
  public:
    WorldEditor();
    ~WorldEditor() override;

    void focusVobSearch();
    void save() override;

  protected:
    std::string_view title() const override;
    BaseTool*        createToolpanel(ToolWindow::Tool tool) override;

    void undo() override;
    void redo() override;
    bool hasUnsavedChanges() const override;
    void preload(ProjectItem& it) const override;
    bool load(ProjectItem& it)override;

    void keyDownEvent(Tempest::KeyEvent& e) override;
    void keyUpEvent  (Tempest::KeyEvent& e) override;

    void mouseDownEvent(Tempest::MouseEvent& e) override;
    void mouseUpEvent  (Tempest::MouseEvent& e) override;
    void mouseDragEvent(Tempest::MouseEvent& e) override;
    void mouseMoveEvent(Tempest::MouseEvent& e) override;
    void mouseWheelEvent(Tempest::MouseEvent& e) override;

    void moveDropOver (DropOverEvent& ev) override;
    void moveDropLeave(DropOverEvent& ev) override;
    void dropDone     (DropOverEvent& ev) override;

    void paintEvent(Tempest::PaintEvent& e) override;
    void resizeEvent(Tempest::SizeEvent& e) override;

  private:
    struct Gizmo;
    struct ViewportLayout;
    struct ViewportSettingsButton;
    struct VobFocusButton;
    struct VobClassFilterButton;

    struct Anim {
      public:
        void start(Tempest::Vec3 from, Tempest::Vec3 to, uint64_t now);
        bool tick (Camera& camera, uint64_t now);

      private:
        Tempest::Vec3 from    = {};
        Tempest::Vec3 to      = {};
        uint64_t      started = 0;
        bool          active  = false;
      };

    enum class GizmoMode : int32_t {
      Drag,
      Rotate,
      Scale,
      };

    enum class State : uint32_t {
      T_Idle,
      T_WASD,
      T_DragX,
      T_DragY,
      T_DragZ,
      T_DragXY,
      T_DragYZ,
      T_DragZX,
      T_RotX,
      T_RotY,
      T_RotZ,
      };

    void load(std::string_view wname);
    void update3d(Tempest::Encoder<Tempest::CommandBuffer>& cmd, uint8_t cmdId);
    void processKeyboard(Tempest::KeyEvent& e);
    void tickCamera(uint64_t dt);
    void focusCameraOnVob();
    void tick();
    void showViewportSettings();

    int  gizmoQuery(Tempest::Point mpos) const;
    auto rayQuery(Tempest::Point mpos) -> RayQuery;
    void placeDecal(const RayQuery& query);
    static uint32_t dragAxes(State st);
    bool dragVob(Tempest::Point mpos, WorldEdit::Vob& vob, State st, bool init = false);
    void rotateVob(Tempest::Point mpos, WorldEdit::Vob& vob, State st, bool init = false);
    void deleteVob();
    void duplicateVob();
    void connectWay();
    void insertPoint(bool wayPoint, Tempest::Vec3 pos, std::string_view name = "");
    auto mouseHit() -> Tempest::Vec3;

    // ---- land: pieces of the level and of the far lands removed by hand (landtool.cpp) ----
    enum class LandTool  : uint8_t { Click, Brush, Box, Patch, Lasso, Place }; // the last two on the map only
    enum class LandLayer : uint8_t { Both, Own, Far };
    struct LandHit {
      bool          hit  = false;
      bool          own  = false;
      uint32_t      triangle = 0;
      uint64_t      cell = 0;
      Tempest::Vec3 pos;
      };
    struct LandState {
      bool                  on          = false;
      LandTool              tool        = LandTool::Click;
      LandLayer             layer       = LandLayer::Both;
      float                 radius      = 500.f;
      bool                  showRemoved = false;
      std::vector<uint32_t> selOwn;   // sorted
      std::vector<uint64_t> selFar;   // sorted
      std::vector<Tempest::Vec3> selLines, removedLines; // triangles to outline, three points each
      bool                  pressed     = false;
      LandHit               boxFrom;
      int                   neighbour   = -1;
      };
    auto landPick(Tempest::Point mpos) -> LandHit;
    auto landPick(Tempest::Vec3 from, Tempest::Vec3 to) -> LandHit;
    void landPress(Tempest::Point mpos);
    void landDrag (Tempest::Point mpos);
    void landRelease(Tempest::Point mpos);
    void landBrush(const LandHit& at);
    void landPatch(const LandHit& at);
    void landBox(Tempest::Vec3 a, Tempest::Vec3 b);
    void landAdd(std::vector<uint32_t> own, std::vector<uint64_t> far, bool toggle = false);
    void landApply(bool removed);
    void landClear();
    void landOutlines();
    void landChanged();
    bool landKey(Tempest::KeyEvent& e);
    void landPlace(float dx, float dy, float dz, float dyaw);
    void landAddNeighbour(std::string_view zen = "");
    void landDropNeighbour();
    void drawLand(Tempest::Painter& p);
    auto landStatus() const -> std::string;
    bool landScript(const std::vector<std::string>& arg);
    // everything `in` holds of, seen from above: triangles of the level and cells of the far lands, as `L` says
    void landRegion(float x0, float z0, float x1, float z1, const std::function<bool(float,float)>& in);

    LandState land;

    // ---- the map: all of it seen from above (mapmode.cpp) ----
    struct MapState {
      enum class Drag : uint8_t { None, Pan, Tool, Move, Turn };
      struct Read {
        std::shared_ptr<const LandMap::Grid> grid;
        float                                centre[2] = {};
        };
      bool                  on        = false;
      bool                  landWasOn = false;
      LandMap               data;
      LandMap::View         view;      // in pixels of the widget
      Tempest::Texture2d    image;
      LandMap::View         imageView; // what the picture shows
      bool                  fitted    = false;
      bool                  dirty     = true;  // draw the picture anew
      bool                  chosenDirty = true;
      uint32_t              landSerial  = uint32_t(-1);
      uint32_t              builds      = uint32_t(-1);
      Drag                  drag        = Drag::None;
      Tempest::Point        press, pointer;
      float                 pressAt[2]  = {};
      float                 viewAt[2]   = {};
      std::vector<BackdropMesh::Neighbour> before; // of a neighbour that is pulled
      float                 pivot[2]    = {};
      float                 angle0      = 0;
      bool                  moved       = false;
      std::vector<float>    lasso;      // x, z of its corners
      std::unordered_map<std::string,Read> read; // the neighbours, in their own frames
      std::string           reading;
      std::future<Read>     work;
      float                 shared      = -1;  // ha
      bool                  shift       = false;
      };
    void mapShow(bool on);
    void mapTick();
    void mapNeighbours();
    void mapRender();
    void mapFit();
    void mapZoom(float factor, Tempest::Point at);
    void mapJump(float x, float z);
    bool mapExport(std::string_view file);
    bool mapKey(Tempest::KeyEvent& e);
    void mapPress(Tempest::MouseEvent& e);
    void mapDrag(Tempest::MouseEvent& e);
    void mapRelease(Tempest::MouseEvent& e);
    bool mapHandle(Tempest::Point& centre, Tempest::Point& grip) const;
    void mapPull(Tempest::Point at);
    void drawMap(Tempest::Painter& p);
    auto mapStatus() const -> std::string;
    bool mapScript(const std::vector<std::string>& arg);

    MapState map;

    struct Marker;
    static bool hasMarker(const WorldEdit::Vob& v);
    void collectMarkers(WorldEdit::Vob& v, std::vector<Marker>& out) const;
    auto pickMarker(Tempest::Point mpos) -> WorldEdit::Vob*;
    void drawMarkers(Tempest::Painter& p);
    void setStatus(std::string_view text);

    void scriptTick();
    void scriptCommand(std::string_view line);
    auto findByName(WorldEdit::Vob& node, std::string_view name) -> WorldEdit::Vob*;
    void selectVob(WorldEdit::Vob* vob);
    void setVobProperty(std::unique_ptr<Command::Action<WorldEdit>>& cmd, bool commit);
    void drawGizmo     (Tempest::Encoder<Tempest::CommandBuffer>& cmd) const;
    void drawGizmoGuide(Tempest::Encoder<Tempest::CommandBuffer>& cmd, Tempest::Vec3 origin) const;
    void drawLightsHud(Tempest::Encoder<Tempest::CommandBuffer>& cmd) const;

    Tempest::Shortcut          onDelete;
    Tempest::Shortcut          onDuplicate;
    struct GizmoState {
      Tempest::Vec3      pos0;
      Tempest::Vec3      ang0;
      Tempest::Matrix4x4 rot0;
      };

    Tempest::Timer             timer;
    Camera                     camera;
    Anim                       cameraAnim;
    std::shared_ptr<WorldEdit> level;

    State                          state     = State::T_Idle;
    GizmoMode                      gizmoMode = GizmoMode::Drag;
    GizmoState                     gizmoState;
    ViewportSettingsMenu::Settings viewportSettings;
    ViewportSettingsButton*        viewportSettingsButton = nullptr;
    uint64_t                       viewportTicks = 0;
    uint64_t                       lastTimerTick = 0;

    Tempest::Fence         fence   [Resources::MaxFramesInFlight];
    Tempest::CommandBuffer commands[Resources::MaxFramesInFlight];
    uint8_t                cmdId = 0;

    Tempest::Attachment    sceneImage;
    Renderer               renderer;

    bool                   ctrl[KeyCodec::Last] = {};
    Tempest::Point         mpos = {};

    Command::UndoStack<WorldEdit> timeline;

    WorldEdit::Vob*        selVob           = nullptr;
    WorldEdit::Vob*        prevWay          = nullptr; // the way point selected before this one, for connecting
    bool                   showMarkers      = true;
    std::string            status;
    Tempest::Point         mouse            = {};

    // Test runs without a hand on the mouse: one command per line (docs/welteditor.md)
    std::vector<std::string> script;
    size_t                   scriptPos  = 0;
    uint64_t                 scriptWait = 0;
    VobTreeView*           vobTree          = nullptr;
    SearchLine*            vobSearch        = nullptr;
    PropertyDelegate*      propertyDelegate = nullptr;

    std::unique_ptr<WorldEdit::Vob> insertVob;
    MeshObjects::Mesh      selectedVobBevel;
  };
