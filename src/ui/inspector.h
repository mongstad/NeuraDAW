// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "style.h"
#include <QLineEdit>
#include <QScrollArea>
#include <functional>

namespace neura::ui {
class Inspector : public QScrollArea {
    Q_OBJECT
  public:
    Inspector();
    void display(const Project&, Selection);
  signals:
    void clipChanged(Clip);
    void trackChanged(Track);
    void savePreset();
    void preview();
    void add();
    void duplicate();
    void remove();

  private:
    Clip clip;
    Track track;
    Selection current{-1, -1};
    bool updating = false;
    QLineEdit* name;
    QComboBox *kind, *color;
    QLabel *help, *type;
    QWidget *pitch, *beat, *seed, *partials, *clipArea, *trackArea;
    QPushButton *save, *copy, *listen, *mute, *solo;
    QVBoxLayout* body;
    QList<std::function<void()>> refresh;
    using Field = double Clip::*;
    QWidget* pair(QString, Field, QString, Field, double, double, double, int, QString);
    void volume(QString, Field, double, double, QString, double factor = 1);
    void section(QString title);
};
} // namespace neura::ui
