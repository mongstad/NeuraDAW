// SPDX-License-Identifier: GPL-3.0-only
#include "export.h"
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <bit>
#include <filesystem>

namespace neura {
QStringList qualities(QString f) {
    if (f == "wav") return {"16-bit PCM", "24-bit PCM", "32-bit float"};
    if (f == "flac") return {"16-bit lossless", "24-bit lossless"};
    if (f == "mp3") return {"128 kbps", "192 kbps", "320 kbps"};
    if (f == "ogg") return {"Vorbis Q3", "Vorbis Q6", "Vorbis Q9"};
    return {};
}

ExportResult exportAudio(const Project& p, const QString& path, ExportOptions opts,
                         std::function<bool(int)> progress) {
    const QFileInfo dest(path);
    const QString format = dest.suffix().toLower();
    const int q = opts.quality;
    if (q < 0 || q >= qualities(format).size()) return {"Unsupported format or quality."};
    if (opts.rate != 44100 && opts.rate != 48000 && (opts.rate != 96000 || format == "mp3"))
        return {"Unsupported sample rate."};
    Engine engine(p, opts.rate, opts.scope, opts.selection);
    if (engine.end <= engine.begin) return {"There is no audio in this selection."};
    // Encode to a seekable file so the muxer can finalize sizes, metadata and seek tables.
    QTemporaryDir dir(dest.absolutePath() + "/.neura-XXXXXX");
    if (!dir.isValid()) return {dir.errorString()};
    const QString file = dir.filePath("audio." + format);
    QStringList args{"-hide_banner", "-loglevel",
                     "error",        "-nostdin",
                     "-f",           std::endian::native == std::endian::little ? "f32le" : "f32be",
                     "-ar",          QString::number(opts.rate),
                     "-ac",          "2",
                     "-i",           "pipe:0"};
    if (format == "wav")
        args << "-c:a" << QStringList{"pcm_s16le", "pcm_s24le", "pcm_f32le"}[q] << "-rf64" << "auto";
    if (format == "flac") args << "-c:a" << "flac" << "-sample_fmt" << (q ? "s32" : "s16");
    if (format == "mp3") args << "-c:a" << "libmp3lame" << "-b:a" << QStringList{"128k", "192k", "320k"}[q];
    if (format == "ogg") args << "-c:a" << "libvorbis" << "-q:a" << QString::number(3 + 3 * q);
    QProcess encoder;
    encoder.start("ffmpeg", args << file);
    if (!encoder.waitForStarted()) return {"Could not start FFmpeg. Install it on your PATH."};
    auto failure = [&]() -> ExportResult {
        if (encoder.state() != QProcess::NotRunning) {
            encoder.kill();
            encoder.waitForFinished();
        }
        auto detail = QString::fromUtf8(encoder.readAllStandardError()).trimmed();
        return {"Encoding failed. " + (detail.isEmpty() ? encoder.errorString() : detail)};
    };
    ExportResult result;
    std::array<Frame, 8192> block;
    for (Sample pos = engine.begin; pos < engine.end;) {
        if (progress && !progress(int(100 * (pos - engine.begin) / (engine.end - engine.begin)))) {
            encoder.kill();
            encoder.waitForFinished();
            return {{}, true};
        }
        const auto n = std::min<Sample>(block.size(), engine.end - pos);
        result.peak = std::max(result.peak, engine.render(pos, std::span(block).first(n)));
        const auto bytes = qint64(n * sizeof(Frame));
        if (encoder.write(reinterpret_cast<const char*>(block.data()), bytes) != bytes) return failure();
        while (encoder.bytesToWrite() > 512 * 1024)
            if (!encoder.waitForBytesWritten()) return failure();
        pos += n;
    }
    encoder.closeWriteChannel();
    if (!encoder.waitForFinished(60000) || encoder.exitStatus() != QProcess::NormalExit ||
        encoder.exitCode() != 0 || QFileInfo(file).size() == 0)
        return failure();
    if (progress && !progress(99)) return {{}, true};
    std::error_code error;
    std::filesystem::rename(QFileInfo(file).filesystemFilePath(), dest.filesystemAbsoluteFilePath(), error);
    if (error) return {"Cannot commit audio file. " + QString::fromStdString(error.message())};
    if (progress) progress(100);
    return result;
}
} // namespace neura
