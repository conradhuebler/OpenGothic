#include "dialogs.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTabWidget>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "src/files.h"
#include "store.h"
#include "widgets.h"

void openFolder(const QString& path) {
  QDir().mkpath(path);
  QDesktopServices::openUrl(QUrl::fromLocalFile(path));
  }

static QTreeWidget* table(const QStringList& header) {
  auto ret = new QTreeWidget();
  ret->setHeaderLabels(header);
  ret->setRootIsDecorated(false);
  ret->setAlternatingRowColors(true);
  ret->setUniformRowHeights(true);
  return ret;
  }

static void fill(QTreeWidget& view, const QVector<Starter::Save>& saves) {
  const auto locale = view.locale();
  for(auto& i:saves) {
    auto item = new QTreeWidgetItem({Starter::saveTitle(i.name),locale.toString(i.time,QLocale::ShortFormat),locale.formattedDataSize(i.size,1)});
    item->setToolTip(0,i.path);
    item->setTextAlignment(2,Qt::AlignRight | Qt::AlignVCenter);
    view.addTopLevelItem(item);
    }
  view.header()->setSectionResizeMode(0,QHeaderView::Stretch);
  view.header()->setStretchLastSection(false);
  view.resizeColumnToContents(1);
  view.resizeColumnToContents(2);
  }

SavesDialog::SavesDialog(Store& store, const Mod& mod, QWidget* parent)
  :QDialog(parent) {
  const auto    work    = Starter::workFolder(store.config(),mod);
  const auto    saves   = Starter::saves(work);
  const auto    backups = Starter::backups(work);
  auto          box     = new QVBoxLayout(this);
  auto          now     = table({tr("Spielstand"),tr("Gespeichert"),tr("Größe")});
  auto          old     = table({tr("Sicherung von"),tr("Gespeichert"),tr("Größe")});
  auto          buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto          restore = buttons->addButton(tr("Sicherung zurückholen …"),QDialogButtonBox::ActionRole);
  auto          open    = buttons->addButton(tr("Ordner öffnen"),QDialogButtonBox::ActionRole);

  setWindowTitle(tr("Spielstände: %1").arg(mod.title));
  resize(620,600);
  fill(*now,saves);
  fill(*old,backups);
  box->addWidget(headline(tr("Im Spiel"),1.0));
  box->addWidget(now,2);
  box->addWidget(headline(tr("Sicherungen"),1.0));
  box->addWidget(new MutedLabel(tr("Vor jedem Start werden neue Spielstände kopiert, die letzten 30 bleiben erhalten.")));
  box->addWidget(old,3);
  box->addWidget(buttons);

  restore->setEnabled(false);
  connect(old,&QTreeWidget::currentItemChanged,restore,[restore](QTreeWidgetItem* i) { restore->setEnabled(i!=nullptr); });
  connect(open,&QPushButton::clicked,this,[work]() { openFolder(work); });
  connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
  connect(restore,&QPushButton::clicked,this,[this,&store,mod,work,backups,old]() {
    if(store.isRunning(mod.key)) {
      QMessageBox::information(this,windowTitle(),tr("Die Mod läuft gerade. Erst das Spiel beenden, dann die Sicherung zurückholen."));
      return;
      }
    const auto backup = backups.value(old->indexOfTopLevelItem(old->currentItem()));
    const auto text   = tr("„%1“ durch die Sicherung vom %2 ersetzen?\n\nDer jetzige Stand wird vorher ebenfalls gesichert.")
                        .arg(Starter::saveTitle(backup.name),locale().toString(backup.time,QLocale::ShortFormat));
    if(QMessageBox::question(this,windowTitle(),text)!=QMessageBox::Yes)
      return;
    if(!Starter::restoreBackup(work,backup)) {
      QMessageBox::critical(this,windowTitle(),tr("Die Sicherung ließ sich nicht zurückholen. Es wurde nichts ersetzt."));
      return;
      }
    emit store.notice(tr("Sicherung zurückgeholt: %1").arg(Starter::saveTitle(backup.name)));
    accept();
    });
  }

