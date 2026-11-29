// tickwave_sync against the real sound (ADR-0045, TESTING §2.5): tickwave plays runs with a
// count-in, changes of tempo and rhythm, a pause, presets, Mute bars/beats and a timer, and at the
// frame of every click it played, positionAt says that click.
//
// Each click is one sample, so the frames that are not zero are exactly the clicks, and their
// value tells which sounds played. A click must come out within one frame of where it sounded: at
// the frame after it the position is on it, and two frames before it the position is not yet.

#include "TestSupport.hpp"
#include "tickwave/Sync.hpp"

#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace {

using test::T;
using tickwave::DecodedSound;
using tickwave::Mark;
using tickwave::Metronome;
using tickwave::Position;
using tickwave::SoundSet;
using tickwave::State;

constexpr int kRate = 48000;
constexpr std::uint8_t A = tickwave::Pattern::kAccentBit;
constexpr std::uint8_t B = tickwave::Pattern::kBeatBit;
constexpr std::uint8_t C = tickwave::Pattern::kSubdivisionBit;

// A click of one sample; the gains tell the sounds apart and their sums stay under the limiter.
constexpr float kGain[3] = {0.4f, 0.2f, 0.1f};

SoundSet impulse() {
    static const auto one = std::make_shared<const DecodedSound>(DecodedSound{kRate, {1.0f}});
    return SoundSet{.sampleRate = kRate,
                    .accent = {.sample = one, .gain = kGain[0]},
                    .beat = {.sample = one, .gain = kGain[1]},
                    .subdivision = {.sample = one, .gain = kGain[2]}};
}

std::uint8_t bitsOf(float value) {
    std::uint8_t best = 0;
    float error = 1.0f;
    for (std::uint8_t bits = 1; bits < 8; ++bits) {
        float sum = 0.0f;
        for (int i = 0; i < 3; ++i) {
            if ((bits & (1u << i)) != 0) sum += kGain[i];
        }
        if (std::fabs(sum - value) < error) {
            error = std::fabs(sum - value);
            best = bits;
        }
    }
    return best;
}

void configure(Metronome& m, const char* pattern, std::int64_t microBpm) {
    m.setSound(impulse());
    m.setPattern(tickwave::Pattern::parse(pattern));
    m.setTempo(microBpm);
}

struct Heard {
    std::int64_t frame;
    std::uint8_t bits;
};

// What a run played and the marks it wrote, all of them, however many.
struct Run {
    std::vector<Heard> clicks;
    std::vector<Mark> marks;
};

bool sameMark(const Mark& a, const Mark& b) {
    return a.frame == b.frame && a.state == b.state && a.tick == b.tick &&
           a.microBpm == b.microBpm && a.preset == b.preset && a.muted == b.muted &&
           a.bar == b.bar && a.barTick == b.barTick && a.playedFrames == b.playedFrames;
}

// Adds the marks written since the last call. The ring holds 64, far more than a block writes.
void collect(const Metronome& m, std::vector<Mark>& all) {
    std::vector<Mark> now(Metronome::kMaxMarks);
    now.resize(m.marks(now.data(), now.size()));
    std::size_t from = 0;
    if (!all.empty()) {
        from = now.size() + 1;
        for (std::size_t i = now.size(); i-- > 0;) {
            if (sameMark(now[i], all.back())) {
                from = i + 1;
                break;
            }
        }
        CHECK(from <= now.size());  // the last mark kept is still in the ring
        if (from > now.size()) return;
    }
    all.insert(all.end(), now.begin() + static_cast<std::ptrdiff_t>(from), now.end());
}

// Renders `total` frames in blocks of `block`, calling `act` with the frame each block starts at.
Run run(Metronome& m, std::int64_t total, std::size_t block,
        const std::function<void(std::int64_t)>& act = {}) {
    Run r;
    std::vector<float> buf(block);
    collect(m, r.marks);
    for (std::int64_t done = 0; done < total;) {
        if (act) act(done);
        const auto n = static_cast<std::size_t>(
            std::min<std::int64_t>(static_cast<std::int64_t>(block), total - done));
        m.render(buf.data(), n);
        for (std::size_t j = 0; j < n; ++j) {
            if (buf[j] != 0.0f) {
                r.clicks.push_back({done + static_cast<std::int64_t>(j), bitsOf(buf[j])});
            }
        }
        collect(m, r.marks);
        done += static_cast<std::int64_t>(n);
    }
    return r;
}

