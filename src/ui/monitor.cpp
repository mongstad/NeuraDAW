// SPDX-License-Identifier: GPL-3.0-only
#include "monitor.h"
#include <QButtonGroup>
#include <QFutureWatcher>
#include <QPainterPath>
#include <QtConcurrentRun>
#include <cmath>

namespace neura::ui {
Meter::Meter() {
    setFixedHeight(34);
    setToolTip("Monitor levels • a gold indicator means the mix exceeded the soft knee");
}
void Meter::set(double l, double r, bool limited) {
    levels[0] = l;
    levels[1] = r;
    hot = limited;
    update();
}
void Meter::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.scale(width() / 145., 1);
    p.setFont(ui::font(10, 550, true));
    for (int i = 0; i < 2; ++i) {
        p.setPen(muted);
        p.drawText(0, 14 + 13 * i, i ? "R" : "L");
        const double amount = (60 + decibels(levels[i])) / 60;
        for (int j = 0; j < 32; ++j) {
            const auto color = j >= 29 ? accent(2) : mint;
            p.fillRect(14 + 4 * j, 7 + 13 * i, 3, 7,
                       (j < 32 * amount || (hot && j == 31)) ? color : QColor("#39414f"));
        }
    }
}
namespace {
double logPosition(double hz) {
    return std::log10(hz / 20) / 3;
}
double frequency(double pos) {
    return 20 * std::pow(1000., pos);
}
QColor heat(double x) {
    x = std::clamp(x, 0., 1.);
    const QColor palette[] = {ink, "#242248", "#614898", "#4384ad", "#64dfc1", "#fff4be"};
    const int i = std::min(4, int(5 * x));
    auto a = palette[i], b = palette[i + 1];
    double t = x * 5 - i;
    return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), t), std::lerp(a.greenF(), b.greenF(), t),
                            std::lerp(a.blueF(), b.blueF(), t));
}
void drawColumn(QImage& image, int x, const Analysis& a) {
    auto bin = [&](int v) { return int(frequency(double(v) / image.height()) * fftSize / monitorRate); };
    for (int y = 0; y < image.height(); ++y) {
        int lo = bin(y), hi = std::max(lo + 1, bin(y + 1));
        double peak = *std::max_element(a.spectrum.begin() + lo, a.spectrum.begin() + hi);
        image.setPixelColor(x, image.height() - y - 1, heat((decibels(peak) + 95) / 90));
    }
}
} // namespace
void Plot::accept(const Window& data, const Analysis& a, bool live) {
    samples = data;
    spectrum = a.spectrum;
    if (live) {
        if (!hasHistory) {
            history.fill(ink);
            head = 0;
        }
        drawColumn(history, head, a);
        head = (head + 1) % history.width();
    }
    hasHistory = live;
    update();
}
void Plot::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(ui::font(10, 500, true));
    int w = width() - 56, h = height() - 28;
    if (w <= 0 || h <= 0) return;
    p.translate(36, 6);
    if (mode == 2) {
        if (hasHistory) {
            double split = double(history.width() - head) * w / history.width();
            p.drawImage(QRectF(0, 0, split, h), history,
                        QRectF(head, 0, history.width() - head, history.height()));
            if (head)
                p.drawImage(QRectF(split, 0, w - split, h), history, QRectF(0, 0, head, history.height()));
        } else if (!overview.isNull()) {
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRect(0, 0, w, h), overview);
        } else {
            p.setPen(muted);
            p.drawText(QRect(0, 0, w, h), Qt::AlignCenter,
                       range.empty() ? "No clips in this selection" : "Analyzing audio…");
        }
        for (int j = 0; j < 4; ++j) {
            int y = h - h * j / 3;
            p.setPen(alpha(muted, 40));
            p.drawLine(0, y, w, y);
            p.setPen(muted);
            p.drawText(-31, y + 3, QStringList{"20", "200", "2k", "20k"}[j]);
        }
        if (hasHistory) {
            p.drawText(0, h + 16, "Frequency (Hz)   /   Older");
            p.drawText(w - 29, h + 16, "Now");
        } else if (!range.empty()) {
            for (int i = 0; i <= 6; ++i) {
                int x = std::clamp(w * i / 6, 8, w - 14);
                p.drawText(QRect(x - 32, h + 3, 64, 18), Qt::AlignCenter,
                           clockText(std::lerp(range.start, range.end, i / 6.)));
            }
        }
        return;
    }
    auto tick = [&](int x, QString text) {
        p.setPen(line);
        p.drawLine(x, 0, x, h);
        p.setPen(muted);
        p.drawText(QRect(x - 22, h + 4, 44, 16), Qt::AlignCenter, text);
    };
    if (mode == 1) {
        for (int hz : {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000})
            tick(qRound(w * logPosition(hz)), hz < 1000 ? num(hz) : num(hz / 1000.) + "k");
        for (int j = 0; j < 4; ++j) {
            int y = h * j / 3;
            p.setPen(line);
            p.drawLine(0, y, w, y);
            p.setPen(muted);
            p.drawText(-27, y + 3, num(-30 * j));
        }
        QPainterPath path;
        for (int x = 0; x <= w; ++x) {
            double pos = frequency(double(x) / w) * fftSize / monitorRate;
            auto b = int(pos);
            double value = std::lerp(spectrum[b], spectrum[b + 1], pos - b);
            int stop = int(frequency(double(x + 1) / w) * fftSize / monitorRate);
            for (int k = b + 1; k <= std::min(stop, fftSize / 2 - 1); ++k)
                value = std::max(value, double(spectrum[k]));
            double y = std::clamp(-decibels(value) / 90, 0., 1.) * h;
            if (x == 0)
                path.moveTo(x, y);
            else
                path.lineTo(x, y);
        }
        p.setPen(QPen(mint, 1.5));
        p.drawPath(path);
        path.lineTo(w, h);
        path.lineTo(0, h);
        path.closeSubpath();
        QLinearGradient grad(0, 0, 0, h);
        grad.setColorAt(0, alpha(mint, 144));
        grad.setColorAt(1, alpha(mint, 12));
        p.fillPath(path, grad);
    } else {
        for (int i = 0; i <= 8; ++i)
            tick(i * w / 8, num(i * 5) + " ms");
        double peak = .0001;
        for (int i = fftSize - 1920; i < fftSize; ++i)
            peak = std::max({peak, std::abs(double(samples[i].l)), std::abs(double(samples[i].r))});
        for (int ch = 0; ch < 2; ++ch) {
            double center = h * (ch ? .75 : .25);
            const auto color = accent(ch);
            p.setPen(color);
            p.drawText(-20, int(center + 4), ch ? "R" : "L");
            p.setPen(QPen(alpha(color, 50)));
            p.drawLine(0, int(center), w, int(center));
            QPainterPath path;
            for (int j = 0; j < 1920; ++j) {
                auto s = samples[fftSize - 1920 + j];
                double y = center - (ch ? s.r : s.l) / peak * h * .24;
                if (j == 0)
                    path.moveTo(0, y);
                else
                    path.lineTo(j * w / 1919., y);
            }
            p.setPen(QPen(alpha(color, 36), 4));
            p.drawPath(path);
            p.setPen(QPen(color, 1.3));
            p.drawPath(path);
        }
    }
}
Monitor::Monitor() {
    auto* body = column(this, 0, 0);
    auto* line = row(nullptr, 14, 5);
    body->addLayout(line);
    auto* group = new QButtonGroup(this);
    plot = new Plot;
    plot->setObjectName("monitorPlot");
    auto* sym = label("");
    sym->setPixmap(icon("wave", mint).pixmap(19, 19));
    line->addWidget(sym);
    line->addSpacing(5);
    int i = 0;
    for (auto title : {"Waveform", "Spectrum", "Spectrogram"}) {
        auto* b = button("", title, title, "tab");
        b->setCheckable(true);
        group->addButton(b, i);
        b->setChecked(!i++);
        line->addWidget(b);
    }
    connect(group, &QButtonGroup::idClicked, this, [this](int i) {
        plot->mode = i;
        plot->update();
        scan();
    });
    line->addStretch();
    sourceLabel = label("", 11, muted);
    stats = label("", 11, mint, 550);
    stats->setFont(ui::font(11, 500, true));
    line->addWidget(sourceLabel);
    line->addSpacing(6);
    line->addWidget(stats);
    body->setContentsMargins(0, 8, 0, 4);
    body->addSpacing(5);
    body->addWidget(plot, 1);
    setMinimumHeight(145);
}
void Monitor::showAudio(const Window& samples, QString source, bool live) {
    Analysis a(samples);
    sourceLabel->setText(source);
    stats->setText(QString("%1 Hz   %2 dBFS").arg(num(a.frequency, 1), num(decibels(a.rms), 1)));
    stats->setToolTip("Dominant frequency and stereo RMS level");
    plot->accept(samples, a, live);
    if (!live) scan();
}

