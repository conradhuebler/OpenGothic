#include "gothicpage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QShowEvent>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

#include "src/files.h"
#include "settingspage.h"
#include "store.h"
#include "widgets.h"

using namespace Options;

namespace {
// The wheel scrolls the page and changes nothing on the way
template<class T>
class Unwheeled : public T {
  public:
    using T::T;

  protected:
    void wheelEvent(QWheelEvent* event) override {
      event->ignore();
      }
  };
}

class OriginalRow : public QWidget {
  public:
    OriginalRow(Store& store, const Original& opt)
      :store(store), opt(opt) {
      auto row  = new QHBoxLayout(this);
      auto text = new QVBoxLayout();
      row->setContentsMargins(14,9,14,9);
      row->setSpacing(20);
      text->setSpacing(1);
      text->addWidget(new QLabel(Options::text(opt.title)));
      if(opt.help[0]!='\0')
        text->addWidget(new MutedLabel(Options::text(opt.help)));
      row->addLayout(text,1);
      setToolTip(QString("[%1] %2").arg(QLatin1String(opt.section),QLatin1String(opt.key)));

      addControl(*row);
      control->setAccessibleName(Options::text(opt.title));
      hold = new QCheckBox(QObject::tr("festlegen"));
      hold->setObjectName("pin:"+id(opt));
      row->addWidget(hold);
      QObject::connect(hold,&QCheckBox::clicked,this,[this](bool on) {
        set(on ? value : QString());
        });
      }

    void sync(const Mod* mod) {
      const auto pinned = store.config().pinned(id(opt));
      value = !pinned.isEmpty() ? pinned : (mod!=nullptr ? Starter::originalValue(store.config(),*mod,opt) : opt.fallback);
      hold->setChecked(!pinned.isEmpty());

      const QSignalBlocker block(control);
      bool         ok     = false;
      const double number = value.toDouble(&ok);
      switch(opt.form) {
        case Form::Switch:
          static_cast<Toggle*>(control)->setChecked(ok && number!=0);
          break;
        case Form::Percent: {
          auto slider = static_cast<QSlider*>(control);
          if(!slider->isSliderDown())
            slider->setValue(qRound(std::clamp(number,0.0,1.0)*100));
          amount->setText(QString("%1 %").arg(slider->value()));
          break;
          }
        case Form::Number:
          static_cast<QSpinBox*>(control)->setValue(int(number));
          break;
        case Form::Choice: {
          auto       box   = static_cast<QComboBox*>(control);
          const auto text  = ok ? Files::toText(number) : value;
          int        index = box->findData(text);
          // a value set by hand in the file
          if(index<0) {
            box->addItem(text,text);
            index = box->count()-1;
            }
          box->setCurrentIndex(index);
          break;
          }
        }
      }

  private:
    void addControl(QHBoxLayout& row) {
      switch(opt.form) {
        case Form::Switch: {
          auto box = new Toggle();
          QObject::connect(box,&Toggle::clicked,this,[this](bool on) { set(on ? "1" : "0"); });
          control = box;
          break;
          }
        case Form::Percent: {
          auto slider = new Unwheeled<QSlider>(Qt::Horizontal);
          slider->setRange(0,100);
          slider->setSingleStep(5);
          slider->setPageStep(10);
          slider->setFixedWidth(210);
          amount = new QLabel();
          amount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
          amount->setFixedWidth(amount->fontMetrics().horizontalAdvance("8888 %"));
          QObject::connect(slider,&QSlider::valueChanged,this,[this,slider](int v) {
            amount->setText(QString("%1 %").arg(v));
            if(!slider->isSliderDown())
              setPercent(v);
            });
          QObject::connect(slider,&QSlider::sliderReleased,this,[this,slider]() { setPercent(slider->value()); });
          control = slider;
          break;
          }
        case Form::Number: {
          auto box = new Unwheeled<QSpinBox>();
          box->setRange(0,opt.max);
          box->setSuffix(Options::text(opt.unit));
          box->setKeyboardTracking(false);
          QObject::connect(box,&QSpinBox::valueChanged,this,[this](int v) { set(QString::number(v)); });
          control = box;
          break;
          }
        case Form::Choice: {
          auto box = new Unwheeled<QComboBox>();
          for(auto& i:opt.choices)
            box->addItem(Options::text(i.second),QString(i.first));
          QObject::connect(box,&QComboBox::activated,this,[this,box](int index) { set(box->itemData(index).toString()); });
          control = box;
          break;
          }
        }
      row.addWidget(control);
      if(amount!=nullptr)
        row.addWidget(amount);
      }

    void setPercent(int percent) {
      set(QString::number(percent/100.0,'f',2));
      }

    void set(const QString& next) {
      store.change([&](Config& cfg) { cfg.pin(id(opt),next); });
      }

    Store&          store;
    const Original& opt;
    QString         value;
    QWidget*        control = nullptr;
    QLabel*         amount  = nullptr;
    QCheckBox*      hold    = nullptr;
  };

GothicPage::GothicPage(Store& store)
  :store(store) {
  auto box = pageLayout(*this,"Gothic",tr("Die Einstellungen des Spiels selbst. Angezeigt wird, was für die gewählte Mod "
                                          "gerade gilt. Nur was „festlegen“ angehakt hat, schreibt der Starter vor jedem "
                                          "Start in die Gothic.ini, für alle Mods; eine Änderung davon im Spiel gilt dann "
                                          "nur bis zum nächsten Start. Wer den Haken entfernt, behält den zuletzt "
                                          "geschriebenen Wert."));
  auto line = new QHBoxLayout();
  mods = new QComboBox();
  mods->setObjectName("gothic:mod");
  line->addWidget(new QLabel(tr("Werte angezeigt für:")));
  line->addWidget(mods,1);
  box->addSpacing(8);
  box->addLayout(line);
  for(auto& group:originals()) {
    auto card = new Card();
    box->addSpacing(8);
    box->addWidget(headline(Options::text(group.title),1.0));
    box->addWidget(card);
    for(auto& opt:group.options) {
      auto row = new OriginalRow(store,opt);
      card->addRow(row);
      rows += row;
      }
    }
  box->addStretch();
  connect(mods,&QComboBox::currentIndexChanged,this,&GothicPage::sync);
  connect(&store,&Store::configChanged,this,&GothicPage::sync);
  connect(&store,&Store::modsChanged,this,&GothicPage::listMods);
  connect(&store,&Store::runningChanged,this,&GothicPage::sync);
  listMods();
  }

void GothicPage::listMods() {
  {
  const QSignalBlocker block(mods);
  mods->clear();
  for(auto& i:store.mods())
    mods->addItem(i.title,i.key);
  }
  sync();
  }

// The mod chosen in the library comes first, and what a game has written since is read again
void GothicPage::showEvent(QShowEvent* event) {
  const int index = mods->findData(store.local().value("window/mod"));
  if(index>=0)
    mods->setCurrentIndex(index);
  sync();
  QScrollArea::showEvent(event);
  }

void GothicPage::sync() {
  const Mod* mod = nullptr;
  for(auto& i:store.mods())
    if(i.key==mods->currentData().toString())
      mod = &i;
  for(auto i:rows)
    i->sync(mod);
  }
