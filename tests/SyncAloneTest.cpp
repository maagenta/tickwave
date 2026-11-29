// tickwave_sync on its own (ADR-0045): marks written by hand, and the arithmetic checked against
// an exact reference in 128 bits. This program links tickwave_sync and nothing else, so it also
// proves that the library builds without the engine, as a web page loads it.

#include "tickwave/Sync.hpp"

#include <cstdint>
#include <cstdio>
#include <random>

namespace {

int failures = 0;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                 \
        }                                                               \
    } while (0)

__extension__ typedef __int128 Int128;

using tickwave::kTicksPerBeat;
using tickwave::Mark;
using tickwave::Pattern;
using tickwave::Position;
using tickwave::State;

constexpr std::int64_t T = kTicksPerBeat;
constexpr std::uint8_t A = Pattern::kAccentBit;
constexpr std::uint8_t B = Pattern::kBeatBit;
constexpr std::uint8_t C = Pattern::kSubdivisionBit;

constexpr std::int64_t bpm(std::int64_t n) { return n * 1000000; }

// The frame of `ticks` after a point, rounded down, as Metronome::ticksToFrames gives it.
std::int64_t exactFrames(std::int64_t ticks, std::int64_t microBpm, std::int64_t rate) {
    const Int128 num = static_cast<Int128>(ticks) * 60 * rate * 1000000;
    const Int128 den = static_cast<Int128>(T) * microBpm;
    return static_cast<std::int64_t>(num / den);
}

Mark markOf(std::int64_t frame, std::int64_t tick, std::int64_t microBpm,
            const char* pattern = nullptr) {
    Mark m;
    m.frame = frame;
    m.tick = tick;
    m.microBpm = microBpm;
    if (pattern != nullptr) {
        m.pattern = Pattern::parse(pattern);
    }
    return m;
}

// ---- The arithmetic ----

void testTheTickReachedIsExact() {
    // From a mark, the position at a frame is the last tick whose frame has been reached: the
    // largest t with frame(t) <= frame. So a click at tick t is reached on its own frame, never a
    // frame before. Tempos of 1 to 900 BPM with a fraction, every common rate, up to a billion
    // beats from the mark: far past hours, all inside 64 bits.
    std::mt19937_64 rng(20261128);
    const std::int64_t rates[] = {44100, 48000, 88200, 96000, 176400, 192000};
    long checked = 0;
    for (int i = 0; i < 200000; ++i) {
        const std::int64_t rate = rates[rng() % 6];
        const std::int64_t microBpm =
            static_cast<std::int64_t>(rng() % static_cast<std::uint64_t>(bpm(900) - bpm(1) + 1)) + bpm(1);
        const std::int64_t span = i % 4 == 0 ? 1000000000LL * T : (i % 4 == 1 ? 1000 * T : 4 * T);
        const std::int64_t d = static_cast<std::int64_t>(rng() % static_cast<std::uint64_t>(span));
        const std::int64_t from = static_cast<std::int64_t>(rng() % 1000000000000ULL);
        const std::int64_t tick0 = static_cast<std::int64_t>(rng() % (1000 * T)) - 10 * T;
        const Mark m = markOf(from, tick0, microBpm);
        const std::int64_t n = exactFrames(d, microBpm, rate);

        const Position at = tickwave::positionAt(m, from + n, static_cast<int>(rate));
        CHECK(at.tick >= tick0 + d);                                          // reached
        CHECK(exactFrames(at.tick + 1 - tick0, microBpm, rate) > n);          // and the last one
        if (n > 0) {
            const Position before = tickwave::positionAt(m, from + n - 1, static_cast<int>(rate));
            CHECK(before.tick < tick0 + d);  // not a frame early
        }
        ++checked;
    }
    CHECK(checked == 200000);
}

void testNothingMovesUnlessPlaying() {
    // Paused or ended, the position stays where the mark put it, and so do the frames played. A
    // frame before the mark gives the mark's own position.
    for (State s : {State::Paused, State::Ended}) {
        Mark m = markOf(5000, 3 * T + 100, bpm(120));
        m.state = s;
        m.playedFrames = 1234;
        m.runPlayedFrames = 5678;
        const Position p = tickwave::positionAt(m, 900000, 48000);
        CHECK(p.state == s);
        CHECK(p.tick == 3 * T + 100);
        CHECK(p.beat == 3);
        CHECK(p.playedFrames == 1234);
        CHECK(p.runPlayedFrames == 5678);
    }
    const Mark m = markOf(5000, 2 * T, bpm(120));
    CHECK(tickwave::positionAt(m, 100, 48000).tick == 2 * T);
}

void testFramesPlayed() {
    // While playing, the frames played grow with the frames heard, the run's with them.
    Mark m = markOf(10000, T, bpm(60));
    m.playedFrames = 200;
    m.runPlayedFrames = 1000;
    const Position p = tickwave::positionAt(m, 10300, 1000);
    CHECK(p.playedFrames == 500);
    CHECK(p.runPlayedFrames == 1300);
}

// ---- The position ----

