#include <QApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QTimer>
#include <QTranslator>

#include "ui/dialogs.h"
#include "ui/mainwindow.h"

// modstarter-grab <folder>: run it with XDG_CONFIG_HOME set to a copy of the configuration
int main(int argc, char** argv) {
  QApplication app(argc,argv);
  if(argc!=2 || qEnvironmentVariableIsEmpty("XDG_CONFIG_HOME"))
    qFatal("usage: XDG_CONFIG_HOME=<copy> modstarter-grab <folder>");
  QTranslator qt;
  if(qt.load(QLocale(QLocale::German),"qtbase","_",QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    app.installTranslator(&qt);
  const QDir out(argv[1]);
  out.mkpath(".");

  const auto grab = [&](QWidget& w, const QString& name) {
    w.show();
    for(int i=0; i<5; ++i)
      app.processEvents();
    w.grab().save(out.filePath(name+".png"));
    };
  MainWindow win;
  for(int i=0; i<win.pages(); ++i) {
    win.showPage(i);
    grab(win,QString("page%1").arg(i));
    }
  Store store;
  for(auto& mod:store.mods())
    if(QDir(Starter::workFolder(store.config(),mod)).exists()) {
      SavesDialog saves(store,mod,&win);
      LogDialog   log  (store,mod,&win);
      grab(saves,"saves");
      grab(log,  "log");
      break;
      }
  GapsDialog   gaps  (store,"",&win);
  Mods::Found  found = Mods::search();
  SearchDialog search(store,found,&win);
  grab(gaps,  "gaps");
  grab(search,"search");
  return 0;
  }
