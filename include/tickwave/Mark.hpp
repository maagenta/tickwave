#ifndef TICKWAVE_MARK_HPP
#define TICKWAVE_MARK_HPP

#include "tickwave/Pattern.hpp"

#include <cstdint>
#include <limits>

namespace tickwave {

// Ticks in a beat (ADR-0003, DOMAIN.md §4): the least common multiple of 1 to 16, so every click
// of a beat split into 1 to 16 falls on a whole tick. A mark's `tick` and `barTick` count in them.
inline constexpr std::int64_t kTicksPerBeat = 720720;

// A mark's `holdTick` when nothing holds the position back.
inline constexpr std::int64_t kNoHold = std::numeric_limits<std::int64_t>::max();

// Whether the position moves.
enum class State { Playing, Paused, Ended };

// From `frame` on, this is what sounds (ADR-0021, ADR-0020). The engine writes one each time that
// changes, at the frame where the change takes effect. The position in it is absolute, never a
// step from the mark before.
struct Mark {
    std::int64_t frame = 0;         // counted from play(); every frame rendered counts, paused too
    State state = State::Playing;   // the position moves only while Playing
    std::int64_t microBpm = 0;      // the tempo from here on
    Pattern pattern;                // the rhythm from here on
    std::int64_t tick = 0;          // ticks from the first beat of bar 1; negative in a count-in
    std::int64_t bar = 0;           // bar `bar` (0 is bar 1) starts at tick `barTick`, and every
    std::int64_t barTick = 0;       // later bar is as long as `pattern`
    int countInBar = 0;             // beats between two accents of the count-in; 0 = none
    std::int64_t playedFrames = 0;  // inside bars of this preset up to `frame`: no count-in, no pause
    bool muted = false;             // Mute bars/beats silences what starts at `frame`
    int preset = 1;                 // 1 after play(), one more at each startPreset that starts
    std::int64_t runPlayedFrames = 0;  // like playedFrames, for the whole run since play()

    // The position stays before this tick while the mark holds; kNoHold when nothing holds it.
    // It is the next cell of `pattern` after the last click, when a change taken since (a slower
    // tempo, a step down, fewer cells) makes the next click sound later than `microBpm` would
    // reach that cell. The next click writes its own mark. Counted like `tick`.
    std::int64_t holdTick = kNoHold;
};

}  // namespace tickwave

#endif  // TICKWAVE_MARK_HPP
