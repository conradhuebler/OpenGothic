#pragma once

#include <QWidget>

#include "src/mods.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;
class Store;

class ModsPage : public QWidget {
  Q_OBJECT
  public:
    explicit ModsPage(Store& store);

    void select(const QString& key);

  signals:
    void showFolders();

  private:
    QWidget* makeEmpty();
    QWidget* makeDetails();
    void     fill();
    void     sync();
    void     showMod();
    void     showGraphics();
    void     play();
    void     editLevel();
    // The one selected, nullptr if there is none
    const Mod* current() const;

    Store&          store;
    QStackedWidget* stack    = nullptr;
    QListWidget*    list     = nullptr;
    QLineEdit*      filter   = nullptr;
    QWidget*        banner   = nullptr;
    QWidget*        details  = nullptr;
    QLabel*         icon     = nullptr;
    QLabel*         title    = nullptr;
    QLabel*         facts    = nullptr;
    QLabel*         history  = nullptr;
    QLabel*         text     = nullptr;
    QPushButton*    start    = nullptr;
    QComboBox*      light    = nullptr;
    QCheckBox*      window   = nullptr;
    QCheckBox*      devmode  = nullptr;
    QCheckBox*      lastSave = nullptr;
    QCheckBox*      edits    = nullptr; // play with what the level editor changed
    QPushButton*    editor   = nullptr;
    QWidget*        graphics = nullptr; // rebuilt for every mod
    QVBoxLayout*    graphicsBox = nullptr;
  };
