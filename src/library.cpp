// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include <QJsonArray>
#include <array>

namespace neura {
QList<Frequency> references() {
    QList<Frequency> out;
    auto add = [&](QString group, QString name, QString note, double hz, double end = 0) {
        out.append({group, name, note, hz, end ? end : hz});
    };
    const QString eeg =
        "EEG band · Approximate research convention. Boundaries vary. Use the midpoint as a beat rate.";
    add("EEG bands", "Delta", eeg, .5, 4);
    add("EEG bands", "Theta", eeg, 4, 8);
    add("EEG bands", "Alpha", eeg, 8, 12);
    add("EEG bands", "Beta", eeg, 13, 30);
    add("EEG bands", "Gamma", eeg, 30, 80);
    for (double hz : {7.83, 14.1, 20., 26.})
        add("Schumann", "Mode " + QString::number(out.size() - 4),
            "Geophysics · Approximate electromagnetic resonance of the Earth–ionosphere cavity. Used here as "
            "a number for synthesis.",
            hz);
    for (int hz : {174, 285, 396, 417, 528, 639, 741, 852, 963})
        add("Solfeggio", QString("%1 Hz").arg(hz),
            "Spiritual association · Modern Solfeggio convention. No therapeutic effect is implied.", hz);
    int i = 0;
    for (const char* name : {"Root", "Sacral", "Solar plexus", "Heart", "Throat", "Third eye", "Crown"})
        add("Chakras", name,
            "Spiritual association · One symbolic mapping among several traditions. No therapeutic effect is "
            "implied.",
            std::array{396, 417, 528, 639, 741, 852, 963}[i++]);
    add("Tuning", "A4 · Standard", "Musical tuning · ISO 16 reference pitch.", 440);
    add("Tuning", "A4 · Alternative", "Musical tuning · Alternative concert pitch.", 432);
    add("Tuning", "C4 · Middle C", "Musical tuning · Equal temperament at A4 = 440 Hz.", 261.626);
    add("Tuning", "A3", "Musical tuning · One octave below concert A.", 220);
    return out;
}
QList<Clip> presets() {
    QList<Clip> out;
    for (const auto& track : demo().tracks)
        for (auto c : track.clips) {
            c.start = 0;
            out.append(c);
        }
    for (int i = 0; i < int(Kind::Count); ++i)
        out.append(makeClip(Kind(i)));
    return out;
}
Library Library::load(const QString& path) {
    auto o = readJson(path);
    require(o["version"] == 1 && o["sounds"].isArray() && o["frequencies"].isArray(),
            "Unsupported preset library");
    Library lib;
    for (auto v : o["sounds"].toArray())
        lib.sounds.append(decodeClip(v.toObject()));
    for (auto v : o["frequencies"].toArray()) {
        auto f = v.toObject();
        double low = number(f, "low", .01, 16000);
        lib.frequencies.append(
            {title(f, "group"), title(f, "name"), "Personal collection", low, number(f, "high", low, 16000)});
    }
    return lib;
}
void Library::save(const QString& path) const {
    QJsonArray s, f;
    for (auto& c : sounds)
        s.append(encode(c));
    for (auto& v : frequencies)
        f.append(QJsonObject{{"group", v.group}, {"name", v.name}, {"low", v.low}, {"high", v.high}});
    saveJson(path, {{"version", 1}, {"sounds", s}, {"frequencies", f}});
}
} // namespace neura
