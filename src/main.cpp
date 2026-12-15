// SPDX-License-Identifier: GPL-3.0-only
#include "audio/export.h"
#include "license.h"
#include "ui/window.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QScreen>
#include <QTextStream>
#include <memory>

using namespace neura;
int main(int argc, char** argv) {
    bool offline = false;
    for (int i = 1; i < argc; ++i) {
        QByteArray arg(argv[i]);
        if (arg == "--license" || arg == "--render" || arg.startsWith("--render=") || arg == "--demo" ||
            arg.startsWith("--demo=") || arg == "--help" || arg == "--help-all" || arg == "-h" ||
            arg == "-v" || arg == "--version")
            offline = true;
    }
    std::unique_ptr<QCoreApplication> app;
    if (offline)
        app = std::make_unique<QCoreApplication>(argc, argv);
    else
        app = std::make_unique<QApplication>(argc, argv);
    app->setApplicationName("NeuraDAW");
    app->setApplicationVersion("0.1.0");
    QCommandLineParser parser;
    parser.setApplicationDescription("Local procedural audio workstation (GPL-3.0-only)");
    parser.addOption({"license", "Show the license and exit."});
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("project", "A .neura project. Defaults to the Stillwater demo.",
                                 "[project]");
    parser.addOption({"render", "Render a mix to WAV, FLAC, MP3 or Ogg without a display.", "output"});
    parser.addOption({"demo", "Write an editable copy of Stillwater.", "file.neura"});
    parser.addOption({"rate", "Render sample rate in Hz.", "rate", "48000"});
    parser.addOption({"quality", "Quality index 0, 1 or 2. FLAC supports 0 and 1.", "index", "1"});
    parser.addOption({"force", "Replace an existing command-line output."});
    parser.process(*app);
    try {
        if (parser.isSet("license")) {
            QFile gpl(":/legal/LICENSE");
            require(gpl.open(QIODevice::ReadOnly), "Cannot open the embedded license.");
            QTextStream(stdout) << licenseNotice << "\n\n" << QString::fromUtf8(gpl.readAll());
            return 0;
        }
        auto args = parser.positionalArguments();
        require(args.size() <= 1, "Expected one project at most.");
        require(!parser.isSet("demo") || (args.isEmpty() && !parser.isSet("render")),
                "Use --demo on its own.");
        auto path = args.value(0);
        auto p = path.isEmpty() ? demo() : decodeProject(readJson(path));
        if (offline) {
            auto dest = parser.value(parser.isSet("demo") ? "demo" : "render");
            require(!dest.isEmpty(), "Specify an output path.");
            require(!QFile::exists(dest) || parser.isSet("force"),
                    "Output exists. Use --force to replace it.");
            if (parser.isSet("demo"))
                saveJson(dest, encode(p));
            else {
                ExportOptions options;
                options.rate = parser.value("rate").toInt();
                bool ok = false;
                options.quality = parser.value("quality").toInt(&ok);
                require(ok, "Quality must be numeric.");
                auto result = exportAudio(p, dest, options);
                require(result.error.isEmpty(), result.error);
                QTextStream(stdout) << "Rendered " << p.duration() << " seconds. Pre-limit peak "
                                    << decibels(result.peak) << " dBFS.\n";
            }
            return 0;
        }
        ui::setupStyle();
        ui::MainWindow window(p, path);
        window.resize(
            window.size().boundedTo(QGuiApplication::primaryScreen()->availableSize() - QSize(32, 65)));
        window.show();
        return app->exec();
    } catch (const std::exception& e) {
        QTextStream(stderr) << "NeuraDAW — " << e.what() << '\n';
        return 1;
    }
}
