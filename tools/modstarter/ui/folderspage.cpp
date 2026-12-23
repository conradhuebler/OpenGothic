#include "folderspage.h"

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

#include "dialogs.h"
#include "settingspage.h"
#include "src/mods.h"
#include "store.h"
#include "widgets.h"

static QString shortPath(const QString& path) {
  const auto home = QDir::homePath()+"/";
  return path.startsWith(home) ? "~/"+path.mid(home.size()) : path;
  }

static QLabel* pathLabel(const QString& path) {
  auto ret = new QLabel(shortPath(path));
  ret->setWordWrap(true);
  ret->setToolTip(path);
  ret->setTextInteractionFlags(Qt::TextSelectableByMouse);
  return ret;
  }

static QWidget* buttonRow(const QVector<QPushButton*>& buttons) {
  auto ret = new QWidget();
  auto row = new QHBoxLayout(ret);
  row->setContentsMargins(12,8,12,8);
  for(auto i:buttons)
    row->addWidget(i);
  row->addStretch();
  return ret;
  }

FoldersPage::FoldersPage(Store& store)
  :store(store) {
  auto find = new QPushButton(tr("Automatisch suchen …"));
  auto box  = pageLayout(*this,tr("Ordner & Engine"),tr("Wo die Spiele, die Mods und das Programm liegen. Die Ordner der Spiele werden nur gelesen."),find);
  connect(find,&QPushButton::clicked,this,[this]() { search(this->store,this); });

  const auto section = [&](const QString& title, const QString& help) {
    auto card = new Card();
    box->addSpacing(8);
    box->addWidget(headline(title,1.0));
    box->addWidget(new MutedLabel(help));
    box->addWidget(card);
    return card;
    };

  games = section(tr("Gothic-Installationen"),tr("Der Ordner, in dem „Data“ und „System“ liegen. Die erste Installation von Gothic II ist das Grundspiel für die Mods aus Spine."));
  auto addGameButton = new QPushButton(tr("Gothic-Ordner hinzufügen …"));
  box->addWidget(addGameButton,0,Qt::AlignLeft);
  connect(addGameButton,&QPushButton::clicked,this,[this]() { addGame(this->store,this); });

  spine = section(tr("Spine-Ordner"),tr("Der Ordner „mods“ des Mod-Verwalters Spine, meist unter AppData/Roaming/Clockwork Origins/Spine."));
  auto addSpineButton = new QPushButton(tr("Spine-Ordner hinzufügen …"));
  box->addWidget(addSpineButton,0,Qt::AlignLeft);
  connect(addSpineButton,&QPushButton::clicked,this,[this]() { addSpine(this->store,this); });

  const auto info = [](QLabel* first, QLabel* second) {
    auto ret = new QWidget();
    auto col = new QVBoxLayout(ret);
    col->setContentsMargins(14,9,14,9);
    col->setSpacing(1);
    col->addWidget(first);
    if(second!=nullptr)
      col->addWidget(second);
    return ret;
    };

  auto program = section(tr("OpenGothic-Engine"),tr("Das Programm Gothic2Notr, das die Mods startet."));
  auto choose  = new QPushButton(tr("Auswählen …"));
  auto freeze  = new QPushButton(tr("Kopie einfrieren …"));
  own       = new QPushButton(tr("Mitgelieferte verwenden"));
  engine    = pathLabel("");
  engineTip = new MutedLabel();
  freeze->setToolTip(tr("Eine Kopie im Arbeitsordner benutzen, die sich beim Neubauen der Engine nicht ändert"));
  program->addRow(info(engine,engineTip));
  program->addRow(buttonRow({choose,own,freeze}));
  connect(choose,&QPushButton::clicked,this,&FoldersPage::chooseEngine);
  connect(freeze,&QPushButton::clicked,this,&FoldersPage::freezeEngine);
  connect(own,   &QPushButton::clicked,this,[this]() {
    this->store.change([](Config& cfg) { cfg.binary.clear(); });
    });

  auto work   = section(tr("Arbeitsordner"),tr("Hier bekommt jede Mod einen Unterordner für Spielstände, Sicherungen, Gothic.ini und Protokoll."));
  auto change = new QPushButton(tr("Ändern …"));
  auto open   = new QPushButton(tr("Öffnen"));
  auto gaps   = new QPushButton(tr("Fehlliste aller Mods"));
  workdir = pathLabel("");
  work->addRow(info(workdir,nullptr));
  work->addRow(buttonRow({change,open,gaps}));
  connect(change,&QPushButton::clicked,this,&FoldersPage::chooseWorkdir);
  connect(open,  &QPushButton::clicked,this,[this]() { openFolder(this->store.config().workdir); });
  connect(gaps,  &QPushButton::clicked,this,[this]() { GapsDialog(this->store,"",this).exec(); });

  box->addStretch();
  connect(&store,&Store::configChanged,this,&FoldersPage::sync);
  connect(&store,&Store::modsChanged,  this,&FoldersPage::sync);
  sync();
  }

