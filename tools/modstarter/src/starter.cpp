#include "starter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMap>
#include <QProcess>

#include <algorithm>
#include <cmath>
#include <tuple>

#include "files.h"
#include "gfxpack.h"
#include "options.h"

using namespace Starter;

// What the starter wrote into the Gothic.ini of a working folder: whatever differs later was changed in the game
static const char* Written = "modstarter-written.json";

struct Setting {
  QString    section;
  QString    key;
  QJsonValue value;
  // a setting of the game: not taken over from it, so not noted as written
  bool       pinned = false;
  };

static QString tr(const char* text) {
  return QCoreApplication::translate("Starter",text);
  }

static QVector<Setting> settings(const Config& cfg, const Mod& mod) {
  QVector<Setting> ret;
  for(auto& i:Options::patches())
    ret.push_back({Options::section(i.key),i.key,cfg.patch(i.key) ? 1 : 0});
  for(auto& i:cfg.valueKeys())
    ret.push_back({Options::section(i),i,cfg.value(i)});
  ret.push_back({"ENGINE","giMethod",cfg.light(mod.key)});
  for(auto& group:Options::originals())
    for(auto& i:group.options)
      if(const auto value = cfg.pinned(Options::id(i)); !value.isEmpty())
        ret.push_back({i.section,i.key,value,true});
  return ret;
  }

static QByteArray writtenJson(const QJsonObject& written) {
  QStringList order;
  for(auto& i:Options::patches())
    order += Options::section(i.key)+"."+i.key;
  for(auto& i:Options::values())
    order += Options::section(i.key)+"."+i.key;
  return Files::toJson(written,order);
  }

static bool writeSettings(const QString& work, const QVector<Setting>& settings) {
  // backwards sorted, as the Python starter goes through them
  for(auto section:{"VIDEO","SOUND","RENDERER_D3D","PATCHES","INTERNAL","GAME","ENGINE"}) {
    Files::Values values;
    for(auto& i:settings)
      if(i.section==QLatin1String(section))
        values.push_back({i.key,Files::toText(i.value)});
    if(!values.isEmpty() && !Files::writeSection(work+"/Gothic.ini",section,values))
      return false;
    }
  QJsonObject written;
  for(auto& i:settings)
    if(!i.pinned)
      written[i.section+"."+i.key] = i.value;
  return Files::writeFile(work+"/"+Written,writtenJson(written));
  }

// The game writes 1 and 1.000000 for the same number
static QJsonValue parse(const QString& key, const QString& text) {
  bool         ok = false;
  const double v  = text.toDouble(&ok);
  if(ok && std::isfinite(v) && key!="logColor")
    return v;
  return text;
  }

bool Starter::adoptSettings(Config& cfg) {
  const QDir root(cfg.workdir);
  QFileInfoList inis;
  for(auto& i:root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
    const QFileInfo ini(root.filePath(i+"/Gothic.ini"));
    if(ini.isFile() && QFileInfo::exists(ini.path()+"/"+Written))
      inis += ini;
    }
  std::stable_sort(inis.begin(),inis.end(),[](const QFileInfo& a, const QFileInfo& b) { return a.lastModified()<b.lastModified(); });

  bool changed = false;
  for(auto& file:inis) {
    const auto work = file.path();
    const auto ini  = Files::Ini::read(file.filePath());
    QByteArray data;
    Files::readFile(work+"/"+Written,data);
    auto written = QJsonDocument::fromJson(data).object();
    bool found   = false;
    if(ini.has("ENGINE","zCloudShadowScale") && !written.contains("ENGINE.zCloudShadowScale"))
      written["ENGINE.zCloudShadowScale"] = QJsonValue();
    for(auto& name:written.keys()) {
      const auto section = name.section('.',0,0);
      const auto key     = name.section('.',1);
      if(!ini.has(section,key))
        continue;
      const auto value = parse(key,ini.value(section,key));
      if(Files::toText(value).compare(Files::toText(written[name]),Qt::CaseInsensitive)==0)
        continue;
      written[name] = value;
      found         = true;
      if(key=="giMethod")
        cfg.setLight(QFileInfo(work).fileName(),value.toInt(-1));
      else if(Options::isPatch(key))
        cfg.setPatch(key,value.isString() ? !value.toString().isEmpty() : value.toDouble()!=0);
      else
        cfg.setValue(key,value);
      }
    if(!found)
      continue;
    // in this order, or the change is lost if the configuration can't be written
    if(cfg.save())
      Files::writeFile(work+"/"+Written,writtenJson(written));
    changed = true;
    }
  return changed;
  }

