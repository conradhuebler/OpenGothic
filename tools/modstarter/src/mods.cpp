#include "mods.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

#include "files.h"

static const char* ArcholosIni = "TheChroniclesOfMyrtana.ini";

static const auto Everything = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;

struct Description {
  QString    path;
  Files::Ini ini;
  };

static QString slug(const QString& text) {
  static const QRegularExpression other("[^a-z0-9]+");
  auto ret = text.toLower().replace(other,"-");
  while(ret.startsWith('-'))
    ret.remove(0,1);
  while(ret.endsWith('-'))
    ret.chop(1);
  return ret;
  }

static QVector<QFileInfo> archives(const QString& folder) {
  QVector<QFileInfo> ret;
  QDirIterator       it(folder,Everything,QDirIterator::Subdirectories);
  while(it.hasNext()) {
    it.next();
    if(it.fileInfo().suffix().compare("mod",Qt::CaseInsensitive)==0)
      ret.push_back(it.fileInfo());
    }
  return ret;
  }

// Mod descriptions below <root>/System whose archives are present
static QVector<Description> descriptions(const QString& root) {
  QVector<Description> ret;
  const auto system = Files::child(root,{"System"});
  const auto data   = Files::child(root,{"Data"});
  if(system.isEmpty() || data.isEmpty())
    return ret;
  auto files = QDir(system).entryList(QDir::Files | QDir::Hidden);
  std::sort(files.begin(),files.end());
  files.removeIf([](const QString& f) { return !f.endsWith(".ini",Qt::CaseInsensitive); });
  if(files.isEmpty())
    return ret;

  QSet<QString> present;
  for(auto& i:archives(data))
    present.insert(i.fileName().toLower());
  for(auto& file:files) {
    const auto path   = QDir(system).filePath(file);
    const auto ini    = Files::Ini::read(path);
    const auto wanted = ini.value("FILES","VDF").toLower().simplified().split(' ');
    if(std::any_of(wanted.begin(),wanted.end(),[&](const QString& i) { return present.contains(i); }))
      ret.push_back({path,ini});
    }
  return ret;
  }

static QString gameIcon(const QString& game) {
  const auto icons = QDir(game).entryList({"goggame-*.ico"},QDir::Files);
  return icons.isEmpty() ? QString() : QDir(game).filePath(icons.front());
  }

static Mod toMod(const Description& d, const QString& key, const QString& game, const QString& overlay) {
  Mod mod;
  mod.key     = key;
  mod.title   = d.ini.value("INFO","Title");
  mod.version = d.ini.value("INFO","Version");
  mod.game    = game;
  mod.ini     = QFileInfo(d.path).fileName();
  mod.overlay = overlay;
  mod.authors = d.ini.value("INFO","Authors");
  mod.webpage = d.ini.value("INFO","Webpage");
  mod.rtf     = d.ini.value("INFO","Description");
  mod.forced  = d.ini.entries("OPENGOTHIC_FORCE");
  if(mod.title.isEmpty())
    mod.title = QFileInfo(d.path).completeBaseName();
  const auto icon = d.ini.value("INFO","Icon");
  if(icon.endsWith(".ico",Qt::CaseInsensitive))
    mod.icon = Files::child(QFileInfo(d.path).path(),{icon});
  return mod;
  }

static bool isNumber(const QString& text) {
  return !text.isEmpty() && std::all_of(text.begin(),text.end(),[](QChar c) { return c>='0' && c<='9'; });
  }

struct SpineMod {
  int         number = 0;
  Description text;
  QStringList folders; // the most important one last
  };

