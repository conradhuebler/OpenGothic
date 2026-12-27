#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include "mods.h"

// Graphics of one installed mod in another, as in scripts/gfxpack.py: both write the same bytes
namespace GfxPack {
  // "plants", "meshes" and "textures"
  QStringList categories();

  struct Offer {
    Mod mod;
    int full[3] = {}; // by category, if the target's own files may be replaced
    int free[3] = {}; // else
    };
  // What the other mods have for this one, by the catalogs alone
  QVector<Offer> offers(const Mod& target, const QVector<Mod>& mods);

  // Bring the pack in the folder up to date with {"from": {key: [categories]}, "override": bool}.
  // Returns whether there is one to lay over the target; error says why not, if it should be there.
  bool prepare(const QString& folder, const Mod& target, const QVector<Mod>& mods, const QJsonObject& choice, QString& error);
  }
