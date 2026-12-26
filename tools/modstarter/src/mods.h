#pragma once

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include "config.h"

struct Mod {
  QString key;     // name of the working folder
  QString title;
  QString version;
  QString game;    // Gothic installation
  QString ini;
  QString overlay; // Spine folder of the mod
  QStringList under; // further copies of it that fill its gaps, lowest first
  bool        local = false; // a mod from <work folder>/mods, the overlay is its folder
  QString authors;
  QString webpage;
  QString icon;    // ico file
  QString rtf;     // description, text or !<symlink>file
  // [OPENGOTHIC_FORCE] of the ini: switches the mod holds while it runs
  QMap<QString,QString> forced;
  };

namespace Mods {
  QVector<Mod> find(const Config& cfg);
  QString      description(const Mod& mod);

  bool         isGame(const QString& folder);
  // The release of Archolos from 2026, a game of its own without an ini for the mod
  bool         isPackedArcholos(const QString& folder);
  // Those in the usual Wine folders of GOG games, they need no entry in the configuration
  QStringList  packedArcholos();
  // The Spine mods get this game
  bool         isBaseGame(const QString& folder);
  bool         isSpine(const QString& folder);
  // The folder meant by the user, who may have picked one above or below it; empty if there is none
  QString      resolveGame(const QString& folder);
  QString      resolveSpine(const QString& folder);

  struct Found {
    QStringList games;
    QStringList spine;
    };
  // Look at the usual places
  Found        search();
  }