QString Starter::workFolder(const Config& cfg, const Mod& mod) {
  return QDir(cfg.workdir).filePath(mod.key);
  }

QString Starter::originalValue(const Config& cfg, const Mod& mod, const Options::Original& opt) {
  if(const auto value = cfg.pinned(Options::id(opt)); !value.isEmpty())
    return value;
  const auto system = opt.own ? QString() : Files::child(mod.game,{"system","Gothic.ini"});
  for(auto& path:{workFolder(cfg,mod)+"/Gothic.ini", system}) {
    if(path.isEmpty())
      continue;
    const auto value = Files::Ini::read(path).value(opt.section,opt.key).section(';',0,0).trimmed();
    if(!value.isEmpty())
      return value;
    }
  return opt.fallback;
  }

QString Starter::patchFolder(const Config& cfg, const QString& key) {
  for(auto& i:Options::patchFiles())
    if(key==QLatin1String(i.key))
      for(auto& number:i.numbers)
        for(auto& spine:cfg.spine) {
          // Spine keeps a patch in mods/<id> or in mods/mods/<id>
          for(const auto& folder:{QDir(spine).filePath(number), QDir(spine).filePath("mods/"+number)})
            if(!Files::child(folder,{"Data"}).isEmpty())
              return folder;
          }
  return "";
  }

// NVIDIA: the shader cache the driver keeps by itself has no effect for the game, so that the first picture after every
// start took 7 to 14 s; in a folder of its own it works (docs/loading.md). Inherited by the programs started from here;
// a folder the user has set stays
static void ownShaderCache(const Config& cfg) {
  const auto folder = QDir(cfg.workdir).filePath("shadercache");
  if(!qEnvironmentVariableIsSet("__GL_SHADER_DISK_CACHE_PATH") && QDir().mkpath(folder))
    qputenv("__GL_SHADER_DISK_CACHE_PATH",folder.toLocal8Bit());
  }

Launch Starter::prepare(Config& cfg, const Mod& mod, const QStringList& extra) {
  Launch ret;
  ret.program = cfg.engine();
  const QFileInfo engine(ret.program);
  if(ret.program.isEmpty())
    ret.error = tr("Es ist keine OpenGothic-Engine eingerichtet. Unter „Ordner & Engine“ lässt sich das Programm Gothic2Notr auswählen.");
  else if(!engine.isFile())
    ret.error = tr("Die OpenGothic-Engine wurde nicht gefunden:\n%1\n\nUnter „Ordner & Engine“ lässt sich eine andere auswählen.").arg(ret.program);
  else if(!engine.isExecutable())
    ret.error = tr("Die Datei der Engine ist nicht ausführbar:\n%1").arg(ret.program);
  else if(!Mods::isGame(mod.game))
    ret.error = tr("In diesem Ordner liegt keine Gothic-Installation (der Unterordner „Data“ fehlt):\n%1").arg(mod.game);
  else if(!mod.overlay.isEmpty() && !QFileInfo(mod.overlay).isDir())
    ret.error = tr("Der Ordner der Mod ist nicht mehr da:\n%1").arg(mod.overlay);
  if(!ret.error.isEmpty())
    return ret;

  ownShaderCache(cfg);
  ret.folder = workFolder(cfg,mod);
  ret.log    = ret.folder+"/console.log";
  if(!QDir().mkpath(ret.folder)) {
    ret.error = tr("Der Arbeitsordner lässt sich nicht anlegen:\n%1").arg(ret.folder);
    return ret;
    }
  if(!backupSaves(ret.folder)) {
    ret.error = tr("Die Spielstände ließen sich nicht sichern, das Spiel wurde nicht gestartet. Ist der Datenträger voll?\n%1").arg(ret.folder+"/backups");
    return ret;
    }
  adoptSettings(cfg);
  if(!writeSettings(ret.folder,settings(cfg,mod))) {
    ret.error = tr("Die Einstellungen lassen sich nicht schreiben:\n%1").arg(ret.folder+"/Gothic.ini");
    return ret;
    }

  ret.arguments = {"-g", mod.game};
  const auto pack = ret.folder+"/gfxpack";
  if(GfxPack::prepare(pack,mod,Mods::find(cfg),cfg.graphics(mod.key),ret.error))
    ret.arguments += {"-overlay", pack};
  if(!ret.error.isEmpty())
    return ret;
  // the last overlay wins, so the mod comes after the patches
  for(auto& i:Options::patchFiles())
    if(const auto folder = mod.forced.value(QString(i.key).toLower(),cfg.patch(i.key) ? "1" : "0")!="0" ? patchFolder(cfg,i.key) : QString(); !folder.isEmpty())
      ret.arguments += {"-overlay", folder};
  for(auto& folder:mod.under)
    ret.arguments += {"-overlay", folder};
  if(!mod.overlay.isEmpty())
    ret.arguments += {"-overlay", mod.overlay};
  // what the level editor changed goes on top
  if(cfg.edits(mod.key) && hasEdits(cfg,mod))
    ret.arguments += {"-overlay", editFolder(cfg,mod)};
  if(!mod.ini.isEmpty())
    ret.arguments += "-game:"+mod.ini;
  ret.arguments += extra;
  return ret;
  }

