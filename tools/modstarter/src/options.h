#pragma once

#include <QJsonValue>
#include <QPair>
#include <QString>
#include <QVector>

// The switches and values of scripts/modstarter.py, arranged like the pages of common/ui/modoptions.cpp
namespace Options {

  enum class Kind {
    Switch, // off or on
    Range,  // slider over values
    Color,  // RRGGBB or off
    };

  struct Option {
    const char*  key;
    Kind         kind;
    const char*  title;
    const char*  help;
    const char*  parent = nullptr; // only has an effect while this switch is on
    QVector<int> values = {};
    const char*  unit   = "";
    };

  struct Group {
    const char*     title;
    QVector<Option> options;
    };

  struct Page {
    const char*    icon;
    const char*    title;
    const char*    help;
    QVector<Group> groups;
    };

  struct Default {
    const char* key;
    QJsonValue  value;
    };

  // Spine patches that bring files for a switch, the first one installed is used
  struct PatchFiles {
    const char* key;
    QStringList numbers;
    };

  // A key of the quality presets; a strength is only turned off or on again, one other than 0 stays
  struct Preset {
    const char* key;
    int         value[3]; // low, medium, high
    bool        strength = false;
    };

  // A setting of the game itself, as far as OpenGothic reads it. Nothing of them is written unless it is pinned
  enum class Form {
    Switch,  // 0 or 1
    Choice,  // one of choices
    Percent, // 0 to 1, shown as percent
    Number,  // 0 to max
    };

  struct Original {
    const char* section;
    const char* key;
    const char* title;
    Form        form;
    const char* fallback; // of the engine, where neither Gothic.ini names a value
    // the engine writes its default into the Gothic.ini of the working folder, the one of the game does not count
    bool        own;
    const char* help;
    QVector<QPair<const char*,const char*>> choices = {}; // value and name
    int         max  = 0;
    const char* unit = "";
    };

  struct OriginalGroup {
    const char*       title;
    QVector<Original> options;
    };

  // In the order the Python starter writes them
  const QVector<OriginalGroup>& originals();
  QString                       id(const Original& opt); // "SECTION.key"

  const QVector<Preset>&     presets();
  // Names of the presets for the command line
  const QStringList&         levels();
  const QVector<Page>&       pages();
  // Both in the order the Python starter writes them
  const QVector<Default>&    patches();
  const QVector<Default>&    values();
  const QVector<PatchFiles>& patchFiles();

  bool          isPatch(const QString& key);
  QString       section(const QString& key);
  const Option* find(const QString& key);
  // Text of a table above in the language of the user
  QString       text(const char* source);
  }
