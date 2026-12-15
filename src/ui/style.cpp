// SPDX-License-Identifier: GPL-3.0-only
#include "style.h"
#include <QApplication>
#include <QFontDatabase>
#include <QPainterPath>
#include <QStyleFactory>
#include <QWheelEvent>
#include <array>

namespace neura::ui {
QColor accent(int index) {
    static const QColor colors[] = {mint,      "#b59aff", "#ffb57e", "#78c6ff",
                                    "#f58ab5", "#ecdb7f", "#9ade90", "#96a3ff"};
    return colors[index % 8];
}
QColor alpha(QColor color, int opacity) {
    color.setAlpha(opacity);
    return color;
}
QFont font(int size, int weight, bool mono) {
    QFont f;
    f.setFamilies(mono ? QStringList{"Adwaita Mono", "DejaVu Sans Mono", "monospace"}
                       : QStringList{"Inter", "Noto Sans", "Arial", "sans-serif"});
    f.setPixelSize(size);
    f.setWeight(QFont::Weight(weight));
    return f;
}
QString num(double n, int precision) {
    QString s = QString::number(n, 'f', precision);
    if (s.contains('.')) {
        while (s.endsWith('0'))
            s.chop(1);
        if (s.endsWith('.')) s.chop(1);
    }
    return s;
}
QString db(double n) {
    return (n > 0 ? "+" : "") + num(n, 1) + " dB";
}
QString clockText(double seconds, bool fraction) {
    const int ms = qRound(seconds * 1000);
    auto digits = [](int i, int width = 2) { return QString("%1").arg(i, width, 10, QChar('0')); };
    QString s = digits(ms / 60000 % 60) + ":" + digits(ms / 1000 % 60);
    if (ms >= 3600000) s = digits(ms / 3600000) + ":" + s;
    if (fraction) s += "." + digits(ms % 1000, 3);
    return s;
}

QIcon icon(QString name, QColor color, int size) {
    QPixmap pix(size * 3, size * 3);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 8., size / 8.);
    p.setPen(QPen(color, 1.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto path = [&](QPolygonF pts) { p.drawPolyline(pts); };
    auto rect = [&](double x, double y, double w, double h, double r = 2) {
        p.drawRoundedRect(QRectF(x, y, w, h), r, r);
    };
    if (name == "logo") {
        p.translate(12, 12);
        for (int i = 0; i < 6; ++i) {
            p.setPen(QPen(i < 3 ? mint : QColor("#91abff"), 1.35));
            p.drawEllipse(QRectF(-4.25, -11, 8.5, 14));
            p.rotate(60);
        }
    } else if (name == "play") {
        p.setBrush(color);
        p.drawPolygon(QPolygonF{{6, 3}, {20, 12}, {6, 21}});
    } else if (name == "pause") {
        p.setBrush(color);
        rect(5, 4, 4, 16, 1);
        rect(15, 4, 4, 16, 1);
    } else if (name == "stop") {
        p.setBrush(color);
        rect(5, 5, 14, 14);
    } else if (name == "back") {
        p.setBrush(color);
        p.drawPolygon(QPolygonF{{18, 5}, {8, 12}, {18, 19}});
        p.drawLine(5, 5, 5, 19);
    } else if (name == "loop") {
        path({{15, 2}, {19, 6}, {15, 10}});
        path({{19, 6}, {6, 6}, {3, 9}, {3, 12}});
        path({{9, 22}, {5, 18}, {9, 14}});
        path({{5, 18}, {18, 18}, {21, 15}, {21, 12}});
    } else if (name == "plus" || name == "minus") {
        p.drawLine(5, 12, 19, 12);
        if (name == "plus") p.drawLine(12, 5, 12, 19);
    } else if (name == "undo" || name == "redo") {
        if (name == "redo") {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        path({{8, 4}, {3, 9}, {8, 14}});
        QPainterPath c;
        c.moveTo(4, 9);
        c.lineTo(14, 9);
        c.cubicTo(22, 9, 22, 19, 16, 20);
        p.drawPath(c);
    } else if (name == "save") {
        path({{3, 3}, {17, 3}, {21, 7}, {21, 21}, {3, 21}, {3, 3}});
        rect(7, 13, 10, 8, 1);
        path({{7, 3}, {7, 8}, {15, 8}, {15, 3}});
    } else if (name == "folder") {
        path({{3, 19}, {2, 5}, {9, 5}, {11, 8}, {20, 8}, {20, 11}});
        path({{3, 19}, {6, 11}, {22, 11}, {19, 19}, {3, 19}});
    } else if (name == "export") {
        path({{3, 15}, {3, 20}, {21, 20}, {21, 15}});
        path({{12, 3}, {12, 15}});
        path({{7, 8}, {12, 3}, {17, 8}});
    } else if (name == "down")
        path({{6, 9}, {12, 15}, {18, 9}});
    else if (name == "speaker") {
        path({{3, 9}, {7, 9}, {12, 5}, {12, 19}, {7, 15}, {3, 15}, {3, 9}});
        p.drawArc(10, 7, 7, 10, -65 * 16, 130 * 16);
        p.drawArc(9, 3, 12, 18, -60 * 16, 120 * 16);
    } else if (name == "fit") {
        path({{8, 5}, {3, 5}, {3, 19}, {8, 19}});
        path({{16, 5}, {21, 5}, {21, 19}, {16, 19}});
        p.drawLine(7, 12, 17, 12);
    } else if (name == "duplicate") {
        rect(8, 8, 13, 13);
        path({{5, 16}, {3, 16}, {3, 3}, {16, 3}, {16, 5}});
    } else if (name == "trash") {
        path({{5, 6}, {6, 21}, {18, 21}, {19, 6}});
        p.drawLine(3, 6, 21, 6);
        p.drawLine(9, 3, 15, 3);
        p.drawLine(10, 10, 10, 17);
        p.drawLine(14, 10, 14, 17);
    } else if (name == "library") {
        rect(3, 4, 4, 16, 1);
        rect(10, 4, 3, 16, 1);
        p.drawLine(17, 5, 21, 19);
    } else if (name == "settings") {
        for (int i = 0; i < 3; i++) {
            int y = 5 + 7 * i, x = (i == 1 ? 15 : 9);
            p.drawLine(3, y, x - 3, y);
            p.drawLine(x + 3, y, 21, y);
            p.drawEllipse(QPoint(x, y), 2, 2);
        }
    } else if (name == "bookmark")
        path({{5, 21}, {5, 3}, {19, 3}, {19, 21}, {12, 16}, {5, 21}});
    else if (name == "keys") {
        rect(2, 5, 20, 14);
        p.drawLine(8, 15, 16, 15);
        for (int i = 6; i <= 18; i += 4)
            p.drawPoint(i, 10);
    } else if (name == "snap") {
        path({{4, 4},
              {4, 14},
              {6, 18},
              {10, 20},
              {14, 20},
              {18, 18},
              {20, 14},
              {20, 4},
              {15, 4},
              {15, 13},
              {14, 15},
              {10, 15},
              {9, 13},
              {9, 4},
              {4, 4}});
        p.drawLine(4, 9, 9, 9);
        p.drawLine(15, 9, 20, 9);
    } else if (name == "menu") {
        for (int i = 5; i < 21; i += 7)
            p.drawLine(4, i, 20, i);
    } else {
        for (int i = 0; i < 7; ++i) {
            int h = std::array{2, 5, 9, 4, 7, 4, 1}[i];
            p.drawLine(3 + i * 3, 12 - h, 3 + i * 3, 12 + h);
        }
    }
    p.end();
    pix.setDevicePixelRatio(3);
    return QIcon(pix);
}
void setupStyle() {
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QApplication::setFont(font(13));
    QPalette palette;
    palette.setColor(QPalette::Window, panel);
    palette.setColor(QPalette::WindowText, foreground);
    palette.setColor(QPalette::Base, ink);
    palette.setColor(QPalette::AlternateBase, panel);
    palette.setColor(QPalette::Button, QColor("#242a35"));
    palette.setColor(QPalette::ButtonText, foreground);
    palette.setColor(QPalette::Text, foreground);
    palette.setColor(QPalette::Highlight, mint);
    palette.setColor(QPalette::HighlightedText, ink);
    palette.setColor(QPalette::PlaceholderText, dim);
    palette.setColor(QPalette::Disabled, QPalette::Text, dim);
    QApplication::setPalette(palette);
    qApp->setStyleSheet(R"(
        QToolTip { background: #303747; color: #f0f5ff; padding: 6px; border: 1px solid #485061; }
        QPushButton { background: #242a35; color: #e7edf8; border: 1px solid #353c4b;
                      border-radius: 7px; padding: 6px 10px; font-weight: 550; }
        QPushButton[look="plain"], QPushButton[look="tab"] { background: transparent; border-color: transparent; color: #aab4c6; padding: 5px; }
        QPushButton:hover, QPushButton[look="plain"]:hover, QPushButton[look="tab"]:hover { background: #303745; color: white; }
        QPushButton:pressed { background: #3b4554; }
        QPushButton:checked { background: #26423f; color: #80ebca; border-color: #365c54; }
        QPushButton[look="tab"]:checked { background: #2b333e; color: #f6f7ff; }
        QPushButton[look="primary"], QPushButton[look="circle"] { background: #75e6c2; color: #0d2621; border: none; font-weight: 650; }
        QPushButton[look="primary"]:hover, QPushButton[look="circle"]:hover { background: #9eefd5; }
        QPushButton[look="circle"] { border-radius: 21px; padding: 0; }
        QPushButton:disabled { color: #636f82; }
        QPushButton:focus { border: 1px solid #83a7bf; }
        QLineEdit, QComboBox, QAbstractSpinBox, QListWidget, QTreeWidget {
            background: #12161e; color: #edf2fa; border: 1px solid #323946; border-radius: 6px;
            padding: 6px 8px; selection-color: #0c2122; selection-background-color: #75e6c2; }
        QComboBox { padding-right: 20px; }
        QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { background: transparent; width: 20px; border: none; }
        QAbstractSpinBox::up-arrow, QAbstractSpinBox::down-arrow { width: 0px; height: 0px; }
        QComboBox::drop-down { border: none; width: 20px; }
        QLineEdit:focus, QComboBox:focus, QAbstractSpinBox:focus { border: 1px solid #60bea5; }
        QLineEdit[look="title"] { font-size: 17px; font-weight: 600; padding: 4px 3px; background: transparent; border-color: transparent; }
        QLineEdit[look="title"]:hover { border-color: #3d4555; }
        QLineEdit[look="title"]:focus { border-color: #75e6c2; }
        QSlider:horizontal { height: 18px; }
        QSlider::groove:horizontal { background: #393f4b; height: 4px; border-radius: 2px; }

        QSlider::handle:horizontal { background: #dbe7ec; width: 12px; margin: -4px 0; border-radius: 6px; }
        QSlider:focus::handle:horizontal { background: #75e6c2; }
        QMenu, QComboBox QAbstractItemView { background: #222834; border: 1px solid #3b4554; color: #ecf2fa; padding: 5px; }
        QMenu::item { padding: 6px 24px 6px 12px; border-radius: 4px; }
        QMenu::item:selected, QComboBox QAbstractItemView::item:selected { background: #344751; color: #c4f9eb; }
        QMenu::separator { height: 1px; background: #363c48; margin: 5px; }
        QScrollArea { border: none; }
        QScrollBar { background: #13171e; width: 10px; height: 10px; }
        QScrollBar::handle { background: #3a4350; border-radius: 4px; min-width: 24px; min-height: 24px; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0px; height: 0px; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
        QTreeWidget { padding: 3px; }
        QTreeWidget::item { padding: 5px 2px; border-radius: 4px; }
        QTreeWidget::item:selected { color: #9bf5d6; background: #26423f; }
    )");
}

QPushButton* button(QString symbol, QString text, QString tip, QString style) {
    auto* b = new QPushButton(text);
    b->setProperty("look", style);
    if (!symbol.isEmpty()) {
        b->setIcon(icon(symbol, style == "primary" || style == "circle" ? ink : foreground));
        b->setIconSize(QSize(18, 18));
    }
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(tip);
    b->setAccessibleName(tip);
    if (text.isEmpty()) b->setFixedSize(32, 32);
    b->setAutoDefault(false);
    return b;
}
QLabel* label(QString text, int size, QColor color, int weight) {
    auto* l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setFont(font(size, weight));
    l->setStyleSheet("color:" + color.name() + "; background: transparent;");
    return l;
}
QWidget* bar(const QString& background, int height) {
    auto* w = new QWidget;
    w->setObjectName("bar");
    w->setStyleSheet("#bar {background:" + background + ";}");
    if (height) w->setFixedHeight(height);
    return w;
}
QWidget* divider(bool vertical) {
    auto* w = bar(line.name());
    if (vertical)
        w->setFixedWidth(1);
    else
        w->setFixedHeight(1);
    return w;
}
QHBoxLayout* row(QWidget* parent, int margin, int spacing) {
    auto* l = new QHBoxLayout(parent);
    l->setContentsMargins(margin, 0, margin, 0);
    l->setSpacing(spacing);
    return l;
}
QVBoxLayout* column(QWidget* parent, int margin, int spacing) {
    auto* l = new QVBoxLayout(parent);
    l->setContentsMargins(margin, margin, margin, margin);
    l->setSpacing(spacing);
    return l;
}
QDoubleSpinBox* numeric(double min, double max, double step, int decimals, QString suffix) {
    class Field : public QDoubleSpinBox {
        void paintEvent(QPaintEvent* e) override {
            QDoubleSpinBox::paintEvent(e);
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(muted, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.translate(width() - 11, height() / 2);
            p.drawPolyline(QPolygon{{-3, -5}, {0, -8}, {3, -5}});
            p.drawPolyline(QPolygon{{-3, 5}, {0, 8}, {3, 5}});
        }
        void wheelEvent(QWheelEvent* e) override {
            if (hasFocus())
                QDoubleSpinBox::wheelEvent(e);
            else
                e->ignore();
        }
    };
    auto* box = new Field;
    box->setDecimals(decimals);
    box->setRange(min, max);
    box->setSingleStep(step);
    box->setSuffix(suffix);
    box->setKeyboardTracking(false);
    box->setMinimumWidth(0);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    box->setFocusPolicy(Qt::StrongFocus);
    return box;
}
QComboBox* combo(QStringList options) {
    class Choice : public QComboBox {
        void paintEvent(QPaintEvent* e) override {
            QComboBox::paintEvent(e);
            QPainter p(this);
            icon("down", muted).paint(&p, width() - 23, (height() - 15) / 2, 15, 15);
        }
        void wheelEvent(QWheelEvent* ev) override { ev->ignore(); }
    };
    auto* b = new Choice;
    b->addItems(options);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
QSlider* slider(int lo, int hi, int value) {
    class Level : public QSlider {
      public:
        Level() : QSlider(Qt::Horizontal) {}
        void paintEvent(QPaintEvent*) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const int x = 6 + QStyle::sliderPositionFromValue(minimum(), maximum(), value(), width() - 12);
            int y = height() / 2;
            p.setPen(QPen(QColor("#414959"), 4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(6, y, width() - 6, y);
            p.setPen(QPen(mint, 4, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(6, y, x, y);
            p.setPen(Qt::NoPen);
            p.setBrush(hasFocus() ? mint : foreground);
            if (hasFocus()) p.drawEllipse(QPoint(x, y), 8, 8);
            p.setBrush(foreground);
            p.drawEllipse(QPoint(x, y), 6, 6);
        }
        void wheelEvent(QWheelEvent* e) override {
            if (hasFocus())
                QSlider::wheelEvent(e);
            else
                e->ignore();
        }
    };
    auto* s = new Level;
    s->setFocusPolicy(Qt::StrongFocus);
    s->setRange(lo, hi);
    s->setValue(value);
    return s;
}
} // namespace neura::ui
