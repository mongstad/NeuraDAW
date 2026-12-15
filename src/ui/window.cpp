// SPDX-License-Identifier: GPL-3.0-only
#include "window.h"
#include "audio/export.h"
#include "inspector.h"
#include "librarypanel.h"
#include "license.h"
#include "monitor.h"
#include "timeline.h"
#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QProgressDialog>
#include <QScrollBar>
#include <QShortcut>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTextBrowser>
#include <QtConcurrentRun>
#include <cmath>

namespace neura::ui {
namespace {
const QStringList scopes{"Full mix", "Track", "Clip"};
const QString shortcutHint =
    "Space   Play / pause      •      Shift + drag   Free move      •      Ctrl + wheel   Zoom";
QWidget* separator(int height = 24) {
    auto* sep = divider();
    sep->setFixedHeight(height);
    return sep;
}
void place(QMenu& menu, QPushButton* b) {
    menu.exec(b->mapToGlobal(QPoint{0, b->height() + 5}));
}
} // namespace
MainWindow::MainWindow(Project p, QString path) {
    auto* central = new QWidget;
    setCentralWidget(central);
    setWindowIcon(icon("logo", mint, 64));
    auto* body = column(central, 0, 0);
    timeline = new Timeline;
    monitor = new Monitor;
    body->addWidget(topBar());
    body->addWidget(divider(false));
    body->addWidget(playbackBar());
    body->addWidget(divider(false));
    auto* center = row(nullptr, 0, 0);
    auto* left = column(nullptr, 0, 0);
    left->addWidget(arrangement());
    left->addWidget(divider(false));
    left->addWidget(timeline, 1);
    left->addWidget(divider(false));
    left->addWidget(monitor);
    center->addLayout(left, 1);
    center->addWidget(divider());
    center->addWidget(sidePanel = sidebar());
    body->addLayout(center, 1);
    body->addWidget(divider(false));
    auto* bottom = bar("#14181f", 31);
    auto* status = row(bottom, 18, 12);
    message = label(shortcutHint, 11, muted);
    message->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    info = label("", 11, muted);
    status->addWidget(message, 1);
    status->addWidget(info);
    body->addWidget(bottom);
    connect(timeline, &Timeline::selected, this, &MainWindow::select);
    connect(timeline, &Timeline::changed, this, [this](Project p, Selection s) { change(p, s); });
    connect(timeline, &Timeline::context, this, &MainWindow::editMenu);
    connect(timeline, &Timeline::seek, this, &MainWindow::seek);
    connect(timeline, &Timeline::scrubBegin, this, [this] {
        resumeAfterScrub = player.active();
        if (resumeAfterScrub) stop();
    });
    connect(timeline, &Timeline::scrubEnd, this, [this] {
        if (resumeAfterScrub) start();
        resumeAfterScrub = false;
    });
    connect(timeline, &Timeline::hint, this, &MainWindow::notify);
    connect(timeline, &Timeline::insertAt, this, [this](int t, double x) {
        select({t, -1});
        insert(makeClip(Kind::Sine), x);
    });
    connect(&poll, &QTimer::timeout, this, &MainWindow::tick);
    previewTimer.setSingleShot(true);
    connect(&previewTimer, &QTimer::timeout, this, &MainWindow::showPreview);
    noticeTimer.setSingleShot(true);
    connect(&noticeTimer, &QTimer::timeout, this, [this] { message->setText(shortcutHint); });
    shortcuts();
    reset(p, path);
    setMinimumSize(1060, 660);
    timeline->setFocus();
    resize(1440, 940);
}
QWidget* MainWindow::topBar() {
    auto* top = bar("#151920", 62);
    auto* layout = row(top, 18, 8);
    auto* logo = label("");
    logo->setPixmap(icon("logo", mint, 36).pixmap(36, 36));
    layout->addWidget(logo);
    layout->addWidget(label("NeuraDAW", 19, foreground, 680));
    layout->addSpacing(12);
    layout->addWidget(separator());
    layout->addSpacing(6);
    projectButton = button("menu", "Project", "Project menu");
    projectButton->setObjectName("projectMenu");
    projectButton->setMinimumWidth(100);
    projectButton->setMaximumWidth(246);
    projectButton->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    projectButton->setFont(ui::font(14, 600));
    connect(projectButton, &QPushButton::clicked, this, &MainWindow::projectMenu);
    layout->addWidget(projectButton);
    auto* openButton = button("folder", "", "Open project (Ctrl+O)");
    auto* saveButton = button("save", "", "Save project (Ctrl+S)");
    layout->addWidget(openButton);
    layout->addWidget(saveButton);
    connect(openButton, &QPushButton::clicked, this, &MainWindow::open);
    connect(saveButton, &QPushButton::clicked, this, [this] { save(); });
    layout->addStretch();
    undo = button("undo", "", "Undo (Ctrl+Z)");
    redo = button("redo", "", "Redo (Ctrl+Shift+Z)");
    connect(undo, &QPushButton::clicked, this, [this] { history(false); });
    connect(redo, &QPushButton::clicked, this, [this] { history(true); });
    layout->addWidget(undo);
    layout->addWidget(redo);
    layout->addWidget(separator());
    layout->addSpacing(4);
    auto* keys = button("keys", "", "Keyboard shortcuts");
    connect(keys, &QPushButton::clicked, this, [this] {
        QMessageBox::information(
            this, "Keyboard shortcuts",
            "Space    Play or pause\nHome    Return to start\nLeft / Right    Seek on the timeline\n"
            "Ctrl + D    Duplicate clip\nCtrl + R    Repeat clip\nDelete    Remove selection\n"
            "Ctrl + T    Add track\nCtrl + I    Add sine clip\nTab / Shift + Tab    Navigate controls\n"
            "Ctrl + [ / ]    Select previous or next clip\nCtrl + Z / Ctrl + Shift + Z    Undo / redo\n"
            "Ctrl + N / O / S    New / open / save\nCtrl + Shift + S    Save as\nCtrl + E    Export\n\n"
            "Drag a clip or either edge. Hold Shift for free movement.\n"
            "Right-click for more actions. Double-click a lane to add a sound.");
    });
    layout->addWidget(keys);
    layout->addSpacing(6);
    auto* exportButton = button("export", " Export audio", "Export audio (Ctrl+E)", "primary");
    exportButton->setObjectName("export");
    exportButton->setFixedSize(139, 36);
    layout->addWidget(exportButton);
    connect(exportButton, &QPushButton::clicked, this, &MainWindow::exportDialog);
    return top;
}
QWidget* MainWindow::playbackBar() {
    auto* w = bar("#1b2029", 70);
    auto* l = row(w, 18, 8);
    auto* back = button("back", "", "Return to start (Home)");
    play = button("play", "", "Play or pause (Space)", "circle");
    play->setObjectName("play");
    play->setFixedSize(42, 42);
    play->setIconSize({22, 22});
    auto* halt = button("stop", "", "Stop and rewind");
    auto* loop = button("loop", "", "Loop playback");
    loop->setCheckable(true);
    for (auto* item : {back, play, halt, loop})
        l->addWidget(item);
    connect(back, &QPushButton::clicked, this, [this] { seek(bounds(project, mode(), selected).start); });
    connect(play, &QPushButton::clicked, this, &MainWindow::toggle);
    connect(halt, &QPushButton::clicked, this, [this] { stop(true); });
    connect(loop, &QPushButton::toggled, this, [this](bool yes) { player.loop = yes; });
    l->addSpacing(8);
    l->addWidget(separator(30));
    l->addSpacing(10);
    clock = label("", 22, mint);
    clock->setFont(ui::font(23, 600, true));
    duration = label("", 13, muted);
    duration->setFont(ui::font(13, 500, true));
    l->addWidget(clock);
    l->addWidget(duration);
    l->addSpacing(14);
    scope = combo(scopes);
    scope->setObjectName("scope");
    scope->setAccessibleName("Playback scope");
    scope->setToolTip("Audition the full mix, selected track or selected clip");
    scope->setFixedWidth(116);
    l->addWidget(scope);
    connect(scope, &QComboBox::activated, this, [this] { stop(true); });
    l->addStretch();
    meter = new Meter;
    l->addWidget(meter);
    l->addSpacing(5);
    auto* speaker = label("");
    speaker->setPixmap(icon("speaker", muted).pixmap(21, 21));
    l->addWidget(speaker);
    auto* output = slider(0, 100, 35);
    output->setToolTip("Listening volume only. Export uses the master gain.");
    output->setAccessibleName("Listening volume");
    output->setFixedWidth(98);
    auto* level = label("35%", 12, muted);
    level->setFixedWidth(38);
    connect(output, &QSlider::valueChanged, this, [this, level](int n) {
        player.volume = n / 100.f;
        level->setText(QString::number(n) + "%");
    });
    l->addWidget(output);
    l->addWidget(level);
    l->addSpacing(4);
    l->addWidget(separator());
    l->addSpacing(4);
    l->addWidget(label("Master", 12, muted));
    master = numeric(-72, 0, .5, 1, " dB");
    master->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    master->setFixedWidth(99);
    master->setAccessibleName("Master gain");
    master->setToolTip("Applies to playback and export");
    l->addWidget(master);
    connect(master, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        auto p = project;
        p.master = value;
        change(p, selected, true);
    });
    return w;
}
QWidget* MainWindow::arrangement() {
    auto* w = bar("#181c24", 54);
    auto* l = row(w, 16, 6);
    l->addWidget(label("Arrangement", 15, foreground, 620));
    l->addSpacing(9);
    auto* addTrackButton = button("plus", "Track", "Add track (Ctrl+T)", "outline");
    auto* addClipButton = button("plus", "Clip", "Choose a generator", "outline");
    l->addWidget(addTrackButton);
    l->addWidget(addClipButton);
    connect(addTrackButton, &QPushButton::clicked, this, &MainWindow::addTrack);
    connect(addClipButton, &QPushButton::clicked, this, [this, addClipButton] {
        addMenu(addClipButton->mapToGlobal(QPoint{0, addClipButton->height()}));
    });
    l->addStretch();
    auto* snap = label("");
    snap->setPixmap(icon("snap", muted).pixmap(17, 17));
    l->addWidget(snap);
    auto* grid = combo({"Off", "0.1 s", "1 s", "5 s", "15 s", "1 min"});
    grid->setCurrentIndex(2);
    grid->setFixedWidth(90);
    grid->setAccessibleName("Snap interval");
    grid->setToolTip("Snap when dragging. Hold Shift to bypass.");
    connect(grid, &QComboBox::activated, this,
            [this](int i) { timeline->snap = std::array{0., .1, 1., 5., 15., 60.}[i]; });
    l->addWidget(grid);
    l->addSpacing(6);
    l->addWidget(separator());
    auto* out = button("minus", "", "Zoom out");
    auto* in = button("plus", "", "Zoom in");
    auto* fit = button("fit", "", "Fit entire composition");
    l->addWidget(out);
    l->addWidget(in);
    l->addWidget(fit);
    connect(out, &QPushButton::clicked, this, [this] { timeline->zoom(1 / 1.5); });
    connect(in, &QPushButton::clicked, this, [this] { timeline->zoom(1.5); });
    connect(fit, &QPushButton::clicked, timeline, &Timeline::fit);
    return w;
}
QWidget* MainWindow::sidebar() {
    auto* w = bar(panel.name());
    auto* body = column(w, 0, 0);
    auto* tabs = bar("#181c24", 54);
    auto* r = row(tabs, 12, 5);
    inspectTab = button("settings", " Inspector", "Edit selection", "tab");
    auto* browse = button("library", " Library", "Browse generators and frequencies", "tab");
    auto* group = new QButtonGroup(this);
    for (auto* b : {inspectTab, browse}) {
        b->setCheckable(true);
        group->addButton(b, b == inspectTab ? 0 : 1);
        b->setFixedHeight(34);
        r->addWidget(b, 1);
    }
    inspectTab->setChecked(true);
    body->addWidget(tabs);
    body->addWidget(divider(false));
    side = new QStackedWidget;
    inspector = new Inspector;
    library = new LibraryPanel;
    side->addWidget(inspector);
    side->addWidget(library);
    connect(group, &QButtonGroup::idClicked, side, &QStackedWidget::setCurrentIndex);
    body->addWidget(side, 1);
    connect(inspector, &Inspector::clipChanged, this, &MainWindow::setClip);
    connect(inspector, &Inspector::trackChanged, this, [this](Track t) {
        auto p = project;
        p.tracks[selected.track] = t;
        change(p, selected, true);
    });
    connect(inspector, &Inspector::preview, this, [this] {
        stop();
        scope->setCurrentIndex(selected.valid(project) ? 2 : 1);
        position = bounds(project, mode(), selected).start;
        start();
    });
    connect(inspector, &Inspector::savePreset, this,
            [this] { library->store(project.tracks[selected.track].clips[selected.clip]); });
    connect(inspector, &Inspector::add, this, [this] { addMenu(QCursor::pos()); });
    connect(inspector, &Inspector::duplicate, this, [this] { duplicate(1); });
    connect(inspector, &Inspector::remove, this, &MainWindow::remove);
    connect(library, &LibraryPanel::insert, this, [this](Clip c) { insert(c, position); });
    connect(library, &LibraryPanel::apply, this, [this](Clip c) {
        setClip(c);
        inspectTab->click();
    });
    connect(library, &LibraryPanel::hint, this, &MainWindow::notify);
    return w;
}
void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    meter->setFixedWidth(width() >= 1160 ? 145 : 87);
    sidePanel->setFixedWidth(std::clamp(width() / 4, 316, 364));
    monitor->setFixedHeight(std::clamp(height() / 4 - 12, 148, 275));
}
void MainWindow::shortcuts() {
    auto bind = [this](QKeySequence keys, auto fn) {
        auto* key = new QShortcut(keys, this);
        connect(key, &QShortcut::activated, this, fn);
    };
    bind(Qt::Key_Space, [this] {
        if (auto* line = qobject_cast<QLineEdit*>(QApplication::focusWidget()))
            line->insert(" ");
        else
            toggle();
    });
    bind(Qt::Key_Home, [this] { seek(bounds(project, mode(), selected).start); });
    bind(QKeySequence::New, [this] {
        if (confirm()) reset({});
    });
    bind(QKeySequence::Open, [this] { open(); });
    bind(QKeySequence::Save, [this] { save(); });
    bind(QKeySequence::SaveAs, [this] { save(true); });
    bind(QKeySequence::Undo, [this] { history(false); });
    bind(QKeySequence("Ctrl+Shift+Z"), [this] { history(true); });
    bind(QKeySequence("Ctrl+Y"), [this] { history(true); });
    bind(QKeySequence("Ctrl+E"), [this] { exportDialog(); });
    bind(QKeySequence("Ctrl+D"), [this] { duplicate(1); });
    bind(QKeySequence("Ctrl+R"), [this] { repeat(); });
    bind(QKeySequence("Ctrl+T"), [this] { addTrack(); });
    bind(QKeySequence("Ctrl+I"), [this] { insert(makeClip(Kind::Sine), position); });
    bind(QKeySequence::Delete, [this] {
        if (!qobject_cast<QLineEdit*>(QApplication::focusWidget()) &&
            !qobject_cast<QAbstractSpinBox*>(QApplication::focusWidget()))
            remove();
    });
    for (int delta : {-1, 1})
        bind(QKeySequence(delta == 1 ? "Ctrl+]" : "Ctrl+["), [this, delta] {
            if (!project.clipCount()) return;
            QList<Selection> all;
            for (int i = 0; i < project.tracks.size(); ++i)
                for (int j = 0; j < project.tracks[i].clips.size(); ++j)
                    all.append({i, j});
            int index = all.indexOf(selected);
            select(all[index < 0 ? 0 : (index + delta + all.size()) % all.size()]);
        });
}
void MainWindow::showLicenses() {
    QDialog dialog(this);
    dialog.setWindowTitle("About and licenses");
    dialog.resize(710, 610);
    auto* layout = column(&dialog, 18, 12);
    layout->addWidget(label("NeuraDAW " + QCoreApplication::applicationVersion(), 19, foreground, 650));
    auto* summary = label(licenseNotice, 13);
    summary->setWordWrap(true);
    layout->addWidget(summary);
    auto* documents = combo({});
    documents->setAccessibleName("License document");
    documents->addItem("GNU GPL version 3 only", ":/legal/LICENSE");
    documents->addItem("Third-party notices", ":/legal/THIRD_PARTY_NOTICES.md");
    const QDir dir(":/legal/third_party/licenses");
    for (const auto& file : dir.entryList({"*.txt"}, QDir::Files, QDir::Name))
        documents->addItem(file, dir.filePath(file));
    layout->addWidget(documents);
    auto* reader = new QTextBrowser;
    reader->setAccessibleName("License text");
    reader->setOpenExternalLinks(true);
    layout->addWidget(reader, 1);
    auto display = [documents, reader] {
        QFile file(documents->currentData().toString());
        if (!file.open(QIODevice::ReadOnly)) {
            reader->setPlainText("Cannot open this document.");
            return;
        }
        const auto text = QString::fromUtf8(file.readAll());
        if (file.fileName().endsWith(".md"))
            reader->setMarkdown(text);
        else
            reader->setPlainText(text);
    };
    connect(documents, &QComboBox::currentIndexChanged, &dialog, display);
    display();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::projectMenu() {
    QMenu menu(this);
    menu.addAction("New project    Ctrl+N", this, [this] {
        if (confirm()) reset({});
    });
    menu.addAction("Open…    Ctrl+O", this, &MainWindow::open);
    menu.addAction("Open Stillwater demo", this, [this] {
        if (confirm()) reset(demo());
    });
    menu.addSeparator();
    menu.addAction("Rename project…", this, [this] {
        auto text =
            QInputDialog::getText(this, "Rename project", "Project name", QLineEdit::Normal, project.name)
                .trimmed();
        if (text.isEmpty()) return;
        auto p = project;
        p.name = text.left(120);
        change(p, selected);
    });
    menu.addAction("Save    Ctrl+S", this, [this] { save(); });
    menu.addAction("Save as…    Ctrl+Shift+S", this, [this] { save(true); });
    menu.addSeparator();
    menu.addAction("Export audio…    Ctrl+E", this, &MainWindow::exportDialog);
    menu.addSeparator();
    menu.addAction("About and licenses…", this, &MainWindow::showLicenses);
    place(menu, projectButton);
}
void MainWindow::editMenu(Selection s, QPoint pt) {
    QMenu menu(this);
    if (s.valid(project)) {
        menu.addAction("Preview clip", this, [this] { emit inspector->preview(); });
        menu.addAction("Duplicate    Ctrl+D", this, [this] { duplicate(1); });
        menu.addAction("Repeat…    Ctrl+R", this, &MainWindow::repeat);
        int prior = previousClip(project, s);
        if (prior >= 0)
            menu.addAction("Crossfade from previous clip…", this, [this, s, prior] {
                const auto& clips = project.tracks[s.track].clips;
                const double maximum =
                    std::floor(500 * std::min(clips[prior].duration, clips[s.clip].duration)) / 1000;
                bool ok = false;
                const double overlap = QInputDialog::getDouble(
                    this, "Crossfade",
                    "Move this clip to overlap the end of “" + clips[prior].name + "”.\nOverlap in seconds",
                    std::min(5., maximum), .005, maximum, 3, &ok);
                if (!ok) return;
                auto p = project;
                if (crossfade(p, s, overlap))
                    change(p, s);
                else
                    notify("Cannot fit this crossfade within the project.");
            });
        menu.addAction("Save as preset…", this, [this] { emit inspector->savePreset(); });
        menu.addAction("Export clip…", this, [this] {
            stop();
            scope->setCurrentIndex(2);
            exportDialog();
        });
        menu.addSeparator();
    } else {
        menu.addAction("Add clip…", this, [this, pt] { addMenu(pt); });
        menu.addAction("Preview track", this, [this] { emit inspector->preview(); });
        menu.addAction("Export track…", this, [this] {
            stop();
            scope->setCurrentIndex(1);
            exportDialog();
        });
        menu.addSeparator();
    }
    menu.addAction(s.clip >= 0 ? "Delete clip" : "Delete track", this, &MainWindow::remove);
    menu.exec(pt);
}
void MainWindow::change(Project p, Selection s, bool group) {
    if (p == project) {
        timeline->setProject(project, selected);
        return;
    }
    auto* focus = QApplication::focusWidget();
    if (!group || !focus || lastControl != focus || s != selected || !editTime.isValid() ||
        editTime.elapsed() > 600) {
        past.append({project, selected});
        if (past.size() > 100) past.removeFirst();
    }
    lastControl = group ? focus : nullptr;
    editTime.start();
    future.clear();
    project = p;
    selected = s;
    refresh();
    if (player.active()) player.replace(Engine(project, monitorRate, mode(), selected));
}
void MainWindow::history(bool forward) {
    auto& to = forward ? future : past;
    if (to.isEmpty()) return;
    (forward ? past : future).append({project, selected});
    auto state = to.takeLast();
    project = state.p;
    selected = state.s;
    lastControl.clear();
    refresh();
    if (player.active()) player.replace(Engine(project, monitorRate, mode(), selected));
}
void MainWindow::select(Selection s) {
    if (selected != s && mode() != Scope::Mix) stop();
    selected = s;
    lastControl.clear();
    refresh();
    if (mode() != Scope::Mix && !player.active()) seek(bounds(project, mode(), selected).start);
}
void MainWindow::setClip(Clip c) {
    if (!selected.valid(project)) return;
    auto p = project;
    c.duration = std::max(c.duration, minDuration);
    c.start = std::min(c.start, maxTime - c.duration);
    p.tracks[selected.track].clips[selected.clip] = c;
    change(p, selected, true);
}
void MainWindow::refresh() {
    Q_ASSERT(selected.track >= 0 && selected.track < project.tracks.size());
    if (!selected.valid(project) && mode() == Scope::Clip) scope->setCurrentIndex(0);
    if (auto* model = qobject_cast<QStandardItemModel*>(scope->model()))
        model->item(2)->setEnabled(selected.valid(project));
    auto name = project.name + (saved == project ? "" : "  •");
    projectButton->setText("  " + projectButton->fontMetrics().elidedText(name, Qt::ElideRight, 184));
    setWindowTitle(name + " — NeuraDAW");
    undo->setEnabled(!past.isEmpty());
    redo->setEnabled(!future.isEmpty());
    {
        QSignalBlocker guard(master);
        master->setValue(project.master);
    }
    timeline->setProject(project, selected);
    inspector->display(project, selected);
    library->display(project, selected);
    info->setText(QString("%1 clips     •     48 kHz     •     Stereo").arg(project.clipCount()));
    position = std::min(position, project.duration());
    refreshClock();
    previewTimer.start(40);
}
void MainWindow::refreshClock() {
    clock->setText(clockText(position, true));
    duration->setText("/  " + clockText(project.duration()));
    timeline->setCursorTime(position, player.active());
}
void MainWindow::insert(Clip c, double at) {
    if (project.clipCount() >= maxClips) {
        notify("This project has reached the clip limit.");
        return;
    }
    auto p = project;
    auto& t = p.tracks[selected.track];
    c.start = std::clamp(std::round(at * 1000.) / 1000., 0., maxTime - c.duration);
    t.clips.append(c);
    change(p, {selected.track, int(t.clips.size() - 1)});
    inspectTab->click();
}
void MainWindow::addTrack() {
    if (project.tracks.size() >= maxTracks) {
        notify("This project has reached the track limit.");
        return;
    }
    auto p = project;
    Track t;
    t.name = "Track " + QString::number(p.tracks.size() + 1);
    t.color = p.tracks.size() % 8;
    p.tracks.append(t);
    change(p, {int(p.tracks.size() - 1), -1});
    inspectTab->click();
    timeline->verticalScrollBar()->setValue(timeline->verticalScrollBar()->maximum());
}
void MainWindow::addMenu(QPoint point) {
    QMenu menu(this);
    for (int i = 0; i < int(Kind::Count); ++i) {
        if (i == 4 || i == 8 || i == 11) menu.addSeparator();
        menu.addAction(kindName(Kind(i)), this, [this, i] { insert(makeClip(Kind(i)), position); });
    }
    menu.exec(point);
}
void MainWindow::repeat() {
    if (!selected.valid(project)) return;
    bool ok = false;
    int n = QInputDialog::getInt(this, "Repeat clip", "Additional copies", 2, 1, 1000, 1, &ok);
    if (ok) duplicate(n);
}
void MainWindow::duplicate(int count) {
    if (!selected.valid(project)) return;
    auto p = project;
    auto& clips = p.tracks[selected.track].clips;
    auto c = clips[selected.clip];
    if (c.end() + c.duration * count > maxTime || project.clipCount() + count > maxClips) {
        notify("Repetition would exceed 24 hours or 10,000 clips.");
        return;
    }
    double initial = c.start;
    for (int i = 1; i <= count; ++i) {
        c.start = initial + c.duration * i;
        clips.append(c);
    }
    change(p, {selected.track, int(clips.size() - 1)});
}
void MainWindow::remove() {
    auto p = project;
    int t = selected.track;
    if (selected.valid(project))
        p.tracks[t].clips.removeAt(selected.clip);
    else {
        if (!p.tracks[t].clips.isEmpty() &&
            QMessageBox::question(this, "Remove track", "Remove this track and all its clips?") !=
                QMessageBox::Yes)
            return;
        p.tracks.removeAt(t);
        if (p.tracks.isEmpty()) p.tracks.append(Track{});
        t = std::min(t, int(p.tracks.size() - 1));
    }
    change(p, {t, -1});
}
void MainWindow::notify(QString text) {
    message->setText(text);
    noticeTimer.start(4500);
}
Scope MainWindow::mode() const {
    return Scope(scope->currentIndex());
}
void MainWindow::showPreview() {
    if (player.active()) return;
    auto range = bounds(project, mode(), selected);
    double time = position;
    if (time <= range.start || time >= range.end)
        time = range.start + std::min(15., (range.end - range.start) * .25);
    Window window;
    Engine(project, monitorRate, mode(), selected).render(frameAt(time, monitorRate) - fftSize / 2, window);
    monitor->setSource(project, mode(), selected);
    monitor->showAudio(window, "Preview  " + clockText(time), false);
}
void MainWindow::toggle() {
    if (player.active())
        stop();
    else
        start();
}
void MainWindow::start() {
    auto range = bounds(project, mode(), selected);
    if (range.empty()) {
        notify("Select a clip or a track with sound to play.");
        return;
    }
    if (position < range.start || position >= range.end) position = range.start;
    player.play(Engine(project, monitorRate, mode(), selected), frameAt(position, monitorRate));
    play->setIcon(icon("pause", ink));
    poll.start(33);
}
void MainWindow::stop(bool rewind) {
    bool wasPlaying = poll.isActive();
    poll.stop();
    player.stop();
    if (wasPlaying) position = std::min(project.duration(), double(player.snapshot().position) / monitorRate);
    if (rewind) position = bounds(project, mode(), selected).start;
    play->setIcon(icon("play", ink));
    meter->set(0, 0, false);
    refreshClock();
    previewTimer.start(40);
}
void MainWindow::seek(double s) {
    bool resume = player.active();
    if (resume) stop();
    position = std::clamp(s, 0., maxTime);
    refreshClock();
    if (resume)
        start();
    else
        previewTimer.start(40);
}
void MainWindow::tick() {
    const auto data = player.snapshot();
    if (!player.active()) {
        stop();
        auto error = player.snapshot().error;
        if (!error.isEmpty())
            QMessageBox::warning(
                this, "Cannot play audio",
                error + "\nCheck the default stereo device and PortAudio. Offline export remains available.");
        return;
    }
    position = double(data.position) / monitorRate;
    refreshClock();
    double left = 0, right = 0;
    for (auto s : data.samples) {
        left = std::max(left, std::abs(double(s.l)));
        right = std::max(right, std::abs(double(s.r)));
    }
    meter->set(left, right, data.limited);
    monitor->showAudio(data.samples, data.limited ? "Soft limit" : "Live", true);
    if (data.underruns) notify(QString("Playback underruns   %1").arg(data.underruns));
}
bool MainWindow::confirm() {
    if (saved == project) return true;
    auto answer = QMessageBox::question(this, "Unsaved project", "Save changes to “" + project.name + "”?",
                                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                        QMessageBox::Save);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save());
}
void MainWindow::closeEvent(QCloseEvent* event) {
    if (!confirm()) {
        event->ignore();
        return;
    }
    stop();
    event->accept();
}
namespace {
QString fileName(QString text) {
    text.replace('/', '-');
    text.replace('\\', '-');
    return text;
}
QString destination(QWidget* parent, QString title, QString proposed, QString suffix) {
    auto path = QFileDialog::getSaveFileName(parent, title, proposed, "*." + suffix, nullptr,
                                             QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty()) return {};
    if (!path.endsWith("." + suffix, Qt::CaseInsensitive)) path += "." + suffix;
    if (QFile::exists(path) &&
        QMessageBox::question(parent, title, "Replace “" + QFileInfo(path).fileName() + "”?",
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes)
        return {};
    return path;
}
} // namespace
bool MainWindow::save(bool saveAs) {
    auto path = file;
    if (path.isEmpty() || saveAs)
        path = destination(this, "Save project", fileName(project.name) + ".neura", "neura");
    if (path.isEmpty()) return false;
    try {
        saveJson(path, encode(project));
        file = path;
        saved = project;
        lastControl.clear();
        refresh();
        notify("Saved   " + path);
        return true;
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Cannot save", e.what());
        return false;
    }
}
void MainWindow::open() {
    auto path =
        QFileDialog::getOpenFileName(this, "Open project", {}, "NeuraDAW projects (*.neura);;All files (*)");
    if (path.isEmpty()) return;
    try {
        auto p = decodeProject(readJson(path));
        if (confirm()) reset(p, path);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Cannot open", e.what());
    }
}
void MainWindow::reset(Project p, QString path) {
    stop();
    project = saved = p;
    file = path;
    selected = {0, p.tracks[0].clips.isEmpty() ? -1 : 0};
    position = 0;
    scope->setCurrentIndex(0);
    past.clear();
    future.clear();
    inspectTab->click();
    refresh();
    timeline->fit();
    timeline->verticalScrollBar()->setValue(0);
}
void MainWindow::exportDialog() {
    if (!project.clipCount()) {
        notify("Add a clip before exporting.");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("Export audio");
    dialog.setMinimumWidth(370);
    auto* body = column(&dialog, 20, 10);
    body->addWidget(label("Export audio", 18, foreground, 650));
    auto field = [&](QString title, QStringList choices) {
        auto* b = combo(choices);
        b->setAccessibleName(title);
        body->addWidget(label(title, 12, muted));
        body->addWidget(b);
        return b;
    };
    auto* source = field("Source", scopes);
    source->setCurrentIndex(scope->currentIndex());
    source->setObjectName("exportScope");
    auto* format = field("Format", {"WAV", "FLAC", "MP3", "Ogg"});
    auto* rate = field("Sample rate", {});
    auto* quality = field("Quality", {});
    auto update = [=] {
        QString f = format->currentText().toLower();
        quality->clear();
        quality->addItems(qualities(f));
        quality->setCurrentIndex(1);
        rate->clear();
        rate->addItems({"44100", "48000"});
        if (f != "mp3") rate->addItem("96000");
        rate->setCurrentIndex(1);
    };
    connect(format, &QComboBox::currentIndexChanged, &dialog, update);
    update();
    auto* details = label("", 12, muted);
    body->addWidget(details);
    auto* actions = row();
    auto* cancel = button("", "Cancel", "Close dialog", "outline");
    auto* submit = button("export", " Export…", "Choose a destination", "primary");
    submit->setObjectName("exportSubmit");
    actions->addStretch();
    actions->addWidget(cancel);
    actions->addWidget(submit);
    body->addLayout(actions);
    auto summary = [=, this] {
        auto r = bounds(project, Scope(source->currentIndex()), selected);
        details->setText(r.empty() ? "Select a source with clips."
                                   : clockText(r.end - r.start, true) + "   ·   Stereo   ·   Master " +
                                         db(project.master));
        submit->setEnabled(!r.empty());
    };
    connect(source, &QComboBox::currentIndexChanged, &dialog, summary);
    summary();
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(submit, &QPushButton::clicked, &dialog, &QDialog::accept);
    if (!dialog.exec()) return;
    const ExportOptions opts{Scope(source->currentIndex()), selected, rate->currentText().toInt(),
                             quality->currentIndex()};
    const QString ext = format->currentText().toLower();
    const auto& t = project.tracks[selected.track];
    auto name = opts.scope == Scope::Mix     ? project.name
                : opts.scope == Scope::Track ? t.name
                                             : t.clips[selected.clip].name;
    auto path = destination(this, "Export audio", fileName(name) + "." + ext, ext);
    if (path.isEmpty()) return;
    QProgressDialog progress("Rendering " + QFileInfo(path).fileName(), "Cancel", 0, 100, this);
    progress.setWindowTitle("Export audio");
    progress.setMinimumWidth(380);
    progress.setAutoClose(false);
    progress.setMinimumDuration(0);
    std::atomic<int> percent{0};
    std::atomic<bool> canceled{false};
    QFutureWatcher<ExportResult> watcher;
    QTimer timer;
    connect(&timer, &QTimer::timeout, &progress, [&] { progress.setValue(std::min(99, percent.load())); });
    connect(&progress, &QProgressDialog::canceled, &progress, [&] { canceled = true; });
    connect(&watcher, &QFutureWatcherBase::finished, &progress, &QDialog::accept);
    watcher.setFuture(QtConcurrent::run([&, p = project] {
        return exportAudio(p, path, opts, [&](int n) {
            percent = n;
            return !canceled;
        });
    }));
    timer.start(75);
    progress.exec();
    if (!watcher.isFinished()) canceled = true;
    watcher.waitForFinished();
    auto result = watcher.result();
    if (!result.error.isEmpty())
        QMessageBox::warning(this, "Cannot export", result.error);
    else if (result.canceled)
        notify("Export canceled");
    else {
        QString msg = "Exported   " + path;
        if (result.peak > .8) msg += "    •    Soft limiting applied";
        notify(msg);
    }
}
} // namespace neura::ui
