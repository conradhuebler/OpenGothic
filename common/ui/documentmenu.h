#pragma once

#include <Tempest/Widget>
#include <Tempest/Texture2d>
#include <Tempest/Timer>

#include <memory>
#include <string>
#include <vector>

class KeyCodec;
class GeneratedMap;

class DocumentMenu : public Tempest::Widget {
  public:
    DocumentMenu(const KeyCodec& key);
    ~DocumentMenu();

    enum Flags : uint8_t {
      F_None,
      F_Margin=1,
      F_Backgr=2,
      F_Font  =4
      };

    struct Text {
      std::string     text;
      Tempest::Margin margins;
      };

    struct Page {
      std::string     img;
      std::string     text;
      std::string     font;
      Tempest::Margin margins;
      Flags           flg=F_None;
      std::vector<Text> printed; // the text above, printed before the margins of the page were changed
      };

    // TODO: set default values for these
    struct Show {
      std::vector<Page> pages;
      std::string       font;
      Tempest::Margin   margins;
      std::string       img;
      // map
      bool              showPlayer=false;
      Tempest::Rect     wbounds;
      };

    void show(const Show& doc);
    bool isActive() const { return active; }
    bool hasPageAt(Tempest::Point pos) const;
    void close();
    void tick(uint64_t dt);
    // a generated map is shown, which can be zoomed and moved
    bool hasMap() const { return active && map!=nullptr; }
    void zoomMap(int wheel);
    void dragMap(Tempest::Point by);

    void keyDownEvent(Tempest::KeyEvent &e);
    void keyUpEvent  (Tempest::KeyEvent &e);

  protected:
    void paintEvent(Tempest::PaintEvent& e);

  private:
    struct PageMask {
      int                  w = 0;
      int                  h = 0;
      std::vector<uint8_t> opaque;
      bool                 valid = false;
      bool                 isOpaque(int x, int y) const;
      };

    void                      computeLayout(float& scale, float& k, int& x, int& y) const;
    Tempest::Rect             mapRect() const;
    void                      paintCursor(Tempest::Painter& p, Tempest::Point at);
    bool                      heroOnMap(float& u, float& v) const;
    void                      zoomBy(float factor);

    DocumentMenu::Show        document;
    // in place of the picture of a map item, see GeneratedMap
    std::unique_ptr<GeneratedMap> map;
    bool                      panKeys[4] = {}; // held: left, right, up, down
    std::vector<PageMask>     pageMasks;
    const KeyCodec&           keycodec;
    const Tempest::Texture2d* cursor = nullptr;
    bool                      active = false;
  };

