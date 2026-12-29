#pragma once

#include <Tempest/Fence>
#include <Tempest/Shortcut>
#include <Tempest/Texture2d>
#include <Tempest/VertexBuffer>
#include <Tempest/IndexBuffer>
#include <Tempest/ZBuffer>
#include <Tempest/Attachment>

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
    void mouseDoubleClickEvent(Tempest::MouseEvent& e) override;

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
      // far land where the level has land, or near it (landOverlap): how near, and how far each cell of the far
      // lands is from land of the level
      bool                  overlap       = false;
      float                 overlapMargin = 0; // cm
      std::string           overlapText;
      struct Near {
        std::shared_ptr<const LandMap::Grid> of;
        int                x0 = 0, z0 = 0, w = 0, h = 0;
        std::vector<float> dist; // cm
        } near;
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
    void landOverlap();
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
    void mapTick(bool draw = true);
    int  mapPlace(Tempest::Point at, float& x, float& z) const;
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

    // ---- the map in space: the lands as plates that are turned about freely (map3d.cpp) ----
    struct Map3d {
      enum class Drag : uint8_t { None, Wait, Orbit, Pan };
      using Vertex = LandMap::Vertex3;
      struct Plate {
        Tempest::VertexBuffer<Vertex>  vbo;
        Tempest::IndexBuffer<uint32_t> ibo;
        int                            plate = 0;
        };
      struct Old {
        std::vector<Plate>            plates;
        Tempest::VertexBuffer<Vertex> lines;
        int                           frames = 0;
        };
      std::vector<Plate>            plates;
      Tempest::VertexBuffer<Vertex> lines;
      std::vector<Old>              old;     // until no frame draws them any more
      Tempest::Attachment           image;
      Tempest::ZBuffer              depth;
      // the camera looks at `target` from `dist` away. yaw: 0 looks north, 90 east; pitch: 90 straight down
      float                         target[3] = {};
      float                         yaw = 0, pitch = 38, dist = 200000;
      bool                          fitted    = false; // set by hand: it no longer follows what is read
      bool                          meshDirty = true, linesDirty = true;
      Drag                          drag      = Drag::None;
      bool                          fromTop   = false;
      Tempest::Point                press;
      float                         yaw0 = 0, pitch0 = 0, target0[3] = {}, grab[3] = {};
      };
    struct Map3dCamera;
    auto map3dCamera() const -> Map3dCamera;
    void map3dEnter();
    void map3dLeave();
    void map3dFit();
    void map3dLook(float yaw, float pitch);
    void map3dZoom(float factor, Tempest::Point at);
    bool map3dProject(const Tempest::Vec3& at, Tempest::Point& px) const;
    // the land under a point of the widget: its plate and the place there; -1 with the place on the ground of the
    // level where there is no land, -2 towards the sky
    int  map3dPick(Tempest::Point at, Tempest::Vec3& hit) const;
    void map3dPress(Tempest::MouseEvent& e);
    void map3dDrag(Tempest::MouseEvent& e);
    void map3dRelease(Tempest::MouseEvent& e);
    bool map3dKey(Tempest::KeyEvent& e);
    void map3dBuild();
    void map3dDraw(Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void drawMap3d(Tempest::Painter& p);
    auto map3dStatus() const -> std::string;
    bool map3dScript(const std::vector<std::string>& arg);

    Map3d map3;

    // ---- other worlds, layers shown or hidden, the stacked view (worldswitch.cpp) ----
    struct WorldsRow {
      enum Kind : uint8_t { Title, World, Own, Neighbour, Near, Wall, Far, Sea, Ways, Stripes, All, Stack };
      Kind        kind = Title;
      std::string text, zen;
      bool        checked = false, canSolo = false;
      };
    struct WorldsState {
      bool                     open   = false;
      int                      cursor = -1, scroll = 0;
      std::vector<std::string> levels;  // of the game and the mods, upper case
      std::vector<std::string> hidden;  // neighbours not shown, by file
      bool                     spaced   = false; // the spacing of the stacked view was set
      uint64_t                 lastDown = 0;
      Tempest::Point           lastAt;
      };
    auto worldsRows() const -> std::vector<WorldsRow>;
    auto worldsButton() const -> Tempest::Rect;
    auto worldsPanel(size_t rows) const -> Tempest::Rect;
    void worldsShow(bool on);
    bool worldsPress(Tempest::MouseEvent& e);
    bool worldsKey(Tempest::KeyEvent& e);
    void worldsAct(const WorldsRow& row, bool solo);
    void drawWorlds(Tempest::Painter& p);
    bool worldsScript(const std::vector<std::string>& arg);
    // 's' saves, 'd' discards, 'c' cancels, else unsaved changes are asked about. `at`: x, z in the frame of the
    // other level that the map shows in its middle then
    void switchWorld(std::string zen, const float* at = nullptr, char answer = 0);
    void resume();
    void layersChanged();
    bool isLayerHidden() const;
    bool isFarCellShown(uint64_t cell) const;
    void layersPrune();
    void stackShow(bool on);

    WorldsState worlds;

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
