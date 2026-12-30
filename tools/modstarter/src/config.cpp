#include "config.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>

#include "files.h"
#include "options.h"

static QStringList toList(const QJsonValue& v) {
  QStringList ret;
  for(auto i:v.toArray())
    if(i.isString())
      ret += i.toString();
  return ret;
  }

static void merge(QJsonObject& obj, const QJsonValue& v) {
  const auto add = v.toObject();
  for(auto i=add.begin(); i!=add.end(); ++i)
    obj[i.key()] = i.value();
  }

QString Config::path() {
#ifdef Q_OS_LINUX
  auto dir = qEnvironmentVariable("XDG_CONFIG_HOME");
  if(dir.isEmpty())
    dir = QDir::homePath()+"/.config";
  return dir+"/opengothic/modstarter.json";
#else
  return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)+"/modstarter.json";
#endif
  }

bool Config::load() {
  *this   = Config();
  workdir = QDir::homePath()+"/Games/opengothic";
  for(auto& i:Options::patches())
    patches[i.key] = i.value;
  for(auto& i:Options::values())
    values[i.key] = i.value;

  stamp = QFileInfo(path()).lastModified();
  if(!QFileInfo::exists(path()))
    return true;
  QByteArray data;
  const auto doc = Files::readFile(path(),data) ? QJsonDocument::fromJson(data) : QJsonDocument();
  if(!doc.isObject()) {
    broken = true;
    return false;
    }
  other = doc.object();
  binary = other.take("binary").toString();
  if(other.contains("workdir"))
    workdir = other.take("workdir").toString(workdir);
  games = toList(other.take("games"));
  spine = toList(other.take("spine"));
  // switches added later keep their default in a saved configuration
  merge(patches,other.take("patches"));
  merge(values, other.take("values"));
  merge(lights, other.take("light"));
  return true;
  }

// The folder of an AppImage is another one at each start, nothing inside of it may be written down
static bool isInPackage(const QString& file) {
  const auto package = QFileInfo(qEnvironmentVariable("APPDIR")).canonicalFilePath();
  if(package.isEmpty() || !QCoreApplication::applicationDirPath().startsWith(package+"/"))
    return false;
  return QFileInfo(file).canonicalFilePath().startsWith(package+"/");
  }

bool Config::save() {
  // what could not be read may still be of use
  if(broken) {
    QFile::remove(path()+".broken");
    if(!QFile::copy(path(),path()+".broken"))
      return false;
    broken = false;
    }

  // chosen by hand, the engine of the package stays "the one that comes with the starter"
  if(isInPackage(binary))
    binary.clear();

  auto obj = other;
  if(!binary.isEmpty())
    obj["binary"] = binary;
  obj["workdir"] = workdir;
  obj["games"]   = QJsonArray::fromStringList(games);
  obj["spine"]   = QJsonArray::fromStringList(spine);
  obj["patches"] = patches;
  obj["values"]  = values;
  obj["light"]   = lights;

  QStringList order = {"binary", "workdir", "games", "spine", "patches", "values", "light"};
  for(auto& i:Options::patches())
    order += i.key;
  for(auto& i:Options::values())
    order += i.key;
  QDir().mkpath(QFileInfo(path()).path());
  if(!Files::writeFile(path(),Files::toJson(obj,order)))
    return false;
  stamp = QFileInfo(path()).lastModified();
  return true;
  }

bool Config::isOutdated() const {
  return QFileInfo(path()).lastModified()!=stamp;
  }

bool Config::patch(const QString& key) const {
  const auto v = patches[key];
  return v.toBool() || v.toDouble()!=0;
  }

void Config::setPatch(const QString& key, bool on) {
  patches[key] = on;
  }

QJsonValue Config::value(const QString& key) const {
  return values[key];
  }

void Config::setValue(const QString& key, const QJsonValue& v) {
  values[key] = v;
  }

QStringList Config::valueKeys() const {
  QStringList ret;
  for(auto& i:Options::values())
    ret += i.key;
  for(auto& i:values.keys())
    if(!ret.contains(i))
      ret += i;
  return ret;
  }

