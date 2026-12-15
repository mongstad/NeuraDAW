// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "style.h"
#include <QAbstractScrollArea>
#include <QCache>

namespace neura::ui {
class Timeline : public QAbstractScrollArea {
    Q_OBJECT
  public:
    Timeline();
    void setProject(const Project&, Selection);
    void setCursorTime(double seconds, bool follow = false);
    void zoom(double factor);
    void fit();
    double snap = 1;
    QRectF clipRect(Selection) const;
  signals:
    void selected(Selection);
    void changed(Project, Selection);
    void seek(double);
    void scrubBegin();
    void scrubEnd();
    void context(Selection, QPoint);
    void insertAt(int, double);
    void hint(QString);

  protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

  private:
    static constexpr int head = 196, ruler = 34;
    enum Drag { None, Move, Left, Right, Gain, Scrub } drag = None;
    struct Lane {
        int top, height;
        QList<int> slotsByClip;
    };
    QList<Lane> lanes;
    Project project;
    Selection selection;
    double cursorTime = 0, scale = 1, zoomLevel = 1;
    int laneHeight = 95;
    QPoint anchor;
    Clip original;
    int target = -1;
    QCache<QByteArray, QList<float>> cache{250000};
    int trackAt(int y) const;
    Selection hit(QPoint pos) const;
    void layoutTracks();
    double x(double time) const;
    double timeAt(int x) const;
    void drawClip(QPainter&, QRectF, const Clip&, QColor, bool);
    void drawHeader(QPainter&, int index, int y);
};
} // namespace neura::ui
