#pragma once

#include <QHash>
#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QStringList>
#include <QVector>

// File formats shared with scripts/modstarter.py
namespace Files {

  class Ini {
    public:
      bool    has  (const QString& section, const QString& key) const;
      QString value(const QString& section, const QString& key) const;
      // all entries of a section, keys in lower case and sorted
      QMap<QString,QString> entries(const QString& section) const;

      static Ini read(const QString& path);

    private:
      // the names of the keys in lower case
      QHash<QString,QHash<QString,QString>> sections;
    };

  using Values = QVector<QPair<QString,QString>>;

  // Case-insensitive path lookup, the mods come from Windows; empty if there is no such file
  QString    child(const QString& folder, const QStringList& names);
  // Executable name on this platform
  QString    programName(const QString& name);
  bool       readFile (const QString& path, QByteArray& data);
  bool       writeFile(const QString& path, const QByteArray& data);
  // Copy with the time of the source
  bool       copyFile (const QString& from, const QString& to);
  // Set keys of one ini section, everything else stays as the game wrote it
  bool       writeSection(const QString& path, const QString& section, const Values& values);

  // As json.dumps(indent=2) prints it; the keys named first come first
  QByteArray toJson(const QJsonObject& obj, const QStringList& first = {});
  // A number or string as Python prints it
  QString    toText(const QJsonValue& value);

  QString    fromCp1252(const QByteArray& data);
  QString    fromRtf(const QByteArray& data);
  }
