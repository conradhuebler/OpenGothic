#include "mainwindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>

#include "dialogs.h"
#include "folderspage.h"
#include "gothicpage.h"
#include "modspage.h"
#include "settingspage.h"
#include "widgets.h"

enum Role {
  Page = Qt::UserRole,
  IconName,
  };

MainWindow::MainWindow() {
  setWindowTitle(tr("OpenGothic Modstarter"));
  auto body = new QWidget();
  auto row  = new QHBoxLayout(body);
  side  = new QListWidget();
  stack = new QStackedWidget();
  row->setContentsMargins(0,0,0,0);
  row->setSpacing(0);
  row->addWidget(side);
  row->addWidget(stack,1);
  setCentralWidget(body);

  side->setFrameShape(QFrame::NoFrame);
  side->setIconSize({22,22});
  side->setSpacing(2);
  side->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  side->setFixedWidth(std::max(200,side->fontMetrics().horizontalAdvance(tr("Wasser & Wetter"))+80));

  auto mods    = new ModsPage(store);
  auto folders = new FoldersPage(store);
  addPage("library",tr("Bibliothek"),mods);
  auto head = new QListWidgetItem(tr("Einstellungen"),side);
  auto font = side->font();
  font.setBold(true);
  head->setFont(font);
  head->setFlags(Qt::NoItemFlags);
  head->setSizeHint({0,44});
  head->setTextAlignment(Qt::AlignLeft | Qt::AlignBottom);
  for(auto& i:Options::pages()) {
    auto page = new SettingsPage(store,i);
    addPage(i.icon,Options::text(i.title),page);
    connect(page,&SettingsPage::showMods,this,[this]() { showPage(0); });
    }
  addPage("original","Gothic",new GothicPage(store));
  addPage("folder",tr("Ordner & Engine"),folders);
  updateIcons();

  connect(side,&QListWidget::currentItemChanged,this,[this](QListWidgetItem* item) {
    if(item!=nullptr)
      stack->setCurrentIndex(item->data(Page).toInt());
    });
  connect(mods,&ModsPage::showFolders,this,[this]() { showPage(pages()-1); });
  connect(&store,&Store::failed,this,[this](const QString& title, const QString& text) { QMessageBox::critical(this,title,text); });
  connect(&store,&Store::notice,this,[this](const QString& text) { statusBar()->showMessage(text,8000); });
  connect(&store,&Store::crashed,this,&MainWindow::crashed);
  connect(&store,&Store::runningChanged,this,[this]() {
    if(!store.isRunning() && isHidden())
      QApplication::quit();
    });
  connect(qApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState state) {
    if(state==Qt::ApplicationActive)
      store.sync();
    });

  resize(1080,720);
  restoreGeometry(store.local().value("window/geometry").toByteArray());
  showPage(0);
  }

void MainWindow::addPage(const QString& icon, const QString& title, QWidget* page) {
  auto item = new QListWidgetItem(title,side);
  item->setData(Page,stack->addWidget(page));
  item->setData(IconName,icon);
  item->setSizeHint({0,38});
  }

int MainWindow::pages() const {
  return stack->count();
  }

void MainWindow::showPage(int index) {
  for(int i=0; i<side->count(); ++i)
    if(side->item(i)->data(Page).isValid() && side->item(i)->data(Page).toInt()==index)
      side->setCurrentRow(i);
  }

void MainWindow::updateIcons() {
  for(int i=0; i<side->count(); ++i)
    if(const auto name = side->item(i)->data(IconName).toString(); !name.isEmpty())
      side->item(i)->setIcon(lineIcon(name));
  }

void MainWindow::changeEvent(QEvent* event) {
  if(event->type()==QEvent::PaletteChange)
    updateIcons();
  QMainWindow::changeEvent(event);
  }

void MainWindow::closeEvent(QCloseEvent* event) {
  store.local().setValue("window/geometry",saveGeometry());
  if(store.isRunning()) {
    // An engine from the AppImage is gone with the process that mounted it, so stay until the game ends
    event->ignore();
    hide();
    return;
    }
  event->accept();
  }

void MainWindow::crashed(const Mod& mod, const QString& reason) {
  show();
  QByteArray data;
  QFile      log(Starter::workFolder(store.config(),mod)+"/console.log");
  if(log.open(QIODevice::ReadOnly)) {
    log.seek(std::max<qint64>(0,log.size()-4096));
    data = log.readAll();
    }
  const auto lines = QString::fromUtf8(data).split('\n',Qt::SkipEmptyParts);
  QMessageBox box(QMessageBox::Warning,mod.title,reason,QMessageBox::Close,this);
  if(!lines.isEmpty())
    box.setInformativeText(tr("Die letzten Zeilen im Protokoll:")+"\n\n"+lines.mid(std::max<qsizetype>(0,lines.size()-4)).join('\n'));
  auto show = box.addButton(tr("Protokoll anzeigen"),QMessageBox::ActionRole);
  box.exec();
  if(box.clickedButton()==show)
    LogDialog(store,mod,this).exec();
  }
