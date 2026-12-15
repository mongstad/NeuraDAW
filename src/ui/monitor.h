// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "audio/analysis.h"
#include "style.h"
#include <atomic>
#include <memory>

namespace neura::ui {
class Meter : public QWidget {
  public:
    Meter();
    void set(double l, double r, bool limited);

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    double levels[2]{};
    bool hot = false;
};
class Plot : public QWidget {
  public:
    int mode = 0;
    QImage overview;
    Range range;
    bool hasHistory = false;
    void accept(const Window&, const Analysis&, bool live);

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    Window samples{};
    std::array<float, fftSize / 2> spectrum{};
    QImage history{640, 256, QImage::Format_RGB32};
    int head = 0;
};
class Monitor : public QWidget {
  public:
    Monitor();
    ~Monitor();
    void setSource(const Project&, Scope, Selection);
    void showAudio(const Window&, QString source, bool live);

  private:
    void scan();
    Project project;
    Scope scope = Scope::Mix;
    Selection selection;
    std::shared_ptr<std::atomic_bool> cancel;
    Plot* plot;
    QLabel *sourceLabel, *stats;
};
} // namespace neura::ui
