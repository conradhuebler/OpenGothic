#pragma once

#include <QDialog>

#include "src/mods.h"

class Store;

class SavesDialog : public QDialog {
  Q_OBJECT
  public:
    SavesDialog(Store& store, const Mod& mod, QWidget* parent);
  };

class GapsDialog : public QDialog {
  Q_OBJECT
  public:
    // Of all mods if there is no key
    GapsDialog(Store& store, const QString& key, QWidget* parent);
  };

class LogDialog : public QDialog {
  Q_OBJECT
  public:
    LogDialog(Store& store, const Mod& mod, QWidget* parent);
  };

// Choose among the installations found
class SearchDialog : public QDialog {
  Q_OBJECT
  public:
    SearchDialog(Store& store, const Mods::Found& found, QWidget* parent);
  };

void openFolder(const QString& path);
