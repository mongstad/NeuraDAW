// SPDX-License-Identifier: GPL-3.0-only
#include "ui/monitor.h"
#include "ui/timeline.h"
#include "ui/window.h"
#include <QFileDialog>
#include <QLineEdit>
#include <QMenu>
#include <QProgressDialog>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTreeWidget>
#include <QtTest>
using namespace neura;
using namespace neura::ui;

class UiTests : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        setupStyle();
    }
    void licenses() {
        MainWindow w;
        w.show();
        bool selected = false, complete = false;
        QTimer::singleShot(0, &w, [&] {
            auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!menu) return;
            menu->close();
            for (auto* action : menu->actions()) {
                if (!action->text().startsWith("About and licenses")) continue;
                selected = true;
                QTimer::singleShot(0, &w, [&] {
                    auto* dialog = QApplication::activeModalWidget();
                    if (!dialog) return;
                    auto* choices = dialog->findChild<QComboBox*>();
                    auto* reader = dialog->findChild<QTextBrowser*>();
                    if (choices && reader) {
                        complete = reader->toPlainText().contains("END OF TERMS AND CONDITIONS") &&
                                   choices->findText("LGPL-3.0-only.txt") >= 0 &&
                                   choices->findText("PortAudio.txt") >= 0;
                        for (int i = 1; i < choices->count(); ++i) {
                            choices->setCurrentIndex(i);
                            complete &= reader->toPlainText().size() > 100;
                        }
                    }
                    dialog->close();
                });
                action->trigger();
                break;
            }
        });
        auto* project = w.findChild<QPushButton*>("projectMenu");
        QVERIFY(project);
        project->click();
        QVERIFY(selected);
        QVERIFY(complete);
    }
    void appearance() {
        MainWindow w;
        w.show();
        QTest::qWait(250);
        auto dir = qEnvironmentVariable("NEURA_SCREENSHOTS");
        if (!dir.isEmpty()) {
            QVERIFY(w.grab().save(dir + "/main.png"));
            w.resize(1060, 700);
            QTest::qWait(120);
            QVERIFY(w.grab().save(dir + "/small.png"));
            for (auto* b : w.findChildren<QPushButton*>())
                if (b->text().trimmed() == "Library" || b->text() == "Spectrum" || b->text() == "Frequencies")
                    b->click();
            QTest::qWait(100);
            QVERIFY(w.grab().save(dir + "/library.png"));
        }
        QVERIFY(w.findChild<Timeline*>()->isVisible());
    }
    void spectrogram() {
        MainWindow w;
        w.show();
        QTest::qWait(100);
        for (auto* b : w.findChildren<QPushButton*>())
            if (b->text() == "Spectrogram") b->click();
        auto* plot = static_cast<Plot*>(w.findChild<QWidget*>("monitorPlot"));
        QVERIFY(plot);
        w.findChild<QDoubleSpinBox*>("Carrier")->setValue(240);
        QTRY_VERIFY_WITH_TIMEOUT(!plot->overview.isNull(), 30000);
        QVERIFY(plot->overview.pixelColor(160, 150) != plot->overview.pixelColor(160, 230));
        auto dir = qEnvironmentVariable("NEURA_SCREENSHOTS");
        if (!dir.isEmpty()) QVERIFY(w.grab().save(dir + "/spectrogram.png"));
    }
    void edit() {
        MainWindow w;
        w.show();
        QTest::qWait(100);
        auto* view = w.findChild<Timeline*>();
        auto* pitch = w.findChild<QDoubleSpinBox*>("Carrier");
        QVERIFY(pitch);
        pitch->setValue(432.125);
        QCOMPARE(w.document().tracks[0].clips[0].endHz, 432.125);
        view->setFocus();
        QTest::keyClick(view, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(w.document().clipCount(), 9);
        QTest::keyClick(view, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(w.document().clipCount(), 8);
        QTest::keyClick(view, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(w.document().clipCount(), 9);
        QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(w.document().clipCount(), 8);
        QTest::keyClick(view, Qt::Key_T, Qt::ControlModifier);
        QCOMPARE(w.document().tracks.size(), 5);
        QTest::keyClick(view, Qt::Key_I, Qt::ControlModifier);
        QCOMPARE(w.document().tracks[4].clips.size(), 1);
        QVERIFY(decodeProject(encode(w.document())) == w.document());
    }
    void library() {
        MainWindow w;
        w.show();
        QTest::qWait(80);
        auto click = [&](QString text) {
            for (auto* button : w.findChildren<QPushButton*>()) {
                if (button->isVisible() && button->text().trimmed() == text) {
                    button->click();
                    return true;
                }
            }
            return false;
        };
        QVERIFY(click("Library"));
        QVERIFY(click("Frequencies"));
        auto* tree = w.findChild<QTreeWidget*>("libraryTree");
        auto entries = tree->findItems("Alpha", Qt::MatchStartsWith | Qt::MatchRecursive);
        QVERIFY(!entries.isEmpty());
        tree->setCurrentItem(entries.last());
        QVERIFY(click("Apply to clip"));
        QCOMPARE(w.document().tracks[0].clips[0].beat, 10.);
        QVERIFY(click("Library"));
        QVERIFY(click("Presets"));
        auto chimes = tree->findItems("Wind chimes", Qt::MatchExactly | Qt::MatchRecursive);
        QVERIFY(!chimes.isEmpty());
        tree->setCurrentItem(chimes.last());
        QVERIFY(click("Insert preset"));
        QCOMPARE(w.document().tracks[0].clips.last().kind, Kind::Chimes);
        QCOMPARE(w.document().clipCount(), 9);
    }
    void fileDialogs() {
        if (QStandardPaths::findExecutable("ffmpeg").isEmpty()) QSKIP("FFmpeg required");
        QTemporaryDir dir;
        MainWindow w;
        w.show();
        QTest::qWait(80);
        auto* duration = w.findChild<QDoubleSpinBox*>("Duration");
        duration->setValue(.25);
        const QString path = dir.filePath("test.neura");
        const QString audio = dir.filePath("test.wav");
        QString output = path;
        QTimer driver;
        int ticks = 0;
        bool choseSource = false;
        connect(&driver, &QTimer::timeout, &w, [&] {
            auto* active = QApplication::activeModalWidget();
            if (!active) return;
            if (++ticks > 200) {
                active->close();
                return;
            }
            if (auto* f = qobject_cast<QFileDialog*>(active)) {
                f->setDirectory(dir.path());
                auto* name = f->findChild<QLineEdit*>("fileNameEdit");
                if (!name) {
                    f->reject();
                    return;
                }
                name->setText(QFileInfo(output).fileName());
                if (f->selectedFiles().value(0) == output)
                    QMetaObject::invokeMethod(f, "accept");
                else
                    f->reject();
            } else if (auto* b = active->findChild<QPushButton*>("exportSubmit")) {
                active->findChild<QComboBox*>("exportScope")->setCurrentIndex(2);
                choseSource = true;
                b->click();
            }
        });
        driver.start(40);
        auto* view = w.findChild<Timeline*>();
        view->setFocus();
        QTest::keyClick(view, Qt::Key_S, Qt::ControlModifier);
        QVERIFY(QFile::exists(path));
        QVERIFY(decodeProject(readJson(path)) == w.document());
        w.activateWindow();
        view->setFocus();
        QTest::qWait(100);
        QTest::keyClick(view, Qt::Key_N, Qt::ControlModifier);
        QCOMPARE(w.document().clipCount(), 0);
        QTest::keyClick(view, Qt::Key_O, Qt::ControlModifier);
        QCOMPARE(w.document().clipCount(), 8);
        output = audio;
        w.exportDialog();
        QVERIFY(choseSource);
        QVERIFY(QFile::exists(audio));
        QVERIFY(QFileInfo(audio).size() > 72000 && QFileInfo(audio).size() < 73000);
    }
    void drag() {
        MainWindow w;
        w.show();
        QTest::qWait(100);
        auto* timeline = w.findChild<Timeline*>();
        auto drag = [&](QPoint a, QPoint b) {
            auto* view = timeline->viewport();
            QTest::mousePress(view, Qt::LeftButton, {}, a);
            QTest::mouseMove(view, b);
            QTest::mouseRelease(view, Qt::LeftButton, {}, b);
        };
        auto clip = timeline->clipRect({0, 0});
        QPoint edge(clip.right() - 3, clip.center().y());
        drag(edge, edge - QPoint(48, 0));
        QVERIFY(w.document().tracks[0].clips[0].duration < 180);
        auto pos = timeline->clipRect({0, 0}).center().toPoint();
        auto dest = timeline->clipRect({1, 0}).center().toPoint();
        drag(pos, dest);
        QCOMPARE(w.document().tracks[0].clips.size(), 1);
        QCOMPARE(w.document().tracks[1].clips.size(), 2);
        QCOMPARE(w.activeSelection().track, 1);
        QVERIFY(w.document().tracks[1].clips[1].start > 0);
    }
};
QTEST_MAIN(UiTests)
#include "ui.moc"
