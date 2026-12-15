// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "project.h"
#include <span>
#include <vector>

namespace neura {
struct Frame {
    float l = 0, r = 0;
    bool operator==(const Frame&) const = default;
};
static_assert(sizeof(Frame) == 2 * sizeof(float));
using Sample = qint64;
inline Sample frameAt(double seconds, int rate) {
    return qRound64(seconds * rate);
}
double dbGain(double db);
double decibels(double amplitude);

// Immutable rendering plan. All oscillators and random streams are addressable by frame.
class Voice {
  public:
    Voice(const Clip&, int rate, double trackGain = 0, double trackPan = 0);
    Frame at(Sample local) const;
    Sample start, length;

  private:
    Clip c;
    double step, left, right, attack, release;
    int harmonics;
};

class Engine {
  public:
    Engine(const Project&, int rate = monitorRate, Scope = Scope::Mix, Selection = {});
    // Absolute project time. Returns the largest pre-protection sample magnitude.
    float render(Sample first, std::span<Frame> output) const;
    Sample begin, end;

  private:
    std::vector<Voice> voices;
    float master;
};
} // namespace neura
