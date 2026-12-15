// SPDX-License-Identifier: GPL-3.0-only
#include "player.h"
#include <QLibrary>
#include <cmath>
#include <stdexcept>

namespace neura {
namespace {
constexpr int blockSize = 512;
// The small blocking subset of the PortAudio v19 ABI. Loading it lazily lets
// the editor and offline renderer work on machines without an audio device.
class Output {
    QLibrary lib{"portaudio", 2};
    using Callback = int(const void*, void*, unsigned long, const void*, unsigned long, void*);
    int (*initialize)() = nullptr, (*terminate)() = nullptr;
    int (*open)(void**, int, int, unsigned long, double, unsigned long, Callback*, void*) = nullptr;
    int (*start)(void*) = nullptr, (*stop)(void*) = nullptr, (*close)(void*) = nullptr;
    int (*write)(void*, const void*, unsigned long) = nullptr;
    const char* (*message)(int) = nullptr;
    void* stream = nullptr;
    bool initialized = false;
    template <class T> void bind(T& fn, const char* name) {
        fn = reinterpret_cast<T>(lib.resolve(name));
        require(fn != nullptr, "PortAudio is missing " + QString(name));
    }
    void check(int code) {
        if (code < 0) throw std::runtime_error(message(code));
    }

  public:
    void begin() {
        if (!lib.load()) {
            lib.setFileName("portaudio");
            require(lib.load(), "PortAudio v19 is required for playback.");
        }
        bind(initialize, "Pa_Initialize");
        bind(terminate, "Pa_Terminate");
        bind(message, "Pa_GetErrorText");
        bind(open, "Pa_OpenDefaultStream");
        bind(start, "Pa_StartStream");
        bind(stop, "Pa_StopStream");
        bind(close, "Pa_CloseStream");
        bind(write, "Pa_WriteStream");
        check(initialize());
        initialized = true;
        void* device = nullptr;
        constexpr unsigned long paFloat32 = 1;
        check(open(&device, 0, 2, paFloat32, monitorRate, blockSize, nullptr, nullptr));
        stream = device;
        check(start(stream));
    }
    bool send(const Frame* frames, int count) {
        const int result = write(stream, frames, count);
        constexpr int paOutputUnderflowed = -9980;
        if (result == paOutputUnderflowed) return false;
        check(result);
        return true;
    }
    ~Output() {
        if (stream) {
            stop(stream);
            close(stream);
        }
        if (initialized) terminate();
    }
};
} // namespace

Player::~Player() {
    stop();
}
void Player::stop() {
    worker.request_stop();
    if (worker.joinable()) worker.join();
}
void Player::play(Engine plan, Sample at) {
    stop();
    if (at < plan.begin || at >= plan.end) at = plan.begin;
    info = {};
    info.position = at;
    replacement.reset();
    if (plan.begin >= plan.end) return;
    running = true;
    worker = std::jthread([this, plan = std::move(plan), at](std::stop_token token) mutable {
        try {
            run(token, std::move(plan), at);
        } catch (const std::exception& e) {
            std::lock_guard lock(mutex);
            info.error = e.what();
        }
        running = false;
    });
}
void Player::replace(Engine plan) {
    auto next = std::make_unique<Engine>(std::move(plan));
    std::lock_guard lock(mutex);
    replacement = std::move(next);
}
PlaybackInfo Player::snapshot() const {
    std::lock_guard lock(mutex);
    return info;
}
void Player::run(std::stop_token token, Engine engine, Sample pos) {
    Output output;
    output.begin();
    std::array<Frame, blockSize> block, old;
    float level = 0;
    while (pos < engine.end) {
        bool finishing = token.stop_requested();
        std::unique_ptr<Engine> next;
        {
            std::lock_guard lock(mutex);
            next = std::move(replacement);
        }
        if (next && (pos < next->begin || pos >= next->end)) {
            finishing = true;
            next.reset();
        }
        const int n = int(std::min<Sample>(blockSize, engine.end - pos));
        if (next) {
            engine.render(pos, std::span(old).first(n));
            engine = std::move(*next);
        }
        const float peak = engine.render(pos, std::span(block).first(n));
        const float target = finishing ? 0.f : volume.load();
        for (int i = 0; i < n; ++i) {
            const float u = float(i + 1) / n;
            if (next) {
                block[i].l = std::lerp(old[i].l, block[i].l, u);
                block[i].r = std::lerp(old[i].r, block[i].r, u);
            }
            const auto gain = std::lerp(level, target, u);
            block[i].l *= gain;
            block[i].r *= gain;
        }
        level = target;
        const bool ok = output.send(block.data(), n);
        pos += n;
        {
            std::lock_guard lock(mutex);
            info.position = pos;
            info.underruns += !ok;
            info.limited = peak > .8f;
            std::move(info.samples.begin() + n, info.samples.end(), info.samples.begin());
            std::copy_n(block.begin(), n, info.samples.end() - n);
        }
        if (finishing) break;
        if (pos >= engine.end && loop) pos = engine.begin;
    }
}
} // namespace neura