GapsDialog::GapsDialog(Store& store, const QString& key, QWidget* parent)
  :QDialog(parent) {
  const auto report  = Starter::gaps(store.config(),key);
  auto       box     = new QVBoxLayout(this);
  auto       view    = table({tr("Was fehlte"),tr("Anzahl"),tr("Wo")});
  auto       buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto       copy    = buttons->addButton(tr("Als Text kopieren"),QDialogButtonBox::ActionRole);

  setWindowTitle(tr("Fehlliste"));
  resize(900,560);
  box->addWidget(new MutedLabel(tr("Was die Mods beim Spielen von der Engine wollten und nicht bekamen. Nützlich, um Fehler zu melden.")));
  view->setRootIsDecorated(true);
  view->setColumnWidth(0,520);
  for(auto& mod:report) {
    auto title = mod.mod;
    for(auto& i:store.mods())
      if(i.key==mod.mod)
        title = i.title;
    auto top = new QTreeWidgetItem(view,{title});
    for(auto& kind:mod.kinds) {
      auto group = new QTreeWidgetItem(top,{kind.kind,tr("%1 verschiedene").arg(kind.gaps.size())});
      for(auto& i:kind.gaps) {
        auto item = new QTreeWidgetItem(group,{i.what,QString::number(i.count),i.where});
        item->setToolTip(0,i.what);
        }
      }
    }
  view->expandToDepth(report.size()==1 ? 1 : 0);
  box->addWidget(view);
  if(report.isEmpty()) {
    view->hide();
    box->addWidget(new QLabel(tr("Noch nichts aufgezeichnet: erst eine Mod spielen.")),1,Qt::AlignCenter);
    }
  copy->setEnabled(!report.isEmpty());
  box->addWidget(buttons);
  connect(copy,&QPushButton::clicked,this,[report]() { QApplication::clipboard()->setText(Starter::gapText(report)); });
  connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
  }

LogDialog::LogDialog(Store& store, const Mod& mod, QWidget* parent)
  :QDialog(parent) {
  const auto work    = Starter::workFolder(store.config(),mod);
  auto       box     = new QVBoxLayout(this);
  auto       tabs    = new QTabWidget();
  auto       buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto       open    = buttons->addButton(tr("Ordner öffnen"),QDialogButtonBox::ActionRole);

  setWindowTitle(tr("Protokoll: %1").arg(mod.title));
  resize(900,600);
  for(auto name:{"console.log","crash.log"}) {
    QFile file(work+"/"+name);
    if(!file.open(QIODevice::ReadOnly))
      continue;
    // the end is what matters, logs may get long
    const qint64 most = 512*1024;
    file.seek(std::max<qint64>(0,file.size()-most));
    auto text = new QPlainTextEdit(QString::fromUtf8(file.readAll()));
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    tabs->addTab(text,QString("%1 (%2)").arg(name,locale().toString(QFileInfo(file).lastModified(),QLocale::ShortFormat)));
    text->moveCursor(QTextCursor::End);
    text->horizontalScrollBar()->setValue(0);
    }
  if(tabs->count()>0)
    box->addWidget(tabs); else
    box->addWidget(new QLabel(tr("Diese Mod wurde noch nicht gestartet, es gibt kein Protokoll.")),1,Qt::AlignCenter);
  box->addWidget(buttons);
  connect(open,&QPushButton::clicked,this,[work]() { openFolder(work); });
  connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
  }

SearchDialog::SearchDialog(Store& store, const Mods::Found& found, QWidget* parent)
  :QDialog(parent) {
  auto        box      = new QVBoxLayout(this);
  auto        view     = new QListWidget();
  auto        buttons  = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bool        base     = false;
  bool        archolos = false;

  setWindowTitle(tr("Gefundene Installationen"));
  resize(760,420);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("Hinzufügen"));
  box->addWidget(new MutedLabel(tr("Was hier angehakt ist, erscheint in der Bibliothek. Es wird nichts kopiert oder verändert.")));
  box->addWidget(view);
  box->addWidget(buttons);

  const auto add = [&](const QString& path, const QString& what, bool on, int kind) {
    auto item = new QListWidgetItem(what+"\n"+QDir::toNativeSeparators(path).replace(QDir::homePath(),"~"),view);
    item->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    item->setData(Qt::UserRole,path);
    item->setData(Qt::UserRole+1,kind);
    item->setToolTip(path);
    };
  for(auto& i:store.config().games)
    if(Mods::isGame(i))
      (Mods::isBaseGame(i) ? base : archolos) = true;
  for(auto& i:found.games) {
    if(store.config().games.contains(i) || Mods::isPackedArcholos(i))
      continue;
    // One copy of each game is enough; Gothic 1 has no archives of the addon
    const bool isBase = Mods::isBaseGame(i);
    const bool good   = !isBase || !Files::child(i,{"Data","Worlds_Addon.vdf"}).isEmpty();
    bool&      have   = isBase ? base : archolos;
    add(i,QFileInfo(i).fileName(),good && !have,0);
    have |= good;
    }
  for(auto& i:found.spine)
    if(!store.config().spine.contains(i))
      add(i,tr("Mods aus Spine"),true,1);

  connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
  connect(buttons,&QDialogButtonBox::accepted,this,[this,&store,view]() {
    store.change([&](Config& cfg) {
      for(int i=0; i<view->count(); ++i)
        if(view->item(i)->checkState()==Qt::Checked)
          (view->item(i)->data(Qt::UserRole+1).toInt()==0 ? cfg.games : cfg.spine) += view->item(i)->data(Qt::UserRole).toString();
      });
    accept();
    });
  }
