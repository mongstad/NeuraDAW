// SPDX-License-Identifier: GPL-3.0-only
#include "timeline.h"
#include "audio/engine.h"
#include <QJsonDocument>
#include <QMouseEvent>
#include <QPainterPath>
#include <QScrollBar>
#include <cmath>
#include <numeric>

namespace neura::ui {
Timeline::Timeline() {
    setFrameShape(NoFrame);
    setFocusPolicy(Qt::StrongFocus);
    viewport()->setMouseTracking(true);
    setAccessibleName("Arrangement timeline");
    setMinimumHeight(170);
    setObjectName("timeline");
}
double Timeline::x(double time) const {
    return head + time * scale - horizontalScrollBar()->value();
}
double Timeline::timeAt(int px) const {
    return std::clamp((px - head + horizontalScrollBar()->value()) / scale, 0., maxTime);
}
void Timeline::setProject(const Project& p, Selection s) {
    project = p;
    selection = s;
    layoutTracks();
}
void Timeline::setCursorTime(double s, bool follow) {
    cursorTime = s;
    if (follow && (x(s) < head || x(s) > viewport()->width() - 4))
        horizontalScrollBar()->setValue(int(s * scale) - 12);
    viewport()->update();
}
void Timeline::zoom(double factor) {
    const double reference =
        std::clamp(x(cursorTime), double(head), double(std::max(head, viewport()->width())));
    zoomLevel = std::clamp(zoomLevel * factor, .25, 100000.);
    layoutTracks();
    horizontalScrollBar()->setValue(qRound(cursorTime * scale - (reference - head)));
}
void Timeline::fit() {
    zoomLevel = 1;
    layoutTracks();
}
void Timeline::layoutTracks() {
    int width = std::max(15, viewport()->width() - head);
    double seconds = project.duration() > 0 ? project.duration() : 120;
    scale = std::min(2000., zoomLevel * (width - 14.) / seconds);
    scale = std::max(.0001, scale);
    horizontalScrollBar()->setRange(0, std::max(0, int(seconds * scale) + 14 - width));
    horizontalScrollBar()->setPageStep(width);
    horizontalScrollBar()->setSingleStep(50);
    lanes.clear();
    int y = 0;
    laneHeight = std::clamp(
        (viewport()->height() - ruler) / int(std::max<qsizetype>(4, project.tracks.size())), 86, 134);
    for (auto& track : std::as_const(project.tracks)) {
        auto& clips = track.clips;
        QList<int> order(clips.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(),
                         [&](int a, int b) { return clips[a].start < clips[b].start; });
        Lane lane{y, laneHeight, QList<int>(clips.size())};
        QList<double> ends;
        for (int ci : order) {
            int n = 0;
            while (n < ends.size() && ends[n] > clips[ci].start + 1e-8)
                ++n;
            if (n == ends.size()) ends.append(0);
            ends[n] = clips[ci].end();
            lane.slotsByClip[ci] = n;
        }
        lane.height = laneHeight * std::max(1, int(ends.size()));
        lanes.append(lane);
        y += lane.height;
    }
    verticalScrollBar()->setRange(0, std::max(0, y + ruler - viewport()->height()));
    verticalScrollBar()->setPageStep(viewport()->height() - ruler);
    verticalScrollBar()->setSingleStep(laneHeight / 2);
    viewport()->update();
}
void Timeline::resizeEvent(QResizeEvent* e) {
    QAbstractScrollArea::resizeEvent(e);
    layoutTracks();
}
int Timeline::trackAt(int y) const {
    if (y < ruler) return -1;
    y += verticalScrollBar()->value() - ruler;
    for (int i = 0; i < lanes.size(); ++i)
        if (y < lanes[i].top + lanes[i].height) return i;
    return -1;
}
QRectF Timeline::clipRect(Selection s) const {
    const auto& clip = project.tracks[s.track].clips[s.clip];
    const auto& lane = lanes[s.track];
    const int top = ruler + lane.top + laneHeight * lane.slotsByClip[s.clip] - verticalScrollBar()->value();
    return {x(clip.start) + 2, top + 5., std::max(5., clip.duration * scale - 4), laneHeight - 10.};
}
Selection Timeline::hit(QPoint pos) const {
    const int t = trackAt(pos.y());
    if (t >= 0 && pos.x() >= head) {
        for (int c = project.tracks[t].clips.size() - 1; c >= 0; --c)
            if (clipRect({t, c}).contains(pos)) return {t, c};
    }
    return {t, -1};
}
void Timeline::drawHeader(QPainter& p, int index, int y) {
    const auto& t = project.tracks[index];
    const auto color = accent(t.color);
    const bool active = index == selection.track;
    const int h = lanes[index].height;
    p.fillRect(0, y, head, h, active ? QColor("#212731") : panel);
    p.fillRect(0, y + 1, 3, h - 1, color);
    if (active) p.fillRect(3, y + 1, head - 3, h - 1, alpha(color, 8));
    y = std::max(y, ruler);
    const int first = y + (laneHeight - 74) / 2;
    p.setFont(ui::font(11, 600, true));
    p.setPen(color);
    p.drawText(QRect(15, first, 24, 24), Qt::AlignVCenter, QString("%1").arg(index + 1, 2, 10, QChar('0')));
    p.setPen(foreground);
    p.setFont(ui::font(14, 600));
    p.drawText(QRect(42, first, 147, 24), Qt::AlignVCenter,
               p.fontMetrics().elidedText(t.name, Qt::ElideRight, 145));
    p.setFont(ui::font(11, 650));
    for (int i = 0; i < 2; ++i) {
        bool on = i ? t.solo : t.mute;
        QRectF b(16 + i * 29, first + 36, 24, 22);
        p.setBrush(on ? (i ? mint : accent(2)) : QColor("#292f3b"));
        p.setPen(QPen(on ? Qt::transparent : QColor("#394251")));
        p.drawRoundedRect(b, 4, 4);
        p.setPen(on ? ink : muted);
        p.drawText(b, Qt::AlignCenter, i ? "S" : "M");
    }
    p.setPen(QPen(QColor("#444e60"), 4, Qt::SolidLine, Qt::RoundCap));
    int barY = first + 47;
    p.drawLine(83, barY, 176, barY);
    p.setPen(QPen(color, 3, Qt::SolidLine, Qt::RoundCap));
    const int pos = 83 + qRound((t.gain + 72) / 78 * 93);
    p.drawLine(83, barY, pos, barY);
    p.setBrush(foreground);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPoint(pos, barY), 5, 5);
    p.setPen(muted);
    p.setFont(ui::font(10, 500, true));
    p.drawText(QRect(82, barY + 5, 96, 17), Qt::AlignRight | Qt::AlignVCenter, db(t.gain));
}

