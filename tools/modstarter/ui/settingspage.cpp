#include "settingspage.h"

#include <QColorDialog>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

#include "src/starter.h"
#include "store.h"
#include "widgets.h"

using namespace Options;

static const QStringList WeatherKeys = {"weatherOvercast", "weatherRain", "weatherStorm", "weatherFog", "weatherGale", "weatherApril"};

OptionRow::OptionRow(Store& store, const Option& opt)
  :store(store), opt(opt) {
  auto row  = new QHBoxLayout(this);
  auto text = new QVBoxLayout();
  // options that belong to a switch stand below it, but the one of this is on another page
  const bool below = opt.parent!=nullptr && qstrcmp(opt.key,"waveSwim")!=0;
  row->setContentsMargins(below ? 36 : 14,9,14,9);
  row->setSpacing(20);
  text->setSpacing(1);
  title = new QLabel(Options::text(opt.title));
  note  = new MutedLabel();
  text->addWidget(title);
  text->addWidget(new MutedLabel(Options::text(opt.help)));
  text->addWidget(note);
  auto font = note->font();
  font.setItalic(true);
  note->setFont(font);
  row->addLayout(text,1);
  setToolTip(QString("[%1] %2").arg(Options::section(opt.key),opt.key));
  }

void OptionRow::setControl(QWidget* w) {
  control = w;
  control->setAccessibleName(title->text());
  layout()->addWidget(control);
  static_cast<QHBoxLayout*>(layout())->setAlignment(control,Qt::AlignVCenter | Qt::AlignRight);
  }

QString OptionRow::blocker() const {
  if(opt.parent==nullptr || store.config().patch(opt.parent))
    return "";
  return QObject::tr("Braucht „%1“.").arg(Options::text(Options::find(opt.parent)->title));
  }

void OptionRow::sync() {
  const auto reason = blocker();
  title  ->setEnabled(reason.isEmpty());
  control->setEnabled(reason.isEmpty());

  auto text = reason;
  if(isPatch(opt.key) && store.config().patch(opt.key))
    for(auto& i:patchFiles())
      if(QLatin1String(i.key)==QLatin1String(opt.key) && Starter::patchFolder(store.config(),opt.key).isEmpty())
        text = QObject::tr("Dafür fehlen Dateien: den Patch Nr. %1 in Spine installieren.").arg(i.numbers.join(QObject::tr(" oder ")));
  // the row above says it already
  note->setVisible(!text.isEmpty() && (reason.isEmpty() || qstrcmp(opt.key,"waveSwim")==0));
  note->setText(text);
  }

namespace {

class SwitchRow : public OptionRow {
  public:
    SwitchRow(Store& store, const Option& opt):OptionRow(store,opt) {
      box = new Toggle();
      setControl(box);
      QObject::connect(box,&Toggle::clicked,this,[this](bool on) {
        this->store.change([&](Config& cfg) {
          if(isPatch(this->opt.key))
            cfg.setPatch(this->opt.key,on); else
            cfg.setValue(this->opt.key,on ? 1 : 0);
          });
        });
      }

    void sync() override {
      OptionRow::sync();
      box->setChecked(isPatch(opt.key) ? store.config().patch(opt.key) : store.config().value(opt.key).toInt()!=0);
      }

  protected:
    void mousePressEvent(QMouseEvent*) override {
      if(box->isEnabled())
        box->click();
      }

  private:
    Toggle* box = nullptr;
  };

// The wheel scrolls the page and changes nothing on the way
class Slider : public QSlider {
  public:
    Slider():QSlider(Qt::Horizontal) {}

  protected:
    void wheelEvent(QWheelEvent* event) override {
      event->ignore();
      }
  };

class RangeRow : public OptionRow {
  public:
    RangeRow(Store& store, const Option& opt):OptionRow(store,opt) {
      auto box = new QWidget();
      auto row = new QHBoxLayout(box);
      row->setContentsMargins(0,0,0,0);
      slider = new Slider();
      slider->setFixedWidth(210);
      slider->setPageStep(1);
      slider->setAccessibleName(Options::text(opt.title));
      label  = new QLabel();
      label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
      label->setFixedWidth(label->fontMetrics().horizontalAdvance("8888 min"));
      row->addWidget(slider);
      row->addWidget(label);
      setControl(box);
      QObject::connect(slider,&QSlider::valueChanged,this,[this]() {
        limit();
        showValue();
        if(!slider->isSliderDown())
          write();
        });
      QObject::connect(slider,&QSlider::sliderReleased,this,[this]() { write(); });
      }

