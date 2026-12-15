// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "project.h"
#include <QBoxLayout>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>

namespace neura::ui {
inline const QColor mint("#75e6c2"), ink("#101319"), panel("#191d25"), line("#2b303a"), foreground("#eef2f9"),
    muted("#9ca7ba"), dim("#78859c");
QColor accent(int index);
QColor alpha(QColor color, int opacity);
QFont font(int size, int weight = 500, bool mono = false);
QString clockText(double seconds, bool fraction = false);
QString num(double n, int precision = 3);
QString db(double n);
QIcon icon(QString name, QColor color = foreground, int size = 20);
void setupStyle();
QPushButton* button(QString symbol, QString text, QString tip, QString style = "plain");
QLabel* label(QString text, int size = 13, QColor color = foreground, int weight = 500);
QWidget* bar(const QString& background, int height = 0);
QWidget* divider(bool vertical = true);
QHBoxLayout* row(QWidget* parent = nullptr, int margin = 0, int spacing = 8);
QVBoxLayout* column(QWidget* parent = nullptr, int margin = 0, int spacing = 8);
QDoubleSpinBox* numeric(double min, double max, double step, int decimals, QString suffix = {});
QComboBox* combo(QStringList options);
QSlider* slider(int lo, int hi, int value);
} // namespace neura::ui
