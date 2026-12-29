#include "modspage.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QJsonArray>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QInputDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "dialogs.h"
#include "folderspage.h"
#include "src/gfxpack.h"
#include "store.h"
#include "widgets.h"

namespace {

enum Role {
  Key = Qt::UserRole,
  Subtitle,
  Icon,
  Running,
  };

// Icon, title and a second line
class ModDelegate : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override {
      return {200,std::max(56,option.fontMetrics.height()*2+18)};
      }

    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
      auto opt = option;
      initStyleOption(&opt,index);
      const auto style = opt.widget->style();
      style->drawPrimitive(QStyle::PE_PanelItemViewItem,&opt,p,opt.widget);

      const bool on    = opt.state & QStyle::State_Selected;
      const auto group = opt.state & QStyle::State_Active ? QPalette::Active : QPalette::Inactive;
      auto       color = opt.palette.color(group,on ? QPalette::HighlightedText : QPalette::Text);
      const auto area  = opt.rect.adjusted(10,0,-10,0);
      const int  size  = 38;
      p->drawPixmap(area.left(),area.center().y()-size/2,modIcon(index.data(Icon).toString(),opt.text,size,opt.widget->devicePixelRatioF()));

      const int  line = opt.fontMetrics.height();
      QRect      row(area.left()+size+12,area.center().y()-line-1,area.width()-size-12,line);
      auto       bold = opt.font;
      bold.setBold(true);
      p->save();
      p->setPen(color);
      p->setFont(bold);
      p->drawText(row,Qt::AlignLeft | Qt::AlignVCenter,QFontMetrics(bold).elidedText(opt.text,Qt::ElideRight,row.width()));
      row.translate(0,line+3);
      color.setAlphaF(0.7f);
      p->setPen(color);
      p->setFont(opt.font);
      const auto sub = index.data(Running).toBool() ? QObject::tr("läuft gerade") : index.data(Subtitle).toString();
      p->drawText(row,Qt::AlignLeft | Qt::AlignVCenter,opt.fontMetrics.elidedText(sub,Qt::ElideRight,row.width()));
      p->restore();
      }
  };
}

ModsPage::ModsPage(Store& store)
  :store(store) {
  auto box = new QVBoxLayout(this);
  box->setContentsMargins(0,0,0,0);
  box->setSpacing(0);

  banner = new QWidget();
  auto warn = new QHBoxLayout(banner);
  auto fix  = new QPushButton(tr("Engine auswählen"));
  banner->setAutoFillBackground(true);
  auto pal = QPalette();
  pal.setColor(QPalette::Window,    QColor("#F3D9A4"));
  pal.setColor(QPalette::WindowText,QColor("#3A2A08"));
  banner->setPalette(pal);
  warn->setContentsMargins(16,8,12,8);
  warn->addWidget(new QLabel(tr("Es ist keine OpenGothic-Engine da, damit startet keine Mod.")),1);
  warn->addWidget(fix);
  box->addWidget(banner);
  connect(fix,&QPushButton::clicked,this,&ModsPage::showFolders);

  stack = new QStackedWidget();
  box->addWidget(stack);
  stack->addWidget(makeEmpty());

  auto library = new QWidget();
  auto columns = new QHBoxLayout(library);
  auto left    = new QVBoxLayout();
  filter = new QLineEdit();
  list   = new QListWidget();
  filter->setPlaceholderText(tr("Suchen …"));
  filter->setClearButtonEnabled(true);
  list->setItemDelegate(new ModDelegate(list));
  list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list->setMinimumWidth(270);
  left->addWidget(filter);
  left->addWidget(list);
  columns->setContentsMargins(16,16,0,16);
  columns->setSpacing(0);
  columns->addLayout(left,2);
  columns->addWidget(details = makeDetails(),3);
  stack->addWidget(library);

  connect(filter,&QLineEdit::textChanged,this,[this](const QString& text) {
    for(int i=0; i<list->count(); ++i)
      list->item(i)->setHidden(!list->item(i)->toolTip().contains(text,Qt::CaseInsensitive));
    });
  connect(list,&QListWidget::currentItemChanged,this,&ModsPage::showMod);
  // not itemActivated: desktops with single click activation, as KDE's default, would start a game by selecting it
  connect(list,&QListWidget::itemDoubleClicked, this,&ModsPage::play);
  for(auto key:{Qt::Key_Return,Qt::Key_Enter})
    connect(new QShortcut(key,list,nullptr,nullptr,Qt::WidgetShortcut),&QShortcut::activated,this,&ModsPage::play);
  connect(&store,&Store::modsChanged,   this,&ModsPage::fill);
  connect(&store,&Store::configChanged, this,&ModsPage::sync);
  connect(&store,&Store::runningChanged,this,&ModsPage::sync);
  connect(new QShortcut(QKeySequence::Find,this),&QShortcut::activated,filter,[this]() { filter->setFocus(); });
  fill();
  }