void Timeline::drawClip(QPainter& p, QRectF rect, const Clip& clip, QColor color, bool active) {
    p.save();
    QPainterPath outline;
    const QRectF visible = rect.intersected(
        QRectF(head - 16, -160, viewport()->width() - head + 32, viewport()->height() + 320));
    outline.addRoundedRect(visible, 6, 6);
    auto bg = QLinearGradient(rect.topLeft(), rect.bottomLeft());
    bg.setColorAt(0, alpha(color, active ? 72 : 45));
    bg.setColorAt(1, alpha(color, active ? 33 : 20));
    p.fillPath(outline, bg);
    p.setPen(QPen(alpha(color, active ? 255 : 119), active ? 1.7 : 1.));
    p.setBrush(Qt::NoBrush);
    p.drawPath(outline);
    p.setClipPath(outline, Qt::IntersectClip);
    const double left = std::max(rect.left(), double(head));
    const double right = std::min(rect.right(), double(viewport()->width()));
    const double center = rect.center().y() + 10;
    const double amplitude = (rect.height() - 32) * .5;
    if (right > left) {
        // Each bin measures a stratified set of samples from the actual generator.
        int bins = std::clamp(int(std::ceil(rect.width() / 2)), 2, 1800);
        Clip keyClip = clip;
        keyClip.name.clear();
        keyClip.start = 0;
        auto key = QJsonDocument(encode(keyClip)).toJson(QJsonDocument::Compact) + QByteArray::number(bins);
        auto* values = cache.object(key);
        if (!values) {
            values = new QList<float>(bins);
            Voice voice(keyClip, monitorRate);
            float peak = 1e-6;
            for (int j = 0; j < bins; ++j) {
                float power = 0;
                for (int i = 0; i < 40; ++i) {
                    const double offset = (i + .5 + .43 * std::sin(7.21 * i + 3.97 * j)) / 40.;
                    Frame sample = voice.at(Sample((j + offset) * voice.length / bins));
                    power += sample.l * sample.l + sample.r * sample.r;
                }
                (*values)[j] = std::sqrt(power / 80);
                peak = std::max(peak, (*values)[j]);
            }
            for (auto& v : *values)
                v /= peak;
            cache.insert(key, values, bins);
        }
        p.setPen(QPen(alpha(color, active ? 231 : 205), 1.35, Qt::SolidLine, Qt::RoundCap));
        for (double px = std::floor(left) + 1.5; px < right - 1; px += 2) {
            auto j = std::min(bins - 1, int((px - rect.x()) * bins / rect.width()));
            double h = std::max(.35, amplitude * (*values)[j]);
            p.drawLine(QPointF(px, center - h), QPointF(px, center + h));
        }
        p.setPen(color.lighter(121));
        p.setFont(ui::font(12, 600));
        QString tag = hasPitch(clip.kind) ? num(clip.hz) + " Hz" : "";
        if (hasBeat(clip.kind)) tag += "  ·  " + num(clip.beat) + " Hz";
        bool show = !tag.isEmpty() && right - left > p.fontMetrics().horizontalAdvance(clip.name + tag) + 45;
        double avail = right - left - 20 - (show ? p.fontMetrics().horizontalAdvance(tag) + 10 : 0);
        if (avail > 10)
            p.drawText(QRectF(left + 10, rect.top() + 3, avail, 21), Qt::AlignVCenter,
                       p.fontMetrics().elidedText(clip.name, Qt::ElideRight, int(avail)));
        if (show) {
            p.setFont(ui::font(11, 500, true));
            p.setPen(color);
            p.drawText(QRectF(left, rect.top() + 3, right - left - 10, 21), Qt::AlignRight | Qt::AlignVCenter,
                       tag);
        }
        if (active && rect.width() > 20) {
            p.setPen(QPen(color.lighter(), 2.5, Qt::SolidLine, Qt::RoundCap));
            for (double px : {rect.left() + 4, rect.right() - 4})
                p.drawLine(QPointF(px, center - 9), QPointF(px, center + 9));
        }
    }
    p.restore();
}
void Timeline::paintEvent(QPaintEvent*) {
    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing);
    int w = viewport()->width(), h = viewport()->height();
    p.fillRect(viewport()->rect(), ink);
    p.fillRect(0, 0, w, ruler, QColor("#171b23"));
    p.setFont(ui::font(11, 550, true));
    double tick = 1;
    for (double d : {.01, .02,  .05,  .1,   .2,   .5,    1.,    2.,    5.,     10.,    15.,   30.,
                     60., 120., 300., 600., 900., 1800., 3600., 7200., 14400., 28800., 86400.}) {
        tick = d;
        if (d * scale > 68) break;
    }
    p.save();
    p.setClipRect(head, 0, w - head, h);
    for (int i = int(timeAt(head) / tick); x(i * tick) < w; ++i) {
        int px = qRound(x(i * tick));
        p.setPen(line);
        p.drawLine(px, ruler, px, h);
        p.setPen(muted);
        const QString stamp = clockText(i * tick, tick < 1);
        if (px + 6 + p.fontMetrics().horizontalAdvance(stamp) < w) p.drawText(px + 6, 21, stamp);
        for (int j = 1; j < 4; ++j) {
            int sub = qRound(x((i + j * .25) * tick));
            p.setPen(QColor("#373d4a"));
            p.drawLine(sub, ruler - 6, sub, ruler);
            p.setPen(QColor("#191e27"));
            p.drawLine(sub, ruler, sub, h);
        }
    }
    p.restore();
    p.setPen(dim);
    p.setFont(ui::font(11, 600));
    p.drawText(16, 21, "TRACKS");
    p.drawText(QRect(80, 0, head - 98, ruler), Qt::AlignRight | Qt::AlignVCenter,
               QString::number(project.tracks.size()));
    p.setClipRect(0, ruler, w, h - ruler);
    for (int i = 0; i < lanes.size(); ++i) {
        int y = ruler + lanes[i].top - verticalScrollBar()->value();
        int bottom = y + lanes[i].height;
        if (bottom < ruler || y > h) continue;
        p.save();
        p.setClipRect(0, y, w, lanes[i].height, Qt::IntersectClip);
        drawHeader(p, i, y);
        p.setClipRect(head, y, w - head, lanes[i].height, Qt::IntersectClip);
        if (i == target) p.fillRect(head, y, w, lanes[i].height, alpha(mint, 18));
        const auto& t = project.tracks[i];
        if (t.mute) p.setOpacity(.38);
        for (int j = 0; j < t.clips.size(); ++j) {
            auto r = clipRect({i, j});
            if (r.right() >= head && r.left() < w && r.bottom() >= ruler && r.top() < h)
                drawClip(p, r, t.clips[j], accent(t.color), selection == Selection{i, j});
        }
        if (t.clips.isEmpty()) {
            p.setFont(ui::font(13));
            p.setPen(dim);
            p.drawText(QRect(head + 20, y, w - head - 40, laneHeight), Qt::AlignCenter,
                       "Double-click to add a sound");
        }
        p.restore();
        p.setPen(line);
        p.drawLine(0, bottom - 1, w, bottom - 1);
    }
    p.setClipping(false);
    p.setPen(line);
    p.drawLine(head - 1, 0, head - 1, h);
    p.drawLine(0, ruler - 1, w, ruler - 1);
    int px = qRound(x(cursorTime));
    if (px >= head && px <= w) {
        p.setPen(QPen(foreground, 1.4));
        p.drawLine(px, ruler - 4, px, h);
        p.setBrush(foreground);
        p.drawPolygon(QPolygon{{px - 5, 23}, {px + 5, 23}, {px + 5, 29}, {px, 34}, {px - 5, 29}});
    }
}