    void sync() override {
      OptionRow::sync();
      if(slider->isSliderDown())
        return;
      // a value set by hand in the file becomes a step of its own
      const int value = current();
      steps = opt.values;
      auto at = std::lower_bound(steps.begin(),steps.end(),value);
      if(at==steps.end() || *at!=value)
        at = steps.insert(at,value);
      const QSignalBlocker block(slider);
      slider->setRange(0,int(steps.size())-1);
      slider->setValue(int(at-steps.begin()));
      showValue();
      }

  private:
    int current() const {
      return qRound(store.config().value(opt.key).toDouble());
      }

    // The kinds of weather share the days
    void limit() {
      if(!WeatherKeys.contains(opt.key))
        return;
      int rest = 100;
      for(auto& i:WeatherKeys)
        if(i!=opt.key)
          rest -= qRound(store.config().value(i).toDouble());
      const QSignalBlocker block(slider);
      while(slider->value()>0 && steps[slider->value()]>rest)
        slider->setValue(slider->value()-1);
      }

    void showValue() {
      label->setText(QString::number(steps[slider->value()])+Options::text(opt.unit));
      }

    void write() {
      const int value = steps[slider->value()];
      if(value!=current())
        store.change([&](Config& cfg) { cfg.setValue(opt.key,value); });
      }

    QSlider*     slider = nullptr;
    QLabel*      label  = nullptr;
    QVector<int> steps;
  };

class ColorRow : public OptionRow {
  public:
    ColorRow(Store& store, const Option& opt):OptionRow(store,opt) {
      button = new QPushButton();
      button->setMinimumWidth(150);
      auto menu = new QMenu(button);
      for(auto& i:colors())
        QObject::connect(menu->addAction(swatch(i.first),i.second),&QAction::triggered,this,[this,i]() { set(i.first); });
      menu->addSeparator();
      QObject::connect(menu->addAction(QObject::tr("Andere Farbe …")),&QAction::triggered,this,[this]() {
        const auto color = QColorDialog::getColor(QColor::fromString("#"+value()),this,Options::text(this->opt.title));
        if(color.isValid())
          set(color.name().mid(1).toUpper());
        });
      button->setMenu(menu);
      setControl(button);
      }

    void sync() override {
      OptionRow::sync();
      auto name = value().toUpper();
      if(!QColor::fromString("#"+value()).isValid())
        name = QObject::tr("keine");
      for(auto& i:colors())
        if(i.first.compare(value(),Qt::CaseInsensitive)==0)
          name = i.second;
      button->setIcon(swatch(value()));
      button->setText(name);
      }

  private:
    using Color = QPair<QString,QString>;

    // As in the menu of the game
    static QVector<Color> colors() {
      return {{"off", QObject::tr("keine")}, {"FFC040", QObject::tr("Gold")}, {"FF9030", QObject::tr("Orange")},
              {"FF6060", QObject::tr("Rot")}, {"70E070", QObject::tr("Grün")}, {"70B8FF", QObject::tr("Blau")}};
      }

    static QIcon swatch(const QString& value) {
      QPixmap img(32,32);
      img.fill(Qt::transparent);
      const auto color = QColor::fromString("#"+value);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(QPen(Qt::gray,2));
      if(color.isValid())
        p.setBrush(color);
      p.drawRoundedRect(QRectF(3,3,26,26),6,6);
      return img;
      }

    QString value() const {
      return store.config().value(opt.key).toString();
      }

    void set(const QString& value) {
      store.change([&](Config& cfg) { cfg.setValue(opt.key,value); });
      }

    QPushButton* button = nullptr;
  };

class WeatherRow : public QWidget {
  public:
    explicit WeatherRow(Store& store):store(store) {
      auto box = new QVBoxLayout(this);
      box->setContentsMargins(36,12,14,10);
      bar = new WeatherBar();
      box->addWidget(bar);
      box->addWidget(new MutedLabel(QObject::tr("Alle sechs zusammen ergeben höchstens 100 %, der Rest sind klare Tage.")));
      }

    void sync() {
      QVector<int> shares;
      for(auto& i:WeatherKeys)
        shares += qRound(store.config().value(i).toDouble());
      bar->setShares(shares);
      bar->setEnabled(store.config().patch("weather"));
      }

  private:
    Store&      store;
    WeatherBar* bar = nullptr;
  };
}

QVBoxLayout* pageLayout(QScrollArea& area, const QString& title, const QString& help, QWidget* corner) {
  area.setWidgetResizable(true);
  area.setFrameShape(QFrame::NoFrame);
  auto body   = new QWidget();
  auto center = new QHBoxLayout(body);
  auto column = new QWidget();
  auto ret    = new QVBoxLayout(column);
  auto head   = new QHBoxLayout();
  column->setMaximumWidth(860);
  center->setContentsMargins(24,20,24,20);
  center->addWidget(column);
  ret->setContentsMargins(0,0,0,0);
  ret->setSpacing(8);
  head->addWidget(headline(title,1.6),1);
  if(corner!=nullptr)
    head->addWidget(corner);
  ret->addLayout(head);
  ret->addWidget(new MutedLabel(help));
  area.setWidget(body);
  return ret;
  }