Position at(const std::vector<Mark>& marks, std::int64_t frame) {
    const Mark* mark = tickwave::markAt(marks.data(), marks.size(), frame);
    CHECK(mark != nullptr);
    return mark != nullptr ? tickwave::positionAt(*mark, frame, kRate) : Position{};
}

// Every click comes out within one frame of where it sounded, with what it played, and each one
// is a new cell, later than the one before in its preset. Returns the position of each click.
std::vector<Position> checkClicks(const Run& r) {
    std::vector<Position> out;
    for (std::size_t i = 0; i < r.clicks.size(); ++i) {
        const Heard& c = r.clicks[i];
        const Position p = at(r.marks, c.frame + 1);
        CHECK(p.state == State::Playing);
        CHECK(!p.muted);
        CHECK(p.sounds == c.bits);
        CHECK(p.tick >= p.cellTick);
        if (c.frame >= 2) {
            const Position q = at(r.marks, c.frame - 2);
            CHECK(q.preset != p.preset || q.cellTick < p.cellTick);
        }
        if (!out.empty() && out.back().preset == p.preset) {
            CHECK(out.back().cellTick < p.cellTick);
        }
        out.push_back(p);
    }
    return out;
}

// Between two clicks, every frame is on the cell of the click before, when no cell of the
// pattern is silent: nothing moves on before the next click sounds.
void checkEveryFrame(const Run& r, const std::vector<Position>& clicks) {
    for (std::size_t i = 0; i + 1 < r.clicks.size(); ++i) {
        for (std::int64_t f = r.clicks[i].frame + 1; f + 1 < r.clicks[i + 1].frame; ++f) {
            const Position p = at(r.marks, f);
            if (p.cellTick != clicks[i].cellTick || p.preset != clicks[i].preset) {
                std::printf("  frame %lld: cell %lld, click %zu at %lld is cell %lld\n",
                            static_cast<long long>(f), static_cast<long long>(p.cellTick), i,
                            static_cast<long long>(r.clicks[i].frame),
                            static_cast<long long>(clicks[i].cellTick));
                CHECK(false);
                return;
            }
        }
    }
}

// ---- A steady run ----

void testEveryClickOfABar() {
    // [a, [b, c], b, [b, c, c]] at 137 BPM: seven clicks a bar, from bar 1. The start is where the
    // tempo began, so every click comes out on its own frame exactly, and not a frame before.
    struct Cell {
        int beat, cell, cells;
        std::uint8_t sounds;
    };
    const Cell cells[] = {{0, 0, 1, A}, {1, 0, 2, B}, {1, 1, 2, C}, {2, 0, 1, B},
                          {3, 0, 3, B}, {3, 1, 3, C}, {3, 2, 3, C}};
    Metronome m;
    configure(m, "[a, [b, c], b, [b, c, c]]", 137000000);
    m.play();
    const Run r = run(m, 20 * kRate, 256);
    CHECK(r.marks.size() == 1);
    CHECK(r.clicks.size() == 80);  // 45.6 beats: 11 bars and 3 clicks
    const std::vector<Position> pos = checkClicks(r);
    for (std::size_t k = 0; k < r.clicks.size(); ++k) {
        const Cell& c = cells[k % 7];
        const Position& p = pos[k];
        CHECK(p.bar == static_cast<std::int64_t>(k / 7));
        CHECK(p.beat == c.beat);
        CHECK(p.cell == c.cell);
        CHECK(p.sounds == c.sounds);
        CHECK(p.cellTick == p.bar * 4 * T + c.beat * T + c.cell * (T / c.cells));
        const std::int64_t f = r.clicks[k].frame;
        CHECK(at(r.marks, f).cellTick == p.cellTick);      // on its frame
        if (f > 0) CHECK(at(r.marks, f - 1).cellTick < p.cellTick);  // not before
        CHECK(p.playedFrames == f + 1);
        CHECK(p.runPlayedFrames == f + 1);
    }
    checkEveryFrame(r, pos);
}

