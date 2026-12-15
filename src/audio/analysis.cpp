// SPDX-License-Identifier: GPL-3.0-only
#include "analysis.h"
#include <complex>
#include <numbers>

namespace neura {
Analysis::Analysis(const Window& input) {
    // Pack the two real channels into one complex FFT, then separate conjugate pairs.
    std::array<std::complex<double>, fftSize> z;
    constexpr double tau = 2 * std::numbers::pi;
    for (int i = 0, j = 0; i < fftSize; ++i) {
        const auto [l, r] = input[i];
        peakL = std::max(peakL, std::abs(double(l)));
        peakR = std::max(peakR, std::abs(double(r)));
        rms += l * l + r * r;
        z[j] = std::complex<double>(l, r) * (.5 - .5 * std::cos(tau * i / fftSize));
        int bit = fftSize / 2;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
    }
    rms = std::sqrt(rms / (fftSize * 2));
    for (int size = 2; size <= fftSize; size *= 2) {
        auto w = std::polar(1., -tau / size);
        for (int start = 0; start < fftSize; start += size) {
            std::complex<double> phase(1);
            for (int j = start; j < start + size / 2; ++j) {
                auto v = phase * z[j + size / 2];
                z[j + size / 2] = z[j] - v;
                z[j] += v;
                phase *= w;
            }
        }
    }
    int best = 1;
    for (int i = 1; i < fftSize / 2; ++i) {
        spectrum[i] = 2 * std::sqrt(std::norm(z[i]) + std::norm(z[fftSize - i])) / fftSize;
        if (spectrum[i] > spectrum[best]) best = i;
    }
    if (spectrum[best] > 1e-6) {
        double bin = best;
        if (best > 1 && best + 1 < fftSize / 2) {
            const double a = decibels(spectrum[best - 1]), b = decibels(spectrum[best]);
            const double c = decibels(spectrum[best + 1]);
            if (a + c < 2 * b) bin += .5 * (a - c) / (a - 2 * b + c);
        }
        frequency = bin * monitorRate / fftSize;
    }
}
} // namespace neura
