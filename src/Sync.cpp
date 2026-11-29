#include "tickwave/Sync.hpp"

#include "MulDiv.hpp"

#include <algorithm>

namespace tickwave {

namespace {

// Frames and ticks: a beat is kTicksPerBeat ticks and 60 × sampleRate × 1 000 000 / microBpm
// frames. Reduced by gcd(720 720, 60 000 000) = 240, as the engine does: a frame is
// 3003 × microBpm / (250 000 × sampleRate) ticks.
constexpr std::uint64_t kTickNum = 3003;
constexpr std::uint64_t kTickDen = 250000;
static_assert(kTickNum * 240 == static_cast<std::uint64_t>(kTicksPerBeat) &&
                  kTickDen * 240 == 60000000,
              "the reduction must follow kTicksPerBeat");

// The frames of `ticks` (0 or more) at a tempo, rounded down: Metronome::ticksToFrames, so that a
// click falls where the engine put it.
std::int64_t framesOf(std::int64_t ticks, std::int64_t microBpm, std::int64_t rate) noexcept {
    return static_cast<std::int64_t>(detail::mulDiv(static_cast<std::uint64_t>(ticks),
                                                    kTickDen * static_cast<std::uint64_t>(rate),
                                                    kTickNum * static_cast<std::uint64_t>(microBpm)));
}

// The last tick whose frame has been reached `frames` (0 or more) after a tick: the largest t
// with framesOf(t) <= frames. framesOf(t) = floor(t × D / N) <= frames exactly when
// t × D < (frames + 1) × N, that is t <= ceil((frames + 1) × N / D) - 1.
std::int64_t ticksReached(std::int64_t frames, std::int64_t microBpm, std::int64_t rate) noexcept {
    const std::uint64_t n = kTickNum * static_cast<std::uint64_t>(microBpm);
    const std::uint64_t d = kTickDen * static_cast<std::uint64_t>(rate);
    std::uint64_t rest = 0;
    const std::uint64_t q = detail::mulDiv(static_cast<std::uint64_t>(frames) + 1, n, d, &rest);
    return static_cast<std::int64_t>(rest == 0 ? q - 1 : q);
}

// Rounded towards minus infinity, for the negative ticks of a count-in. b > 0.
std::int64_t floorDiv(std::int64_t a, std::int64_t b) noexcept {
    const std::int64_t q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}

}  // namespace

const Mark* markAt(const Mark* marks, std::size_t count, std::int64_t frame) noexcept {
    if (marks == nullptr) {
        return nullptr;
    }
    for (std::size_t i = count; i-- > 0;) {
        if (marks[i].frame <= frame) {
            return &marks[i];
        }
    }
    return nullptr;
}

Position positionAt(const Mark& mark, std::int64_t frame, int sampleRate) noexcept {
    Position pos;
    pos.state = mark.state;
    pos.muted = mark.muted;
    pos.microBpm = mark.microBpm;
    pos.preset = mark.preset;

    // How far the music has gone since the mark: only while it plays, and never back. A mark that
    // holds the position keeps it before its `holdTick`: the next click has been moved later, and
    // its own mark moves the position on when it sounds (C20).
    std::int64_t tick = mark.tick;
    std::int64_t played = mark.playedFrames;
    if (mark.state == State::Playing && frame >= mark.frame && mark.microBpm > 0 && sampleRate > 0) {
        const std::int64_t since = frame - mark.frame;
        tick = mark.tick + ticksReached(since, mark.microBpm, sampleRate);
        if (mark.holdTick != kNoHold) {
            tick = std::max(mark.tick, std::min(tick, mark.holdTick - 1));
        }
        if (mark.tick >= 0) {
            played += since;
        } else if (tick >= 0) {
            // From a mark of the count-in: the frames since bar 1 began.
            const std::int64_t bar1 = mark.frame + framesOf(-mark.tick, mark.microBpm, sampleRate);
            played += std::max<std::int64_t>(0, frame - bar1);
        }
    }
    pos.tick = tick;
    pos.playedFrames = played;
    pos.runPlayedFrames = mark.runPlayedFrames + (played - mark.playedFrames);

    if (tick < 0) {
        // The count-in: one click a beat, counted back from bar 1.
        const std::int64_t beat = floorDiv(tick, kTicksPerBeat);
        const std::int64_t perBar = mark.countInBar;
        if (perBar > 0) {
            pos.bar = floorDiv(beat, perBar);
            pos.beat = static_cast<int>(beat - pos.bar * perBar);
        } else {
            pos.bar = beat;
            pos.beat = 0;
        }
        pos.cell = 0;
        pos.beatTick = beat * kTicksPerBeat;
        pos.cellTick = pos.beatTick;
        pos.sounds = perBar > 0 && pos.beat == 0 ? Pattern::kAccentBit : Pattern::kBeatBit;
        return pos;
    }

    // From bar 1 on: bars of the mark's pattern, counted from barTick, where bar `bar` starts (a
    // mark of the count-in has bar 1 at tick 0).
    const Pattern& pattern = mark.pattern;
    const int beats = std::clamp(pattern.getBeats(), 1, Pattern::kMaxBeats);
    const std::int64_t barTicks = beats * kTicksPerBeat;
    const std::int64_t sinceBar = tick - mark.barTick;
    const std::int64_t bars = floorDiv(sinceBar, barTicks);
    const std::int64_t inBar = sinceBar - bars * barTicks;
    pos.bar = mark.bar + bars;
    pos.beat = static_cast<int>(inBar / kTicksPerBeat);
    const std::int64_t inBeat = inBar % kTicksPerBeat;
    const int cells = std::clamp(pattern.getSubdivisions(pos.beat), 1, Pattern::kMaxSubdivisions);
    const std::int64_t cellTicks = kTicksPerBeat / cells;
    pos.cell = static_cast<int>(inBeat / cellTicks);
    pos.beatTick = tick - inBeat;
    pos.cellTick = pos.beatTick + pos.cell * cellTicks;
    pos.sounds = pattern.getSounds(pos.beat, pos.cell);
    return pos;
}

}  // namespace tickwave
