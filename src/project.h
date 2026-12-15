// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <algorithm>

namespace neura {

constexpr double maxTime = 24 * 3600;
constexpr double minDuration = .05;
constexpr int maxTracks = 128;
constexpr int maxClips = 10000;
constexpr int monitorRate = 48000;

enum class Kind {
    Sine,
    Triangle,
    Square,
    Saw,
    Binaural,
    Monaural,
    Pulse,
    Sweep,
    White,
    Pink,
    Harmonics,
    Ocean,
    Chimes,
    Pad,
    Count
};
QString kindName(Kind kind);
QString description(Kind kind);
bool hasBeat(Kind kind);
bool hasPitch(Kind kind);
bool hasSeed(Kind kind);

struct Clip {
    QString name = "Pure tone";
    Kind kind = Kind::Sine;
    double start = 0, duration = 60;
    double hz = 220, endHz = 220, beat = 6, endBeat = 6;
    double gain = -16, gainChange = 0, pan = 0;
    double fadeIn = 2, fadeOut = 3;
    double modRate = .08, modDepth = 0;
    int seed = 1, partials = 5;
    double end() const { return start + duration; }
    bool operator==(const Clip&) const = default;
};
Clip makeClip(Kind kind);

struct Track {
    QString name = "Track 1";
    int color = 0;
    double gain = 0, pan = 0;
    bool mute = false, solo = false;
    QList<Clip> clips;
    bool operator==(const Track&) const = default;
};

struct Project {
    QString name = "Untitled";
    QList<Track> tracks = {Track{}};
    double master = -3;
    double duration() const;
    int clipCount() const;
    bool operator==(const Project&) const = default;
};

struct Selection {
    int track = 0, clip = -1;
    bool valid(const Project& p) const;
    bool operator==(const Selection&) const = default;
};

enum class Scope { Mix, Track, Clip };
struct Range {
    double start = 0, end = 0;
    bool empty() const { return end <= start; }
};
Range bounds(const Project& p, Scope scope, Selection sel);
Project demo();
int previousClip(const Project&, Selection);
bool crossfade(Project&, Selection, double seconds);

QJsonObject encode(const Clip&);
QJsonObject encode(const Project&);
Clip decodeClip(const QJsonObject&);
Project decodeProject(const QJsonObject&);
QJsonObject readJson(const QString& path);
void saveJson(const QString& path, const QJsonObject& data);
void require(bool condition, const QString& message);
double number(const QJsonObject&, const QString& key, double lo, double hi);
QString title(const QJsonObject&, const QString& key);

} // namespace neura
