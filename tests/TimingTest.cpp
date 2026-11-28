// The timing arithmetic and where every click lands (ENGINE §4, ADR-0044, TESTING §2.1 to §2.3,
// NF-1).
//
// The engine plays the Pattern itself: the next click is found from the last one, at tick
// b·T + s·T/k, and its frame is worked out from the anchor (the start, or the click where the last
// tempo change applied) with exact integer arithmetic, rounded down. Nothing is carried from bar to
// bar, so nothing builds up.

#include "TestSupport.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

__extension__ typedef __int128 Int128;

using test::T;
using tickwave::DecodedSound;
using tickwave::Metronome;
using tickwave::SoundSet;

constexpr int kRate = 48000;

// The exact frame of `ticks` at a tempo, rounded down, in 128 bits: the reference.
std::int64_t exactFrames(std::int64_t ticks, std::int64_t microBpm, std::int64_t rate) {
    const Int128 num = static_cast<Int128>(ticks) * 60 * rate * 1000000;
    const Int128 den = static_cast<Int128>(T) * microBpm;
    return static_cast<std::int64_t>(num / den);
}

// A click of one sample: each click leaves exactly one frame that is not zero. The gains tell the
// sounds apart, and their sums stay under the limiter's knee, so nothing is bent.
constexpr float kGain[3] = {0.4f, 0.2f, 0.1f};

SoundSet impulse() {
    static const auto one = std::make_shared<const DecodedSound>(DecodedSound{kRate, {1.0f}});
    return SoundSet{.sampleRate = kRate,
                    .accent = {.sample = one, .gain = kGain[0]},
                    .beat = {.sample = one, .gain = kGain[1]},
                    .subdivision = {.sample = one, .gain = kGain[2]}};
}

// The clicks one bar of a pattern plays: their tick within the bar and what they sum to.
struct Cell {
    std::int64_t tick;
    float value;
};

std::vector<Cell> cellsOf(const tickwave::Pattern& p) {
    std::vector<Cell> out;
    for (int b = 0; b < p.getBeats(); ++b) {
        const int k = p.getSubdivisions(b);
        for (int s = 0; s < k; ++s) {
            const std::uint8_t bits = p.getSounds(b, s);
            float value = 0.0f;
            for (int i = 0; i < 3; ++i) {
                if ((bits & (1u << i)) != 0) value += kGain[i];
            }
            if (bits != 0) {
                out.push_back({b * T + s * (T / k), value});
            }
        }
    }
    return out;
}

// The clicks a run plays, in order: frame and value, from an anchor at a tempo. The frame of the
// next click is worked out once, when it becomes the next.
class Expected {
public:
    Expected(const tickwave::Pattern& p, std::int64_t microBpm, std::int64_t anchorFrame = 0,
             std::int64_t anchorTick = 0, std::int64_t firstTick = 0)
        : cells_(cellsOf(p)), barTicks_(p.getBeats() * T), microBpm_(microBpm),
          anchorFrame_(anchorFrame), anchorTick_(anchorTick) {
        while (!cells_.empty() && tickOf(i_) < firstTick) ++i_;
        update();
    }
    std::int64_t frame() const { return frame_; }
    float value() const { return value_; }
    void next() {
        ++i_;
        update();
    }

private:
    std::int64_t tickOf(std::int64_t i) const {
        const auto n = static_cast<std::int64_t>(cells_.size());
        return (i / n) * barTicks_ + cells_[static_cast<std::size_t>(i % n)].tick;
    }
    // A pattern that is all silence plays nothing: no click is ever expected.
    void update() {
        if (cells_.empty()) {
            frame_ = INT64_MAX;
            value_ = 0.0f;
            return;
        }
        frame_ = anchorFrame_ + exactFrames(tickOf(i_) - anchorTick_, microBpm_, kRate);
        value_ = cells_[static_cast<std::size_t>(i_ % static_cast<std::int64_t>(cells_.size()))].value;
    }

    std::vector<Cell> cells_;
    std::int64_t barTicks_;
    std::int64_t microBpm_;
    std::int64_t anchorFrame_;
    std::int64_t anchorTick_;
    std::int64_t i_ = 0;
    std::int64_t frame_ = 0;
    float value_ = 0.0f;
};