void testSlowestAndFastest() {
    // 1 BPM, a click a minute; 900 BPM with 16 clicks a beat, 240 a second.
    Metronome slow;
    configure(slow, "[a, b]", tickwave::bpm(1));
    slow.play();
    const Run s = run(slow, 125 * kRate, 4096);
    CHECK(s.clicks.size() == 3);
    const std::vector<Position> sp = checkClicks(s);
    for (std::size_t k = 0; k < s.clicks.size(); ++k) {
        CHECK(at(s.marks, s.clicks[k].frame).cellTick == sp[k].cellTick);
        CHECK(sp[k].beat == static_cast<int>(k % 2));
    }

    Metronome fast;
    configure(fast, "[[a, c, c, c, c, c, c, c, c, c, c, c, c, c, c, c]]", tickwave::bpm(900));
    fast.play();
    const Run f = run(fast, 10 * kRate, 512);
    CHECK(f.clicks.size() == 2400);
    const std::vector<Position> fp = checkClicks(f);
    for (std::size_t k = 0; k < f.clicks.size(); ++k) {
        CHECK(fp[k].bar == static_cast<std::int64_t>(k / 16));
        CHECK(fp[k].cell == static_cast<int>(k % 16));
        CHECK(at(f.marks, f.clicks[k].frame).cellTick == fp[k].cellTick);
    }
    checkEveryFrame(f, fp);
}

// ---- The count-in ----

void testCountInInBars() {
    // Two bars of [a, b, b] before bar 1, at 90 BPM: an accent and two beats in each, the bars
    // counted back from bar 1. Nothing is played before bar 1, and from there the frames count.
    Metronome m;
    configure(m, "[a, b, b]", tickwave::bpm(90));
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 2));
    m.play();
    const Run r = run(m, 10 * kRate, 300);
    const std::vector<Position> pos = checkClicks(r);
    CHECK(pos.size() == 15);  // 15 beats in 10 s
    const std::int64_t bars[] = {-2, -2, -2, -1, -1, -1};
    for (std::size_t k = 0; k < 6; ++k) {
        CHECK(pos[k].bar == bars[k]);
        CHECK(pos[k].beat == static_cast<int>(k % 3));
        CHECK(pos[k].sounds == (k % 3 == 0 ? A : B));
        CHECK(pos[k].tick < 0);
        CHECK(pos[k].playedFrames == 0);
    }
    const std::int64_t bar1 = r.clicks[6].frame;
    for (std::size_t k = 6; k < pos.size(); ++k) {
        CHECK(pos[k].bar == static_cast<std::int64_t>((k - 6) / 3));
        CHECK(pos[k].beat == static_cast<int>((k - 6) % 3));
        CHECK(pos[k].tick >= 0);
        CHECK(std::llabs(pos[k].playedFrames - (r.clicks[k].frame + 1 - bar1)) <= 1);
    }
    checkEveryFrame(r, pos);

    // With only the first mark, as a reader that missed the mark of bar 1: the same clicks.
    const std::vector<Mark> first(r.marks.begin(), r.marks.begin() + 1);
    for (std::size_t k = 0; k < pos.size(); ++k) {
        const Position p = tickwave::positionAt(first[0], r.clicks[k].frame + 1, kRate);
        CHECK(p.cellTick == pos[k].cellTick);
        CHECK(p.bar == pos[k].bar);
        CHECK(std::llabs(p.playedFrames - pos[k].playedFrames) <= 1);
    }
}

