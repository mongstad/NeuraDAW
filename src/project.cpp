// SPDX-License-Identifier: GPL-3.0-only
#include "project.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <cmath>
#include <stdexcept>

namespace neura {
namespace {
struct Generator {
    const char* id;
    const char* label;
    const char* help;
};
constexpr Generator types[] = {
    {"sine", "Sine wave", "A pure, single-frequency tone. Set a different end pitch for a glide."},
    {"triangle", "Triangle wave", "Soft odd harmonics with a hollow, flute-like quality."},
    {"square", "Square wave", "A bright tone made from odd harmonics."},
    {"saw", "Sawtooth wave", "A full, bright series of consecutive harmonics."},
    {"binaural", "Binaural beats",
     "Use headphones. The right ear hears the carrier plus the beat frequency."},
    {"monaural", "Monaural beats", "Two nearby frequencies summed in both channels produce audible pulses."},
    {"pulse", "Isochronic tones", "A smooth rhythmic gate pulses the carrier at the beat rate."},
    {"sweep", "Frequency sweep", "The pitch glides linearly from the carrier to the end frequency."},
    {"white", "White noise", "Independent broadband noise in each ear. Change the seed for a new texture."},
    {"pink", "Pink noise", "Layered noise octaves for a softer, low-weighted texture."},
    {"harmonics", "Harmonic stack",
     "Layer integer multiples of a fundamental. Partials control the brightness."},
    {"ocean", "Ocean surf", "Stereo swells of filtered noise. Change the seed to vary the water."},
    {"chimes", "Wind chimes", "Seeded bells ring in a pentatonic scale above the root frequency."},
    {"pad", "Drifting pad", "Slowly moving stereo layers built from fifths, octaves and detuned voices."}};
static_assert(std::size(types) == int(Kind::Count));
int integer(const QJsonObject& obj, const QString& key, int low, int high) {
    const double n = number(obj, key, low, high);
    require(n == std::floor(n), "Expected an integer for " + key);
    return int(n);
}
bool boolean(const QJsonObject& obj, const QString& key) {
    require(obj[key].isBool(), "Invalid flag for " + key);
    return obj[key].toBool();
}
} // namespace

QString kindName(Kind k) {
    return types[int(k)].label;
}
QString description(Kind k) {
    return types[int(k)].help;
}
bool hasBeat(Kind k) {
    return k == Kind::Binaural || k == Kind::Monaural || k == Kind::Pulse;
}
bool hasPitch(Kind k) {
    return k != Kind::White && k != Kind::Pink && k != Kind::Ocean;
}
bool hasSeed(Kind k) {
    return !hasPitch(k) || k == Kind::Chimes;
}

Clip makeClip(Kind k) {
    Clip c;
    c.kind = k;
    c.name = kindName(k);
    if (k == Kind::Sweep) c.endHz = 110;
    if (k == Kind::Pad || k == Kind::Harmonics) c.endHz = c.hz = 110;
    if (k == Kind::Chimes) c.endHz = c.hz = 440;
    if (k == Kind::White) c.gain = -26;
    return c;
}

double Project::duration() const {
    double last = 0;
    for (auto& t : tracks)
        for (auto& c : t.clips)
            last = std::max(last, c.end());
    return last;
}
int Project::clipCount() const {
    int count = 0;
    for (auto& t : tracks)
        count += t.clips.size();
    return count;
}
bool Selection::valid(const Project& p) const {
    return track >= 0 && track < p.tracks.size() && clip >= 0 && clip < p.tracks[track].clips.size();
}
Range bounds(const Project& p, Scope scope, Selection sel) {
    if (scope == Scope::Mix) return {0, p.duration()};
    if (sel.track < 0 || sel.track >= p.tracks.size()) return {};
    const auto& clips = p.tracks[sel.track].clips;
    if (scope == Scope::Clip) {
        if (!sel.valid(p)) return {};
        return {clips[sel.clip].start, clips[sel.clip].end()};
    }
    if (clips.isEmpty()) return {};
    Range range{maxTime, 0};
    for (auto& c : clips) {
        range.start = std::min(range.start, c.start);
        range.end = std::max(range.end, c.end());
    }
    return range;
}

int previousClip(const Project& p, Selection s) {
    if (!s.valid(p)) return -1;
    const auto& clips = p.tracks[s.track].clips;
    int before = -1;
    for (int i = 0; i < clips.size(); ++i)
        if (clips[i].start < clips[s.clip].start && (before < 0 || clips[i].start > clips[before].start))
            before = i;
    return before;
}

bool crossfade(Project& p, Selection s, double seconds) {
    const int i = previousClip(p, s);
    if (i < 0 || !std::isfinite(seconds)) return false;
    auto& clips = p.tracks[s.track].clips;
    auto& a = clips[i];
    auto& b = clips[s.clip];
    const double start = a.end() - seconds;
    if (seconds < .005 || seconds > .5 * std::min(a.duration, b.duration) || start + b.duration > maxTime)
        return false;
    b.start = start;
    a.fadeOut = b.fadeIn = seconds;
    return true;
}

Project demo() {
    Project p;
    p.name = "Stillwater";
    p.tracks.clear();
    for (const char* name : {"Binaural bed", "Ocean waves", "Harmonic pad", "Wind chimes"}) {
        Track t;
        t.name = name;
        t.color = p.tracks.size();
        p.tracks.append(t);
    }
    auto add = [&](int track, Kind k, QString name, double at, double length, double hz, double gain,
                   double fade, double depth, double rate) -> Clip& {
        Clip c = makeClip(k);
        c.name = name;
        c.start = at;
        c.duration = length;
        c.gain = gain;
        c.endHz = c.hz = hz;
        c.fadeIn = c.fadeOut = fade;
        c.modDepth = depth;
        c.modRate = rate;
        c.seed = 43 + int(at);
        p.tracks[track].clips.append(c);
        return p.tracks[track].clips.last();
    };
    add(0, Kind::Binaural, "Theta drift", 0, 180, 180, -21, 12, .45, .037);
    auto& b = add(0, Kind::Binaural, "Slow return", 180, 120, 180, -22, 14, .36, .052);
    b.endBeat = 10;
    add(1, Kind::Ocean, "Shoreline", 0, 300, 220, -13, 9, .16, .026);
    add(2, Kind::Pad, "Warm horizon", 24, 108, 90, -15, 18, .56, .029);
    add(2, Kind::Harmonics, "Afterglow", 144, 138, 135, -22, 20, .6, .021);
    add(3, Kind::Chimes, "First light", 12, 72, 360, -21, 6, 0, .08);
    add(3, Kind::Chimes, "Glass garden", 108, 96, 270, -21, 9, 0, .08);
    add(3, Kind::Chimes, "Embers", 222, 60, 360, -23, 6, 0, .08);
    return p;
}

void require(bool condition, const QString& message) {
    if (!condition) throw std::runtime_error(message.toStdString());
}
double number(const QJsonObject& obj, const QString& key, double lo, double hi) {
    const auto val = obj[key];
    const double n = val.toDouble();
    require(val.isDouble() && n >= lo && n <= hi, "Missing or out-of-range value for " + key);
    return n;
}
QString title(const QJsonObject& obj, const QString& key) {
    const QString s = obj[key].toString();
    require(!s.trimmed().isEmpty() && s.size() <= 120, "Invalid text for " + key);
    return s;
}
QJsonObject encode(const Clip& c) {
    return {{"name", c.name},
            {"generator", types[int(c.kind)].id},
            {"start", c.start},
            {"duration", c.duration},
            {"hz", c.hz},
            {"endHz", c.endHz},
            {"beat", c.beat},
            {"endBeat", c.endBeat},
            {"gain", c.gain},
            {"gainChange", c.gainChange},
            {"pan", c.pan},
            {"fadeIn", c.fadeIn},
            {"fadeOut", c.fadeOut},
            {"modRate", c.modRate},
            {"modDepth", c.modDepth},
            {"seed", c.seed},
            {"partials", c.partials}};
}
Clip decodeClip(const QJsonObject& obj) {
    Clip c;
    c.name = title(obj, "name");
    int k = 0;
    while (k < int(Kind::Count) && obj["generator"].toString() != types[k].id)
        ++k;
    require(k < int(Kind::Count), "Unknown generator");
    c.kind = Kind(k);
    c.start = number(obj, "start", 0, maxTime);
    c.duration = number(obj, "duration", minDuration, maxTime);
    require(c.end() <= maxTime + 1e-8, "Clip exceeds 24 hours");
    c.hz = number(obj, "hz", .01, 16000);
    c.endHz = number(obj, "endHz", .01, 16000);
    c.beat = number(obj, "beat", .01, 200);
    c.endBeat = number(obj, "endBeat", .01, 200);
    c.gain = number(obj, "gain", -72, 6);
    c.gainChange = number(obj, "gainChange", -60, 12);
    c.pan = number(obj, "pan", -1, 1);
    c.fadeIn = number(obj, "fadeIn", 0, maxTime);
    c.fadeOut = number(obj, "fadeOut", 0, maxTime);
    c.modRate = number(obj, "modRate", .001, 30);
    c.modDepth = number(obj, "modDepth", 0, 1);
    c.seed = integer(obj, "seed", 1, 999999);
    c.partials = integer(obj, "partials", 1, 24);
    return c;
}

QJsonObject encode(const Project& p) {
    QJsonArray tracks;
    for (const Track& t : p.tracks) {
        QJsonArray clips;
        for (const Clip& c : t.clips)
            clips.append(encode(c));
        tracks.append(QJsonObject{{"name", t.name},
                                  {"color", t.color},
                                  {"gain", t.gain},
                                  {"pan", t.pan},
                                  {"mute", t.mute},
                                  {"solo", t.solo},
                                  {"clips", clips}});
    }
    return {
        {"format", "NeuraDAW"}, {"version", 1}, {"name", p.name}, {"master", p.master}, {"tracks", tracks}};
}
Project decodeProject(const QJsonObject& obj) {
    require(obj["format"] == "NeuraDAW" && obj["version"] == 1, "Unsupported NeuraDAW project");
    Project p;
    p.name = title(obj, "name");
    p.master = number(obj, "master", -72, 0);
    const auto tracks = obj["tracks"].toArray();
    require(!tracks.isEmpty() && tracks.size() <= maxTracks, "Invalid track count");
    p.tracks.clear();
    int count = 0;
    for (auto v : tracks) {
        auto o = v.toObject();
        Track t;
        t.name = title(o, "name");
        t.color = integer(o, "color", 0, 7);
        t.gain = number(o, "gain", -72, 6);
        t.pan = number(o, "pan", -1, 1);
        t.mute = boolean(o, "mute");
        t.solo = boolean(o, "solo");
        require(o["clips"].isArray(), "Missing clips");
        auto clips = o["clips"].toArray();
        count += clips.size();
        require(count <= maxClips, "Too many clips");
        for (auto c : clips)
            t.clips.append(decodeClip(c.toObject()));
        p.tracks.append(t);
    }
    return p;
}
QJsonObject readJson(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error((file.errorString() + " — " + path).toStdString());
    require(file.size() <= 32 * 1024 * 1024, "File exceeds 32 MiB");
    QJsonParseError error;
    auto data = QJsonDocument::fromJson(file.readAll(), &error);
    require(data.isObject(), "Invalid JSON document — " + error.errorString());
    return data.object();
}
void saveJson(const QString& path, const QJsonObject& data) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) throw std::runtime_error(file.errorString().toStdString());
    const auto bytes = QJsonDocument(data).toJson();
    if (file.write(bytes) != bytes.size() || !file.commit())
        throw std::runtime_error(file.errorString().toStdString());
}
} // namespace neura