QString Starter::editFolder(const Config& cfg, const Mod& mod) {
  return QDir(cfg.workdir).filePath("welteditor/"+mod.key+"/overlay");
  }

bool Starter::hasEdits(const Config& cfg, const Mod& mod) {
  return QFileInfo(editFolder(cfg,mod)+"/Data/welteditor.vdf").isFile();
  }

// The names of the levels in an archive of the game; nothing for one that is packed another way
static void levelsOf(const QString& archive, QStringList& out) {
  QFile file(archive);
  if(!file.open(QIODevice::ReadOnly))
    return;
  // comment 256, signature 16, then entries, files, time, size of the data, offset of the catalogue, size of an entry
  const auto head = file.read(296);
  if(head.size()<296)
    return;
  const auto word = [&head](int at) {
    return quint32(quint8(head[at])) | quint32(quint8(head[at+1]))<<8 | quint32(quint8(head[at+2]))<<16 | quint32(quint8(head[at+3]))<<24;
    };
  const quint32 count = word(272), offset = word(288), size = word(292);
  if(size!=80 || count>200000 || !file.seek(offset))
    return;
  const auto catalogue = file.read(qint64(count)*80);
  for(qint64 i=0; i+80<=catalogue.size(); i+=80) {
    const auto name = QString::fromLatin1(catalogue.mid(i,64)).trimmed().toUpper();
    if(name.endsWith(".ZEN") && !out.contains(name))
      out += name;
    }
  }

QStringList Starter::levels(const Config& cfg, const Mod& mod) {
  QStringList edited, ret;
  for(auto& i:QDir(editFolder(cfg,mod)+"/_work/Data/Worlds").entryInfoList({"*.ZEN","*.FARLANDS"},QDir::Files,QDir::Name)) {
    const auto name = i.completeBaseName().toUpper()+".ZEN";
    if(!edited.contains(name))
      edited += name;
    }
  QStringList folders = mod.under;
  if(!mod.overlay.isEmpty())
    folders += mod.overlay;
  QStringList ofMod, ofGame;
  for(auto& folder:folders) {
    const auto data = Files::child(folder,{"Data"});
    for(auto& dir:{data, Files::child(data,{"modvdf"})})
      if(!dir.isEmpty())
        for(auto& i:QDir(dir).entryInfoList({"*.mod","*.vdf"},QDir::Files,QDir::Name))
          levelsOf(i.filePath(),ofMod);
    }
  if(const auto data = Files::child(mod.game,{"Data"}); !data.isEmpty())
    for(auto& i:QDir(data).entryInfoList({"*.vdf"},QDir::Files,QDir::Name))
      levelsOf(i.filePath(),ofGame);
  ofMod.sort();
  ofGame.sort();
  for(auto& list:{edited,ofMod,ofGame})
    for(auto& i:list)
      if(!ret.contains(i))
        ret += i;
  return ret;
  }

