#include "config.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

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
  auto dir = qEnvironmentVariable("XDG_CONFIG_HOME");
  if(dir.isEmpty())
    dir = QDir::homePath()+"/.config";
  return dir+"/opengothic/modstarter.json";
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

bool Config::save() {
  // what could not be read may still be of use
  if(broken) {
    QFile::remove(path()+".broken");
    if(!QFile::copy(path(),path()+".broken"))
      return false;
    broken = false;
    }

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

int Config::light(const QString& mod) const {
  const int method = lights[mod].toInt(-1);
  return method>=0 && method<=4 ? method : -1;
  }

void Config::setLight(const QString& mod, int method) {
  lights[mod] = method<0 ? QJsonValue() : QJsonValue(method);
  }

QString Config::engine() const {
  return binary.isEmpty() ? ownEngine() : binary;
  }

QString Config::ownEngine() {
  QDir dir(QCoreApplication::applicationDirPath());
  if(QFileInfo(dir.filePath("Gothic2Notr")).isFile())
    return dir.filePath("Gothic2Notr");
  do {
    if(QFileInfo(dir.filePath("build/opengothic/Gothic2Notr")).isFile())
      return dir.filePath("build/opengothic/Gothic2Notr");
    } while(dir.cdUp());
  return "";
  }