void testCountInInBeats() {
    // Three beats, no accent: each is a bar of one beat, counted back from bar 1.
    Metronome m;
    configure(m, "[a, b]", tickwave::bpm(120));
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 3));
    m.play();
    const Run r = run(m, 3 * kRate, 256);
    const std::vector<Position> pos = checkClicks(r);
    for (std::size_t k = 0; k < 3; ++k) {
        CHECK(pos[k].bar == static_cast<std::int64_t>(k) - 3);
        CHECK(pos[k].beat == 0);
        CHECK(pos[k].sounds == B);
    }
    CHECK(pos[3].bar == 0);
    CHECK(pos[3].sounds == A);
}

// ---- Changes while playing ----

void testFasterTempo() {
    // [a, b, b, b] at 100 BPM, faster at 1 s and again with the tempo % at 2.5 s. Each change is a
    // mark at its click; every click comes out where it sounded, the bars go on as they were
    // counted, and each position carries the tempo it was played at.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(100));
    m.play();
    const Run r = run(m, 5 * kRate, 240, [&](std::int64_t f) {
        if (f == 48000) m.setTempo(tickwave::bpm(157));
        if (f == 120000) m.setTempoPercent(150);
    });
    CHECK(r.marks.size() == 3);
    const std::vector<Position> pos = checkClicks(r);
    for (std::size_t k = 0; k < pos.size(); ++k) {
        CHECK(pos[k].bar == static_cast<std::int64_t>(k / 4));
        CHECK(pos[k].beat == static_cast<int>(k % 4));
        const std::int64_t f = r.clicks[k].frame;
        const std::int64_t want = f < r.marks[1].frame   ? tickwave::bpm(100)
                                  : f < r.marks[2].frame ? tickwave::bpm(157)
                                                         : 235500000;
        CHECK(pos[k].microBpm == want);
    }
    checkEveryFrame(r, pos);
}

void testSlowerTempo() {
    // [a, b, b, b] at 120 BPM, slower at 1.1 s: to 60 BPM. The next click comes a beat of 60 BPM
    // after the last one (ADR-0043), at 2 s, half a second later than 120 BPM would have put it.
    // The engine says so at once, in the block where it takes the change: a mark that holds the
    // position before that click (C20). The position stays on beat 3 until beat 4 sounds.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 4 * kRate, 240, [&](std::int64_t f) {
        if (f == 52800) m.setTempo(tickwave::bpm(60));
    });
    CHECK(r.marks.size() == 3);
    CHECK(r.marks[1].frame == 52800);                    // where the change is taken
    CHECK(r.marks[1].microBpm == tickwave::bpm(120));    // the tempo still sounding
    CHECK(r.marks[1].holdTick == 3 * T);                 // beat 4 has not sounded
    CHECK(r.marks[2].frame == 96000);                    // beat 4, a beat of 60 BPM after 1 s
    CHECK(r.marks[2].holdTick == tickwave::kNoHold);
    CHECK(r.marks[0].holdTick == tickwave::kNoHold);
    const std::vector<Position> pos = checkClicks(r);
    for (std::size_t k = 0; k < pos.size(); ++k) {
        CHECK(pos[k].bar == static_cast<std::int64_t>(k / 4));
        CHECK(pos[k].beat == static_cast<int>(k % 4));
    }
    checkEveryFrame(r, pos);
    // Where 120 BPM would have put beat 4, beat 3 still holds.
    CHECK(at(r.marks, 72000).beat == 2);
}

void testMuchSlowerTempo() {
    // The same down to 30 BPM: the next click comes 2 s after the last one. Without the hold the
    // position would run on at 120 BPM into bar 2 and jump back when beat 4 sounds. It waits.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 6 * kRate, 240, [&](std::int64_t f) {
        if (f == 52800) m.setTempo(tickwave::bpm(30));
    });
    const std::vector<Position> pos = checkClicks(r);
    CHECK(r.clicks[3].frame == 48000 + 96000);
    for (std::size_t k = 0; k < pos.size(); ++k) {
        CHECK(pos[k].bar == static_cast<std::int64_t>(k / 4));
        CHECK(pos[k].beat == static_cast<int>(k % 4));
    }
    checkEveryFrame(r, pos);
    for (std::int64_t f = 48000; f < 144000; f += 480) {
        CHECK(at(r.marks, f).bar == 0);  // never in bar 2 before beat 4 of bar 1 has sounded
    }
}