SettingsPage::SettingsPage(Store& store, const Page& page)
  :store(store), page(page) {
  auto reset = new QToolButton();
  auto menu  = new QMenu(reset);
  reset->setText(tr("Zurücksetzen"));
  reset->setPopupMode(QToolButton::InstantPopup);
  reset->setMenu(menu);
  connect(menu->addAction(tr("Nur „%1“ auf Standard …").arg(text(page.title))),&QAction::triggered,this,[this]() { restoreDefaults(false); });
  connect(menu->addAction(tr("Alle Einstellungen auf Standard …")),&QAction::triggered,this,[this]() { restoreDefaults(true); });

  const auto help = text(page.help)+" "+tr("Gilt für alle Mods, ab dem nächsten Start.");
  auto       box  = pageLayout(*this,text(page.title),help,reset);
  if(page.icon==QLatin1String("graphics"))
    addQuality(*box);
  for(auto& group:page.groups) {
    auto card = new Card();
    box->addSpacing(8);
    box->addWidget(headline(text(group.title),1.0));
    box->addWidget(card);
    for(auto& opt:group.options) {
      OptionRow* row = nullptr;
      switch(opt.kind) {
        case Kind::Switch:
          row = new SwitchRow(store,opt);
          break;
        case Kind::Range:
          row = new RangeRow(store,opt);
          break;
        case Kind::Color:
          row = new ColorRow(store,opt);
          break;
        }
      card->addRow(row);
      rows += row;
      // the bar of the shares below the last of them
      if(opt.key==QLatin1String("weatherFog"))
        card->addRow(weather = new WeatherRow(store));
      }
    }
  if(page.icon==QLatin1String("graphics")) {
    auto light = new MutedLabel(tr("Das indirekte Licht (Raytracing) wird für jede Mod einzeln gewählt: <a href=\"mods\">zur Bibliothek</a>."));
    connect(light,&QLabel::linkActivated,this,&SettingsPage::showMods);
    box->addSpacing(8);
    box->addWidget(light);
    }
  box->addStretch();
  connect(&store,&Store::configChanged,this,&SettingsPage::sync);
  sync();
  }

void SettingsPage::addQuality(QVBoxLayout& box) {
  auto card = new Card();
  auto row  = new QWidget();
  auto line = new QHBoxLayout(row);
  auto txt  = new QVBoxLayout();
  line->setContentsMargins(14,9,14,9);
  line->setSpacing(20);
  txt->setSpacing(1);
  txt->addWidget(new QLabel(tr("Qualität")));
  txt->addWidget(new MutedLabel(tr("Stellt alles, was Leistung kostet, auf einmal ein, auch auf den anderen Seiten; danach einzeln änderbar.")));
  quality = new QComboBox();
  quality->setObjectName("quality");
  quality->addItems({tr("Eigene"), tr("Niedrig"), tr("Mittel"), tr("Hoch")});
  quality->setAccessibleName(tr("Qualität"));
  line->addLayout(txt,1);
  line->addWidget(quality);
  card->addRow(row);
  box.addSpacing(8);
  box.addWidget(card);
  connect(quality,&QComboBox::activated,this,[this](int index) {
    if(index>0)
      store.change([index](Config& cfg) { cfg.applyPreset(index-1); });
    sync();
    });
  }

void SettingsPage::sync() {
  if(quality!=nullptr)
    quality->setCurrentIndex(store.config().preset()+1);
  for(auto i:rows)
    i->sync();
  if(weather!=nullptr)
    static_cast<WeatherRow*>(weather)->sync();
  }

void SettingsPage::restoreDefaults(bool all) {
  const auto question = all ? tr("Alle Einstellungen aller Seiten auf ihre Standardwerte setzen?\n\nOrdner, Engine und das Licht der einzelnen Mods bleiben.")
                            : tr("Die Einstellungen der Seite „%1“ auf ihre Standardwerte setzen?").arg(text(page.title));
  if(QMessageBox::question(this,tr("Standard wiederherstellen"),question)!=QMessageBox::Yes)
    return;
  const auto wanted = [&](const char* key) {
    return all || std::any_of(page.groups.begin(),page.groups.end(),[&](const Group& g) {
      return std::any_of(g.options.begin(),g.options.end(),[&](const Option& o) { return qstrcmp(o.key,key)==0; });
      });
    };
  store.change([&](Config& cfg) {
    for(auto& i:patches())
      if(wanted(i.key))
        cfg.setPatch(i.key,i.value.toBool());
    for(auto& i:values())
      if(wanted(i.key))
        cfg.setValue(i.key,i.value);
    });
  }