QWidget* FoldersPage::folderRow(const QString& path, const QString& state, bool good, bool game, bool promote, bool listed) {
  auto ret    = new QWidget();
  auto row    = new QHBoxLayout(ret);
  auto text   = new QVBoxLayout();
  auto remove = new QToolButton();
  auto label  = new MutedLabel(state);
  row->setContentsMargins(14,9,12,9);
  text->setSpacing(1);
  text->addWidget(pathLabel(path));
  text->addWidget(label);
  if(!good) {
    auto pal = label->palette();
    pal.setColor(QPalette::WindowText,QColor("#D0453E"));
    label->setPalette(pal);
    }
  row->addLayout(text,1);
  if(promote) {
    auto up = new QToolButton();
    up->setText(tr("Als Grundspiel"));
    up->setToolTip(tr("Die Mods aus Spine mit dieser Installation starten"));
    row->addWidget(up);
    connect(up,&QToolButton::clicked,this,[this,path]() {
      store.change([&](Config& cfg) {
        if(cfg.games.removeAll(path)>0)
          cfg.games.prepend(path);
        });
      });
    }
  remove->setVisible(listed);
  remove->setText(tr("Entfernen"));
  remove->setToolTip(tr("Aus der Liste nehmen, die Dateien bleiben"));
  row->addWidget(remove);
  connect(remove,&QToolButton::clicked,this,[this,game,path]() {
    store.change([&](Config& cfg) { (game ? cfg.games : cfg.spine).removeAll(path); });
    });
  return ret;
  }

void FoldersPage::sync() {
  const auto& cfg = store.config();
  games->clear();
  spine->clear();

  const auto count = [&](auto match) { return int(std::count_if(store.mods().begin(),store.mods().end(),match)); };
  bool       base  = false;
  for(auto& path:cfg.games) {
    QString    state;
    const bool good = Mods::isGame(path);
    if(!QFileInfo(path).isDir())
      state = tr("Der Ordner ist nicht da. Ist der Datenträger eingehängt?");
    else if(!good)
      state = tr("Keine Gothic-Installation, der Unterordner „Data“ fehlt.");
    else if(Mods::isPackedArcholos(path))
      state = tr("Archolos – Mod of the Decade, eigenständig");
    else if(!Mods::isBaseGame(path))
      state = tr("Archolos, eigenständig");
    else if(!base)
      state = tr("Grundspiel für die Mods aus Spine");
    else
      state = tr("Weitere Installation");
    games->addRow(folderRow(path,state,good,true,base && Mods::isBaseGame(path)));
    base |= Mods::isBaseGame(path);
    }
  const auto packed = Mods::packedArcholos();
  for(auto& i:packed)
    if(!cfg.games.contains(i))
      games->addRow(folderRow(i,tr("Archolos – Mod of the Decade, von selbst gefunden"),true,true,false,false));
  for(auto& path:cfg.spine) {
    const bool  there = QFileInfo(path).isDir();
    const int   mods  = count([&](const Mod& m) { return m.overlay.startsWith(QDir::cleanPath(path)+"/"); });
    QString     state;
    if(mods==1)
      state = tr("Eine Mod gefunden");
    else if(mods>1)
      state = tr("%1 Mods gefunden").arg(mods);
    else if(!there)
      state = tr("Der Ordner ist nicht da. Ist der Datenträger eingehängt?");
    else if(!base)
      state = tr("Erst eine Installation von Gothic II hinzufügen, darauf bauen die Mods auf.");
    else
      state = tr("Keine Mods gefunden. Sind sie in Spine installiert?");
    spine->addRow(folderRow(path,state,mods>0,false,false));
    }
  const auto empty = [](const QString& text) {
    auto ret = new MutedLabel(text);
    ret->setContentsMargins(14,11,14,11);
    return ret;
    };
  if(cfg.games.isEmpty() && packed.isEmpty())
    games->addRow(empty(tr("Noch keine Installation eingetragen.")));
  if(cfg.spine.isEmpty())
    spine->addRow(empty(tr("Keiner eingetragen. Nur nötig für Mods, die mit Spine installiert wurden.")));

  const auto path = cfg.engine();
  engine->setText(path.isEmpty() ? tr("Keine Engine eingerichtet") : cfg.binary.isEmpty() ? tr("Mitgelieferte Engine") : shortPath(path));
  engine->setToolTip(path);
  const auto version = Starter::engineVersion(path);
  if(path.isEmpty())
    engineTip->setText(tr("Ohne sie startet keine Mod. OpenGothic selbst bauen oder herunterladen und die Datei Gothic2Notr auswählen."));
  else if(!QFileInfo(path).isFile())
    engineTip->setText(tr("Die Datei ist nicht da."));
  else
    engineTip->setText(tr("Stand vom %1").arg(locale().toString(QFileInfo(path).lastModified(),QLocale::ShortFormat))
                       + (version.isEmpty() ? QString() : "  ·  "+version));
  own->setVisible(!cfg.binary.isEmpty() && !Config::ownEngine().isEmpty());
  workdir->setText(shortPath(cfg.workdir));
  workdir->setToolTip(cfg.workdir);
  }