Launch Starter::prepareEditor(const Config& cfg, const Mod& mod, const QString& level) {
  Launch ret;
  ret.program = cfg.editor();
  if(ret.program.isEmpty())
    ret.error = tr("Der Welteditor (Programm „Spacer“) wurde nicht gefunden. Er liegt neben der Engine: bei einer eingefrorenen Engine nach erneutem Einfrieren, sonst nach „cmake --build build --target Spacer“.");
  else if(!QFileInfo(ret.program).isExecutable())
    ret.error = tr("Die Datei des Welteditors ist nicht ausführbar:\n%1").arg(ret.program);
  else if(!Mods::isGame(mod.game))
    ret.error = tr("In diesem Ordner liegt keine Gothic-Installation (der Unterordner „Data“ fehlt):\n%1").arg(mod.game);
  else if(!mod.overlay.isEmpty() && !QFileInfo(mod.overlay).isDir())
    ret.error = tr("Der Ordner der Mod ist nicht mehr da:\n%1").arg(mod.overlay);
  if(!ret.error.isEmpty())
    return ret;

  ownShaderCache(cfg);
  const auto out = editFolder(cfg,mod);
  ret.folder = QFileInfo(out).path();
  ret.log    = ret.folder+"/console.log";
  if(!QDir().mkpath(out)) {
    ret.error = tr("Der Arbeitsordner lässt sich nicht anlegen:\n%1").arg(out);
    return ret;
    }
  // the editor shows the level with the settings the mod is played with: a copy, the game's own file stays as it is
  if(const auto ini = workFolder(cfg,mod)+"/Gothic.ini"; QFileInfo(ini).isFile()) {
    QFile::remove(ret.folder+"/Gothic.ini");
    Files::copyFile(ini,ret.folder+"/Gothic.ini");
    }

  ret.arguments = {"-g", mod.game};
  for(auto& i:Options::patchFiles())
    if(const auto folder = mod.forced.value(QString(i.key).toLower(),cfg.patch(i.key) ? "1" : "0")!="0" ? patchFolder(cfg,i.key) : QString(); !folder.isEmpty())
      ret.arguments += {"-overlay", folder};
  for(auto& folder:mod.under)
    ret.arguments += {"-overlay", folder};
  if(!mod.overlay.isEmpty())
    ret.arguments += {"-overlay", mod.overlay};
  // the last overlay wins: levels edited earlier open as they were saved
  ret.arguments += {"-overlay", out};
  if(!mod.ini.isEmpty())
    ret.arguments += "-game:"+mod.ini;
  if(!level.isEmpty())
    ret.arguments += {"-w", level};
  ret.arguments += {"-out", out};
  return ret;
  }

static QVector<Save> listSaves(const QString& folder, const QString& pattern, QDir::SortFlags sort) {
  QVector<Save> ret;
  for(auto& i:QDir(folder).entryInfoList({pattern},QDir::Files,sort)) {
    const auto name = i.fileName();
    ret.push_back({i.filePath(),name.mid(std::max<qsizetype>(0,name.indexOf("save_"))),i.lastModified(),i.size()});
    }
  return ret;
  }

QVector<Save> Starter::saves(const QString& work) {
  return listSaves(work,"save_*.sav",QDir::Time);
  }

QVector<Save> Starter::backups(const QString& work) {
  return listSaves(work+"/backups","*.sav",QDir::Name | QDir::Reversed);
  }

QString Starter::saveTitle(const QString& name) {
  const auto number = name.section('_',2).section('.',0,0);
  if(name.startsWith("save_slot_"))
    return tr("Spielstand %1").arg(number);
  if(name.startsWith("save_quick_"))
    return tr("Schnellspeichern %1").arg(number);
  if(name.startsWith("save_auto_"))
    return tr("Automatisch %1").arg(number);
  return name;
  }

bool Starter::backupSaves(const QString& work, int keep) {
  const QDir store(work+"/backups");
  for(auto& i:saves(work)) {
    const auto copy = store.filePath(i.time.toString("yyyyMMdd-HHmmss")+"_"+i.name);
    if(QFileInfo::exists(copy))
      continue;
    if(!store.mkpath(".") || !Files::copyFile(i.path,copy)) {
      // half a copy would count as a backup next time
      QFile::remove(copy);
      return false;
      }
    }
  const auto all = backups(work);
  for(auto& i:all.mid(std::min<qsizetype>(keep,all.size())))
    QFile::remove(i.path);
  return true;
  }

bool Starter::restoreBackup(const QString& work, const Save& backup) {
  // the backup itself may be the oldest one and go when the current state is added
  const auto next   = work+"/restore.tmp";
  const auto target = work+"/"+backup.name;
  QFile::remove(next);
  if(!Files::copyFile(backup.path,next) || !backupSaves(work)) {
    QFile::remove(next);
    return false;
    }
  QFile::remove(target);
  return QFile::rename(next,target);
  }

