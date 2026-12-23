#pragma once

#include <QMainWindow>

#include "store.h"

class ModsPage;
class QListWidget;
class QStackedWidget;

class MainWindow : public QMainWindow {
  Q_OBJECT
  public:
    MainWindow();

    void showPage(int index);
    int  pages() const;

  protected:
    void closeEvent (QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

  private:
    void addPage(const QString& icon, const QString& title, QWidget* page);
    void updateIcons();
    void crashed(const Mod& mod, const QString& reason);

    Store           store;
    QListWidget*    side  = nullptr;
    QStackedWidget* stack = nullptr;
  };
