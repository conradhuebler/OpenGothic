#pragma once

#include <QAbstractButton>
#include <QFrame>
#include <QIcon>
#include <QLabel>
#include <QVector>

class QVBoxLayout;

// Line drawings in the color of the text
QIcon   lineIcon(const QString& name);
// Icon of a mod, its first letter if it has none
QPixmap modIcon(const QString& file, const QString& title, int size, qreal scale);

// Text less important than its surroundings
class MutedLabel : public QLabel {
  public:
    explicit MutedLabel(const QString& text={}, QWidget* parent=nullptr);

  protected:
    void changeEvent(QEvent* event) override;

  private:
    void applyColor();
  };

QLabel* headline(const QString& text, qreal scale);

class Toggle : public QAbstractButton {
  public:
    explicit Toggle(QWidget* parent=nullptr);

    QSize sizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
  };

// Rows with a line between them, on the background of a text field
class Card : public QFrame {
  public:
    explicit Card(QWidget* parent=nullptr);

    void addRow(QWidget* row);
    void clear();

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    QVBoxLayout*      rows = nullptr;
    QVector<QWidget*> list;
  };

// The share of each kind of weather
class WeatherBar : public QWidget {
  public:
    explicit WeatherBar(QWidget* parent=nullptr);

    void  setShares(const QVector<int>& percent);
    QSize sizeHint() const override;

  protected:
    void  paintEvent(QPaintEvent* event) override;

  private:
    QVector<int> shares; // overcast, rain, thunderstorm, fog, gale, April
  };