void testBarsBeatsAndCells() {
    // [a, [b, c], b] at 60 BPM and 1000 Hz: a beat is 1000 frames. Bar 5 starts at tick 10 T; the
    // mark is at beat 1.5 of it, on the c.
    Mark m = markOf(0, 11 * T + T / 2, bpm(60), "[a, [b, c], b]");
    m.bar = 5;
    m.barTick = 10 * T;
    Position p = tickwave::positionAt(m, 0, 1000);
    CHECK(p.bar == 5);
    CHECK(p.beat == 1);
    CHECK(p.cell == 1);
    CHECK(p.sounds == C);
    CHECK(p.beatTick == 11 * T);
    CHECK(p.cellTick == 11 * T + T / 2);

    p = tickwave::positionAt(m, 499, 1000);  // still the c
    CHECK(p.cellTick == 11 * T + T / 2);
    p = tickwave::positionAt(m, 500, 1000);  // beat 2: b
    CHECK(p.beat == 2);
    CHECK(p.cell == 0);
    CHECK(p.sounds == B);
    p = tickwave::positionAt(m, 1500, 1000);  // bar 6, its first beat
    CHECK(p.bar == 6);
    CHECK(p.beat == 0);
    CHECK(p.sounds == A);
    CHECK(p.cellTick == 13 * T);
}

void testOneAndSixteenBeats() {
    // A bar of one beat and a bar of sixteen, at 60 BPM and 1000 Hz.
    const Mark one = markOf(0, 0, bpm(60), "[a]");
    CHECK(tickwave::positionAt(one, 2999, 1000).bar == 2);
    CHECK(tickwave::positionAt(one, 2999, 1000).beat == 0);
    const Mark sixteen = markOf(0, 0, bpm(60), "[a, b, b, b, b, b, b, b, b, b, b, b, b, b, b, b]");
    Position p = tickwave::positionAt(sixteen, 15999, 1000);
    CHECK(p.bar == 0);
    CHECK(p.beat == 15);
    CHECK(p.sounds == B);
    p = tickwave::positionAt(sixteen, 16000, 1000);
    CHECK(p.bar == 1);
    CHECK(p.beat == 0);
    CHECK(p.sounds == A);
}

void testSilentCell() {
    const Mark m = markOf(0, 0, bpm(60), "[a, s]");
    const Position p = tickwave::positionAt(m, 1000, 1000);
    CHECK(p.beat == 1);
    CHECK(p.sounds == 0);
}

void testMarkFieldsPassThrough() {
    Mark m = markOf(0, 0, bpm(97));
    m.muted = true;
    m.preset = 3;
    const Position p = tickwave::positionAt(m, 4000, 48000);
    CHECK(p.muted);
    CHECK(p.preset == 3);
    CHECK(p.microBpm == bpm(97));
    CHECK(p.state == State::Playing);
}

// ---- The count-in ----

void testCountInInBars() {
    // Two bars of three beats before bar 1, at 60 BPM and 1000 Hz: ticks from -6 T. Each bar of
    // the count-in has its accent first; the bars count back from bar 1, -1 being the last.
    Mark m = markOf(0, -6 * T, bpm(60));
    m.countInBar = 3;
    struct Want {
        std::int64_t frame, bar;
        int beat;
        std::uint8_t sounds;
    };
    const Want want[] = {{0, -2, 0, A},    {999, -2, 0, A},  {1000, -2, 1, B}, {2999, -2, 2, B},
                         {3000, -1, 0, A}, {5999, -1, 2, B}, {6000, 0, 0, A}};
    for (const Want& w : want) {
        const Position p = tickwave::positionAt(m, w.frame, 1000);
        CHECK(p.bar == w.bar);
        CHECK(p.beat == w.beat);
        CHECK(p.cell == 0);
        CHECK(p.sounds == w.sounds);
        CHECK((p.tick < 0) == (w.frame < 6000));
        CHECK(p.playedFrames == 0);
    }
    // Past bar 1 from the count-in's own mark, as when the mark of bar 1 has not been read: the
    // bars of the pattern from tick 0, and the frames played from bar 1.
    const Position p = tickwave::positionAt(m, 6500, 1000);
    CHECK(p.bar == 0);
    CHECK(p.playedFrames == 500);
    CHECK(tickwave::positionAt(m, 10000, 1000).bar == 1);
}

void testCountInInBeats() {
    // Three beats, no accents: each beat is a bar of one.
    Mark m = markOf(0, -3 * T, bpm(60));
    m.countInBar = 0;
    for (int k = 0; k < 3; ++k) {
        const Position p = tickwave::positionAt(m, k * 1000 + 10, 1000);
        CHECK(p.bar == k - 3);
        CHECK(p.beat == 0);
        CHECK(p.sounds == B);
        CHECK(p.cellTick == (k - 3) * T);
    }
}

// ---- Choosing the mark ----

void testMarkAt() {
    CHECK(tickwave::markAt(nullptr, 3, 100) == nullptr);
    Mark marks[4];
    marks[0].frame = 0;
    marks[1].frame = 100;
    marks[2].frame = 100;
    marks[3].frame = 250;
    CHECK(tickwave::markAt(marks, 0, 100) == nullptr);
    CHECK(tickwave::markAt(marks, 4, -1) == nullptr);  // before the first: nothing has sounded
    CHECK(tickwave::markAt(marks, 4, 0) == &marks[0]);
    CHECK(tickwave::markAt(marks, 4, 99) == &marks[0]);
    CHECK(tickwave::markAt(marks, 4, 100) == &marks[2]);  // two on one frame: the newer
    CHECK(tickwave::markAt(marks, 4, 249) == &marks[2]);
    CHECK(tickwave::markAt(marks, 4, 1000000) == &marks[3]);
}

}  // namespace

int main() {
    testTheTickReachedIsExact();
    testNothingMovesUnlessPlaying();
    testFramesPlayed();
    testBarsBeatsAndCells();
    testOneAndSixteenBeats();
    testSilentCell();
    testMarkFieldsPassThrough();
    testCountInInBars();
    testCountInInBeats();
    testMarkAt();
    if (failures == 0) {
        std::printf("sync (alone): all checks passed\n");
        return 0;
    }
    std::printf("sync (alone): %d check(s) failed\n", failures);
    return 1;
}