// Renders `total` frames in blocks of `block` and checks that every frame that sounds is the next
// expected click, with its value, and that no expected click is missing. Returns how many sounded.
long checkRun(Metronome& m, Expected& e, std::int64_t from, std::int64_t total, std::size_t block, bool& ok) {
    std::vector<float> buf(block);
    long clicks = 0;
    for (std::int64_t at = from; at < total;) {
        const auto n = static_cast<std::size_t>(std::min<std::int64_t>(static_cast<std::int64_t>(block), total - at));
        m.render(buf.data(), n);
        for (std::size_t j = 0; j < n; ++j) {
            const std::int64_t f = at + static_cast<std::int64_t>(j);
            if (buf[j] != 0.0f) {
                if (f != e.frame() || std::fabs(buf[j] - e.value()) > 1e-6f) {
                    if (ok) {
                        std::printf("  click at %lld (%.3f), expected at %lld (%.3f)\n",
                                    static_cast<long long>(f), buf[j],
                                    static_cast<long long>(e.frame()), e.value());
                    }
                    ok = false;
                }
                e.next();
                ++clicks;
            } else if (f == e.frame()) {
                if (ok) std::printf("  no click at %lld\n", static_cast<long long>(f));
                ok = false;
                e.next();
            }
        }
        at += static_cast<std::int64_t>(n);
    }
    return clicks;
}

// ---- ticksToFrames (ENGINE §4.2, TESTING §2.1, §2.2) ----

void testTicksToFramesIsTheExactFloor() {
    // Every cell of bars of 1 to 16 beats with 1 to 16 cells, at tempos from 1 to 900 BPM, some
    // of them prime or fractional, at the rates a device gives: the exact frame, rounded down.
    const std::int64_t tempos[] = {1000000,   2000000,   40000000,  60000000,  100000000, 120000000,
                                   123300000, 137000000, 199000000, 300000000, 500000000, 900000000};
    const std::int64_t rates[] = {44100, 48000, 96000, 192000};
    const int beatsList[] = {1, 3, 4, 5, 7, 16};
    const int clicksList[] = {1, 3, 4, 7, 16};
    long checked = 0;
    long wrong = 0;
    for (std::int64_t mb : tempos) {
        for (std::int64_t rate : rates) {
            for (int beats : beatsList) {
                for (int clicks : clicksList) {
                    for (int n = 0; n <= beats * clicks; ++n) {
                        const std::int64_t tick = static_cast<std::int64_t>(n) * (T / clicks);
                        ++checked;
                        if (Metronome::ticksToFrames(tick, mb, rate) != exactFrames(tick, mb, rate)) ++wrong;
                    }
                }
            }
        }
    }
    std::printf("ticksToFrames: %ld positions, %ld off the exact frame\n", checked, wrong);
    CHECK(wrong == 0);
}

void testNoOverflowAtTheExtremes() {
    // 192 kHz, the highest rate a SoundSet takes, at 1 and at 900 BPM: a 16-beat bar of 16 cells,
    // its last cell, and runs of a billion and of ten billion beats.
    const std::int64_t ticks[] = {16 * T, 16 * T - T / 16, 1000000000LL * T, 10000000000LL * T,
                                  10000000000LL * T + T - 1};
    for (std::int64_t mb : {std::int64_t{1000000}, std::int64_t{900000000}}) {
        for (std::int64_t t : ticks) {
            CHECK(Metronome::ticksToFrames(t, mb, 192000) == exactFrames(t, mb, 192000));
        }
    }
}

void testAMillionBarsAt137() {
    // TESTING §2.1: a million bars at 137 BPM, about three weeks, in 4/4 and in 7/8. From the
    // anchor, each one is exact: there is nothing to carry from bar to bar.
    for (std::int64_t beats : {std::int64_t{4}, std::int64_t{7}}) {
        const std::int64_t t = 1000000 * beats * T;
        CHECK(Metronome::ticksToFrames(t, 137000000, kRate) == exactFrames(t, 137000000, kRate));
        CHECK(Metronome::ticksToFrames(t + T / 3, 137000000, kRate) == exactFrames(t + T / 3, 137000000, kRate));
    }
}

// ---- Every click on its frame (TESTING §2.3, ADR-0044) ----

