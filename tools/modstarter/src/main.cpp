#include <QApplication>
#include <QDir>
#include <QJsonArray>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QProcess>
#include <QTranslator>

#include <cstdio>

#include "gfxpack.h"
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
  "  opengothic-modstarter levels <key>         the levels the level editor can open for a mod\n"
  "  opengothic-modstarter edit-args <key> [LEVEL.ZEN]  the command that opens a level in the level editor\n"
  "  opengothic-modstarter freeze               play with a copy of the current build, unaffected by later builds\n"
  "  opengothic-modstarter gaps [key]           what the mods asked for and did not get while playing\n"
  "  opengothic-modstarter graphics <key>       what other installed mods have for this one (trees, models, textures)\n"
  "  opengothic-modstarter graphics <key> <source> plants,meshes,textures|off\n"
  "  opengothic-modstarter graphics <key> override on|off\n"
  "                                             also replace what the mod has made of its own\n";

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

static int graphics(Config& cfg, const QStringList& args) {
  const auto mods = Mods::find(cfg);
  const auto cats = GfxPack::categories();
  const auto mod  = std::find_if(mods.begin(),mods.end(),[&](const Mod& m) { return m.key==args[0]; });
  if(mod==mods.end())
    return fail("unknown mod: "+args[0]);
  if(args.size()==1) {
    const auto choice = cfg.graphics(mod->key);
    print(QString("override %1").arg(choice["override"].toBool() ? "on" : "off"));
    for(auto& offer:GfxPack::offers(*mod,mods)) {
      const auto chosen = choice["from"].toObject()[offer.mod.key].toArray();
      for(int i=0; i<cats.size(); ++i)
        if(offer.full[i]>0)
          print(QString("[%1] %2 %3: %4 (%5)").arg(chosen.contains(cats[i]) ? "x" : " ",offer.mod.key,cats[i])
                .arg(offer.free[i]).arg(offer.full[i]));
      }
    return 0;
    }
  if(args[1]=="override" && (args[2]=="on" || args[2]=="off")) {
    cfg.overrideGraphics(mod->key,args[2]=="on");
    }
  else {
    const auto wanted = args[2]=="off" ? QStringList() : args[2].split(',');
    const bool known  = std::any_of(mods.begin(),mods.end(),[&](const Mod& m) { return m.key==args[1]; }) &&
                        std::all_of(wanted.begin(),wanted.end(),[&](const QString& c) { return cats.contains(c); });
    if(!known)
      return fail(Usage);
    QStringList ordered;
    for(auto& c:cats)
      if(wanted.contains(c))
        ordered += c;
    cfg.chooseGraphics(mod->key,args[1],ordered);
    }
  return cfg.save() ? 0 : fail("not writable: "+Config::path());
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
  if(name=="graphics" && (args.size()==2 || args.size()==4))
    return graphics(cfg,args.mid(1));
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
  if(name=="edit-args" && args.size()>1) {
    // what the button "Welt bearbeiten" would start, for scripts and tests
    for(auto& mod:Mods::find(cfg))
      if(mod.key==args[1]) {
        const auto launch = Starter::prepareEditor(cfg,mod,args.value(2));
        if(!launch.error.isEmpty())
          return fail(launch.error);
        print(launch.program);
        for(auto& i:launch.arguments)
          print(i);
        return 0;
        }
    return fail("unknown mod: "+args[1]);
    }
  if(name=="levels" && args.size()>1) {
    for(auto& mod:Mods::find(cfg))
      if(mod.key==args[1]) {
        for(auto& i:Starter::levels(cfg,mod))
          print(i);
        return 0;
        }
    return fail("unknown mod: "+args[1]);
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
