#include "files.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QSaveFile>
#include <QStringDecoder>

#include <cmath>

using namespace Files;

// Of a missing or unreadable file nothing is left
Ini Ini::read(const QString& path) {
  Ini        ret;
  QByteArray data;
  readFile(path,data);
  QString section;
  for(auto line:fromCp1252(data).split('\n')) {
    line = line.trimmed();
    if(line.isEmpty() || line[0]==';' || line[0]=='#')
      continue;
    if(line[0]=='[') {
      section = line.mid(1,line.indexOf(']')-1);
      continue;
      }
    const auto eq = line.indexOf('=');
    if(eq>0)
      ret.sections[section][line.left(eq).trimmed().toLower()] = line.mid(eq+1).trimmed();
    }
  return ret;
  }

bool Ini::has(const QString& section, const QString& key) const {
  return sections.value(section).contains(key.toLower());
  }

QString Ini::value(const QString& section, const QString& key) const {
  return sections.value(section).value(key.toLower());
  }

QMap<QString,QString> Ini::entries(const QString& section) const {
  QMap<QString,QString> ret;
  const auto s = sections.value(section);
  for(auto i=s.begin(); i!=s.end(); ++i)
    ret.insert(i.key(),i.value().section(';',0,0).trimmed());
  return ret;
  }

QString Files::programName(const QString& name) {
#ifdef Q_OS_WIN
  return name+".exe";
#else
  return name;
#endif
  }

