#pragma once

#include <QScrollArea>
#include <QVector>

#include "src/options.h"

class QComboBox;
class QLabel;
class QVBoxLayout;
class Store;

// A row of a page; sync shows the state of the configuration
class OptionRow : public QWidget {
  public:
    OptionRow(Store& store, const Options::Option& opt);
    virtual void sync();

  protected:
    void setControl(QWidget* control);
    // The reason if the option has no effect at the moment
    virtual QString blocker() const;

    Store&                 store;
    const Options::Option& opt;

  private:
    QWidget* control = nullptr;
    QLabel*  title   = nullptr;
    QLabel*  note    = nullptr;
  };

class SettingsPage : public QScrollArea {
  Q_OBJECT
  public:
    SettingsPage(Store& store, const Options::Page& page);

  signals:
    void showMods();

  private:
    void sync();
    void addQuality(QVBoxLayout& box);
    void restoreDefaults(bool all);

    Store&               store;
    const Options::Page& page;
    QVector<OptionRow*>  rows;
    QWidget*             weather = nullptr;
    QComboBox*           quality = nullptr;
  };

// Scroll area with the title of a page above its content
QVBoxLayout* pageLayout(QScrollArea& area, const QString& title, const QString& help, QWidget* corner=nullptr);