void FoldersPage::addGame(Store& store, QWidget* parent) {
  const auto folder = QFileDialog::getExistingDirectory(parent,tr("Gothic-Installation wählen"),QDir::homePath());
  if(folder.isEmpty())
    return;
  const auto game = Mods::resolveGame(folder);
  if(game.isEmpty()) {
    QMessageBox::warning(parent,tr("Keine Gothic-Installation"),
                         tr("In diesem Ordner liegt keine eindeutige Gothic-Installation:\n%1\n\nGesucht ist der Ordner, der „Data“ und „System“ enthält, "
                            "zum Beispiel „Gothic 2 Gold“.").arg(folder));
    return;
    }
  store.change([&](Config& cfg) {
    if(!cfg.games.contains(game))
      cfg.games += game;
    });
  }

void FoldersPage::addSpine(Store& store, QWidget* parent) {
  const auto folder = QFileDialog::getExistingDirectory(parent,tr("Spine-Ordner „mods“ wählen"),QDir::homePath());
  if(folder.isEmpty())
    return;
  const auto mods = Mods::resolveSpine(folder);
  if(mods.isEmpty()) {
    QMessageBox::warning(parent,tr("Kein Spine-Ordner"),
                         tr("In diesem Ordner liegen keine Mods aus Spine:\n%1\n\nGesucht ist der Ordner „mods“ mit Unterordnern, die Nummern als Namen haben.").arg(folder));
    return;
    }
  store.change([&](Config& cfg) {
    if(!cfg.spine.contains(mods))
      cfg.spine += mods;
    });
  }

void FoldersPage::search(Store& store, QWidget* parent) {
  QApplication::setOverrideCursor(Qt::WaitCursor);
  auto found = Mods::search();
  QApplication::restoreOverrideCursor();
  found.games.removeIf([&](const QString& i) { return store.config().games.contains(i) || Mods::isPackedArcholos(i); });
  found.spine.removeIf([&](const QString& i) { return store.config().spine.contains(i); });
  if(found.games.isEmpty() && found.spine.isEmpty()) {
    QMessageBox::information(parent,tr("Automatisch suchen"),
                             tr("In den üblichen Ordnern (~/Games, Wine, Steam, Lutris, Bottles) liegt nichts Neues. Andere Ordner lassen sich von Hand hinzufügen."));
    return;
    }
  SearchDialog(store,found,parent).exec();
  }

void FoldersPage::chooseEngine() {
  const auto file = QFileDialog::getOpenFileName(this,tr("OpenGothic-Engine wählen"),QFileInfo(store.config().engine()).path());
  if(file.isEmpty())
    return;
  if(!QFileInfo(file).isExecutable()) {
    QMessageBox::warning(this,tr("Keine Engine"),tr("Diese Datei ist kein ausführbares Programm:\n%1").arg(file));
    return;
    }
  store.change([&](Config& cfg) { cfg.binary = file; });
  }

void FoldersPage::chooseWorkdir() {
  const auto folder = QFileDialog::getExistingDirectory(this,tr("Arbeitsordner wählen"),store.config().workdir);
  if(folder.isEmpty() || folder==store.config().workdir)
    return;
  const auto text = tr("Künftig diesen Arbeitsordner verwenden?\n%1\n\nVorhandene Spielstände bleiben im alten Ordner und sind im Spiel erst wieder zu sehen, "
                       "wenn sie von Hand verschoben werden.").arg(folder);
  if(QMessageBox::question(this,tr("Arbeitsordner wechseln"),text)==QMessageBox::Yes)
    store.change([&](Config& cfg) { cfg.workdir = folder; });
  }

void FoldersPage::freezeEngine() {
  auto source = Config::ownEngine();
  if(source.isEmpty())
    source = QFileDialog::getOpenFileName(this,tr("Engine zum Einfrieren wählen"));
  if(source.isEmpty())
    return;
  const auto text = tr("Diese Engine in den Arbeitsordner kopieren und ab jetzt die Kopie benutzen?\n%1\n\nSpätere Builds ändern sie nicht. "
                       "Die bisherige Kopie bleibt als „Gothic2Notr.previous“ erhalten.").arg(source);
  if(QMessageBox::question(this,tr("Kopie einfrieren"),text)==QMessageBox::Yes)
    store.freeze(source);
  }
