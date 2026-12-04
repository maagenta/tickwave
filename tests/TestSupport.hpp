#ifndef TICKWAVE_TEST_SUPPORT_HPP
#define TICKWAVE_TEST_SUPPORT_HPP

// Shared by the tests of the marks, the timer, Mute bars/beats and the presets.

#include "tickwave/ClickLibrary.hpp"
#include "tickwave/Mark.hpp"
#include "tickwave/Metronome.hpp"
#include "tickwave/Pattern.hpp"
#include "tickwave/Preset.hpp"
#include "tickwave/SoundSet.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace test {

inline int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            ++test::failures;                                              \
        }                                                                  \
    } while (0)

constexpr std::int64_t T = 720720;  // ticks per beat

// The default sound at 1000 Hz: each click is 30 frames long, and at 60 BPM a beat is 1000 frames.
inline tickwave::SoundSet slowSound() {
    return tickwave::detail::defaultSoundSet(1000);
}

// Sets sound, pattern and tempo on a metronome (sound at 1000 Hz).
inline void configure(tickwave::Metronome& m, const char* pattern, int bpm) {
    m.setSound(slowSound());
    m.setPattern(tickwave::Pattern::parse(pattern));
    m.setTempo(tickwave::bpm(bpm));
}

inline tickwave::Preset presetOf(const char* pattern, int bpm) {
    return tickwave::Preset{.pattern = tickwave::Pattern::parse(pattern), .tempo = tickwave::bpm(bpm)};
}

// Renders `total` frames in blocks of `block` and returns them.
inline std::vector<float> renderAll(tickwave::Metronome& m, std::size_t total, std::size_t block) {
    std::vector<float> out;
    out.reserve(total);
    std::vector<float> buf(block);
    while (out.size() < total) {
        const std::size_t n = std::min(block, total - out.size());
        m.render(buf.data(), n);
        out.insert(out.end(), buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(n));
    }
    return out;
}

// Renders on until `out` holds `to` frames, in blocks of at most `block`. A scenario that acts
// between two calls does so at the same frame whatever the block size.
inline void renderTo(tickwave::Metronome& m, std::vector<float>& out, std::size_t to,
                     std::size_t block) {
    std::vector<float> buf(block);
    while (out.size() < to) {
        const std::size_t n = std::min(block, to - out.size());
        m.render(buf.data(), n);
        out.insert(out.end(), buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(n));
    }
}

// Renders `total` frames and keeps none of them, for long runs.
inline void renderDiscard(tickwave::Metronome& m, std::size_t total) {
    std::vector<float> buf(4096);
    for (std::size_t done = 0; done < total;) {
        const std::size_t n = std::min(buf.size(), total - done);
        m.render(buf.data(), n);
        done += n;
    }
}

inline const tickwave::ClickLibrary& reference() {
    static const tickwave::ClickLibrary lib(slowSound());
    return lib;
}

// Sample `i` of the click `type`, alone, as render() writes it: with its sound's gain.
inline float played(const tickwave::ClickLibrary& lib, tickwave::ClickType type, std::size_t i,
                    std::size_t version = 0) {
    return lib.getGain(type) * lib.getSamples(type, version)[i];
}

// The click `type`, alone, starts at `frame`: its second sample is there.
inline bool clickAt(const std::vector<float>& out, std::size_t frame, tickwave::ClickType type) {
    return frame + 1 < out.size() && out[frame + 1] == played(reference(), type, 1);
}

// Something sounds at `frame + 1`.
inline bool soundsAt(const std::vector<float>& out, std::size_t frame) {
    return frame + 1 < out.size() && out[frame + 1] != 0.0f;
}

inline bool silentAt(const std::vector<float>& out, std::size_t frame) {
    return frame + 1 < out.size() && out[frame + 1] == 0.0f;
}

inline std::vector<tickwave::Mark> marksOf(const tickwave::Metronome& m) {
    std::vector<tickwave::Mark> out(tickwave::Metronome::kMaxMarks);
    out.resize(m.marks(out.data(), out.size()));
    return out;
}

inline bool samePattern(const tickwave::Pattern& a, const tickwave::Pattern& b) {
    if (a.getBeats() != b.getBeats()) {
        return false;
    }
    for (int beat = 0; beat < a.getBeats(); ++beat) {
        if (a.getSubdivisions(beat) != b.getSubdivisions(beat)) {
            return false;
        }
        for (int s = 0; s < a.getSubdivisions(beat); ++s) {
            if (a.getSounds(beat, s) != b.getSounds(beat, s)) {
                return false;
            }
        }
    }
    return true;
}

// The die of ADR-0025, written again from the ADR, so that the tests check the engine against
// the decision and not against itself.
inline std::uint64_t mix(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15u;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9u;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBu;
    return x ^ (x >> 31);
}

constexpr std::uint64_t kBarsDie = 1;
constexpr std::uint64_t kBeatsDie = 2;

inline std::int64_t roll(std::uint64_t seed, std::uint64_t die, std::int64_t preset, std::int64_t n) {
    return static_cast<std::int64_t>(
        mix(seed ^ mix(die ^ mix(static_cast<std::uint64_t>(preset) ^ mix(static_cast<std::uint64_t>(n))))) %
        10000);
}

inline int finish(const char* name) {
    if (failures == 0) {
        std::printf("%s: all checks passed\n", name);
        return 0;
    }
    std::printf("%s: %d check(s) failed\n", name, failures);
    return 1;
}

}  // namespace test

#endif  // TICKWAVE_TEST_SUPPORT_HPP
