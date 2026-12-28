#pragma once

#include <QScrollArea>
#include <QVector>

class OriginalRow;
class QComboBox;
class Store;

// The settings of the game itself. A row shows what is in effect for the chosen mod and writes nothing until it is pinned
class GothicPage : public QScrollArea {
  Q_OBJECT
  public:
    explicit GothicPage(Store& store);

  protected:
    void showEvent(QShowEvent* event) override;

  private:
    void listMods();
    void sync();

    Store&                store;
    QComboBox*            mods = nullptr;
    QVector<OriginalRow*> rows;
  };
