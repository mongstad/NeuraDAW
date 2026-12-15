// SPDX-License-Identifier: GPL-3.0-only
#include "inspector.h"
#include <QScrollBar>

namespace neura::ui {
void Inspector::section(QString text) {
    body->addSpacing(4);
    body->addWidget(divider(false));
    body->addSpacing(2);
    body->addWidget(label(text, 11, muted, 700));
}
QWidget* Inspector::pair(QString a, Field first, QString b, Field second, double lo, double hi, double step,
                         int decimals, QString units) {
    auto* w = new QWidget;
    auto* fields = row(w, 0, 10);
    for (auto [title, key] : {std::pair{a, first}, std::pair{b, second}}) {
        auto* v = column(nullptr, 0, 5);
        auto* box = numeric(lo, hi, step, decimals, units);
        box->setAccessibleName(title);
        box->setObjectName(title);
        v->addWidget(label(title, 12, muted));
        v->addWidget(box);
        fields->addLayout(v, 1);
        refresh.append([=, this] {
            if (key == &Clip::duration) box->setRange(minDuration, maxTime - clip.start);
            if (key == &Clip::start) box->setMaximum(maxTime - clip.duration);
            box->setValue(clip.*key);
        });
        connect(box, &QDoubleSpinBox::valueChanged, this, [=, this](double x) {
            if (updating) return;
            if (key == &Clip::hz && clip.hz == clip.endHz) clip.endHz = x;
            if (key == &Clip::beat && clip.beat == clip.endBeat) clip.endBeat = x;
            clip.*key = x;
            emit clipChanged(clip);
        });
    }
    body->addWidget(w);
    return w;
}
void Inspector::volume(QString text, Field key, double lo, double hi, QString units, double factor) {
    auto* r = row(nullptr, 0, 9);
    auto* s = slider(qRound(lo * 10), qRound(hi * 10), 0);
    s->setAccessibleName(text);
    auto* value = numeric(lo, hi, 1, 1, units);
    value->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    value->setFixedWidth(105);
    value->setAccessibleName(text);
    auto* title = label(text, 12, muted);
    title->setMinimumWidth(46);
    r->addWidget(title);
    r->addWidget(s, 1);
    r->addWidget(value);
    body->addLayout(r);
    connect(s, &QSlider::valueChanged, this, [=, this](int n) {
        if (!updating) value->setValue(n / 10.);
    });
    connect(value, &QDoubleSpinBox::valueChanged, this, [=, this](double n) {
        if (updating) return;
        if (current.clip >= 0) {
            clip.*key = n / factor;
            emit clipChanged(clip);
        } else {
            (key == &Clip::gain ? track.gain : track.pan) = n / factor;
            emit trackChanged(track);
        }
    });
    refresh.append([=, this] {
        auto n = factor * (current.clip >= 0 ? clip.*key : key == &Clip::gain ? track.gain : track.pan);
        s->setValue(qRound(n * 10));
        value->setValue(n);
    });
}
Inspector::Inspector() {
    auto* page = new QWidget;
    setWidget(page);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body = column(page, 16, 10);
    body->setAlignment(Qt::AlignTop);
    auto* heading = row(nullptr, 0, 3);
    type = label("", 11, mint, 700);
    heading->addWidget(type);
    heading->addStretch();
    listen = button("play", "", "Preview selection");
    copy = button("duplicate", "", "Duplicate clip (Ctrl+D)");
    save = button("bookmark", "", "Save as a sound preset");
    auto* trash = button("trash", "", "Remove selection");
    for (auto* b : {listen, copy, save, trash})
        heading->addWidget(b);
    connect(listen, &QPushButton::clicked, this, &Inspector::preview);
    connect(copy, &QPushButton::clicked, this, &Inspector::duplicate);
    connect(save, &QPushButton::clicked, this, &Inspector::savePreset);
    connect(trash, &QPushButton::clicked, this, &Inspector::remove);
    body->addLayout(heading);
    name = new QLineEdit;
    name->setProperty("look", "title");
    name->setMaxLength(120);
    name->setToolTip("Click to rename");
    name->setAccessibleName("Selection name");
    body->addWidget(name);
    connect(name, &QLineEdit::editingFinished, this, [this] {
        if (updating) return;
        QString text = name->text().trimmed();
        if (text.isEmpty()) {
            name->setText(current.clip >= 0 ? clip.name : track.name);
            return;
        }
        if (current.clip >= 0) {
            clip.name = text;
            emit clipChanged(clip);
        } else {
            track.name = text;
            emit trackChanged(track);
        }
    });
    auto* root = body;
    auto startArea = [&]() {
        auto* w = new QWidget;
        root->addWidget(w);
        body = column(w, 0, 10);
        return w;
    };
    trackArea = startArea();
    body->addWidget(label("Track color", 12, muted));
    color = combo({"Seafoam", "Lavender", "Apricot", "Sky", "Rose", "Honey", "Leaf", "Iris"});
    for (int i = 0; i < color->count(); ++i) {
        QPixmap px(14, 14);
        px.fill(accent(i));
        color->setItemIcon(i, QIcon(px));
    }
    connect(color, &QComboBox::activated, this, [this](int k) {
        track.color = k;
        emit trackChanged(track);
    });
    body->addWidget(color);
    auto* flags = row();
    mute = button("", "Mute", "Mute in the full mix", "outline");
    solo = button("", "Solo", "Solo in the full mix", "outline");
    for (auto* b : {mute, solo}) {
        b->setCheckable(true);
        flags->addWidget(b, 1);
        connect(b, &QPushButton::clicked, this, [this, b](bool yes) {
            (b == mute ? track.mute : track.solo) = yes;
            emit trackChanged(track);
        });
    }
    body->addLayout(flags);
    auto* insert = button("plus", "Add clip", "Add a new sound on this track", "outline");
    body->addWidget(insert);
    connect(insert, &QPushButton::clicked, this, &Inspector::add);
    clipArea = startArea();
    QStringList kinds;
    for (int k = 0; k < int(Kind::Count); ++k)
        kinds.append(kindName(Kind(k)));
    kind = combo(kinds);
    kind->setObjectName("generator");
    kind->setAccessibleName("Generator");
    body->addWidget(kind);
    connect(kind, &QComboBox::activated, this, [this](int k) {
        auto next = makeClip(Kind(k));
        if (clip.name == kindName(clip.kind)) clip.name = next.name;
        if (next.kind == Kind::Sweep && clip.hz == clip.endHz) clip.endHz = clip.hz > .02 ? clip.hz * .5 : 1;
        if (clip.kind == Kind::Sweep && next.kind == Kind::Sine) clip.endHz = clip.hz;
        clip.kind = next.kind;
        emit clipChanged(clip);
    });
    help = label("", 12, muted);
    help->setWordWrap(true);
    body->addWidget(help);
    pitch = pair("Carrier", &Clip::hz, "End pitch", &Clip::endHz, .01, 16000, 1, 3, " Hz");
    beat = pair("Beat rate", &Clip::beat, "End beat", &Clip::endBeat, .01, 200, .1, 3, " Hz");
    auto integer = [&](QString name, int Clip::* key, int max) {
        auto* w = new QWidget;
        auto* l = row(w);
        auto* input = numeric(1, max, 1, 0);
        input->setAccessibleName(name);
        l->addWidget(label(name, 12, muted), 1);
        l->addWidget(input, 1);
        refresh.append([=, this] { input->setValue(clip.*key); });
        connect(input, &QDoubleSpinBox::valueChanged, this, [=, this](double x) {
            if (!updating) {
                clip.*key = int(x);
                emit clipChanged(clip);
            }
        });
        body->addWidget(w);
        return w;
    };
    seed = integer("Random seed", &Clip::seed, 999999);
    partials = integer("Partials", &Clip::partials, 24);
    section("TIMING");
    pair("Start", &Clip::start, "Duration", &Clip::duration, 0, maxTime, 1, 3, " s");
    pair("Fade in", &Clip::fadeIn, "Fade out", &Clip::fadeOut, 0, maxTime, .5, 3, " s");
    body = root;
    section("MIX");
    volume("Gain", &Clip::gain, -72, 6, " dB");
    volume("Pan", &Clip::pan, -100, 100, " %", 100);
    auto* mod = startArea();
    refresh.append([=, this] { mod->setVisible(current.clip >= 0); });
    section("EVOLUTION");
    volume("Level Δ", &Clip::gainChange, -60, 12, " dB");
    volume("Depth", &Clip::modDepth, 0, 100, " %", 100);
    auto* rate = numeric(.001, 30, .01, 3, " Hz");
    auto* r = row();
    r->addWidget(label("Amplitude modulation", 12, muted), 3);
    r->addWidget(rate, 2);
    rate->setAccessibleName("Amplitude modulation rate");
    body->addLayout(r);
    refresh.append([=, this] { rate->setValue(clip.modRate); });
    connect(rate, &QDoubleSpinBox::valueChanged, this, [=, this](double x) {
        if (!updating) {
            clip.modRate = x;
            emit clipChanged(clip);
        }
    });
    auto* tip =
        label("Level Δ changes the gain over the clip. Depth controls how much the sound pulses.", 12, muted);
    tip->setWordWrap(true);
    body->addWidget(tip);
    root->addStretch();
}
void Inspector::display(const Project& p, Selection s) {
    updating = true;
    if (s != current) verticalScrollBar()->setValue(0);
    current = s;
    track = p.tracks[s.track];
    const bool selected = s.valid(p);
    if (selected) clip = track.clips[s.clip];
    type->setText(selected ? "CLIP" : "TRACK");
    type->setStyleSheet("color:" + accent(track.color).name());
    color->setCurrentIndex(track.color);
    mute->setChecked(track.mute);
    solo->setChecked(track.solo);
    name->setText(selected ? clip.name : track.name);
    save->setVisible(selected);
    copy->setVisible(selected);
    clipArea->setVisible(selected);
    trackArea->setVisible(!selected);
    kind->setCurrentIndex(int(clip.kind));
    help->setText(description(clip.kind));
    pitch->setVisible(hasPitch(clip.kind));
    beat->setVisible(hasBeat(clip.kind));
    seed->setVisible(hasSeed(clip.kind));
    partials->setVisible(clip.kind == Kind::Harmonics);
    for (const auto& update : std::as_const(refresh))
        update();
    updating = false;
}
} // namespace neura::ui