QWidget* ModsPage::makeEmpty() {
  auto ret    = new QWidget();
  auto box    = new QVBoxLayout(ret);
  auto logo   = new QLabel();
  auto head   = headline(tr("Willkommen beim Modstarter"),1.7);
  auto help   = new MutedLabel(tr("Der Modstarter braucht eine installierte Kopie von Gothic II – Die Nacht des Raben oder Archolos. "
                                  "Mods, die mit Spine installiert wurden, erscheinen dann von selbst in der Bibliothek."));
  auto find   = new QPushButton(tr("Automatisch suchen …"));
  auto game   = new QPushButton(tr("Gothic-Ordner wählen …"));
  auto spine  = new QPushButton(tr("Spine-Ordner wählen …"));
  logo->setPixmap(QPixmap(":/modstarter.png").scaled(112,112,Qt::KeepAspectRatio,Qt::SmoothTransformation));
  help->setAlignment(Qt::AlignCenter);
  help->setFixedSize(480,help->heightForWidth(480));
  find->setDefault(true);
  box->addStretch(2);
  box->addWidget(logo,0,Qt::AlignCenter);
  box->addSpacing(8);
  box->addWidget(head,0,Qt::AlignCenter);
  box->addWidget(help,0,Qt::AlignCenter);
  box->addSpacing(16);
  for(auto i:{find,game,spine}) {
    i->setFixedWidth(260);
    i->setMinimumHeight(34);
    box->addWidget(i,0,Qt::AlignCenter);
    }
  box->addStretch(3);
  connect(find, &QPushButton::clicked,this,[this]() { FoldersPage::search  (store,this); });
  connect(game, &QPushButton::clicked,this,[this]() { FoldersPage::addGame (store,this); });
  connect(spine,&QPushButton::clicked,this,[this]() { FoldersPage::addSpine(store,this); });
  return ret;
  }