void testSlowerTempoInTheCountIn() {
    // A count-in of four beats at 120 BPM, slower at 1.1 s: its last beat waits too.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.setCountIn(tickwave::CountInUnit::Beats, 4);
    m.play();
    const Run r = run(m, 6 * kRate, 240, [&](std::int64_t f) {
        if (f == 52800) m.setTempo(tickwave::bpm(60));
    });
    const std::vector<Position> pos = checkClicks(r);
    CHECK(r.clicks[3].frame == 96000);  // the count-in's last beat, a beat of 60 BPM after 1 s
    CHECK(pos[3].bar == -1);
    CHECK(pos[4].bar == 0);
    checkEveryFrame(r, pos);
    CHECK(at(r.marks, 95000).playedFrames == 0);  // bar 1 has not begun
}

void testFewerCells() {
    // [[a, c, c, c], [b, c, c, c]] at 60 BPM; just after the third cell, at 0.5 s, the rhythm
    // becomes [[a, c], [b, c]]. The next click is then beat 2 at 1 s, not the fourth cell at
    // 0.75 s, which never sounds: the position stays on the third cell until beat 2.
    Metronome m;
    configure(m, "[[a, c, c, c], [b, c, c, c]]", tickwave::bpm(60));
    m.play();
    const Run r = run(m, 3 * kRate, 240, [&](std::int64_t f) {
        if (f == 24240) m.setPattern(tickwave::Pattern::parse("[[a, c], [b, c]]"));
    });
    CHECK(r.clicks[2].frame == 24000);
    CHECK(r.clicks[3].frame == 48000);
    CHECK(r.clicks[3].bits == B);
    const std::vector<Position> pos = checkClicks(r);
    checkEveryFrame(r, pos);
    CHECK(at(r.marks, 40000).cellTick == T / 2);
}

void testStepDown() {
    // The speed trainer steps down to 60 BPM at beat 4 (setTempoAt). Beat 4 sounds a beat of
    // 60 BPM after beat 3. The engine knows at beat 3, so beat 3's mark holds the position.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 4 * kRate, 240, [&](std::int64_t f) {
        if (f == 0) CHECK(m.setTempoAt(tickwave::bpm(60), 4));
    });
    CHECK(r.clicks[4].frame == 72000 + 48000);
    const std::vector<Position> pos = checkClicks(r);
    checkEveryFrame(r, pos);
    CHECK(r.marks.size() == 3);
    CHECK(r.marks[1].frame == 72000);  // beat 3, the click before the step
    CHECK(r.marks[1].holdTick == 4 * T);
    CHECK(r.marks[2].frame == 120000);
    CHECK(r.marks[2].microBpm == tickwave::bpm(60));
}

void testAHoldIsWrittenOnceAndOnlyWhenSlower() {
    // Four slower tempos between two clicks, as a slider dragged down: one mark holds, and the
    // click writes the next. A faster tempo needs none: its click comes before the position.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 3 * kRate, 240, [&](std::int64_t f) {
        if (f == 52800) m.setTempo(tickwave::bpm(110));
        if (f == 53760) m.setTempo(tickwave::bpm(100));
        if (f == 54720) m.setTempo(tickwave::bpm(90));
        if (f == 55680) m.setTempo(tickwave::bpm(80));
        if (f == 120000) m.setTempo(tickwave::bpm(160));
    });
    std::size_t holds = 0;
    for (const Mark& mk : r.marks) holds += mk.holdTick != tickwave::kNoHold ? 1 : 0;
    CHECK(holds == 1);
    const std::vector<Position> pos = checkClicks(r);
    checkEveryFrame(r, pos);
}

