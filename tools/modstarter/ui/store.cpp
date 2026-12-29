#include "store.h"

#include <QFileInfo>
#include <QProcess>
#include <QTimer>

Store::Store(QObject* parent)
  :QObject(parent), app(QFileInfo(Config::path()).path()+"/modstarter-app.ini",QSettings::IniFormat) {
  if(!cfg.load())
    // after the window is connected
    QTimer::singleShot(0,this,[this]() {
      emit failed(tr("Konfiguration nicht lesbar"),
                  tr("%1 ist beschädigt. Es gelten die Standardwerte; beim nächsten Speichern bleibt die alte Datei als „%2“ erhalten.")
                  .arg(Config::path(),"modstarter.json.broken"));
      });
  else
    Starter::adoptSettings(cfg);
  list = Mods::find(cfg);
  }

void Store::save() {
  if(!cfg.save())
    emit failed(tr("Speichern fehlgeschlagen"),tr("Die Konfiguration lässt sich nicht schreiben:\n%1").arg(Config::path()));
  }

void Store::change(const std::function<void(Config&)>& edit) {
  if(cfg.isOutdated())
    cfg.load();
  const auto before = cfg;
  edit(cfg);
  save();
  if(before.games!=cfg.games || before.spine!=cfg.spine)
    rescan();
  emit configChanged();
  }

void Store::sync() {
  const auto before = cfg;
  const bool reload = cfg.isOutdated();
  if(reload)
    cfg.load();
  if(!Starter::adoptSettings(cfg) && !reload)
    return;
  if(before.games!=cfg.games || before.spine!=cfg.spine)
    rescan();
  emit configChanged();
  }

void Store::rescan() {
  list = Mods::find(cfg);
  emit modsChanged();
  }

void Store::freeze(const QString& engine) {
  QString message;
  if(!Starter::freeze(cfg,engine,message)) {
    emit failed(tr("Einfrieren fehlgeschlagen"),message);
    return;
    }
  emit configChanged();
  emit notice(tr("Eingefroren: %1").arg(message));
  }

void Store::start(const Mod& mod) {
  if(isRunning(mod.key))
    return;
  if(isRunning("welteditor/"+mod.key)) {
    emit failed(tr("Start fehlgeschlagen"),tr("Der Welteditor dieser Mod läuft noch. Erst speichern und schließen."));
    return;
    }
  sync();
  QStringList extra;
  if(app.value(mod.key+"/window").toBool())
    extra += "-window";
  if(app.value(mod.key+"/devmode").toBool())
    extra += "-devmode";
  if(app.value(mod.key+"/lastSave").toBool())
    extra += "-lastSave";
  const auto launch = Starter::prepare(cfg,mod,extra);
  emit configChanged();
  if(!launch.error.isEmpty()) {
    emit failed(tr("Start fehlgeschlagen"),launch.error);
    return;
    }

  auto process = new QProcess(this);
  process->setWorkingDirectory(launch.folder);
  process->setProcessChannelMode(QProcess::MergedChannels);
  process->setStandardOutputFile(launch.log);
  connect(process,&QProcess::finished,this,[this,mod,process](int code, QProcess::ExitStatus status) {
    QString error;
    if(status==QProcess::CrashExit)
      error = tr("Das Spiel ist abgestürzt (Signal %1).").arg(code);
    else if(code!=0)
      error = tr("Das Spiel wurde mit einem Fehler beendet (Code %1).").arg(code);
    finished(mod,process,error);
    });
  connect(process,&QProcess::errorOccurred,this,[this,mod,process](QProcess::ProcessError e) {
    if(e==QProcess::FailedToStart)
      finished(mod,process,tr("Die Engine ließ sich nicht starten: %1").arg(process->errorString()));
    });
  games[mod.key] = process;
  process->start(launch.program,launch.arguments);
  emit runningChanged();
  }

void Store::edit(const Mod& mod, const QString& level) {
  // the editor and the game together overload the graphics card
  if(isRunning()) {
    emit failed(tr("Welteditor"),tr("Es läuft noch ein Spiel oder ein Welteditor. Beides zugleich überlastet die Grafikkarte."));
    return;
    }
  sync();
  const auto launch = Starter::prepareEditor(cfg,mod,level);
  if(!launch.error.isEmpty()) {
    emit failed(tr("Welteditor"),launch.error);
    return;
    }
  auto process = new QProcess(this);
  process->setWorkingDirectory(launch.folder);
  process->setProcessChannelMode(QProcess::MergedChannels);
  process->setStandardOutputFile(launch.log);
  const auto key = "welteditor/"+mod.key;
  const auto end = [this,key,process]() {
    if(games.value(key)!=process)
      return;
    games.remove(key);
    process->deleteLater();
    emit runningChanged();
    emit configChanged();
    };
  connect(process,&QProcess::finished,this,[end](int, QProcess::ExitStatus) { end(); });
  connect(process,&QProcess::errorOccurred,this,[this,end,process](QProcess::ProcessError e) {
    if(e==QProcess::FailedToStart) {
      emit failed(tr("Welteditor"),tr("Der Welteditor ließ sich nicht starten: %1").arg(process->errorString()));
      end();
      }
    });
  games[key] = process;
  process->start(launch.program,launch.arguments);
  emit runningChanged();
  }

void Store::finished(const Mod& mod, QProcess* process, const QString& error) {
  games.remove(mod.key);
  process->deleteLater();
  sync();
  emit runningChanged();
  if(!error.isEmpty())
    emit crashed(mod,error);
  }
