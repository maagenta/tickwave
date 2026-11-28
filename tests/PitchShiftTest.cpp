#include "tickwave/PitchShift.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace {

int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

constexpr double kPi = 3.141592653589793238462643383279502884;

tickwave::DecodedSound sine(double hz, int rate, int frames) {
    tickwave::DecodedSound s;
    s.sampleRate = rate;
    for (int i = 0; i < frames; ++i) {
        s.samples.push_back(static_cast<float>(0.5 * std::sin(2 * kPi * hz * i / rate)));
    }
    return s;
}

// A click: silence, then a sharp attack and an exponential decay.
tickwave::DecodedSound click(int rate, int silence, int frames) {
    tickwave::DecodedSound s;
    s.sampleRate = rate;
    s.samples.assign(silence, 0.0f);
    for (int i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / rate;
        s.samples.push_back(static_cast<float>(std::exp(-t / 0.01) * std::sin(2 * kPi * 1000 * t)));
    }
    return s;
}

// The frequency of a steady tone, from its upward zero crossings, away from both ends.
double frequency(const tickwave::DecodedSound& s) {
    const std::size_t from = s.samples.size() / 4, to = s.samples.size() * 3 / 4;
    int crossings = 0;
    std::size_t first = 0, last = 0;
    for (std::size_t i = from + 1; i < to; ++i) {
        if (s.samples[i - 1] < 0.0f && s.samples[i] >= 0.0f) {
            if (crossings == 0) first = i;
            last = i;
            ++crossings;
        }
    }
    return crossings < 2 ? 0.0 : (crossings - 1) * static_cast<double>(s.sampleRate) / (last - first);
}

// The first frame louder than a tenth of the peak.
std::size_t onset(const tickwave::DecodedSound& s) {
    float peak = 0.0f;
    for (float x : s.samples) peak = std::fmax(peak, std::fabs(x));
    for (std::size_t i = 0; i < s.samples.size(); ++i) {
        if (std::fabs(s.samples[i]) > peak / 10) return i;
    }
    return s.samples.size();
}

void keepsLengthAndRate() {
    const auto in = sine(440, 48000, 48000);
    for (float hz : {tickwave::kMinPitchHz, 523.25f, 2000.0f, tickwave::kMaxPitchHz}) {
        const auto out = tickwave::shiftPitch(in, hz);
        CHECK(out.sampleRate == 48000);
        CHECK(out.samples.size() == in.samples.size());
    }
}

// How far `got` is from `expected`, in cents (a hundredth of a semitone).
double cents(double got, double expected) {
    return std::fabs(1200.0 * std::log2(got / expected));
}

void movesThePitch() {
    // Up it is exact: an octave and three octaves up within 1 % (TESTING §3). Down it is less
    // exact the lower it ends, because short blocks resolve low frequencies less finely; they are
    // what keeps the attack sharp. ADR-0030 measured up to 8 cents one octave down and up to 70
    // cents three down: 440 Hz taken to C1, 55 Hz, comes out at about 56.2 Hz (36 cents).
    const auto in = sine(440, 48000, 48000);
    const double up = frequency(tickwave::shiftPitch(in, 2 * tickwave::kC4Hz));
    const double top = frequency(tickwave::shiftPitch(in, tickwave::kMaxPitchHz));
    const double octaveDown = frequency(tickwave::shiftPitch(in, tickwave::kC4Hz / 2));
    const double down = frequency(tickwave::shiftPitch(in, tickwave::kMinPitchHz));
    const double expectedDown = 440 * tickwave::kMinPitchHz / tickwave::kC4Hz;
    std::printf("440 Hz an octave up: %.1f Hz; three up: %.1f Hz; an octave down: %.2f Hz; "
                "down to C1: %.2f Hz (expected %.2f, %.0f cents off)\n",
                up, top, octaveDown, down, expectedDown, cents(down, expectedDown));
    CHECK(std::fabs(up - 880) < 8.8);
    CHECK(std::fabs(top - 3520) < 35.2);
    CHECK(cents(octaveDown, 220) < 10);
    CHECK(cents(down, expectedDown) < 70);
}

void theRangeIsC1ToC7() {
    // ADR-0030 item 5: three octaves each way from C4.
    CHECK(std::fabs(tickwave::kMinPitchHz - 32.70f) < 0.01f);
    CHECK(std::fabs(tickwave::kMaxPitchHz - 2093.00f) < 0.01f);
}

void c4IsUntouched() {
    const auto in = click(48000, 100, 4000);
    const auto out = tickwave::shiftPitch(in, tickwave::kC4Hz);
    CHECK(out.samples == in.samples);
}

void theAttackStaysInPlace() {
    // 10 ms of silence, then the click: three octaves up, its attack moves less than 2 ms.
    const auto in = click(48000, 480, 4800);
    const auto out = tickwave::shiftPitch(in, 2000.0f);
    const long moved = static_cast<long>(onset(out)) - static_cast<long>(onset(in));
    std::printf("attack moved %ld frames (%.2f ms)\n", moved, moved / 48.0);
    CHECK(std::labs(moved) < 96);
}

void shortSoundsWork() {
    // Shorter than one 30 ms block: 10 ms.
    const auto in = click(48000, 0, 480);
    const auto out = tickwave::shiftPitch(in, 1000.0f);
    CHECK(out.samples.size() == 480);
    bool finite = true;
    for (float x : out.samples) finite = finite && std::isfinite(x);
    CHECK(finite);
}

void noNaN() {
    const auto in = click(44100, 50, 20000);
    for (float hz : {tickwave::kMinPitchHz, 100.0f, 300.0f, 1000.0f, tickwave::kMaxPitchHz}) {
        bool finite = true;
        for (float x : tickwave::shiftPitch(in, hz).samples) finite = finite && std::isfinite(x);
        CHECK(finite);
    }
}

void rejectsBadInput() {
    const auto in = sine(440, 48000, 1000);
    auto throws = [](auto f) {
        try { f(); } catch (const std::invalid_argument&) { return true; }
        return false;
    };
    CHECK(throws([&] { tickwave::shiftPitch(in, 32.0f); }));
    CHECK(throws([&] { tickwave::shiftPitch(in, 2094.0f); }));
    CHECK(!throws([&] { tickwave::shiftPitch(in, tickwave::kMinPitchHz); }));
    CHECK(!throws([&] { tickwave::shiftPitch(in, tickwave::kMaxPitchHz); }));
    CHECK(throws([&] { tickwave::shiftPitch(in, std::nanf("")); }));
    CHECK(throws([] { tickwave::shiftPitch(tickwave::DecodedSound{}, 440.0f); }));
    CHECK(throws([] { tickwave::shiftPitch(tickwave::DecodedSound{48000, {}}, 440.0f); }));
}

}  // namespace

int main() {
    keepsLengthAndRate();
    movesThePitch();
    theRangeIsC1ToC7();
    c4IsUntouched();
    theAttackStaysInPlace();
    shortSoundsWork();
    noNaN();
    rejectsBadInput();
    if (failures == 0) {
        std::printf("pitch shift: all checks passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