// Spine may keep two copies of a mod, mods/<id> and mods/mods/<id>. The newer one wins, but it holds only what an update
// has changed: files that are missing there, an archive or the ini, come from the other one.
static QVector<SpineMod> spineMods(const QStringList& spines) {
  struct Copy {
    QDateTime     stamp;
    QString       folder;
    QSet<QString> present;
    };
  QMap<int,QMap<QString,QVector<Copy>>> copies;
  for(auto& spine:spines)
    for(auto& parent:{spine,spine+"/mods"})
      for(auto& name:QDir(parent).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if(!isNumber(name))
          continue;
        Copy copy;
        copy.stamp  = QDateTime::fromSecsSinceEpoch(0);
        copy.folder = QDir::cleanPath(parent+"/"+name);
        for(auto& i:archives(copy.folder))
          copy.stamp = std::max(copy.stamp,i.lastModified());
        if(const auto data = Files::child(copy.folder,{"Data"}); !data.isEmpty())
          for(auto& i:archives(data))
            copy.present.insert(i.fileName().toLower());
        copies[name.toInt()][name].push_back(copy);
        }

  QVector<SpineMod> ret;
  for(auto number=copies.begin(); number!=copies.end(); ++number)
    for(auto& found:*number) {
      std::stable_sort(found.begin(),found.end(),[](const Copy& a, const Copy& b) { return a.stamp>b.stamp; });
      QSet<QString> done;
      for(auto& home:found) {
        const auto system = Files::child(home.folder,{"System"});
        if(system.isEmpty())
          continue;
        auto files = QDir(system).entryList(QDir::Files | QDir::Hidden);
        std::sort(files.begin(),files.end());
        for(auto& file:files) {
          if(!file.endsWith(".ini",Qt::CaseInsensitive) || done.contains(file.toLower()))
            continue;
          const auto    path = QDir(system).filePath(file);
          const auto    ini  = Files::Ini::read(path);
          QSet<QString> sources;
          for(auto& name:ini.value("FILES","VDF").toLower().simplified().split(' ',Qt::SkipEmptyParts))
            for(auto& copy:found)
              if(copy.present.contains(name)) {
                sources.insert(copy.folder);
                break;
                }
          if(sources.isEmpty())
            continue;
          done.insert(file.toLower());
          SpineMod mod;
          mod.number = number.key();
          mod.text   = {path,ini};
          for(auto i=found.rbegin(); i!=found.rend(); ++i)
            if(sources.contains(i->folder) || i->folder==home.folder)
              mod.folders.push_back(i->folder);
          ret.push_back(mod);
          }
        }
      }
  return ret;
  }

struct LocalMod {
  Description text;
  QString     folder;
  };

// Mods of one's own: every <root>/<name> with System/*.ini and _work/Data
static QVector<LocalMod> localMods(const QString& root) {
  QVector<LocalMod> ret;
  auto names = QDir(root).entryList(QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot);
  std::sort(names.begin(),names.end());
  for(auto& name:names) {
    const auto home   = QDir::cleanPath(root+"/"+name);
    const auto work   = Files::child(home,{"_work","Data"});
    const auto system = Files::child(home,{"System"});
    if(work.isEmpty() || !QFileInfo(work).isDir() || system.isEmpty())
      continue;
    auto files = QDir(system).entryList(QDir::Files | QDir::Hidden);
    std::sort(files.begin(),files.end());
    for(auto& file:files) {
      if(!file.endsWith(".ini",Qt::CaseInsensitive))
        continue;
      const auto path = QDir(system).filePath(file);
      const auto ini  = Files::Ini::read(path);
      // a mod description, not a Gothic.ini or the like
      if(ini.entries("FILES").isEmpty() && ini.entries("SETTINGS").isEmpty())
        continue;
      ret.push_back({{path,ini},home});
      }
    }
  return ret;
  }

