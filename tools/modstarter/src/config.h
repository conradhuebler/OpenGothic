#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QStringList>

// ~/.config/opengothic/modstarter.json on Linux, shared with scripts/modstarter.py; elsewhere the platform's config folder
class Config {
  public:
    QString     binary; // empty: the engine that comes with the starter
    QString     workdir;
    QStringList games;
    QStringList spine;

    static QString path();

    // False if the file is there and can't be read, everything has its default then
    bool       load();
    bool       save();
    // Written by another starter since the last load
    bool       isOutdated() const;

    bool       patch(const QString& key) const;
    void       setPatch(const QString& key, bool on);
    QJsonValue value(const QString& key) const;
    void       setValue(const QString& key, const QJsonValue& v);
    // All values, first the known ones
    QStringList valueKeys() const;

    // Level of Options::presets() the settings match, -1 for none
    int        preset() const;
    void       applyPreset(int level);

    // Method of the indirect light, -1 for the default of the game
    int        light(const QString& mod) const;
    void       setLight(const QString& mod, int method);

    // A setting of the game held at a value for every start, "SECTION.key"; empty: left to the Gothic.ini
    QString    pinned(const QString& id) const;
    // An empty value lets the setting go
    void       pin(const QString& id, const QString& value);

    // Graphics of other mods in one: {"from": {key: [categories]}, "override": bool}
    QJsonObject graphics(const QString& mod) const;
    void        chooseGraphics(const QString& mod, const QString& source, const QStringList& categories);
    void        overrideGraphics(const QString& mod, bool on);

    // Play with what the level editor changed for a mod (docs/welteditor.md); on unless switched off
    bool        edits(const QString& mod) const;
    void        setEdits(const QString& mod, bool on);

    // The level editor that belongs to the engine, empty if there is none
    QString    editor() const;

    // The engine to start, empty if there is none
    QString    engine() const;
    // The engine next to the starter or in its source tree
    static QString ownEngine();

  private:
    QJsonObject patches;
    QJsonObject values;
    QJsonObject lights;
    QJsonObject other;
    QDateTime   stamp;
    bool        broken = false;
  };
