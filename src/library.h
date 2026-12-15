// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "project.h"

namespace neura {
struct Frequency {
    QString group, name, note;
    double low, high;
    double midpoint() const { return .5 * (low + high); }
    bool operator==(const Frequency&) const = default;
};
QList<Frequency> references();
QList<Clip> presets();
struct Library {
    QList<Clip> sounds;
    QList<Frequency> frequencies;
    static Library load(const QString& path);
    void save(const QString& path) const;
    bool operator==(const Library&) const = default;
};
} // namespace neura