QWidget* ModsPage::makeDetails() {
  auto area = new QScrollArea();
  auto body = new QWidget();
  auto box  = new QVBoxLayout(body);
  auto head = new QHBoxLayout();
  auto name = new QVBoxLayout();
  area->setWidgetResizable(true);
  area->setFrameShape(QFrame::NoFrame);
  area->setWidget(body);
  box->setContentsMargins(24,4,24,4);
  box->setSpacing(10);

  icon  = new QLabel();
  title = headline("",1.6);
  facts = new MutedLabel();
  title->setWordWrap(true);
  facts->setOpenExternalLinks(true);
  name->setSpacing(2);
  name->addWidget(title);
  name->addWidget(facts);
  head->setSpacing(16);
  head->addWidget(icon,0,Qt::AlignTop);
  head->addLayout(name,1);
  head->setAlignment(name,Qt::AlignVCenter);
  box->addLayout(head);

  start   = new QPushButton();
  history = new MutedLabel();
  auto font = start->font();
  font.setPointSizeF(font.pointSizeF()*1.2);
  font.setBold(true);
  start->setObjectName("start");
  start->setFont(font);
  start->setMinimumSize(180,44);
  start->setIconSize({22,22});
  start->setDefault(true);
  auto go = new QHBoxLayout();
  go->setSpacing(16);
  go->addWidget(start);
  go->addWidget(history,1);
  box->addSpacing(4);
  box->addLayout(go);
  box->addSpacing(8);
  connect(start,&QPushButton::clicked,this,&ModsPage::play);

  auto options = new Card();
  auto form    = new QWidget();
  auto rows    = new QFormLayout(form);
  auto checks  = new QVBoxLayout();
  light    = new QComboBox();
  lastSave = new QCheckBox(tr("Letzten Spielstand laden"));
  window   = new QCheckBox(tr("Im Fenster"));
  devmode  = new QCheckBox(tr("Marvin-Modus (Konsole)"));
  // the probe grid is the method that is kept up; another one a mod already has is added for it in showMod
  light->addItem(tr("Standard, wie GI im Grafikmenü"),-1);
  light->addItem(tr("Aus"),0);
  light->addItem(tr("Sondengitter"),3);
  light->setToolTip(tr("Raytracing für das indirekte Licht, braucht eine passende Grafikkarte"));
  rows->setContentsMargins(14,12,14,12);
  rows->setHorizontalSpacing(20);
  rows->setVerticalSpacing(10);
  rows->addRow(tr("Indirektes Licht:"),light);
  checks->addWidget(lastSave);
  checks->addWidget(window);
  checks->addWidget(devmode);
  rows->addRow(tr("Beim Start:"),checks);
  auto world = new QHBoxLayout();
  editor = new QPushButton(tr("Welt bearbeiten …"));
  edits  = new QCheckBox(tr("Mit den Bearbeitungen spielen"));
  editor->setToolTip(tr("Öffnet eine Welt dieser Mod im Welteditor: Objekte, Wegpunkte, Gelände und ferne Lande. Gespeichert wird in den Arbeitsordner, nie in das Spiel oder die Mod."));
  edits ->setToolTip(tr("Aus: Das Spiel startet so, wie die Mod es mitbringt. Die Bearbeitungen bleiben erhalten."));
  world->addWidget(editor);
  world->addWidget(edits,1);
  rows->addRow(tr("Welteditor:"),world);
  connect(editor,&QPushButton::clicked,this,&ModsPage::editLevel);
  connect(edits,&QCheckBox::clicked,this,[this](bool on) {
    if(auto mod = current())
      this->store.change([&](Config& cfg) { cfg.setEdits(mod->key,on); });
    });
  options->addRow(form);
  box->addWidget(headline(tr("Nur für diese Mod"),1.0));
  box->addWidget(options);
  connect(light,&QComboBox::activated,this,[this](int index) {
    if(auto mod = current())
      this->store.change([&](Config& cfg) { cfg.setLight(mod->key,light->itemData(index).toInt()); });
    });
  const auto remember = [this](QCheckBox* check, const QString& name) {
    connect(check,&QCheckBox::clicked,this,[this,name](bool on) {
      if(auto mod = current())
        store.local().setValue(mod->key+"/"+name,on);
      });
    };
  remember(lastSave,"lastSave");
  remember(window,  "window");
  remember(devmode, "devmode");

  auto tools  = new QHBoxLayout();
  auto button = [&](const QString& text, auto action) {
    auto b = new QPushButton(text);
    tools->addWidget(b);
    connect(b,&QPushButton::clicked,this,[this,action]() {
      if(auto mod = current())
        action(*mod);
      });
    };
  button(tr("Spielstände …"), [this](const Mod& mod) { SavesDialog(store,Mod(mod),this).exec(); sync(); });
  button(tr("Arbeitsordner"), [this](const Mod& mod) { openFolder(Starter::workFolder(store.config(),mod)); });
  button(tr("Protokoll …"),   [this](const Mod& mod) { LogDialog(store,Mod(mod),this).exec(); });
  button(tr("Fehlliste …"),   [this](const Mod& mod) { GapsDialog(store,mod.key,this).exec(); });
  tools->addStretch();
  box->addLayout(tools);

  graphics    = new QWidget();
  graphicsBox = new QVBoxLayout(graphics);
  graphicsBox->setContentsMargins(0,8,0,0);
  box->addWidget(graphics);

  text = new QLabel();
  text->setWordWrap(true);
  text->setTextFormat(Qt::PlainText);
  text->setTextInteractionFlags(Qt::TextSelectableByMouse);
  text->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  box->addSpacing(8);
  box->addWidget(text);
  box->addStretch(1);
  return area;
  }