QVector<Mod> Mods::find(const Config& cfg) {
  QVector<Mod> mods;
  const auto known = [&](const QString& key) {
    return std::find_if(mods.begin(),mods.end(),[&](const Mod& m) { return m.key==key; });
    };
  const auto add = [&](const Mod& mod) {
    const auto i = known(mod.key);
    if(i==mods.end())
      mods.push_back(mod); else
      *i = mod;
    };

  QString base;
  auto    games = cfg.games;
  for(auto& i:packedArcholos())
    if(!games.contains(i))
      games += i;
  for(auto& path:games) {
    if(!isGame(path))
      continue;
    const auto game = QDir::cleanPath(path);
    Mod        mod;
    mod.game = game;
    mod.icon = gameIcon(game);
    if(isPackedArcholos(game)) {
      // own key, its saves do not fit the older release
      mod.key     = "archolos-ii";
      mod.title   = "The Chronicles of Myrtana: Archolos – Mod of the Decade";
      mod.version = "2.0";
      if(known(mod.key)==mods.end())
        add(mod);
      continue;
      }
    if(!isBaseGame(game)) {
      mod.key   = "archolos";
      mod.title = "The Chronicles of Myrtana: Archolos";
      mod.ini   = ArcholosIni;
      add(mod);
      continue;
      }
    if(base.isEmpty())
      base = game;
    mod.title = QFileInfo(game).fileName();
    mod.key   = slug(mod.title);
    add(mod);
    for(auto& i:descriptions(game))
      add(toMod(i,slug(QFileInfo(i.path).completeBaseName()),game,""));
    }
  if(base.isEmpty())
    return mods;

  for(auto i:spineMods(cfg.spine)) {
    auto key = slug(QFileInfo(i.text.path).completeBaseName());
    if(known(key)!=mods.end())
      key += "-"+QString::number(i.number);
    auto mod = toMod(i.text,key,base,i.folders.takeLast());
    mod.under = i.folders;
    const auto icon = i.text.ini.value("INFO","Icon");
    for(auto& folder:mod.under)
      if(mod.icon.isEmpty() && icon.endsWith(".ico",Qt::CaseInsensitive))
        mod.icon = Files::child(folder,{"System",icon});
    add(mod);
    }

  for(auto& i:localMods(cfg.workdir+"/mods")) {
    auto key = slug(QFileInfo(i.text.path).completeBaseName());
    // "mods" holds these folders and "stable" the frozen engine, neither is a working folder of a mod
    if(known(key)!=mods.end() || key=="mods" || key=="stable")
      key += "-"+slug(QFileInfo(i.folder).fileName());
    auto mod  = toMod(i.text,key,base,i.folder);
    mod.local = true;
    add(mod);
    }
  return mods;
  }

QString Mods::description(const Mod& mod) {
  static const QString link = "!<symlink>";
  if(!mod.rtf.startsWith(link))
    return Files::fromRtf(mod.rtf.toLatin1());
  auto roots = mod.under;
  roots.prepend(mod.overlay.isEmpty() ? mod.game : mod.overlay);
  QString path;
  for(auto& root:roots)
    if(path.isEmpty())
      path = Files::child(root,{"System",mod.rtf.mid(link.size()).trimmed()});
  QByteArray data;
  if(path.isEmpty() || QFileInfo(path).size()>4*1024*1024 || !Files::readFile(path,data))
    return "";
  return Files::fromRtf(data);
  }

bool Mods::isGame(const QString& folder) {
  return !folder.isEmpty() && !Files::child(folder,{"Data"}).isEmpty();
  }

bool Mods::isBaseGame(const QString& folder) {
  return isGame(folder) && Files::child(folder,{"System",ArcholosIni}).isEmpty() && !isPackedArcholos(folder);
  }

bool Mods::isPackedArcholos(const QString& folder) {
  return !Files::child(folder,{"Data","KM_Worlds.mod"}).isEmpty() && Files::child(folder,{"System",ArcholosIni}).isEmpty();
  }

QStringList Mods::packedArcholos() {
  const auto  dirs = QDir::Dirs | QDir::NoDotAndDotDot;
  const QDir  home(QDir::homePath()+"/Games");
  QStringList prefixes, ret;
  for(auto& i:home.entryList(dirs)) {
    prefixes += home.filePath(i);
    for(auto& r:QDir(home.filePath(i)).entryList(dirs))
      prefixes += home.filePath(i)+"/"+r;
    }
  for(auto& i:prefixes) {
    const QDir games(i+"/drive_c/GOG Games");
    for(auto& r:games.entryList(dirs))
      if(isPackedArcholos(games.filePath(r)))
        ret += games.filePath(r);
    }
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
  QStringList bases;
#if defined(Q_OS_WIN)
  const auto root = QDir::rootPath();
  bases << root+"GOG Games"
        << root+"Program Files (x86)/Steam/steamapps/common"
        << root+"Program Files/Steam/steamapps/common"
        << root+"SteamLibrary/steamapps/common";
#else
  bases << QDir::homePath()+"/Library/Application Support/Steam/steamapps/common";
#endif
  for(auto& base:bases) {
    const QDir games(base);
    for(auto& r:games.entryList(dirs))
      if(isPackedArcholos(games.filePath(r)))
        ret += games.filePath(r);
    }
#endif
  std::sort(ret.begin(),ret.end());
  // Proton links the prefix into itself
  QStringList real;
  ret.removeIf([&](const QString& i) {
    const auto path = QFileInfo(i).canonicalFilePath();
    const bool twin = real.contains(path);
    real += path;
    return twin;
    });
  return ret;
  }