QString Files::child(const QString& folder, const QStringList& names) {
  auto path = folder;
  for(auto& name:names) {
    const QDir dir(path);
    // the common case without listing the folder
    if(QFileInfo::exists(dir.filePath(name))) {
      path = dir.filePath(name);
      continue;
      }
    bool found = false;
    for(auto& i:dir.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
      if(i.compare(name,Qt::CaseInsensitive)==0) {
        path  = dir.filePath(i);
        found = true;
        break;
        }
    if(!found)
      return "";
    }
  return path;
  }

bool Files::readFile(const QString& path, QByteArray& data) {
  QFile f(path);
  if(!f.open(QIODevice::ReadOnly))
    return false;
  data = f.readAll();
  return true;
  }

bool Files::writeFile(const QString& path, const QByteArray& data) {
  QSaveFile f(path);
  return f.open(QIODevice::WriteOnly) && f.write(data)==data.size() && f.commit();
  }

bool Files::copyFile(const QString& from, const QString& to) {
  const auto time = QFileInfo(from).lastModified();
  if(!QFile::copy(from,to))
    return false;
  QFile f(to);
  return f.open(QIODevice::ReadWrite) && f.setFileTime(time,QFileDevice::FileModificationTime);
  }

bool Files::writeSection(const QString& path, const QString& section, const Values& values) {
  QByteArray data;
  if(QFileInfo::exists(path) && !readFile(path,data))
    return false;
  data.replace("\r\n","\n").replace('\r','\n');
  auto lines = data.split('\n');
  if(lines.back().isEmpty())
    lines.pop_back();

  const auto header = QString("[%1]").arg(section).toUtf8();
  qsizetype  first  = 0;
  while(first<lines.size() && lines[first].trimmed().toLower()!=header.toLower())
    ++first;
  if(first==lines.size())
    lines.push_back(header);
  auto end = first+1;
  while(end<lines.size() && !lines[end].trimmed().startsWith('['))
    ++end;

  auto out = lines.mid(0,first+1);
  QList<QByteArray> keys;
  for(auto& i:values) {
    keys.push_back(i.first.toUtf8());
    out .push_back(keys.back()+"="+i.second.toUtf8());
    }
  for(auto& line:lines.mid(first+1,end-first-1))
    if(!line.trimmed().isEmpty() && !keys.contains(line.split('=')[0].trimmed()))
      out.push_back(line);
  out += lines.mid(end);
  return writeFile(path,out.join('\n')+"\n");
  }

static QByteArray jsonString(const QString& text) {
  QByteArray ret = "\"";
  for(auto c:text) {
    const auto u = c.unicode();
    if(u=='"' || u=='\\')
      ret += '\\', ret += char(u);
    else if(u=='\n')
      ret += "\\n";
    else if(u=='\r')
      ret += "\\r";
    else if(u=='\t')
      ret += "\\t";
    else if(u<0x20 || u>0x7E)
      ret += "\\u" + QByteArray::number(u,16).rightJustified(4,'0');
    else
      ret += char(u);
    }
  return ret+"\"";
  }

static QByteArray jsonValue(const QJsonValue& value, int indent, const QStringList& first) {
  const QByteArray in  = QByteArray(indent+2,' ');
  const QByteArray out = QByteArray(indent,  ' ');
  QByteArrayList   items;
  switch(value.type()) {
    case QJsonValue::Bool:
      return value.toBool() ? "true" : "false";
    case QJsonValue::Double:
      return toText(value).toUtf8();
    case QJsonValue::String:
      return jsonString(value.toString());
    case QJsonValue::Array:
      for(auto i:value.toArray())
        items += in + jsonValue(i,indent+2,first);
      return items.isEmpty() ? "[]" : "[\n" + items.join(",\n") + "\n" + out + "]";
    case QJsonValue::Object: {
      const auto  obj  = value.toObject();
      QStringList keys;
      for(auto& i:first)
        if(obj.contains(i))
          keys += i;
      for(auto& i:obj.keys())
        if(!keys.contains(i))
          keys += i;
      for(auto& i:keys)
        items += in + jsonString(i) + ": " + jsonValue(obj[i],indent+2,first);
      return items.isEmpty() ? "{}" : "{\n" + items.join(",\n") + "\n" + out + "}";
      }
    default:
      return "null";
    }
  }

QByteArray Files::toJson(const QJsonObject& obj, const QStringList& first) {
  return jsonValue(obj,0,first)+"\n";
  }

QString Files::toText(const QJsonValue& value) {
  if(value.isString())
    return value.toString();
  if(value.isBool())
    return value.toBool() ? "1" : "0";
  const double v = value.toDouble();
  if(v==std::floor(v) && std::abs(v)<1e15)
    return QString::number(qint64(v));
  return QString::number(v,'g',QLocale::FloatingPointShortest);
  }

QString Files::fromCp1252(const QByteArray& data) {
  static const char16_t high[] =
    u"\u20AC\uFFFD\u201A\u0192\u201E\u2026\u2020\u2021\u02C6\u2030\u0160\u2039\u0152\uFFFD\u017D\uFFFD"
    u"\uFFFD\u2018\u2019\u201C\u201D\u2022\u2013\u2014\u02DC\u2122\u0161\u203A\u0153\uFFFD\u017E\u0178";
  QString ret = QString::fromLatin1(data);
  for(auto& c:ret)
    if(c.unicode()>=0x80 && c.unicode()<0xA0)
      c = high[c.unicode()-0x80];
  return ret;
  }

// Only the text, the descriptions of the mods hold little more
QString Files::fromRtf(const QByteArray& data) {
  if(!data.trimmed().startsWith("{\\rtf"))
    return fromCp1252(data).trimmed();

  static const QList<QByteArray> hidden = {"fonttbl", "colortbl", "stylesheet", "info", "pict", "object", "header", "footer",
                                           "listtable", "listoverridetable", "generator", "themedata"};
  QByteArray     codepage = "1252";
  QByteArray     bytes;
  QString        ret;
  QVector<bool>  skip = {false};
  const auto     flush = [&]() {
    QStringDecoder dec(("windows-"+codepage).constData());
    ret += codepage!="1252" && dec.isValid() ? QString(dec(bytes)) : fromCp1252(bytes);
    bytes.clear();
    };

  for(qsizetype i=0; i<data.size(); ++i) {
    const char c = data[i];
    if(c=='{') {
      skip.push_back(skip.back());
      continue;
      }
    if(c=='}') {
      if(skip.size()>1)
        skip.pop_back();
      continue;
      }
    if(c=='\r' || c=='\n')
      continue;
    if(c!='\\') {
      if(!skip.back())
        bytes += c;
      continue;
      }
    if(++i>=data.size())
      break;
    if(data[i]=='\'') {
      if(!skip.back())
        bytes += QByteArray::fromHex(data.mid(i+1,2));
      i += 2;
      continue;
      }
    if(data[i]=='*') {
      skip.back() = true;
      continue;
      }
    if(!std::isalpha(uint8_t(data[i]))) {
      if(!skip.back())
        bytes += data[i]=='~' ? ' ' : data[i];
      continue;
      }
    const auto from = i;
    while(i<data.size() && std::isalpha(uint8_t(data[i])))
      ++i;
    const auto word = data.mid(from,i-from);
    const auto num  = i;
    if(i<data.size() && data[i]=='-')
      ++i;
    while(i<data.size() && std::isdigit(uint8_t(data[i])))
      ++i;
    const auto arg = data.mid(num,i-num);
    if(i>=data.size() || data[i]!=' ')
      --i;

    if(hidden.contains(word))
      skip.back() = true;
    else if(word=="ansicpg")
      codepage = arg;
    else if(skip.back())
      continue;
    else if(word=="par" || word=="line")
      bytes += '\n';
    else if(word=="tab")
      bytes += ' ';
    else if(word=="u") {
      flush();
      ret += QChar(char16_t(arg.toInt()));
      // the replacement for readers without unicode
      if(data.mid(i+1,2)=="\\'")
        i += 4; else
        i += 1;
      }
    }
  flush();

  QStringList lines;
  for(auto& line:ret.split('\n')) {
    const auto text = line.simplified();
    if(!text.isEmpty() || (!lines.isEmpty() && !lines.back().isEmpty()))
      lines += text;
    }
  return lines.join('\n').trimmed();
  }