QVector<GapReport> Starter::gaps(const Config& cfg, const QString& key) {
  QVector<GapReport> ret;
  const QDir root(cfg.workdir);
  auto       names = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
  std::sort(names.begin(),names.end());
  for(auto& name:names) {
    QByteArray data;
    if((!key.isEmpty() && name!=key) || !Files::readFile(root.filePath(name+"/gaps.tsv"),data))
      continue;
    QMap<QString,QVector<Gap>> kinds;
    for(auto& row:QString::fromUtf8(data).split('\n')) {
      const auto fields = row.trimmed().isEmpty() ? QStringList() : row.split('\t');
      bool       ok     = false;
      const auto count  = fields.value(2).trimmed().toLongLong(&ok);
      if(ok)
        kinds[fields[0]].push_back({count,fields[1],fields.value(3).trimmed()});
      }
    GapReport report = {name,{}};
    for(auto i=kinds.begin(); i!=kinds.end(); ++i) {
      std::sort(i->begin(),i->end(),[](const Gap& a, const Gap& b) {
        return std::tie(a.count,a.what,a.where)>std::tie(b.count,b.what,b.where);
        });
      report.kinds.push_back({i.key(),i.value()});
      }
    ret.push_back(report);
    }
  return ret;
  }

QString Starter::gapText(const QVector<GapReport>& report) {
  QStringList lines;
  for(auto& mod:report) {
    lines += "=== "+mod.mod;
    for(auto& kind:mod.kinds) {
      lines += "  "+tr("%1: %2 verschiedene").arg(kind.kind).arg(kind.gaps.size());
      for(auto& i:kind.gaps.mid(0,15))
        lines += QString("    %1x  %2").arg(i.count,8).arg(i.what) + (i.where.isEmpty() ? QString() : "   <- "+i.where);
      }
    }
  return lines.isEmpty() ? tr("Noch nichts aufgezeichnet: erst eine Mod spielen.") : lines.join('\n');
  }

bool Starter::freeze(Config& cfg, const QString& engine, QString& message) {
  const auto stable = QDir(cfg.workdir).filePath("stable");
  const auto target = stable+"/"+Files::programName("Gothic2Notr");
  const auto spacer = Files::programName("Spacer");
  if(!QFileInfo(engine).isFile()) {
    message = tr("Die OpenGothic-Engine wurde nicht gefunden:\n%1").arg(engine);
    return false;
    }
  if(QFileInfo(engine).canonicalFilePath()==QFileInfo(target).canonicalFilePath()) {
    message = tr("Diese Engine ist bereits die eingefrorene Kopie:\n%1").arg(engine);
    return false;
    }
  const auto next = target+".new";
  QFile::remove(next);
  if(!QDir().mkpath(stable) || !Files::copyFile(engine,next)) {
    QFile::remove(next);
    message = tr("Die Engine lässt sich nicht kopieren nach:\n%1").arg(target);
    return false;
    }
  if(QFileInfo::exists(target)) {
    QFile::remove(target+".previous");
    QFile::rename(target,target+".previous");
    }
  if(!QFile::rename(next,target)) {
    message = tr("Die Engine lässt sich nicht kopieren nach:\n%1").arg(target);
    return false;
    }

  // the level editor and the files of the far lands belong to this build and go with it; both may be missing
  const auto from = QFileInfo(engine).dir();
  if(const auto editor = from.filePath(spacer); QFileInfo(editor).isFile()) {
    const auto copy = stable+"/"+spacer;
    QFile::remove(copy+".new");
    if(Files::copyFile(editor,copy+".new")) {
      QFile::remove(copy);
      QFile::rename(copy+".new",copy);
      }
    }
  for(const auto& lands:{from.filePath("farlands"), from.filePath("../../scripts/farlands")})
    if(const auto files = QDir(lands).entryInfoList({"*.farlands"},QDir::Files); !files.isEmpty()) {
      QDir target(stable+"/farlands");
      target.mkpath(".");
      for(auto& old:target.entryInfoList({"*.farlands"},QDir::Files))
        QFile::remove(old.filePath());
      for(auto& i:files)
        Files::copyFile(i.filePath(),target.filePath(i.fileName()));
      break;
      }

  QProcess git;
  git.start("git",{"-C",QFileInfo(engine).path(),"log","-1","--format=%h %s"});
  git.waitForFinished();
  message = QString::fromUtf8(git.readAllStandardOutput()).trimmed();
  if(message.isEmpty())
    message = engineVersion(engine);
  Files::writeFile(stable+"/VERSION",message.toUtf8()+"\n");
  cfg.binary = target;
  cfg.save();
  return true;
  }

QString Starter::engineVersion(const QString& engine) {
  QByteArray data;
  Files::readFile(QFileInfo(engine).path()+"/VERSION",data);
  return QString::fromUtf8(data).trimmed();
  }
