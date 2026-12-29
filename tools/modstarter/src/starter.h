#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "config.h"
#include "mods.h"
#include "options.h"

// What happens around a start of the game, as in scripts/modstarter.py
namespace Starter {

  struct Launch {
    QString     error; // nothing to start if set
    QString     program;
    QStringList arguments;
    QString     folder;
    QString     log;
    };

  QString     workFolder(const Config& cfg, const Mod& mod);
  // Back up the savegames, write Gothic.ini and put the command line together
  Launch      prepare(Config& cfg, const Mod& mod, const QStringList& extra);
  // The level editor (docs/welteditor.md): it writes into editFolder only, never into the game or the mod
  QString     editFolder(const Config& cfg, const Mod& mod);
  bool        hasEdits(const Config& cfg, const Mod& mod);
  // Levels to offer: those edited already, those of the mod and of the game, by the names in their archives
  QStringList levels(const Config& cfg, const Mod& mod);
  // `level` empty: the one the mod starts in
  Launch      prepareEditor(const Config& cfg, const Mod& mod, const QString& level);

  // Take over what was changed in the game since the last start, the latest change wins
  bool        adoptSettings(Config& cfg);

  // What is in effect for a mod of a setting of the game
  QString     originalValue(const Config& cfg, const Mod& mod, const Options::Original& opt);

  // The folder of the Spine patch with the files of a switch, empty if none is installed
  QString     patchFolder(const Config& cfg, const QString& key);

  struct Save {
    QString   path;
    QString   name; // of the savegame, without the time a backup starts with
    QDateTime time;
    qint64    size = 0;
    };
  QVector<Save> saves  (const QString& work);
  QVector<Save> backups(const QString& work);
  QString       saveTitle(const QString& name);
  bool          backupSaves(const QString& work, int keep=30);
  // The savegame that is replaced stays as a backup
  bool          restoreBackup(const QString& work, const Save& backup);

  struct Gap {
    qint64  count = 0;
    QString what;
    QString where;
    };
  struct GapKind {
    QString      kind;
    QVector<Gap> gaps;
    };
  struct GapReport {
    QString          mod;
    QVector<GapKind> kinds;
    };
  QVector<GapReport> gaps(const Config& cfg, const QString& key={});
  QString            gapText(const QVector<GapReport>& report);

  // Copy a build aside and use the copy, returns the version or an error
  bool        freeze(Config& cfg, const QString& engine, QString& message);
  QString     engineVersion(const QString& engine);
  }