void Timeline::mousePressEvent(QMouseEvent* e) {
    anchor = e->pos();
    auto s = hit(anchor);
    if (s.track < 0 && anchor.x() < head) return;
    if (e->button() == Qt::RightButton) {
        if (s.track >= 0) {
            emit selected(s);
            emit context(s, e->globalPosition().toPoint());
        }
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    if (anchor.x() < head) {
        int y = std::max(ruler, ruler + lanes[s.track].top - verticalScrollBar()->value());
        int rel = anchor.y() - y - (laneHeight - 74) / 2;
        auto& t = project.tracks[s.track];
        if (rel >= 31 && rel <= 64 && anchor.x() >= 14 && anchor.x() <= 72) {
            if (anchor.x() < 43)
                t.mute = !t.mute;
            else
                t.solo = !t.solo;
            emit changed(project, selection);
        } else if (rel >= 31 && rel <= 64 && anchor.x() > 75) {
            drag = Gain;
            target = s.track;
            mouseMoveEvent(e);
        } else
            emit selected(s);
    } else if (s.clip < 0) {
        if (s.track >= 0) emit selected(s);
        drag = Scrub;
        emit scrubBegin();
        emit seek(timeAt(anchor.x()));
    } else {
        emit selected(s);
        original = project.tracks[s.track].clips[s.clip];
        auto r = clipRect(s);
        const double edge = std::min(8., r.width() * .24);
        drag = anchor.x() < r.left() + edge ? Left : anchor.x() > r.right() - edge ? Right : Move;
    }
}
void Timeline::mouseMoveEvent(QMouseEvent* e) {
    int px = e->pos().x();
    if (drag == None) {
        auto s = hit(e->pos());
        auto shape = Qt::ArrowCursor;
        if (s.clip >= 0) {
            auto r = clipRect(s);
            const double edge = std::min(8., r.width() * .24);
            shape = px < r.left() + edge || px > r.right() - edge ? Qt::SizeHorCursor : Qt::OpenHandCursor;
        } else if (px >= head)
            shape = Qt::CrossCursor;
        viewport()->setCursor(shape);
        return;
    }
    if (drag == Scrub) {
        emit seek(timeAt(px));
        return;
    }
    if (drag == Gain) {
        auto& t = project.tracks[target];
        t.gain = std::clamp(std::round((px - 83) * 78. / 93) - 72, -72., 6.);
        emit hint(t.name + "   " + db(t.gain));
    } else {
        const double delta = (px - anchor.x()) / scale;
        auto rounded = [&](double v) {
            const auto interval = snap > 0 && !(e->modifiers() & Qt::ShiftModifier) ? snap : .001;
            return std::round(v / interval) * interval;
        };
        auto& c = project.tracks[selection.track].clips[selection.clip];
        if (drag == Move) {
            viewport()->setCursor(Qt::ClosedHandCursor);
            c.start = std::clamp(rounded(original.start + delta), 0., maxTime - c.duration);
            target = trackAt(e->pos().y());
        } else if (drag == Left) {
            c.start = std::clamp(rounded(original.start + delta), 0., original.end() - minDuration);
            c.duration = std::max(minDuration, original.end() - c.start);
        } else
            c.duration =
                std::clamp(rounded(original.end() + delta) - c.start, minDuration, maxTime - c.start);
        emit hint(clockText(c.start, true) + "    →    " + clockText(c.end(), true));
    }
    viewport()->update();
}
void Timeline::mouseReleaseEvent(QMouseEvent*) {
    if (drag == Move && target >= 0 && target != selection.track) {
        auto c = project.tracks[selection.track].clips.takeAt(selection.clip);
        selection = {target, int(project.tracks[target].clips.size())};
        project.tracks[target].clips.append(c);
    }
    if (drag == Scrub) emit scrubEnd();
    const bool commit = drag != None && drag != Scrub;
    drag = None;
    target = -1;
    viewport()->unsetCursor();
    if (commit) emit changed(project, selection);
}
void Timeline::mouseDoubleClickEvent(QMouseEvent* e) {
    auto s = hit(e->pos());
    if (s.track >= 0 && s.clip < 0 && e->pos().x() >= head) emit insertAt(s.track, timeAt(e->pos().x()));
}
void Timeline::wheelEvent(QWheelEvent* e) {
    if (e->modifiers() & Qt::ControlModifier)
        zoom(e->angleDelta().y() > 0 ? 1.35 : 1. / 1.35);
    else
        QAbstractScrollArea::wheelEvent(e);
}
void Timeline::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right) {
        emit seek(
            std::clamp(cursorTime + (e->key() == Qt::Key_Left ? -1 : 1) * (snap ? snap : .1), 0., maxTime));
    } else
        QAbstractScrollArea::keyPressEvent(e);
}
} // namespace neura::ui
