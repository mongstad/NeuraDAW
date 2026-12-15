// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "analysis.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace neura {
struct PlaybackInfo {
    Sample position = 0;
    Window samples{};
    int underruns = 0;
    bool limited = false;
    QString error;
};

class Player {
  public:
    ~Player();
    void play(Engine plan, Sample at);
    void replace(Engine plan);
    void stop();
    bool active() const { return running; }
    PlaybackInfo snapshot() const;
    std::atomic<float> volume{.35f};
    std::atomic<bool> loop{false};

  private:
    void run(std::stop_token, Engine, Sample);
    mutable std::mutex mutex;
    PlaybackInfo info;
    std::unique_ptr<Engine> replacement;
    std::atomic<bool> running{false};
    std::jthread worker;
};
} // namespace neura
