// SPDX-License-Identifier: GPL-3.0-only
#include "audio/analysis.h"
#include "audio/export.h"
#include "audio/player.h"
#include "library.h"
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
#include <numbers>
using namespace neura;

namespace {
Project single(Kind k) {
    Project p;
    auto c = makeClip(k);
    c.duration = 2;
    c.fadeIn = c.fadeOut = 0;
    c.gain = -12;
    p.tracks[0].clips.append(c);
    return p;
}
double magnitude(const std::vector<Frame>& data, double hz, bool right = false) {
    double re = 0, im = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        double angle = i * 2 * std::numbers::pi * hz / monitorRate;
        double sample = right ? data[i].r : data[i].l;
        re += sample * std::cos(angle);
        im += sample * std::sin(angle);
    }
    return 2 * std::hypot(re, im) / data.size();
}
} // namespace
class CoreTests : public QObject {
    Q_OBJECT
  private slots:
    void persistence() {
        auto p = demo();
        QTemporaryDir dir;
        QString path = dir.filePath("test.neura");
        saveJson(path, encode(p));
        QVERIFY(decodeProject(readJson(path)) == p);
        Library lib{presets(), {{"Personal", "Deep", "Personal collection", 2, 6}}};
        lib.save(dir.filePath("lib.json"));
        QVERIFY(Library::load(dir.filePath("lib.json")) == lib);
        auto obj = encode(p);
        obj["version"] = 2;
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, decodeProject(obj));
        auto c = encode(makeClip(Kind::Sine));
        c["duration"] = -1;
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, decodeClip(c));
        c["duration"] = 3;
        c["generator"] = "unknown";
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, decodeClip(c));
    }
    void frequency() {
        std::vector<Frame> data(monitorRate);
        auto p = single(Kind::Binaural);
        Engine(p).render(5000, data);
        const double gain = dbGain(-15);
        QVERIFY(std::abs(magnitude(data, 220) - gain) < 1e-6);
        QVERIFY(std::abs(magnitude(data, 226, true) - gain) < 1e-6);
        QVERIFY(magnitude(data, 220, true) < 1e-6);
        Engine(single(Kind::Monaural)).render(5000, data);
        QVERIFY(std::abs(magnitude(data, 220) - gain / 2) < 1e-6);
        QVERIFY(std::abs(magnitude(data, 226) - gain / 2) < 1e-6);
        QVERIFY(std::all_of(data.begin(), data.end(), [](Frame f) { return f.l == f.r; }));
        Engine(single(Kind::Pulse)).render(5000, data);
        QVERIFY(magnitude(data, 220 + 6) > .04);
        Engine(single(Kind::Harmonics)).render(5000, data);
        QVERIFY(magnitude(data, 330) > .025);
        QVERIFY(magnitude(data, 660) < 1e-6);
        Engine(single(Kind::Square)).render(5000, data);
        QVERIFY(magnitude(data, 660) > .05);
        QVERIFY(magnitude(data, 440) < 1e-6);
        Window window;
        Engine(single(Kind::Sine)).render(1000, window);
        Analysis a(window);
        QVERIFY(std::abs(a.frequency - 220) < .12);
        QVERIFY(std::abs(a.rms - gain / std::sqrt(2.)) < .002);
    }
    void sweepAndFades() {
        auto p = single(Kind::Sweep);
        Window window;
        Engine engine(p);
        engine.render(0, window);
        QCOMPARE(window.front().l, 0.f);
        engine.render(engine.end - fftSize, window);
        QCOMPARE(window.back().l, 0.f);
        engine.render(monitorRate - fftSize / 2, window);
        QVERIFY(std::abs(Analysis(window).frequency - 165) < .2);
        auto& c = p.tracks[0].clips[0];
        c.fadeIn = .5;
        c.fadeOut = .5;
        c.gainChange = -6;
        Engine(p).render(0, window);
        QVERIFY(Analysis(window).peakL < .06);
        Engine(p).render(monitorRate - fftSize / 2, window);
        QVERIFY(std::abs(Analysis(window).peakL - dbGain(-18)) < .006);
    }
    void seeking() {
        for (int k = 0; k < int(Kind::Count); ++k) {
            Project p = single(Kind(k));
            auto& c = p.tracks[0].clips[0];
            c.start = .123;
            c.duration = 86000;
            c.modDepth = .5;
            c.endHz = 432;
            for (int rate : {44100, 48000, 96000}) {
                Engine e(p, rate);
                std::vector<Frame> a(rate * 2), b(rate * 2);
                auto at = frameAt(77350.125, rate);
                e.render(at, a);
                for (size_t i = 0; i < b.size(); i += 511)
                    e.render(at + i, std::span(b).subspan(i, std::min<size_t>(511, b.size() - i)));
                QVERIFY(a == b);
                QVERIFY(std::any_of(a.begin(), a.end(), [](auto f) { return std::abs(f.l) > 1e-6; }));
                QVERIFY(std::all_of(a.begin(), a.end(),
                                    [](auto f) { return std::abs(f.l) < 1 && std::abs(f.r) < 1; }));
            }
        }
    }
    void crossfades() {
        auto p = single(Kind::Sine);
        auto second = p.tracks[0].clips[0];
        second.start = 5;
        p.tracks[0].clips.append(second);
        QVERIFY(!crossfade(p, {0, 0}, .5));
        QVERIFY(!crossfade(p, {0, 1}, 1.5));
        QVERIFY(crossfade(p, {0, 1}, .5));
        QCOMPARE(p.tracks[0].clips[1].start, 1.5);
        QCOMPARE(p.tracks[0].clips[0].fadeOut, .5);
        QCOMPARE(p.tracks[0].clips[1].fadeIn, .5);
        // For in-phase tones the complementary envelopes must sum to unity.
        std::vector<Frame> audio(monitorRate);
        Engine(p).render(60000, audio);
        QVERIFY(std::abs(magnitude(audio, 220) - dbGain(-15)) < .00001);
    }
    void mixing() {
        auto p = single(Kind::Sine);
        p.tracks[0].clips[0].start = 5;
        p.tracks[0].mute = true;
        Window data;
        Engine(p).render(6 * monitorRate, data);
        QCOMPARE(Analysis(data).peakL, 0.);
        Engine track(p, monitorRate, Scope::Track, {0, -1});
        QCOMPARE(track.begin, 5 * monitorRate);
        track.render(6 * monitorRate, data);
        QVERIFY(Analysis(data).peakL > .1);
        p.tracks[0].mute = false;
        p.tracks.append(p.tracks[0]);
        p.tracks[1].solo = true;
        p.tracks[1].pan = 1;
        Engine(p).render(6 * monitorRate, data);
        QCOMPARE(Analysis(data).peakL, 0.);
        QVERIFY(Analysis(data).peakR > .1);
        for (int i = 0; i < 20; ++i)
            p.tracks[1].clips.append(p.tracks[0].clips.first());
        QVERIFY(Engine(p).render(6 * monitorRate, data) > 1);
        QVERIFY(Analysis(data).peakR <= .981);
        Engine clip(p, monitorRate, Scope::Clip, {1, 1});
        QCOMPARE(clip.end - clip.begin, 2 * monitorRate);
        QVERIFY(clip.render(6 * monitorRate, data) < .2);
    }
    void exports() {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("Install FFmpeg for codec tests");
        QTemporaryDir dir;
        for (QString fmt : {"wav", "flac", "mp3", "ogg"}) {
            const QString path = dir.filePath("test." + fmt);
            auto result = exportAudio(single(Kind::Sine), path, {});
            QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
            QProcess decode;
            decode.start("ffmpeg", {"-v", "error", "-i", path, "-f", "f32le", "pipe:1"});
            QVERIFY(decode.waitForFinished());
            QCOMPARE(decode.exitCode(), 0);
            auto bytes = decode.readAll();
            QVERIFY(std::abs(qint64(bytes.size()) - 2 * monitorRate * 8) < 8192);
            std::vector<Frame> data(monitorRate);
            std::memcpy(data.data(), bytes.constData() + 40000, monitorRate * sizeof(Frame));
            QVERIFY(std::abs(magnitude(data, 220) - dbGain(-15)) < .02);
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            auto original = f.readAll();
            f.close();
            QVERIFY(exportAudio(demo(), path, {}, [](int n) { return n < 1; }).canceled);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(original, f.readAll());
        }
    }
    void scopedExports() {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg required");
        QTemporaryDir dir;
        auto p = single(Kind::Binaural);
        auto& track = p.tracks[0];
        track.mute = true;
        track.clips[0].start = 2;
        Clip next = makeClip(Kind::Monaural);
        next.start = 5;
        next.duration = .5;
        track.clips.append(next);
        for (auto scope : {Scope::Track, Scope::Clip}) {
            QString output = dir.filePath("scope.wav");
            ExportOptions opts{scope, {0, 1}, 96000, 2};
            auto result = exportAudio(p, output, opts);
            QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
            QFile file(output);
            QVERIFY(file.open(QIODevice::ReadOnly));
            auto wav = file.readAll();
            int offset = wav.indexOf("data") + 8;
            QVERIFY(offset > 8);
            Engine renderer(p, opts.rate, scope, {0, 1});
            std::vector<Frame> expected(renderer.end - renderer.begin);
            renderer.render(renderer.begin, expected);
            QCOMPARE(wav.size() - offset, qint64(expected.size() * sizeof(Frame)));
            if (QSysInfo::ByteOrder == QSysInfo::LittleEndian)
                QCOMPARE(
                    std::memcmp(wav.constData() + offset, expected.data(), expected.size() * sizeof(Frame)),
                    0);
        }
    }
    void nullDevice() {
        if (!qEnvironmentVariableIsSet("NEURA_TEST_AUDIO")) QSKIP("Requires an explicit test sink");
        Player player;
        player.play(Engine(single(Kind::Sine)), 0);
        QTRY_VERIFY_WITH_TIMEOUT(!player.active(), 5000);
        auto info = player.snapshot();
        QVERIFY2(info.error.isEmpty(), qPrintable(info.error));
        QCOMPARE(info.position, 2 * monitorRate);
        QVERIFY(Analysis(info.samples).peakL > .04);
        player.loop = true;
        player.play(Engine(single(Kind::Sine)), 0);
        QTRY_VERIFY_WITH_TIMEOUT(player.snapshot().position > 0, 3000);
        player.replace(Engine(single(Kind::Triangle)));
        QTest::qWait(40);
        player.stop();
        QVERIFY(!player.active());
        QVERIFY(player.snapshot().error.isEmpty());
    }
};
QTEST_GUILESS_MAIN(CoreTests)
#include "core.moc"
