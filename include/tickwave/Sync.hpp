#ifndef TICKWAVE_SYNC_HPP
#define TICKWAVE_SYNC_HPP

// tickwave_sync (ADR-0045): where the music is at a frame, from the marks the engine writes.
// A library of its own, beside the engine: it makes no sound, starts no thread, keeps no state,
// reads no clock and allocates nothing. It needs nothing from the engine but Mark and Pattern,
// so it builds alone, also as a small WebAssembly module for a web page.
//
// It answers about the music only: where it is and what sounds there. How that is shown or felt
// (lights, counters, times, what is left of a count-in, a counter that starts again, the latency
// offset) is the app's.
//
//   tickwave::Mark marks[tickwave::Metronome::kMaxMarks];
//   const std::size_t n = met.marks(marks, std::size(marks));
//   if (const tickwave::Mark* mark = tickwave::markAt(marks, n, frameHeard)) {
//       const tickwave::Position pos = tickwave::positionAt(*mark, frameHeard, sampleRate);
//       // pos.bar, pos.beat, pos.cell: the click being heard
//   }

#include "tickwave/Mark.hpp"

#include <cstddef>
#include <cstdint>

namespace tickwave {

// Where the music is at one frame.
struct Position {
    State state = State::Playing;  // that of the mark: the position moves only while Playing

    // The last tick whose frame has been reached, from the first beat of bar 1: the clicks up to
    // it have sounded, the next has not. Negative in a count-in.
    std::int64_t tick = 0;

    // Where `tick` is: the bar, the beat in it and the cell in that beat, all from 0. From bar 1
    // on, bar 0 is bar 1. In a count-in `bar` is negative, -1 being the last bar before bar 1, and
    // `cell` is 0; a count-in in beats has no bars, so each of its beats is a bar of one beat.
    std::int64_t bar = 0;
    int beat = 0;
    int cell = 0;
    std::int64_t beatTick = 0;  // where that beat starts
    std::int64_t cellTick = 0;  // where that cell starts: a new value is the next click

    // What that cell plays: Pattern::kAccentBit, kBeatBit and kSubdivisionBit; 0 for a silent
    // cell. A count-in plays an accent on the first beat of each of its bars, and beats otherwise.
    std::uint8_t sounds = 0;
    bool muted = false;  // Mute bars/beats silences it: nothing sounds, whatever `sounds` says

    std::int64_t microBpm = 0;         // the tempo
    std::int64_t playedFrames = 0;     // played inside bars of the preset, up to this frame
    std::int64_t runPlayedFrames = 0;  // the same, over the whole run since play()
    int preset = 1;                    // 1 after play(), one more at each preset started
};

// The mark that holds for `frame`: the newest one whose frame is not after it. `marks` are oldest
// first, as Metronome::marks() copies them. nullptr if there is none: before the first mark,
// nothing has sounded.
const Mark* markAt(const Mark* marks, std::size_t count, std::int64_t frame) noexcept;

// Where the music is at `frame`, from the mark that holds for it, with the output's
// `sampleRate`. Each click of the run comes out within one frame of where the engine played it
// (21 µs at 48 kHz): on that frame exactly from a mark where the tempo began (the start of a
// preset, a change of tempo), at most one frame early from a mark written at a click, and at most
// one frame late from a mark written between clicks, as a resume is. A frame before the mark
// gives the mark's own position. A mark that holds (`holdTick`) keeps the position before that
// tick: after a slower tempo, a step down or fewer cells, nothing moves on before the next click
// sounds.
Position positionAt(const Mark& mark, std::int64_t frame, int sampleRate) noexcept;

}  // namespace tickwave

#endif  // TICKWAVE_SYNC_HPP