void testAWithdrawnChangeIsReleasedAtTheClick() {
    // Slower at 1.1 s, back to 120 BPM at 1.2 s: beat 4 sounds at 1.5 s after all. The hold
    // written at 1.1 s ends there, with a mark of its own.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 3 * kRate, 240, [&](std::int64_t f) {
        if (f == 52800) m.setTempo(tickwave::bpm(60));
        if (f == 57600) m.setTempo(tickwave::bpm(120));
    });
    CHECK(r.clicks[3].frame == 72000);
    CHECK(r.marks.size() == 3);
    CHECK(r.marks[2].frame == 72000);
    CHECK(r.marks[2].holdTick == tickwave::kNoHold);
    const std::vector<Position> pos = checkClicks(r);
    checkEveryFrame(r, pos);
}

void testAPauseWhileHeld() {
    // Slower at 1.1 s, paused at 1.7 s, after 120 BPM would have put beat 4, and resumed at 2.5 s.
    // The pause's mark is still on beat 3, and so is everything until beat 4 sounds.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 5 * kRate, 240, [&](std::int64_t f) {
        if (f == 52800) m.setTempo(tickwave::bpm(60));
        if (f == 81600) m.pause();
        if (f == 120000) m.resume();
    });
    const Mark* paused = nullptr;
    for (const Mark& mk : r.marks) {
        if (mk.state == State::Paused) paused = &mk;
    }
    CHECK(paused != nullptr);
    if (paused != nullptr) CHECK(paused->tick < 3 * T);
    CHECK(r.clicks[3].frame == 96000 + (120000 - 81600));
    const std::vector<Position> pos = checkClicks(r);
    checkEveryFrame(r, pos);
}

void testRhythmChange() {
    // [a, b, b, b] at 120 BPM; at beat 2.5 the rhythm becomes [a, [b, c], b]. It applies at the
    // next click, its bars counted from the bar that is sounding (ADR-0017): beat 3 is then the
    // first beat of bar 2.
    Metronome m;
    configure(m, "[a, b, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 4 * kRate, 240, [&](std::int64_t f) {
        if (f == 60000) m.setPattern(tickwave::Pattern::parse("[a, [b, c], b]"));
    });
    CHECK(r.marks.size() == 2);
    const std::vector<Position> pos = checkClicks(r);
    CHECK(pos[3].bar == 1);
    CHECK(pos[3].beat == 0);
    CHECK(pos[3].sounds == A);
    CHECK(pos[4].beat == 1);
    CHECK(pos[5].beat == 1);
    CHECK(pos[5].cell == 1);
    CHECK(pos[5].sounds == C);
    checkEveryFrame(r, pos);
}

void testPause() {
    // [a, b, b] at 120 BPM, paused at 1.3 s and resumed at 2 s. While paused the position does
    // not move, and the frames played leave the pause out.
    Metronome m;
    configure(m, "[a, b, b]", tickwave::bpm(120));
    m.play();
    const Run r = run(m, 4 * kRate, 240, [&](std::int64_t f) {
        if (f == 62400) m.pause();
        if (f == 96000) m.resume();
    });
    const Position paused = at(r.marks, 62400);
    CHECK(paused.state == State::Paused);
    for (std::int64_t f = 62400; f < 96000; f += 97) {
        const Position p = at(r.marks, f);
        CHECK(p.state == State::Paused);
        CHECK(p.tick == paused.tick);
        CHECK(p.playedFrames == paused.playedFrames);
    }
    CHECK(paused.playedFrames == 62400);
    const std::vector<Position> pos = checkClicks(r);
    for (std::size_t k = 0; k < pos.size(); ++k) {
        CHECK(pos[k].bar == static_cast<std::int64_t>(k / 3));
        CHECK(pos[k].beat == static_cast<int>(k % 3));
        const std::int64_t f = r.clicks[k].frame;
        const std::int64_t played = f < 62400 ? f + 1 : f + 1 - (96000 - 62400);
        CHECK(std::llabs(pos[k].playedFrames - played) <= 1);
    }
    checkEveryFrame(r, pos);
}

