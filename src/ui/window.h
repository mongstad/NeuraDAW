// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "audio/player.h"
#include "style.h"
#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>

class QStackedWidget;
namespace neura::ui {
class Timeline;
class Inspector;
class Monitor;
class Meter;
class LibraryPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    explicit MainWindow(Project = demo(), QString path = {});
    const Project& document() const { return project; }
    Selection activeSelection() const { return selected; }
    void exportDialog();

  protected:
    void closeEvent(QCloseEvent*) override;
    void resizeEvent(QResizeEvent*) override;

  private:
    struct State {
        Project p;
        Selection s;
    };
    Project project, saved;
    Selection selected;
    QString file;
    QList<State> past, future;
    QPointer<QWidget> lastControl;
    QElapsedTimer editTime;
    Player player;
    double position = 0;
    bool resumeAfterScrub = false;
    QTimer poll, previewTimer, noticeTimer;
    Timeline* timeline;
    Inspector* inspector;
    LibraryPanel* library;
    Monitor* monitor;
    Meter* meter;
    QPushButton *undo, *redo, *play, *projectButton, *inspectTab;
    QLabel *clock, *duration, *message, *info;
    QComboBox* scope;
    QDoubleSpinBox* master;
    QStackedWidget* side;
    QWidget* sidePanel;
    QWidget* topBar();
    QWidget* playbackBar();
    QWidget* arrangement();
    QWidget* sidebar();
    void shortcuts();
    void projectMenu();
    void showLicenses();
    void editMenu(Selection, QPoint);
    void change(Project, Selection, bool group = false);
    void history(bool forward);
    void select(Selection);
    void setClip(Clip);
    void refresh();
    void refreshClock();
    void insert(Clip, double at);
    void addTrack();
    void addMenu(QPoint);
    void duplicate(int count);
    void repeat();
    void remove();
    void notify(QString);
    void showPreview();
    Scope mode() const;
    void toggle();
    void start();
    void stop(bool rewind = false);
    void seek(double);
    void tick();
    bool confirm();
    bool save(bool saveAs = false);
    void open();
    void reset(Project, QString path = {});
};
} // namespace neura::ui
