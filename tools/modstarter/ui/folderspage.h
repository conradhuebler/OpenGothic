#pragma once

#include <QScrollArea>

class Card;
class MutedLabel;
class QLabel;
class QPushButton;
class Store;

class FoldersPage : public QScrollArea {
  Q_OBJECT
  public:
    explicit FoldersPage(Store& store);

    // Also offered while the library is empty
    static void addGame (Store& store, QWidget* parent);
    static void addSpine(Store& store, QWidget* parent);
    static void search  (Store& store, QWidget* parent);

  private:
    void     sync();
    QWidget* folderRow(const QString& path, const QString& state, bool good, bool game, bool promote, bool listed=true);
    void     chooseEngine();
    void     chooseWorkdir();
    void     freezeEngine();

    Store&       store;
    Card*        games     = nullptr;
    Card*        spine     = nullptr;
    QLabel*      engine    = nullptr;
    QLabel*      engineTip = nullptr;
    QPushButton* own       = nullptr;
    QLabel*      workdir   = nullptr;
  };