Monitor::~Monitor() {
    if (cancel) *cancel = true;
}
void Monitor::setSource(const Project& p, Scope mode, Selection s) {
    if (p == project && scope == mode && (mode == Scope::Mix || s == selection)) return;
    if (cancel) *cancel = true;
    cancel.reset();
    project = p;
    scope = mode;
    selection = s;
    plot->overview = {};
    plot->range = bounds(project, scope, selection);
}
void Monitor::scan() {
    if (plot->mode != 2 || plot->hasHistory || cancel || plot->range.empty()) return;
    // A bounded set of windows keeps overview cost independent of session length.
    auto token = std::make_shared<std::atomic_bool>(false);
    cancel = token;
    auto* job = new QFutureWatcher<QImage>(this);
    connect(job, &QFutureWatcherBase::finished, this, [this, job, token] {
        if (!*token) {
            plot->overview = job->result();
            plot->update();
        }
        job->deleteLater();
    });
    job->setFuture(QtConcurrent::run([plan = Engine(project, monitorRate, scope, selection), token] {
        Window samples;
        QImage result(320, 256, QImage::Format_RGB32);
        for (int x = 0; x < result.width(); ++x) {
            if (*token) return QImage();
            Sample center = plan.begin + (plan.end - plan.begin) * (2 * x + 1) / (2 * result.width());
            plan.render(center - fftSize / 2, samples);
            drawColumn(result, x, Analysis(samples));
        }
        return result;
    }));
}
} // namespace neura::ui
