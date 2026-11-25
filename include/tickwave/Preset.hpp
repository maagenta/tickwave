#ifndef TICKWAVE_PRESET_HPP
#define TICKWAVE_PRESET_HPP

#include "tickwave/Pattern.hpp"

#include <cstdint>
#include <optional>

namespace tickwave {

// A tempo in micro-BPM (BPM × 1 000 000), the unit of every tempo in tickwave:
// bpm(120) == 120 000 000. For a fractional tempo, write the micro-BPM: 123 300 000.
constexpr std::int64_t bpm(std::int64_t beatsPerMinute) noexcept {
    return beatsPerMinute * 1000000;
}

// What a count-in is measured in.
enum class CountInUnit { Bars, Beats };

// Clicks played before bar 1 (TM-5). Off keeps the unit and the length.
struct CountIn {
    bool enabled = false;
    CountInUnit unit = CountInUnit::Bars;
    int n = 1;  // 1–99 bars or beats
};

// What a timer is measured in: bars, or seconds of time played (DOMAIN TimerSpec).
enum class TimerUnit { Bars, Time };

// The timer that ends the run (TM-1, TM-2), counted from bar 1, the count-in and pauses left
// out. It is armed when it is enabled and, in Time, when seconds is above 0. Off keeps the values.
struct Timer {
    bool enabled = false;
    TimerUnit unit = TimerUnit::Bars;
    int bars = 16;    // 1–9999
    int seconds = 0;  // 0–5999 (99:59); 0 is no time set
};

// Mute bars/beats (ST-7 to ST-9, ADR-0025). The three modes combine: a click is silent if any
// of them silences it.
struct RegularMute {
    bool enabled = false;
    int playBars = 3;  // 1–99
    int muteBars = 1;  // 1–99
};
struct RandomMute {
    bool enabled = false;
    int percent = 20;             // 5–95, in steps of 5
    int increaseOverSeconds = 0;  // 0 (off), 30, 60, 120 or 300
};
struct MuteSpec {
    bool enabled = false;
    RegularMute regularBars;
    RandomMute randomBars;
    RandomMute randomBeats;
    std::optional<std::uint64_t> seed;  // empty: tickwave draws one at each play()
};

// What sounds and is saved with a preset (ADR-0020). Write it with designated initializers:
// the fields left out keep their defaults.
//
//   const tickwave::Preset slowBlues{
//       .pattern = tickwave::Pattern::parse("[a, b, s, b]"),
//       .tempo   = tickwave::bpm(74),
//       .countIn = {.enabled = true, .n = 2},     // unit left out: bars
//       .timer   = {.enabled = true, .bars = 12},
//   };                                            // mute left out: off
struct Preset {
    Pattern pattern;                // [a, b, b, b]
    std::int64_t tempo = bpm(120);  // 1–900 BPM, in micro-BPM, as setTempo
    CountIn countIn;
    Timer timer;
    MuteSpec mute;  // off; live mode leaves it off
};

// When startPreset starts the next preset.
enum class At {
    EndOfBar,     // the first frame of the next bar; during a count-in, the end of the count-in
    EndOfPreset,  // when the timer of the preset that is sounding is reached
    Now,          // the next block
};

}  // namespace tickwave

#endif  // TICKWAVE_PRESET_HPP
