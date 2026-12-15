// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "library.h"
#include "style.h"
#include <QLineEdit>
#include <QTreeWidget>

namespace neura::ui {
class LibraryPanel : public QWidget {
    Q_OBJECT
  public:
    LibraryPanel();
    void store(Clip);
    void display(const Project&, Selection);
  signals:
    void insert(Clip);
    void apply(Clip);
    void hint(QString);

  private:
    Library custom;
    QString path;
    QList<Frequency> frequencies;
    QList<Clip> sounds;
    QLineEdit* search;
    QTreeWidget* tree;
    QLabel* note;
    QPushButton *use, *remove;
    QComboBox* target;
    Clip clip;
    bool valid = false;
    int page = 0;
    int index() const;
    void populate();
    void describe();
    void activate();
    void addFrequency();
    void save(Library);
};
} // namespace neura::ui
