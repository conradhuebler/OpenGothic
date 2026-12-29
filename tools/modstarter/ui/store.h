#pragma once

#include <QHash>
#include <QObject>
#include <QSettings>

#include <functional>

#include "src/config.h"
#include "src/starter.h"

class QProcess;

// The configuration and the running games, for all pages of the window
class Store : public QObject {
  Q_OBJECT
  public:
    explicit Store(QObject* parent=nullptr);

    const Config&       config() const { return cfg; }
    const QVector<Mod>& mods()   const { return list; }
    // Window, start options and the like, nothing the Python starter knows
    QSettings&          local()        { return app;  }

    // Apply a change to the state on disk and save it
    void change(const std::function<void(Config&)>& edit);
    // What another starter or the game changed meanwhile
    void sync();
    void rescan();
    void freeze(const QString& engine);

    void start(const Mod& mod);
    // The level editor for a level of the mod; empty: the one the mod starts in
    void edit(const Mod& mod, const QString& level);
    bool isRunning(const QString& key) const { return games.contains(key); }
    bool isRunning() const { return !games.isEmpty(); }

  signals:
    void configChanged();
    void modsChanged();
    void runningChanged();
    void failed(const QString& title, const QString& text);
    void notice(const QString& text);
    // The game ended with an error
    void crashed(const Mod& mod, const QString& reason);

  private:
    void save();
    void finished(const Mod& mod, QProcess* process, const QString& error);

    Config                   cfg;
    QVector<Mod>             list;
    QSettings                app;
    QHash<QString,QProcess*> games;
  };
