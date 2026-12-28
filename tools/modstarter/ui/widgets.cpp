#include "widgets.h"

#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <QVBoxLayout>

static QString drawing(const QString& name) {
  if(name=="library")
    return "<rect x='4' y='4' width='7' height='7' rx='1.5'/><rect x='13' y='4' width='7' height='7' rx='1.5'/>"
           "<rect x='4' y='13' width='7' height='7' rx='1.5'/><rect x='13' y='13' width='7' height='7' rx='1.5'/>";
  if(name=="display")
    return "<rect x='3' y='4.5' width='18' height='12' rx='1.5'/><path d='M9 20h6M12 16.5V20'/>";
  if(name=="play")
    return "<path d='M20 4l-9.5 9.5M20 4h-4L8.5 11.5M20 4v4l-7.5 7.5M7 11l6 6M8.5 15.500L4 20'/>";
  if(name=="graphics")
    return "<circle cx='12' cy='12' r='4'/><path d='M12 3v2.500M12 18.500V21M3 12h2.500M18.500 12H21M5.600 5.600l1.800 1.800M16.600 16.600l1.800 1.800M5.600 18.400l1.800-1.800M16.600 7.400l1.800-1.800'/>";
  if(name=="light")
    return "<path d='M12 3c1 3.500 5 5 5 10a5 5 0 0 1-10 0c0-2 1-3.500 2-4.500.5 1.500 1 2 2 2.500 0-3 .5-5.500 1-8z'/>";
  if(name=="sky")
    return "<path d='M7.500 18a4 4 0 0 1 .3-8 5.500 5.500 0 0 1 10.200 1.500A3.300 3.300 0 0 1 17.500 18z'/>";
  if(name=="water")
    return "<path d='M3 7c1.500-1.500 3-1.500 4.500 0s3 1.500 4.500 0 3-1.500 4.500 0 3 1.500 4.500 0M3 12.500c1.500-1.500 3-1.500 4.500 0s3 1.500 4.500 0 3-1.500 4.500 0 3 1.500 4.500 0M3 18c1.500-1.500 3-1.500 4.500 0s3 1.500 4.500 0 3-1.500 4.500 0 3 1.500 4.500 0'/>";
  if(name=="landscape")
    return "<path d='M3 19l6-10 4 6 2.500-3.500L21 19zM15 5.500a2 2 0 1 0 .01 0'/>";
  if(name=="original") // a shield
    return "<path d='M12 3l8 3v5c0 5-3.500 8.500-8 10-4.500-1.500-8-5-8-10V6z'/>";
  if(name=="folder")
    return "<path d='M3.500 18.500v-13h6l2 2.500h9v10.500z'/>";
  if(name=="start")
    return "<path d='M8 5l11 7-11 7z' fill='currentColor'/>";
  return "";
  }

static QPixmap draw(const QString& name, const QColor& color, int size) {
  const auto   svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><g fill='none' stroke='currentColor' "
                             "stroke-width='1.6' stroke-linecap='round' stroke-linejoin='round'>%1</g></svg>")
                     .arg(drawing(name)).replace("currentColor",color.name());
  QSvgRenderer render(svg.toUtf8());
  QPixmap      ret(size,size);
  ret.fill(Qt::transparent);
  QPainter     p(&ret);
  render.render(&p);
  return ret;
  }

QIcon lineIcon(const QString& name) {
  const auto pal = QApplication::palette();
  QIcon      ret;
  for(int size:{22,32,44,66}) {
    ret.addPixmap(draw(name,pal.color(QPalette::WindowText),size));
    ret.addPixmap(draw(name,pal.color(QPalette::HighlightedText),size),QIcon::Selected);
    ret.addPixmap(draw(name,pal.color(QPalette::Disabled,QPalette::WindowText),size),QIcon::Disabled);
    }
  return ret;
  }

QPixmap modIcon(const QString& file, const QString& title, int size, qreal scale) {
  const int px = int(size*scale);
  QPixmap   ret(px,px);
  ret.fill(Qt::transparent);
  QPainter  p(&ret);
  p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
  const QIcon icon = file.isEmpty() ? QIcon() : QIcon(file);
  // the largest picture of the file, small ones are not blown up beyond double size
  QPixmap     best;
  for(auto& i:icon.availableSizes())
    if(i.width()>best.width())
      best = icon.pixmap(i,1.0);
  if(!best.isNull()) {
    const auto to = best.size().scaled(QSize(px,px).boundedTo(best.size()*2),Qt::KeepAspectRatio);
    p.drawPixmap(QRect(QPoint((px-to.width())/2,(px-to.height())/2),to),best);
    } else {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor::fromHsv(int(qHash(title,0)%360),110,130));
    p.drawRoundedRect(QRectF(0,0,px,px),px*0.18,px*0.18);
    auto font = QApplication::font();
    font.setPixelSize(int(px*0.5));
    font.setBold(true);
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(ret.rect(),Qt::AlignCenter,title.left(1).toUpper());
    }
  p.end();
  ret.setDevicePixelRatio(scale);
  return ret;
  }

MutedLabel::MutedLabel(const QString& text, QWidget* parent)
  :QLabel(text,parent) {
  setWordWrap(true);
  applyColor();
  }

