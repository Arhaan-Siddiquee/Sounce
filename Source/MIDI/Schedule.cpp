// SPDX-License-Identifier: AGPL-3.0-only
#include "Voices.h"

namespace sounce {
namespace {
using Message = juce::MidiMessage;
Message control(int number, int value) noexcept {
    return number == 128 ? Message::pitchWheel(1, std::clamp(value, 0, 16383))
                         : Message::controllerEvent(1, number, std::clamp(value, 0, 127));
}
}

// Time in the project advances by step frames for each actual sample.
// Treat each output sample as the half-open interval [t, t + step).
void schedule(const Track& track, double pos, double step, int n,
              juce::MidiBuffer& out, bool chase) noexcept {
    if (step <= 0 || n < 1 || !std::isfinite(pos) || !std::isfinite(step)) return;
    constexpr double epsilon = 1.0e-5;
    const auto stop = pos + n * step;
    int budget = 131072;
    int slots = 2048; // engine reserves MIDI storage before the callback
    auto emit = [&](const Message& msg, double when) {
        const double offset = (when - pos + epsilon) / step;
        if (offset >= 0 && offset < n && slots > 1) {
            out.addEvent(msg, (int)offset);
            --slots;
        }
    };
    for (const auto& c : track.clips) {
        if (--budget <= 0 || slots < 2) break;
        if (c.sample || c.start >= stop || c.end() + epsilon < pos || c.length <= 0) continue;
        const auto period = c.loopLength;
        const auto origin = c.start - c.offset;
        // Include the previous turn so that an exact-boundary release is emitted.
        const Frame first = period > 0 ? std::max<Frame>(0, (Frame)((pos - origin) / period) - 1) : 0;
        bool hasPedal = false;
        for (Frame base = origin + first * period; base < stop && base < c.end(); base += period) {
            if (--budget <= 0 || slots < 2) break;
            const auto limit = period > 0 ? std::min(c.end(), base + period) : c.end();
            const auto begin = std::max(base, c.start);
            if (!c.cc.empty() && begin < limit) {
                const bool restore = (chase && begin <= pos && pos < limit)
                                  || (begin > base && begin + epsilon >= pos);
                const auto at = chase ? std::max(pos, (double)begin) : (double)begin;
                if (restore) {
                    std::array<const CC*, 129> latest{};
                    for (const auto& event : c.cc) {
                        if (--budget <= 0) break;
                        if (event.number < 0 || event.number > 128 || base + event.time + epsilon >= at) continue;
                        auto& candidate = latest[(size_t)event.number];
                        if (!candidate || candidate->time < event.time) candidate = &event;
                    }
                    for (const auto* event : latest)
                        if (event) emit(control(event->number, event->value), at);
                }
                for (const auto& event : c.cc) {
                    if (--budget <= 0 || slots < 2) break;
                    hasPedal |= event.number == 64;
                    const auto t = base + event.time;
                    if (event.number >= 0 && event.number <= 128 && t >= begin && t < limit)
                        emit(control(event.number, event.value), (double)t);
                }
                if (hasPedal) emit(control(64, 0), (double)limit);
            }
            for (const auto& note : c.notes) {
                if (--budget <= 0 || slots < 2) break;
                auto on = std::max(begin, base + note.start);
                const auto off = std::min(limit, base + note.start + note.length);
                if (on >= off || off + epsilon < pos || on >= stop || note.key < 0 || note.key > 127) continue;
                const auto intensity = std::clamp(c.gain * note.velocity, 0.0f, 1.0f);
                const bool resume = chase && on + epsilon < pos && off > pos + epsilon;
                if (intensity > 0 && !(resume && track.kind == Kind::Drums))
                    emit(Message::noteOn(1, note.key, std::max(1.0f/127, intensity)), resume ? pos : (double)on);
                emit(Message::noteOff(1, note.key), (double)off);
            }
            if (period <= 0) break;
        }
    }
    // Fail closed on pathological event storms. No held voice can drone indefinitely.
    if (slots < 2 || budget <= 0) out.addEvent(Message::allSoundOff(1), n - 1);
}
}
