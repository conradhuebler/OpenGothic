#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QProcess>
#include <QTranslator>

#include <cstdio>

#include "options.h"
#include "starter.h"
#include "ui/mainwindow.h"

static const char* Usage =
  "Start OpenGothic with a mod from a Gothic installation or a Spine mod folder.\n"
  "\n"
  "  opengothic-modstarter                      window\n"
  "  opengothic-modstarter list                 show all mods found\n"
  "  opengothic-modstarter start <key> [args]   start one, extra args go to OpenGothic\n"
  "  opengothic-modstarter add-game <dir>       add a Gothic installation\n"
  "  opengothic-modstarter add-spine <dir>      add a Spine \"mods\" folder\n"
  "  opengothic-modstarter preset [low|medium|high]\n"
  "                                             show or set the quality preset\n"
  "  opengothic-modstarter freeze               play with a copy of the current build, unaffected by later builds\n"
  "  opengothic-modstarter gaps [key]           what the mods asked for and did not get while playing\n";

static void print(const QString& text) {
  std::fputs((text+"\n").toUtf8().constData(),stdout);
  }

static int fail(const QString& text) {
  std::fputs((text+"\n").toUtf8().constData(),stderr);
  return 1;
  }

static int start(Config& cfg, const QString& key, const QStringList& extra) {
  for(auto& mod:Mods::find(cfg)) {
    if(mod.key!=key)
      continue;
    const auto launch = Starter::prepare(cfg,mod,extra);
    if(!launch.error.isEmpty())
      return fail(launch.error);
    QProcess game;
    game.setWorkingDirectory(launch.folder);
    game.setProcessChannelMode(QProcess::MergedChannels);
    game.setStandardOutputFile(launch.log);
    game.start(launch.program,launch.arguments);
    if(!game.waitForStarted())
      return fail(game.errorString());
    game.waitForFinished(-1);
    return game.exitStatus()==QProcess::CrashExit ? 128+game.exitCode() : game.exitCode();
    }
  return fail("unknown mod: "+key);
  }

static int command(const QStringList& args) {
  Config cfg;
  if(!cfg.load())
    return fail("not readable: "+Config::path());
  Starter::adoptSettings(cfg);

  const auto name = args[0];
  if(name=="list") {
    for(auto& i:Mods::find(cfg))
      print(QString("%1 %2 %3  [%4]").arg(i.key,-24).arg(i.title,i.version,i.overlay.isEmpty() ? i.game : i.overlay));
    return 0;
    }
  if(name=="gaps") {
    print(Starter::gapText(Starter::gaps(cfg,args.value(1))));
    return 0;
    }
  if(name=="preset") {
    if(args.size()>1) {
      const int level = Options::levels().indexOf(args[1]);
      if(level<0)
        return fail("unknown preset: "+args[1]);
      cfg.applyPreset(level);
      if(!cfg.save())
        return fail("not writable: "+Config::path());
      }
    print(cfg.preset()<0 ? QString("custom") : Options::levels()[cfg.preset()]);
    return 0;
    }
  if(name=="freeze") {
    QString message;
    return Starter::freeze(cfg,Config::ownEngine(),message) ? (print("eingefroren: "+message), 0) : fail(message);
    }
  if(name=="start" && args.size()>1)
    return start(cfg,args[1],args.mid(2));
  if((name=="add-game" || name=="add-spine") && args.size()==2) {
    const auto folder = QFileInfo(args[1]).canonicalFilePath();
    if(folder.isEmpty())
      return fail("no such directory: "+args[1]);
    auto& list = name=="add-game" ? cfg.games : cfg.spine;
    if(!list.contains(folder)) {
      list += folder;
      if(!cfg.save())
        return fail("not writable: "+Config::path());
      }
    return 0;
    }
  return fail(Usage);
  }

int main(int argc, char** argv) {
  if(argc>1 && argv[1][0]!='-') {
    QCoreApplication app(argc,argv);
    return command(app.arguments().mid(1));
    }

  QApplication app(argc,argv);
  QApplication::setApplicationName("opengothic-modstarter");
  QApplication::setApplicationDisplayName("OpenGothic Modstarter");
  QApplication::setDesktopFileName("opengothic-modstarter");
  QApplication::setWindowIcon(QIcon(":/modstarter.png"));

  // The texts in the source are German, another language needs a translation
  QTranslator texts, qt;
  const bool  translated = texts.load(QLocale(),"modstarter","_",":/i18n") && !texts.isEmpty();
  if(translated)
    app.installTranslator(&texts);
  if(qt.load(translated ? QLocale() : QLocale(QLocale::German),"qtbase","_",QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    app.installTranslator(&qt);

  if(argc>1) {
    std::fputs(Usage,stdout);
    return 0;
    }
  MainWindow win;
  win.show();
  return app.exec();
  }