int Config::preset() const {
  for(int level=0; level<Options::levels().size(); ++level) {
    bool match = true;
    for(auto& i:Options::presets()) {
      const int want = i.value[level];
      if(QLatin1String(i.key)==QLatin1String("giMethod")) {
        // without any choice of a light there is nothing that differs
        for(auto v:lights)
          match &= v.toInt(-1)==want;
        }
      else if(Options::isPatch(i.key)) {
        match &= patch(i.key)==(want!=0);
        }
      else {
        // the SSAO is on unless something has set it
        const double found = values[i.key].toDouble(QLatin1String(i.key)==QLatin1String("zCloudShadowScale") ? 1 : 0);
        match &= i.strength ? (found!=0)==(want!=0) : found==want;
        }
      }
    if(match)
      return level;
    }
  return -1;
  }

void Config::applyPreset(int level) {
  for(auto& i:Options::presets()) {
    const int want = i.value[level];
    if(QLatin1String(i.key)==QLatin1String("giMethod"))
      lights = {{"*", want}};
    else if(Options::isPatch(i.key))
      setPatch(i.key,want!=0);
    else if(!(i.strength && want!=0 && values[i.key].toDouble()!=0))
      setValue(i.key,want);
    }
  }

int Config::light(const QString& mod) const {
  // "*" is what a preset chose for every mod without a choice of its own
  const int method = lights[lights.contains(mod) ? mod : QString("*")].toInt(-1);
  return method>=0 && method<=4 ? method : -1;
  }

void Config::setLight(const QString& mod, int method) {
  lights[mod] = method<0 ? QJsonValue() : QJsonValue(method);
  }

QString Config::pinned(const QString& id) const {
  return other["gothic"].toObject()[id].toString();
  }

void Config::pin(const QString& id, const QString& value) {
  auto all = other["gothic"].toObject();
  if(value.isEmpty())
    all.remove(id); else
    all[id] = value;
  if(all.isEmpty())
    other.remove("gothic"); else
    other["gothic"] = all;
  }

QJsonObject Config::graphics(const QString& mod) const {
  return other["graphics"].toObject()[mod].toObject();
  }

void Config::chooseGraphics(const QString& mod, const QString& source, const QStringList& categories) {
  auto all    = other["graphics"].toObject();
  auto choice = all[mod].toObject();
  auto from   = choice["from"].toObject();
  from.remove(source);
  if(!categories.isEmpty())
    from[source] = QJsonArray::fromStringList(categories);
  choice["from"]    = from;
  all[mod]          = choice;
  other["graphics"] = all;
  }

void Config::overrideGraphics(const QString& mod, bool on) {
  auto all    = other["graphics"].toObject();
  auto choice = all[mod].toObject();
  choice["override"] = on;
  all[mod]           = choice;
  other["graphics"]  = all;
  }

QString Config::engine() const {
  return binary.isEmpty() ? ownEngine() : binary;
  }

bool Config::edits(const QString& mod) const {
  return other["edits"].toObject()[mod].toBool(true);
  }

void Config::setEdits(const QString& mod, bool on) {
  auto all = other["edits"].toObject();
  // on is the default and leaves no entry, as in scripts/modstarter.py
  if(on)
    all.remove(mod); else
    all[mod] = false;
  if(all.isEmpty())
    other.remove("edits"); else
    other["edits"] = all;
  }

QString Config::editor() const {
  if(const auto env = qEnvironmentVariable("OPENGOTHIC_SPACER"); !env.isEmpty())
    return env;
  const auto spacer = Files::programName("Spacer");
  // beside the engine: the frozen copy or the build
  const auto engine = this->engine();
  if(!engine.isEmpty())
    if(const QFileInfo beside(QFileInfo(engine).dir().filePath(spacer)); beside.isFile())
      return beside.filePath();
  // the starter itself may be a link into the build
  for(const auto& start:{QCoreApplication::applicationDirPath(), QFileInfo(QCoreApplication::applicationFilePath()).canonicalPath()}) {
    QDir dir(start);
    if(QFileInfo(dir.filePath(spacer)).isFile())
      return dir.filePath(spacer);
    do {
      if(QFileInfo(dir.filePath("build/opengothic/"+spacer)).isFile())
        return dir.filePath("build/opengothic/"+spacer);
      } while(dir.cdUp());
    }
  return "";
  }

QString Config::ownEngine() {
  const auto engine = Files::programName("Gothic2Notr");
  QDir dir(QCoreApplication::applicationDirPath());
  if(QFileInfo(dir.filePath(engine)).isFile())
    return dir.filePath(engine);
  do {
    if(QFileInfo(dir.filePath("build/opengothic/"+engine)).isFile())
      return dir.filePath("build/opengothic/"+engine);
    } while(dir.cdUp());
  return "";
  }
