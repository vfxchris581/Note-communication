#pragma once
// Lock-free record of the notes sent to the MIDI output, for the MIDI monitor.
// Single producer (audio thread), single consumer (message thread). If the UI falls behind,
// new events are dropped from the monitor only; MIDI output itself is never affected.
#include <array>
#include <atomic>
#include <cstdint>

struct MonitorEvent {
    int64_t tick = -1;      // song position in ticks, -1 = auditioned by hand
    int16_t articulation = -1;
    uint8_t channel = 10;
    uint8_t note = 0;
    uint8_t velocity = 0;
};

class MidiMonitorFeed {
public:
    static constexpr int kSize = 2048;
    void push(const MonitorEvent& e) noexcept {
        const int w = write.load(std::memory_order_relaxed);
        const int next = (w + 1) % kSize;
        total.fetch_add(1, std::memory_order_relaxed);
        if (next == read.load(std::memory_order_acquire)) return;  // full: drop from the monitor
        buf[static_cast<size_t>(w)] = e;
        write.store(next, std::memory_order_release);
    }
    template <class F>
    void drain(F&& f) {
        int r = read.load(std::memory_order_relaxed);
        const int w = write.load(std::memory_order_acquire);
        while (r != w) {
            f(buf[static_cast<size_t>(r)]);
            r = (r + 1) % kSize;
        }
        read.store(r, std::memory_order_release);
    }
    uint64_t totalSent() const noexcept { return total.load(std::memory_order_relaxed); }

private:
    std::array<MonitorEvent, kSize> buf{};
    std::atomic<int> write{0}, read{0};
    std::atomic<uint64_t> total{0};
};
