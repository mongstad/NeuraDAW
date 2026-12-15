// SPDX-License-Identifier: GPL-3.0-only
#include "engine.h"
#include <cmath>
#include <numbers>

namespace neura {
namespace {
constexpr double tau = 2 * std::numbers::pi;
inline double sine(double cycles) {
    return std::sin(tau * cycles);
}
inline double smooth(double x) {
    x = std::clamp(x, 0., 1.);
    return x * x * (3 - 2 * x);
}
// Avalanche both halves of the counter so hour-long streams do not wrap at 2^32.
double noise(quint64 i, quint32 seed) {
    quint32 x = quint32(i) ^ (quint32(i >> 32) * 0x9e3779b9U) ^ (seed * 0x85ebca6bU);
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return double(x) / 2147483648. - 1.;
}
double colored(Sample i, quint32 seed, int first) {
    double sum = 0;
    for (int b = first; b < 13; ++b) {
        const auto n = i >> b;
        const auto fraction = double(i & ((1 << b) - 1)) / (1 << b);
        seed += 0x9e3779b9U;
        const double a = noise(n, seed);
        sum += a + fraction * (noise(n + 1, seed) - a);
    }
    return sum / 6.;
}
double protect(double x) {
    // Unity through the linear region, then a continuous soft knee below full scale.
    if (std::abs(x) <= .8) return x;
    return std::copysign(.8 + .18 * std::tanh((std::abs(x) - .8) / .18), x);
}
double cycles(double from, double to, double t, double duration) {
    return t * (from + .5 * (to - from) * t / duration);
}
} // namespace

double dbGain(double db) {
    return std::pow(10., db / 20);
}
double decibels(double amplitude) {
    return 20 * std::log10(std::max(1e-6, amplitude));
}

Voice::Voice(const Clip& clip, int rate, double trackGain, double trackPan)
    : start(frameAt(clip.start, rate)), length(frameAt(clip.end(), rate) - start), c(clip), step(1. / rate) {
    double gain = dbGain(c.gain + trackGain);
    left = gain * (1 - std::max(0., c.pan)) * (1 - std::max(0., trackPan));
    right = gain * (1 + std::min(0., c.pan)) * (1 + std::min(0., trackPan));
    attack = std::clamp(c.fadeIn, .005, c.duration * .5);
    release = std::clamp(c.fadeOut, .005, c.duration * .5);
    const int cap = c.kind == Kind::Harmonics ? c.partials : 48;
    harmonics = std::min(cap, int(.48 * rate / std::max(c.hz, c.endHz)));
}

Frame Voice::at(Sample local) const {
    if (local < 0 || local >= length) return {};
    const double t = local * step;
    const double ph = cycles(c.hz, c.endHz, t, c.duration);
    const double beat = cycles(c.beat, c.endBeat, t, c.duration);
    double l = 0, r = 0;
    switch (c.kind) {
    case Kind::Sine:
    case Kind::Sweep:
        l = r = sine(ph);
        break;
    case Kind::Binaural:
        l = sine(ph);
        r = sine(ph + beat);
        break;
    case Kind::Monaural:
        l = r = .5 * (sine(ph) + sine(ph + beat));
        break;
    case Kind::Pulse:
        l = r = sine(ph) * smooth(.5 + 1.8 * sine(beat));
        break;
    case Kind::Triangle:
    case Kind::Saw:
    case Kind::Square:
    case Kind::Harmonics: {
        const bool odd = c.kind == Kind::Square || c.kind == Kind::Triangle;
        for (int k = 1; k <= harmonics; k += odd ? 2 : 1) {
            double a = 1. / k;
            if (c.kind == Kind::Triangle) a *= (k % 4 == 1 ? 1. : -1.) / k;
            l += a * sine(k * ph);
        }
        if (!odd) l *= .55;
        r = l;
        break;
    }
    case Kind::White:
        l = noise(local, c.seed);
        r = noise(local, c.seed + 990001);
        break;
    case Kind::Pink:
    case Kind::Ocean: {
        bool sea = c.kind == Kind::Ocean;
        l = colored(local, c.seed, sea ? 2 : 0);
        r = colored(local, c.seed + 990001, sea ? 2 : 0);
        if (sea) {
            const double swell = t * .085 + .18 * sine(.027 * t) + noise(0, c.seed);
            l *= .56 + .32 * sine(swell) + .12 * sine(.213 * t);
            r *= .56 + .32 * sine(swell - .06) + .12 * sine(.187 * t);
        }
        break;
    }
    case Kind::Chimes: {
        constexpr double scale[] = {1, 1.125, 1.25, 1.5, 5. / 3., 2, 2.25, 2.5, 3};
        const int slot = int(t / 2.5);
        for (int i = std::max(0, slot - 3); i <= slot; ++i) {
            double onset = i * 2.5 + .95 * (1 + noise(i, c.seed));
            double age = t - onset;
            if (age <= 0) continue;
            double ratio = scale[int((1 + noise(i, c.seed + 1)) * 4.5)];
            if (ratio > harmonics) ratio = 1;
            const double a = ratio * (ph - cycles(c.hz, c.endHz, onset, c.duration));
            double tone = sine(a);
            if (ratio * 2.01 <= harmonics) tone += .34 * std::exp(-age) * sine(2.01 * a);
            tone *= smooth(age / .016) * std::exp(-.92 * age) * smooth((8 - age) / .5);
            const double side = .65 * noise(i, c.seed + 2);
            l += tone * (1 + side) * .62;
            r += tone * (1 - side) * .62;
        }
        break;
    }
    case Kind::Pad: {
        double root = .48 * sine(ph);
        double fifth = harmonics >= 2 ? .23 * sine(1.5 * ph + .09 * sine(.041 * t)) : 0;
        l = root + fifth + .29 * sine(ph * .998 + .07 * sine(.1 * t));
        r = root + fifth + .29 * sine(ph * 1.002 - .07 * sine(.09 * t));
        break;
    }
    case Kind::Count:
        break;
    }
    double envelope = smooth(t / attack) * smooth((length - 1 - local) * step / release);
    if (c.modDepth) envelope *= 1 - c.modDepth * (.5 - .5 * sine(c.modRate * t));
    if (c.gainChange) envelope *= dbGain(c.gainChange * t / c.duration);
    return {float(l * left * envelope), float(r * right * envelope)};
}

Engine::Engine(const Project& p, int rate, Scope scope, Selection sel) {
    auto range = bounds(p, scope, sel);
    begin = frameAt(range.start, rate);
    end = frameAt(range.end, rate);
    master = dbGain(p.master);
    const bool solo = std::any_of(p.tracks.begin(), p.tracks.end(), [](auto& t) { return t.solo; });
    for (int ti = 0; ti < p.tracks.size(); ++ti) {
        auto& t = p.tracks[ti];
        if (scope == Scope::Mix ? (t.mute || (solo && !t.solo)) : ti != sel.track) continue;
        for (int ci = 0; ci < t.clips.size(); ++ci)
            if (scope != Scope::Clip || ci == sel.clip) voices.emplace_back(t.clips[ci], rate, t.gain, t.pan);
    }
}

float Engine::render(Sample first, std::span<Frame> output) const {
    std::fill(output.begin(), output.end(), Frame{});
    for (auto& v : voices) {
        const Sample stop = std::min<Sample>(v.start + v.length - first, output.size());
        for (Sample i = std::max<Sample>(0, v.start - first); i < stop; ++i) {
            const auto sample = v.at(first + i - v.start);
            output[i].l += sample.l;
            output[i].r += sample.r;
        }
    }
    float peak = 0;
    for (auto& frame : output) {
        frame.l *= master;
        frame.r *= master;
        peak = std::max({peak, std::abs(frame.l), std::abs(frame.r)});
        frame.l = protect(frame.l);
        frame.r = protect(frame.r);
    }
    return peak;
}
} // namespace neura
