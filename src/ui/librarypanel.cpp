// SPDX-License-Identifier: GPL-3.0-only
#include "librarypanel.h"
#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QDir>
#include <QInputDialog>
#include <QMessageBox>
#include <QStandardPaths>

namespace neura::ui {
LibraryPanel::LibraryPanel() {
    auto* body = column(this, 14, 10);
    auto* tabs = row();
    auto* group = new QButtonGroup(this);
    for (int i = 0; i < 2; ++i) {
        auto* b = button("", i ? "Frequencies" : "Presets", "Switch category", "outline");
        group->addButton(b, i);
        b->setCheckable(true);
        b->setChecked(!i);
        tabs->addWidget(b, 1);
    }
    body->addLayout(tabs);
    search = new QLineEdit;
    search->setPlaceholderText("Search the library");
    search->setClearButtonEnabled(true);
    body->addWidget(search);
    tree = new QTreeWidget;
    tree->setHeaderHidden(true);
    tree->setIndentation(14);
    tree->setObjectName("libraryTree");
    tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body->addWidget(tree, 1);
    note = label("", 12, muted);
    note->setWordWrap(true);
    body->addWidget(note);
    target = combo({});
    target->setAccessibleName("Apply frequency to");
    body->addWidget(target);
    auto* actions = row();
    use = button("", "Insert preset", "Use this library entry", "primary");
    actions->addWidget(use, 1);
    remove = button("trash", "", "Delete personal entry");
    actions->addWidget(remove);
    body->addLayout(actions);
    auto* add = button("plus", "Custom frequency", "Add a frequency to a collection", "outline");
    body->addWidget(add);
    path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/library.json";
    if (QFile::exists(path)) {
        try {
            custom = Library::load(path);
        } catch (const std::exception& e) {
            path.clear();
            QMessageBox::warning(this, "Library is read-only", e.what());
        }
    }
    connect(group, &QButtonGroup::idClicked, this, [this](int i) {
        page = i;
        search->clear();
        populate();
    });
    connect(tree, &QTreeWidget::currentItemChanged, this, [this] { describe(); });
    connect(tree, &QTreeWidget::itemDoubleClicked, this, [this] { activate(); });
    connect(search, &QLineEdit::textChanged, this, [this] { populate(); });
    connect(use, &QPushButton::clicked, this, &LibraryPanel::activate);
    connect(add, &QPushButton::clicked, this, &LibraryPanel::addFrequency);
    connect(remove, &QPushButton::clicked, this, [this] {
        int n = index();
        if (n < 0 ||
            QMessageBox::question(this, "Library", "Delete this personal entry?") != QMessageBox::Yes)
            return;
        Library lib = custom;
        if (page)
            lib.frequencies.removeAt(n);
        else
            lib.sounds.removeAt(n);
        save(lib);
    });
    populate();
}
int LibraryPanel::index() const {
    auto* item = tree->currentItem();
    return item && item->parent() ? item->data(0, Qt::UserRole).toInt() : -1;
}
void LibraryPanel::populate() {
    tree->clear();
    sounds = custom.sounds + presets();
    frequencies = custom.frequencies + references();
    QMap<QString, QTreeWidgetItem*> groups;
    auto add = [&](QString category, QString name, int i) {
        if (!(category + " " + name).contains(search->text().trimmed(), Qt::CaseInsensitive)) return;
        auto*& g = groups[category];
        if (!g) {
            g = new QTreeWidgetItem(tree, {category});
            g->setForeground(0, mint);
            g->setFont(0, ui::font(12, 650));
            g->setExpanded(true);
        }
        auto* item = new QTreeWidgetItem(g, {name});
        item->setData(0, Qt::UserRole, i);
        item->setToolTip(0, name);
    };
    if (page) {
        for (int i = 0; i < frequencies.size(); ++i) {
            auto& f = frequencies[i];
            auto name = f.name;
            if (!name.endsWith(" Hz"))
                name += "   ·   " + num(f.low) + (f.high == f.low ? "" : "–" + num(f.high)) + " Hz";
            add(i < custom.frequencies.size() ? "My collection  /  " + f.group : f.group, name, i);
        }
    } else
        for (int i = 0; i < sounds.size(); ++i) {
            const int n = i - custom.sounds.size();
            add(n < 0 ? "My presets" : n < 8 ? "Stillwater" : "Generators", sounds[i].name, i);
        }
    if (tree->topLevelItemCount()) tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    describe();
}
void LibraryPanel::display(const Project& p, Selection s) {
    valid = s.valid(p);
    if (valid) clip = p.tracks[s.track].clips[s.clip];
    describe();
}
void LibraryPanel::describe() {
    int n = index();
    target->clear();
    target->hide();
    remove->setVisible(n >= 0 && n < (page ? custom.frequencies.size() : custom.sounds.size()));
    use->setEnabled(n >= 0);
    use->setText(page ? "Apply to clip" : "Insert preset");
    if (n < 0) {
        note->setText("Select an entry to see details.");
        return;
    }
    if (!page) {
        auto& c = sounds[n];
        note->setText(kindName(c.kind) + "   ·   " + clockText(c.duration) + "\n" + description(c.kind));
        return;
    }
    auto& f = frequencies[n];
    note->setText(f.note + (valid ? "" : " Select a clip first."));
    if (valid) {
        if (hasBeat(clip.kind) && f.midpoint() <= 200)
            target->addItem("Beat rate   ·   " + num(f.midpoint()) + " Hz", 0);
        if (hasPitch(clip.kind)) {
            target->addItem("Carrier   ·   " + num(f.midpoint()) + " Hz", 1);
            if (f.low != f.high)
                target->addItem("Pitch sweep   ·   " + num(f.low) + "–" + num(f.high) + " Hz", 2);
        }
        if (f.midpoint() <= 30) target->addItem("Modulation   ·   " + num(f.midpoint()) + " Hz", 3);
        if (!target->count()) note->setText("Select a pitched generator to use this frequency.");
    }
    target->setVisible(target->count() > 0);
    use->setEnabled(target->count() > 0);
}
void LibraryPanel::activate() {
    int n = index();
    if (n < 0 || !use->isEnabled()) return;
    if (!page) {
        emit insert(sounds[n]);
        return;
    }
    auto f = frequencies[n];
    switch (target->currentData().toInt()) {
    case 0:
        clip.beat = clip.endBeat = f.midpoint();
        break;
    case 1:
        clip.hz = clip.endHz = f.midpoint();
        break;
    case 2:
        clip.hz = f.low;
        clip.endHz = f.high;
        break;
    case 3:
        clip.modRate = f.midpoint();
        if (!clip.modDepth) clip.modDepth = .5;
        break;
    }
    emit apply(clip);
}
void LibraryPanel::save(Library lib) {
    try {
        require(!path.isEmpty(), "Resolve the invalid library file before saving.");
        require(QDir().mkpath(QFileInfo(path).absolutePath()), "Cannot create the application data folder.");
        lib.save(path);
        custom = lib;
        populate();
        emit hint("Library saved locally");
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Library", e.what());
    }
}
void LibraryPanel::store(Clip c) {
    auto name =
        QInputDialog::getText(this, "Save preset", "Preset name", QLineEdit::Normal, c.name).trimmed();
    if (name.isEmpty()) return;
    c.name = name.left(120);
    c.start = 0;
    auto lib = custom;
    lib.sounds.prepend(c);
    save(lib);
}
void LibraryPanel::addFrequency() {
    QDialog dialog(this);
    dialog.setWindowTitle("Custom frequency");
    dialog.setMinimumWidth(320);
    auto* body = column(&dialog, 18, 10);
    auto* group = combo({"Favorites"});
    for (auto& f : custom.frequencies)
        if (group->findText(f.group) < 0) group->addItem(f.group);
    group->setEditable(true);
    auto* name = new QLineEdit;
    name->setMaxLength(120);
    body->addWidget(label("Collection"));
    body->addWidget(group);
    body->addWidget(label("Name"));
    body->addWidget(name);
    auto* lo = numeric(.01, 16000, 1, 3, " Hz");
    auto* hi = numeric(.01, 16000, 1, 3, " Hz");
    body->addWidget(label("Frequency"));
    body->addWidget(lo);
    body->addWidget(label("Upper bound for a range"));
    body->addWidget(hi);
    connect(lo, &QDoubleSpinBox::valueChanged, hi, [hi](double x) {
        hi->setMinimum(x);
        hi->setValue(x);
    });
    lo->setValue(440);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    body->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!name->text().trimmed().isEmpty() && !group->currentText().trimmed().isEmpty())
            dialog.accept();
        else
            QMessageBox::information(&dialog, "Custom frequency", "Enter a name and collection.");
    });
    if (!dialog.exec()) return;
    auto lib = custom;
    lib.frequencies.prepend({group->currentText().trimmed().left(120), name->text().trimmed(),
                             "Personal collection", lo->value(), hi->value()});
    save(lib);
}
} // namespace neura::ui
