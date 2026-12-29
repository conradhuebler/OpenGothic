#pragma once

#include <Tempest/Font>
#include <Tempest/Texture2d>
#include <Tempest/Timer>
#include <Tempest/Widget>
#include <Tempest/SoundEffect>
#include <Tempest/SoundDevice>

#include <optional>
#include <utility>

#include "game/gamescript.h"
#include "camera.h"

class Npc;
class Interactive;
class InventoryMenu;
class GthFont;

class DialogMenu : public Tempest::Widget {
  public:
    DialogMenu(InventoryMenu& trade);
    ~DialogMenu();

    void tick(uint64_t dt);
    void clear();
    void stopSounds();

    void onWorldChanged();

    bool isMobsiDialog() const;
    void dialogCamera(Camera& camera);
    /// where the depth of field keeps the image sharp
    auto speakerPositions() const -> std::optional<std::pair<Tempest::Vec3,Tempest::Vec3>>;

    void openPipe(Npc &player, Npc& npc, AiOuputPipe*& out);
    /// a character that speaks in the dialog besides the two of it (a trialog of the mods)
    void addGuest(Npc& guest);
    bool isNpcInDialog(const Npc* npc) const;

    bool isActive() const;
    /// lines are spoken: no choices to pick from, no text to type, no trading ([PATCHES] drawInTalk)
    bool isTalking() const;
    bool hasContent() const;

    void print      (std::string_view msg);
    void printScreen(std::string_view msg, int x, int y, int time, const GthFont &font);
    // the texts placed on the screen; also drawn over the inventory
    void paintScreenTexts(Tempest::Painter& p);
    // the same with a dark box behind the text, for lines that must be read over any picture
    // marked: so many signs from the start of the text stand out in green
    void printScreenFramed(std::string_view msg, int x, int y, int time, const GthFont &font, size_t marked);
    void drawMsg    (Tempest::Painter& p, int offsetY);

    void keyDownEvent   (Tempest::KeyEvent&   event) override;
    void keyUpEvent     (Tempest::KeyEvent&   event) override;
    // Touch: picks the choice under the finger; false when no choice is there
    bool tapChoice(Tempest::Point pos);
    void keyRepeatEvent (Tempest::KeyEvent&   event) override;

    /// A choice of the dialog asks for a text (CoM): the keys are characters, the screen keyboard is needed
    bool wantsText() const { return prompt.active; }

  protected:
    void paintEvent (Tempest::PaintEvent& e) override;
    void paintChoice(Tempest::PaintEvent& e);

    void mouseDownEvent (Tempest::MouseEvent& event) override;
    void mouseMoveEvent (Tempest::MouseEvent& event) override;
    void mouseWheelEvent(Tempest::MouseEvent& event) override;

    void onSelect();
    size_t choiceAt(Tempest::Point pos) const;
    float  choiceFontScale() const;
    std::string choiceTitle(size_t i) const;
    std::string choiceLabel(size_t i) const;
    void        updatePreview();
    void setupSettings();
    bool isChoiceMenuActive() const;

  private:
    const Tempest::Texture2d* tex    =nullptr;
    const Tempest::Texture2d* ambient=nullptr;

    struct Pipe : AiOuputPipe {
      Pipe(DialogMenu& owner):owner(owner){}

      bool output   (Npc& npc, std::string_view text) override;
      bool outputSvm(Npc& npc, std::string_view text) override;
      bool outputOv (Npc& npc, std::string_view text) override;
      bool printScr (Npc& npc, int time, std::string_view msg, int x, int y, std::string_view font) override;

      bool close() override;
      bool isFinished() override;

      DialogMenu& owner;
      };

    enum {
      MAX_PRINT = 3,
      ANIM_TIME = 200,
      // the choices stay shut this long after one was picked, so it is seen that something was picked
      REOPEN_TIME = 300,
      QUEUE_WAIT_MAX = 60000,
      FIGHT_WAIT_MAX = 20000,
      FIGHT_CLOSE_DELAY = 2000,
      };