static QString source(const Mod& mod) {
  if(mod.local)
    return QObject::tr("Eigene Mod");
  if(!mod.overlay.isEmpty())
    return QObject::tr("Spine %1").arg(QFileInfo(mod.overlay).fileName());
  return QObject::tr("Installation");
  }

void ModsPage::fill() {
  auto key = store.local().value("window/mod").toString();
  if(auto mod = list->currentItem())
    key = mod->data(Key).toString();
  const QSignalBlocker block(list);
  list->clear();
  for(auto& i:store.mods()) {
    // the end is what tells the two releases of Archolos apart
    auto item = new QListWidgetItem(QString(i.title).remove("The Chronicles of Myrtana: "),list);
    item->setData(Key,     i.key);
    item->setData(Subtitle,i.version.isEmpty() ? source(i) : i.version+"  ·  "+source(i));
    item->setData(Icon,    i.icon);
    item->setToolTip(i.title);
    }
  if(list->count()>0)
    list->setCurrentRow(0);
  select(key);
  stack->setCurrentIndex(list->count()>0 ? 1 : 0);
  emit filter->textChanged(filter->text());
  showMod();
  }

void ModsPage::select(const QString& key) {
  for(int i=0; i<list->count(); ++i)
    if(list->item(i)->data(Key)==key)
      list->setCurrentRow(i);
  }

const Mod* ModsPage::current() const {
  if(auto item = list->currentItem())
    for(auto& i:store.mods())
      if(i.key==item->data(Key).toString())
        return &i;
  return nullptr;
  }

void ModsPage::showMod() {
  const auto mod = current();
  details->setVisible(mod!=nullptr);
  if(mod!=nullptr) {
    store.local().setValue("window/mod",mod->key);
    QStringList about;
    if(!mod->version.isEmpty())
      about += tr("Version %1").arg(mod->version.toHtmlEscaped());
    if(!mod->authors.isEmpty())
      about += tr("von %1").arg(mod->authors.toHtmlEscaped());
    about += source(*mod);
    if(mod->webpage.startsWith("http"))
      about += QString("<a href=\"%1\">%2</a>").arg(mod->webpage.toHtmlEscaped(),tr("Webseite"));
    icon ->setPixmap(modIcon(mod->icon,mod->title,72,devicePixelRatioF()));
    title->setText(mod->title);
    facts->setText(about.join("  ·  "));
    if(!mod->forced.isEmpty()) {
      QStringList held;
      for(auto i=mod->forced.begin(); i!=mod->forced.end(); ++i)
        held += (i.key()+"="+i.value()).toHtmlEscaped();
      facts->setText(facts->text()+"<br>"+tr("Von der Mod festgelegt: %1").arg(held.join(", ")));
      }
    text ->setText(Mods::description(*mod));
    showGraphics();
    }
  sync();
  }

