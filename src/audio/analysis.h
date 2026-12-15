// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "engine.h"
#include <array>

namespace neura {
constexpr int fftSize = 8192;
using Window = std::array<Frame, fftSize>;
struct Analysis {
    std::array<float, fftSize / 2> spectrum{};
    double peakL = 0, peakR = 0, rms = 0, frequency = 0;
    explicit Analysis(const Window& samples);
};
} // namespace neura