    enum class State : uint8_t {
      Idle    =0,
      PreStart=1,
      Active  =2
      };

    struct Entry {
      std::string txt;
      uint64_t    msgTime = 0;
      uint64_t    time    = 0;
      };

    struct Forward {
      std::string txt;
      Npc*        npc=nullptr;
      };

    struct PScreen {
      std::string    txt;
      const GthFont* font=nullptr;
      uint64_t       time=0;
      int            x=-1;
      int            y=-1;
      bool           framed=false;
      size_t         marked=0;
      };

    bool onStart(Npc& pl,Npc& other,bool important=false);
    void onEntry(const GameScript::DlgChoice& e);
    void onDoneText();
    void close();
    bool aiOutput  (Npc& npc, std::string_view msg);
    bool aiPrintScr(Npc& npc, int time, std::string_view msg, int x, int y, std::string_view font);
    bool aiClose();

    bool haveToWaitOutput() const;
    bool haveToWaitQueues() const;
    bool haveToWaitFight() const;
    void tickFight(uint64_t dt);
    bool hasPrintMsg() const;
    bool haveToShowSubtitles(bool isPl) const;

    void drawTextMultiline(Tempest::Painter& p, int x, int y, int w, int h, std::string_view txt, bool isPl);
    Tempest::Size processTextMultiline(Tempest::Painter* p, int x, int y, int w, int h, std::string_view txt, bool isPl);

    void startTrade();
    void skipPhrase();
    void stopGestures(Npc* except);

    void openPrompt(const GameScript::DlgChoice& e);
    void promptKey(Tempest::KeyEvent& e);
    void promptDone(bool ok);
    void paintPrompt(Tempest::Painter& p);

    InventoryMenu&                      trade;
    Pipe                                pipe;

    Tempest::SoundDevice                soundDevice;

    std::vector<GameScript::DlgChoice>  choice;
    // [PATCHES] learnPreview: a second line for the choices that teach, one per choice
    std::vector<std::string>            preview;
    GameScript::DlgChoice               selected;
    bool                                selectedStops = false;
    Npc*                                pl   =nullptr;
    Npc*                                other=nullptr;
    std::vector<Npc*>                   guests;      // the other speakers of a trialog
    Npc*                                speaker=nullptr;   // who speaks now (the camera of the dialog looks at him)
    size_t                              dlgSel=0;
    uint32_t                            depth=0;
    std::vector<uint32_t>               except;

    State                               state=State::Idle;
    Entry                               current;
    Tempest::SoundEffect                currentSnd;
    bool                                curentIsPl=false;
    std::string                         subtitleName;
    uint32_t                            subtitleColor=0xFFFFFFFF;
    bool                                dlgTrade=false;
    int32_t                             mobsiState=-1;
    bool                                nextInfoPending=false;   // waits for the end of a fight
    uint64_t                            fightTime=0;
    uint64_t                            fightCloseDelay=0;

    std::vector<PScreen>                pscreen;
    PScreen                             printMsg[MAX_PRINT];
    uint64_t                            remPrint=0;

    bool                                dlgAnimation        = true;
    // subtitle of a line spoken without this window
    void                                overhear(Npc& speaker, std::string_view msg);
    std::string                         heardText, heardName;
    uint64_t                            heardTime = 0;
    bool                                heardIsPl = false;

    bool                                showSubtitles       = true;
    bool                                showSubtitlesPlayer = true;
    uint64_t                            choiceAnimTime      = 0;
    uint64_t                            reopenTime          = 0;
    uint64_t                            queueWaitTime       = 0;   // how long the actions of the characters keep the choices back

    struct Prompt {
      bool                  active = false;
      std::string           text;
      GameScript::DlgChoice choice;
      };
    Prompt                              prompt;
  };