void testPresets() {
    // [a, b] at 100 BPM, then at the end of its bar [a, b, b] at 140 BPM with a bar of count-in.
    // The new preset counts from its own start: preset 2, its count-in below zero, its frames
    // played from its bar 1, and the run's frames going on.
    Metronome m;
    configure(m, "[a, b]", tickwave::bpm(100));
    m.play();
    const tickwave::Preset next{.pattern = tickwave::Pattern::parse("[a, b, b]"),
                                .tempo = tickwave::bpm(140),
                                .countIn = {.enabled = true, .n = 1}};
    const Run r = run(m, 5 * kRate, 240, [&](std::int64_t f) {
        if (f == 24000) m.startPreset(next, tickwave::At::EndOfBar);
    });
    const std::vector<Position> pos = checkClicks(r);
    std::size_t k = 0;
    while (pos[k].preset == 1) ++k;
    CHECK(r.clicks[k].frame == 57600);  // a bar of [a, b] at 100 BPM
    for (std::size_t j = 0; j < 3; ++j) {
        CHECK(pos[k + j].preset == 2);
        CHECK(pos[k + j].bar == -1);
        CHECK(pos[k + j].beat == static_cast<int>(j));
        CHECK(pos[k + j].sounds == (j == 0 ? A : B));
        CHECK(pos[k + j].playedFrames == 0);
        CHECK(std::llabs(pos[k + j].runPlayedFrames - 57600) <= 1);
    }
    const std::int64_t bar1 = r.clicks[k + 3].frame;
    for (std::size_t j = k + 3; j < pos.size(); ++j) {
        CHECK(pos[j].bar == static_cast<std::int64_t>((j - k - 3) / 3));
        CHECK(std::llabs(pos[j].playedFrames - (r.clicks[j].frame + 1 - bar1)) <= 1);
        CHECK(std::llabs(pos[j].runPlayedFrames - (57600 + r.clicks[j].frame + 1 - bar1)) <= 1);
    }
    checkEveryFrame(r, pos);
}

void testMute() {
    // Regular bars, one played and one silent, on [a, b] at 120 BPM. The silent bars still have
    // their clicks where they would sound, and the position says they are muted.
    Metronome plain;
    configure(plain, "[a, b]", tickwave::bpm(120));
    plain.play();
    const Run all = run(plain, 4 * kRate, 256);

    Metronome m;
    configure(m, "[a, b]", tickwave::bpm(120));
    tickwave::MuteSpec mute;
    mute.enabled = true;
    mute.regularBars = {.enabled = true, .playBars = 1, .muteBars = 1};
    CHECK(m.setMute(mute));
    m.play();
    const Run r = run(m, 4 * kRate, 256);
    for (std::size_t k = 0; k < all.clicks.size(); ++k) {
        const Position p = at(r.marks, all.clicks[k].frame + 1);
        CHECK(p.bar == static_cast<std::int64_t>(k / 2));
        CHECK(p.muted == (p.bar % 2 == 1));
    }
    checkClicks(r);  // what sounds is never muted
}

void testTimer() {
    // A timer of 2 bars of [a, b] at 120 BPM ends the run at 96 000: from there the position
    // stays, with the two bars played.
    Metronome m;
    configure(m, "[a, b]", tickwave::bpm(120));
    m.setTimer(tickwave::Timer{.enabled = true, .unit = tickwave::TimerUnit::Bars, .bars = 2});
    m.play();
    const Run r = run(m, 3 * kRate, 256);
    CHECK(r.clicks.size() == 4);
    checkClicks(r);
    for (std::int64_t f : {96000, 100000, 140000}) {
        const Position p = at(r.marks, f);
        CHECK(p.state == State::Ended);
        CHECK(p.playedFrames == 96000);
        CHECK(p.tick == 4 * T);
    }
}

}  // namespace

int main() {
    testEveryClickOfABar();
    testSlowestAndFastest();
    testCountInInBars();
    testCountInInBeats();
    testFasterTempo();
    testSlowerTempo();
    testMuchSlowerTempo();
    testSlowerTempoInTheCountIn();
    testFewerCells();
    testStepDown();
    testAHoldIsWrittenOnceAndOnlyWhenSlower();
    testAWithdrawnChangeIsReleasedAtTheClick();
    testAPauseWhileHeld();
    testRhythmChange();
    testPause();
    testPresets();
    testMute();
    testTimer();
    return test::finish("sync");
}