bool Mods::isSpine(const QString& folder) {
  const auto dirs = QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
  return std::any_of(dirs.begin(),dirs.end(),isNumber);
  }

// More than isGame asks for, there are many folders called Data
static bool isInstallation(const QString& folder) {
  const auto data = Files::child(folder,{"Data"});
  return !data.isEmpty() && !Files::child(folder,{"System"}).isEmpty() && !QDir(data).entryList({"*.vdf"},QDir::Files).isEmpty();
  }

static void collect(const QString& folder, int depth, Mods::Found& out) {
  if(isInstallation(folder)) {
    out.games += folder;
    return;
    }
  if(depth==0)
    return;
  for(auto& i:QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
    const auto path = folder+"/"+i;
    if(i=="drive_c")
      for(auto& user:QDir(path+"/users").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const auto spine = path+"/users/"+user+"/AppData/Roaming/Clockwork Origins/Spine/mods";
        if(Mods::isSpine(spine))
          out.spine += spine;
        }
    if(i.compare("windows",Qt::CaseInsensitive)!=0 && i!="users")
      collect(path,depth-1,out);
    }
  }

QString Mods::resolveGame(const QString& folder) {
  if(folder.isEmpty())
    return "";
  if(isInstallation(folder))
    return QDir::cleanPath(folder);
  const auto name = QFileInfo(folder).fileName().toLower();
  const auto up   = QFileInfo(folder).path();
  if((name=="system" || name=="data" || name=="_work") && isInstallation(up))
    return up;
  Found found;
  collect(QDir::cleanPath(folder),4,found);
  return found.games.size()==1 ? found.games.front() : QString();
  }

QString Mods::resolveSpine(const QString& folder) {
  if(folder.isEmpty())
    return "";
  for(auto& i:{folder+"/mods",folder+"/Spine/mods",folder})
    if(QFileInfo(i).isDir() && isSpine(i))
      // mods/mods holds further copies
      return QDir::cleanPath(QFileInfo(folder).fileName()=="mods" ? folder : i);
  return "";
  }

Mods::Found Mods::search() {
  const auto home = QDir::homePath();
  Found      ret;
  QStringList roots = {home+"/Games",home+"/GOG Games",home+"/.wine",home+"/.steam/steam/steamapps/common",
                       home+"/.local/share/Steam/steamapps/common",home+"/.local/share/lutris",home+"/.var/app/com.valvesoftware.Steam/data/Steam/steamapps/common",
                       home+"/.local/share/bottles/bottles",home+"/.var/app/com.usebottles.bottles/data/bottles/bottles"};
#if defined(Q_OS_WIN)
  const auto root = QDir::rootPath();
  roots << root+"GOG Games"
        << root+"Program Files (x86)/Steam/steamapps/common"
        << root+"Program Files/Steam/steamapps/common"
        << root+"SteamLibrary/steamapps/common";
#elif defined(Q_OS_MACOS)
  roots << home+"/Library/Application Support/Steam/steamapps/common";
#endif
  for(auto& i:roots)
    if(QFileInfo(i).isDir())
      collect(QFileInfo(i).canonicalFilePath(),6,ret);
  QStringList spines;
#if defined(Q_OS_WIN)
  auto appdata = qEnvironmentVariable("APPDATA");
  if(appdata.isEmpty())
    appdata = home+"/AppData/Roaming";
  spines << appdata+"/Clockwork Origins/Spine/mods";
#elif defined(Q_OS_MACOS)
  spines << home+"/Library/Application Support/Clockwork Origins/Spine/mods";
#endif
  for(auto& i:spines)
    if(QFileInfo(i).isDir() && isSpine(i))
      ret.spine += QDir::cleanPath(QFileInfo(i).canonicalFilePath());
  ret.games.removeDuplicates();
  ret.spine.removeDuplicates();
  return ret;
  }
