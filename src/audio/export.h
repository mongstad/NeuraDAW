// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "engine.h"
#include <functional>

namespace neura {
struct ExportOptions {
    Scope scope = Scope::Mix;
    Selection selection;
    int rate = 48000;
    int quality = 1;
};
struct ExportResult {
    QString error;
    bool canceled = false;
    float peak = 0;
};
QStringList qualities(QString format);
ExportResult exportAudio(const Project&, const QString& path, ExportOptions,
                         std::function<bool(int)> progress = {});
} // namespace neura