void MutedLabel::applyColor() {
  auto       pal   = QApplication::palette();
  const auto front = pal.color(QPalette::Active,QPalette::WindowText);
  const auto back  = pal.color(QPalette::Active,QPalette::Base);
  const auto mix   = [&](int a, int b) { return (a*7+b*3)/10; };
  const QColor color(mix(front.red(),back.red()),mix(front.green(),back.green()),mix(front.blue(),back.blue()));
  pal.setColor(QPalette::Active,  QPalette::WindowText,color);
  pal.setColor(QPalette::Inactive,QPalette::WindowText,color);
  setPalette(pal);
  }

void MutedLabel::changeEvent(QEvent* event) {
  if(event->type()==QEvent::ApplicationPaletteChange)
    applyColor();
  QLabel::changeEvent(event);
  }

QLabel* headline(const QString& text, qreal scale) {
  auto ret  = new QLabel(text);
  auto font = ret->font();
  font.setPointSizeF(font.pointSizeF()*scale);
  font.setBold(true);
  ret->setFont(font);
  return ret;
  }

Toggle::Toggle(QWidget* parent)
  :QAbstractButton(parent) {
  setCheckable(true);
  setFocusPolicy(Qt::StrongFocus);
  setCursor(Qt::PointingHandCursor);
  setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
  }

QSize Toggle::sizeHint() const {
  return {44,26};
  }

void Toggle::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const auto   pal   = palette();
  const QRectF track = QRectF(rect()).adjusted(3,3,-3,-3);
  const qreal  r     = track.height()/2;
  auto         off   = pal.color(QPalette::WindowText);
  off.setAlpha(90);
  if(!isEnabled())
    p.setOpacity(0.4);
  p.setPen(Qt::NoPen);
  p.setBrush(isChecked() ? pal.color(QPalette::Active,QPalette::Highlight) : off);
  p.drawRoundedRect(track,r,r);
  p.setBrush(Qt::white);
  const qreal x = isChecked() ? track.right()-r : track.left()+r;
  p.drawEllipse(QPointF(x,track.center().y()),r-3,r-3);
  if(hasFocus()) {
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(pal.color(QPalette::Highlight),1.5));
    p.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1),r+2,r+2);
    }
  }

Card::Card(QWidget* parent)
  :QFrame(parent) {
  rows = new QVBoxLayout(this);
  rows->setContentsMargins(1,1,1,1);
  rows->setSpacing(1);
  }

void Card::addRow(QWidget* row) {
  rows->addWidget(row);
  list.push_back(row);
  }

void Card::clear() {
  for(auto i:list) {
    i->hide();
    i->deleteLater();
    }
  list.clear();
  }

void Card::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  auto line = palette().color(QPalette::WindowText);
  line.setAlpha(45);
  p.setPen(line);
  p.setBrush(palette().color(QPalette::Base));
  p.drawRoundedRect(QRectF(rect()).adjusted(0.5,0.5,-0.5,-0.5),6,6);
  p.setRenderHint(QPainter::Antialiasing,false);
  line.setAlpha(28);
  p.setPen(line);
  bool first = true;
  for(auto i:list) {
    if(i->isHidden())
      continue;
    if(!first)
      p.drawLine(12,i->y()-1,width()-13,i->y()-1);
    first = false;
    }
  }

WeatherBar::WeatherBar(QWidget* parent)
  :QWidget(parent), shares(4,0) {
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  }

void WeatherBar::setShares(const QVector<int>& percent) {
  shares = percent;
  update();
  }

QSize WeatherBar::sizeHint() const {
  return {400,24+fontMetrics().height()};
  }

void WeatherBar::paintEvent(QPaintEvent*) {
  static const QColor colors[] = {"#E0A92E", "#8D99A6", "#3F7FBF", "#6B4FA0", "#5FA59B", "#C06A3A", "#86B04A"};
  const QString       names [] = {QCoreApplication::translate("WeatherBar","Klar"),   QCoreApplication::translate("WeatherBar","Bedeckt"),
                                  QCoreApplication::translate("WeatherBar","Regen"),  QCoreApplication::translate("WeatherBar","Gewitter"),
                                  QCoreApplication::translate("WeatherBar","Nebel"),
                                  QCoreApplication::translate("WeatherBar","Sturm"),
                                  QCoreApplication::translate("WeatherBar","April")};
  int sum = 0;
  for(auto i:shares)
    sum += i;
  auto all = shares;
  all.prepend(std::max(0,100-sum));
  const qreal scale = width()/qreal(std::max(100,sum));

  QPainter     p(this);
  QPainterPath clip;
  p.setRenderHint(QPainter::Antialiasing);
  if(!isEnabled())
    p.setOpacity(0.4);
  clip.addRoundedRect(QRectF(0,0,width(),12),4,4);
  p.save();
  p.setClipPath(clip);
  qreal x = 0;
  for(int i=0; i<all.size(); ++i) {
    p.fillRect(QRectF(x,0,all[i]*scale,12),colors[i]);
    x += all[i]*scale;
    }
  p.restore();

  int at = 0;
  for(int i=0; i<all.size(); ++i) {
    const auto text = QString("%1 %2 %").arg(names[i]).arg(all[i]);
    p.setPen(Qt::NoPen);
    p.setBrush(colors[i]);
    p.drawEllipse(QPointF(at+4,20+fontMetrics().height()/2),4,4);
    p.setPen(palette().color(QPalette::WindowText));
    p.drawText(at+13,20+fontMetrics().ascent(),text);
    at += 13+fontMetrics().horizontalAdvance(text)+18;
    }
  }