void ModsPage::showGraphics() {
  const auto mod = current();
  while(auto item = graphicsBox->takeAt(0)) {
    // not at once: the box that was just ticked may be among them
    if(auto w = item->widget()) {
      w->hide();
      w->deleteLater();
      }
    delete item;
    }
  if(mod==nullptr)
    return;
  const auto offers = GfxPack::offers(*mod,store.mods());
  graphics->setVisible(!offers.isEmpty());
  if(offers.isEmpty())
    return;

  const auto key    = mod->key;
  const auto cats   = GfxPack::categories();
  const auto choice = store.config().graphics(key);
  const bool over   = choice["override"].toBool();
  const QStringList names = {tr("Bäume und Pflanzen: %1 Modelle"), tr("Alle Modelle: %1"), tr("Alle Texturen: %1")};

  graphicsBox->addWidget(headline(tr("Grafik aus anderen Mods"),1.0));
  auto card = new Card();
  auto body = new QWidget();
  auto rows = new QVBoxLayout(body);
  rows->setContentsMargins(14,12,14,12);
  for(auto& offer:offers) {
    auto title = new QLabel(offer.mod.title);
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    auto font = title->font();
    font.setBold(true);
    title->setFont(font);
    rows->addWidget(title);
    const auto chosen = choice["from"].toObject()[offer.mod.key].toArray();
    const auto source = offer.mod.key;
    for(int i=0; i<cats.size(); ++i) {
      if(offer.full[i]==0)
        continue;
      auto note = names[i].arg(over ? offer.full[i] : offer.free[i]);
      if(!over && offer.free[i]<offer.full[i])
        note += " "+tr("(%1 weitere hat diese Mod selbst)").arg(offer.full[i]-offer.free[i]);
      auto check = new QCheckBox(note);
      check->setObjectName("gfx:"+source+":"+cats[i]);
      check->setChecked(chosen.contains(cats[i]));
      rows->addWidget(check);
      const auto category = cats[i];
      connect(check,&QCheckBox::clicked,this,[this,key,source,category](bool on) {
        store.change([&](Config& cfg) {
          const auto before = cfg.graphics(key)["from"].toObject()[source].toArray();
          QStringList wanted;
          for(auto& c:GfxPack::categories())
            if(c==category ? on : before.contains(c))
              wanted += c;
          cfg.chooseGraphics(key,source,wanted);
          });
        });
      }
    }
  auto replace = new QCheckBox(tr("Auch ersetzen, was diese Mod selbst mitbringt"));
  replace->setObjectName("gfx:override");
  replace->setChecked(over);
  rows->addSpacing(6);
  rows->addWidget(replace);
  connect(replace,&QCheckBox::clicked,this,[this,key](bool on) {
    store.change([&](Config& cfg) { cfg.overrideGraphics(key,on); });
    showGraphics();
    });
  card->addRow(body);
  graphicsBox->addWidget(card);
  }

void ModsPage::sync() {
  banner->setVisible(!QFileInfo(store.config().engine()).isFile());
  for(int i=0; i<list->count(); ++i)
    list->item(i)->setData(Running,store.isRunning(list->item(i)->data(Key).toString()));

  const auto mod = current();
  if(mod==nullptr)
    return;
  const bool running = store.isRunning(mod->key);
  const auto work    = Starter::workFolder(store.config(),*mod);
  const auto saves   = Starter::saves(work);
  const QFileInfo log(work+"/console.log");
  auto       count   = saves.size()==1 ? tr("ein Spielstand") : tr("%1 Spielstände").arg(saves.size());
  start->setEnabled(!running);
  start->setIcon(lineIcon("start"));
  start->setText(running ? tr("Läuft …") : tr("Starten"));
  history->setText(log.exists() ? tr("Zuletzt gespielt: %1\n%2").arg(locale().toString(log.lastModified(),QLocale::ShortFormat),count)
                                : tr("Noch nicht gespielt"));
  const int method = store.config().light(mod->key);
  while(light->count()>3)
    light->removeItem(light->count()-1);
  if(light->findData(method)<0)
    light->addItem(tr("Verfahren %1 (nur noch hier gesetzt)").arg(method),method);
  light   ->setCurrentIndex(light->findData(method));
  lastSave->setChecked(store.local().value(mod->key+"/lastSave").toBool());
  window  ->setChecked(store.local().value(mod->key+"/window").toBool());
  devmode ->setChecked(store.local().value(mod->key+"/devmode").toBool());
  // the switch counts once something was saved with the editor
  const bool edited = Starter::hasEdits(store.config(),*mod);
  edits ->setEnabled(edited);
  edits ->setChecked(edited && store.config().edits(mod->key));
  editor->setEnabled(!store.isRunning());
  }

void ModsPage::editLevel() {
  auto mod = current();
  if(mod==nullptr)
    return;
  const auto first = tr("Startwelt der Mod");
  QStringList names = {first};
  names += Starter::levels(store.config(),*mod);
  bool       ok   = false;
  const auto name = QInputDialog::getItem(this,tr("Welt bearbeiten"),tr("Welche Welt von „%1“ soll der Welteditor öffnen?").arg(mod->title),
                                          names,0,true,&ok).trimmed();
  if(!ok || name.isEmpty())
    return;
  store.edit(Mod(*mod),name==first ? QString() : name);
  }

void ModsPage::play() {
  if(auto mod = current())
    store.start(Mod(*mod));
  }