std::string randomPattern(std::mt19937& rng) {
    std::uniform_int_distribution<int> beatsOf(1, 16), cellsOf(1, 16), soundOf(0, 7);
    const char* letters[8] = {"s", "a", "b", "ab", "c", "ac", "bc", "abc"};
    std::string text = "[";
    const int beats = beatsOf(rng);
    for (int b = 0; b < beats; ++b) {
        if (b > 0) text += ", ";
        const int k = rng() % 3 == 0 ? 1 : cellsOf(rng);
        if (k == 1) {
            text += letters[soundOf(rng)];
            continue;
        }
        text += "[";
        for (int s = 0; s < k; ++s) {
            if (s > 0) text += ", ";
            text += letters[soundOf(rng)];
        }
        text += "]";
    }
    return text + "]";
}

void testEveryClickOfRandomPatternsLandsOnItsFrame() {
    // 300 patterns, made at random with a fixed seed, at tempos from 37.3 to 900 BPM, rendered in
    // blocks of random sizes: every cell that sounds plays on its exact frame, with all its sounds
    // and nothing else; a silent cell plays nothing.
    std::mt19937 rng(20261128);
    const std::int64_t tempos[] = {37300000, 60000000, 137000000, 199000000, 333300000, 900000000};
    bool ok = true;
    long clicks = 0;
    for (int i = 0; i < 300 && ok; ++i) {
        const std::string text = randomPattern(rng);
        const tickwave::Pattern p = tickwave::Pattern::parse(text);
        const std::int64_t mb = tempos[static_cast<std::size_t>(i) % 6];
        Metronome m;
        m.setSound(impulse());
        m.setPattern(p);
        m.setTempo(mb);
        m.play();
        Expected e(p, mb);
        const std::int64_t bars = 3;
        const std::int64_t total = exactFrames(bars * p.getBeats() * T, mb, kRate);
        clicks += checkRun(m, e, 0, std::min<std::int64_t>(total, 30 * kRate), 1 + rng() % 3000, ok);
        if (!ok) std::printf("  pattern %s at %lld micro-BPM\n", text.c_str(), static_cast<long long>(mb));
    }
    std::printf("random patterns: %ld clicks checked\n", clicks);
    CHECK(ok);
}

void testAfterATempoChangeTheAnchorMoves() {
    // [a, b, b] at 60 BPM; at frame 50 000 the tempo goes to 137 BPM. Beat 2 comes 21 021 frames
    // after beat 1, a beat at 137 BPM (ADR-0043), and from there every click is counted from it,
    // 2 000 beats on, with no drift.
    const tickwave::Pattern p = tickwave::Pattern::parse("[a, b, b]");
    Metronome m;
    m.setSound(impulse());
    m.setPattern(p);
    m.setTempo(tickwave::bpm(60));
    m.play();
    bool ok = true;
    Expected before(p, tickwave::bpm(60));
    checkRun(m, before, 0, 50000, 4096, ok);
    CHECK(m.setTempo(tickwave::bpm(137)));
    const std::int64_t anchor = 48000 + exactFrames(T, tickwave::bpm(137), kRate);
    CHECK(anchor == 69021);
    Expected after(p, tickwave::bpm(137), anchor, 2 * T, 2 * T);
    const long clicks = checkRun(m, after, 50000, anchor + exactFrames(2000 * T, tickwave::bpm(137), kRate) + 1, 4096, ok);
    CHECK(clicks == 2001);
    CHECK(ok);
}

void testThirtyMinutesDoNotDrift() {
    // NF-1: 30 minutes at 1, 60, 300 and 900 BPM, every click on its exact frame, the last ones
    // as exact as the first.
    const tickwave::Pattern p = tickwave::Pattern::parse("[a, [b, c, c]]");
    for (int bpm : {1, 60, 300, 900}) {
        Metronome m;
        m.setSound(impulse());
        m.setPattern(p);
        m.setTempo(tickwave::bpm(bpm));
        m.play();
        Expected e(p, tickwave::bpm(bpm));
        bool ok = true;
        const long clicks = checkRun(m, e, 0, 30LL * 60 * kRate, 4096, ok);
        std::printf("30 min at %d BPM: %ld clicks, %s\n", bpm, clicks, ok ? "all exact" : "OFF");
        CHECK(ok);
        CHECK(clicks > 0);
    }
}

}  // namespace

int main() {
    testTicksToFramesIsTheExactFloor();
    testNoOverflowAtTheExtremes();
    testAMillionBarsAt137();
    testEveryClickOfRandomPatternsLandsOnItsFrame();
    testAfterATempoChangeTheAnchorMoves();
    testThirtyMinutesDoNotDrift();
    return test::finish("timing");
}
