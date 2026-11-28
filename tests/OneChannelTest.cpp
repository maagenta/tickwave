// One channel, and each sound prepared in several lengths (ADR-0037, TESTING §3).

#include "TestSupport.hpp"
#include "tickwave/FitLength.hpp"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <new>
#include <stdexcept>
#include <vector>

// Every allocation in this program is counted while `counting` is on, to show that render()
// allocates nothing while clicks cut one another (R2, TESTING §3).
namespace {
std::atomic<bool> counting{false};
std::atomic<long> allocations{0};

void* allocate(std::size_t n) {
    if (counting.load(std::memory_order_relaxed)) {
        allocations.fetch_add(1, std::memory_order_relaxed);
    }
    if (void* p = std::malloc(n == 0 ? 1 : n)) {
        return p;
    }
    throw std::bad_alloc();
}
}  // namespace

void* operator new(std::size_t n) { return allocate(n); }
void* operator new[](std::size_t n) { return allocate(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {

using tickwave::ClickLibrary;
using tickwave::ClickType;
using tickwave::DecodedSound;
using tickwave::Metronome;

constexpr int kRate = 48000;
constexpr std::size_t kWhole = 14400;  // 300 ms at 48 kHz
constexpr std::size_t kCutFade = 72;   // 1.5 ms at 48 kHz

// A sine at `hz` that rises over 1 ms and dies away over `ms`, as the default clicks do.
std::shared_ptr<const DecodedSound> synth(double hz, double ms) {
    auto s = std::make_shared<DecodedSound>();
    s->sampleRate = kRate;
    const auto frames = static_cast<std::size_t>(kRate * ms / 1000.0);
    const auto attack = static_cast<std::size_t>(kRate / 1000);
    const double decay = std::log(1000.0) / static_cast<double>(frames);
    for (std::size_t n = 0; n < frames; ++n) {
        double env = std::exp(-decay * static_cast<double>(n));
        if (n < attack) env *= static_cast<double>(n) / static_cast<double>(attack);
        s->samples.push_back(static_cast<float>(env * std::sin(6.283185307179586 * hz * n / kRate)));
    }
    return s;
}

// A 300 ms click at 48 kHz: long enough to overlap from 200 BPM on, and to be squeezed.
tickwave::SoundSet longClick() {
    static const auto accent = synth(1500, 300);
    static const auto beat = synth(1000, 300);
    static const auto subdivision = synth(750, 300);
    return tickwave::SoundSet{.sampleRate = kRate,
                              .accent = {.sample = accent, .gain = 1.0f},
                              .beat = {.sample = beat, .gain = 0.7f},
                              .subdivision = {.sample = subdivision, .gain = 0.45f}};
}

const ClickLibrary& lib() {
    static const ClickLibrary l(longClick());
    return l;
}

DecodedSound wholeBeat() {
    const float* s = lib().getSamples(ClickType::Beat);
    return DecodedSound{kRate, std::vector<float>(s, s + lib().getLength(ClickType::Beat))};
}

double rms(const std::vector<float>& s, std::size_t from, std::size_t to) {
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) {
        sum += static_cast<double>(s[i]) * s[i];
    }
    return std::sqrt(sum / static_cast<double>(to - from));
}

// `version` of the beat sound, alone, from `frame` on: every one of its frames, at its gain.
bool beatAt(const std::vector<float>& out, std::size_t frame, std::size_t version) {
    const float* s = lib().getSamples(ClickType::Beat, version);
    const float g = lib().getGain(ClickType::Beat);
    const std::size_t n = lib().getLength(ClickType::Beat, version);
    if (frame + n > out.size()) {
        return false;
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (out[frame + i] != g * s[i]) {
            return false;
        }
    }
    return true;
}

bool silentBetween(const std::vector<float>& out, std::size_t from, std::size_t to) {
    for (std::size_t i = from; i < to && i < out.size(); ++i) {
        if (out[i] != 0.0f) {
            return false;
        }
    }
    return true;
}

std::vector<float> run(const char* pattern, int bpm, std::size_t total, std::size_t block) {
    Metronome m;
    m.setSound(longClick());
    m.setPattern(tickwave::Pattern::parse(pattern));
    m.setTempo(tickwave::bpm(bpm));
    m.play();
    return test::renderAll(m, total, block);
}

// ---- fitLength ----

void testFitLengthLeavesAShortSoundAlone() {
    const DecodedSound s{kRate, std::vector<float>(1000, 0.5f)};
    CHECK(tickwave::fitLength(s, 1000).samples == s.samples);
    CHECK(tickwave::fitLength(s, 5000).samples == s.samples);
}

void testFitLengthSqueezesKeepingTheAttack() {
    const DecodedSound whole = wholeBeat();
    const DecodedSound out = tickwave::fitLength(whole, 7200);
    CHECK(out.sampleRate == kRate);
    CHECK(out.samples.size() == 7200);
    CHECK(out.samples.back() == 0.0f);

    // Up to the crossfade (12 ms of attack less 3 ms of join), the recording itself.
    bool same = true;
    for (std::size_t i = 0; i < kRate * 9 / 1000; ++i) {
        same = same && out.samples[i] == whole.samples[i];
    }
    CHECK(same);

    // It decays as the whole sound does: the last tenth is far quieter than the first, and
    // nothing goes past full scale.
    CHECK(rms(out.samples, 0, 720) > 4.0 * rms(out.samples, 6480, 7200));
    bool bounded = true;
    for (float x : out.samples) {
        bounded = bounded && std::isfinite(x) && std::fabs(x) <= 1.0f;
    }
    CHECK(bounded);
}

void testFitLengthCutsWhatIsTooShortToSqueeze() {
    // 10 ms is shorter than Signalsmith's blocks: cut, with a fade of a quarter of it.
    const DecodedSound whole = wholeBeat();
    const DecodedSound out = tickwave::fitLength(whole, 480);
    CHECK(out.samples.size() == 480);
    bool same = true;
    for (std::size_t i = 0; i < 360; ++i) {
        same = same && out.samples[i] == whole.samples[i];
    }
    CHECK(same);
    CHECK(out.samples.back() == 0.0f);
}

void testFitLengthRejectsBadInput() {
    auto throws = [](const DecodedSound& s, std::size_t frames) {
        try {
            (void)tickwave::fitLength(s, frames);
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    CHECK(throws(DecodedSound{kRate, {}}, 10));
    CHECK(throws(DecodedSound{0, {0.1f, 0.2f}}, 1));
    CHECK(throws(DecodedSound{kRate, {0.1f, 0.2f}}, 0));
}

// ---- ClickLibrary ----

void testVersionsHalveDownToTheShortestGap() {
    // 14 400, 7 200, 3 600, 1 800, 900, 450, 225, 112: the last is under 200 frames, the gap
    // between two clicks at 900 BPM with 16 clicks per beat.
    for (auto type : {ClickType::Accent, ClickType::Beat, ClickType::Subdivision}) {
        const std::size_t count = lib().getVersionCount(type);
        CHECK(count == 8);
        CHECK(lib().getLength(type, 0) == kWhole);
        CHECK(lib().getLength(type) == kWhole);
        for (std::size_t v = 1; v < count; ++v) {
            CHECK(lib().getLength(type, v) == lib().getLength(type, v - 1) / 2);
        }
        CHECK(lib().getLength(type, count - 1) <= kRate / ClickLibrary::kMaxClicksPerSecond);
        CHECK(lib().getLength(type, count - 2) > kRate / ClickLibrary::kMaxClicksPerSecond);
    }
}

void testVersionForTakesTheLongestThatFits() {
    CHECK(lib().versionFor(ClickType::Beat, 1000000) == 0);
    CHECK(lib().versionFor(ClickType::Beat, 14400) == 0);
    CHECK(lib().versionFor(ClickType::Beat, 14399) == 1);
    CHECK(lib().versionFor(ClickType::Beat, 3600) == 2);
    CHECK(lib().versionFor(ClickType::Beat, 3599) == 3);
    CHECK(lib().versionFor(ClickType::Beat, 50) == 7);  // none fits: the shortest
    CHECK(lib().versionFor(ClickType::Beat, 0) == 7);
}

void testTheDefaultSoundHasItsVersions() {
    // 30 ms at 48 kHz: 1 440, 720, 360, 180.
    const ClickLibrary def;
    CHECK(def.getVersionCount(ClickType::Accent) == 4);
    CHECK(def.getLength(ClickType::Accent, 3) == 180);
}

// ---- Metronome ----

void testSlowTempoPlaysTheWholeSound() {
    // 60 BPM: 48 000 frames between clicks, and the sound is 14 400.
    const auto out = run("[b]", 60, 3 * 48000, 512);
    for (std::size_t k = 0; k < 3; ++k) {
        CHECK(beatAt(out, k * 48000, 0));
        CHECK(silentBetween(out, k * 48000 + kWhole, (k + 1) * 48000));
    }
}

void testFastTempoPlaysTheVersionThatFits() {
    // 900 BPM: 3 200 frames between clicks; 1 800 is the longest version that fits.
    const auto out = run("[b]", 900, 20 * 3200, 256);
    for (std::size_t k = 0; k < 19; ++k) {
        CHECK(beatAt(out, k * 3200, 3));
        CHECK(silentBetween(out, k * 3200 + 1800, (k + 1) * 3200));
    }
}

void testNoTwoClicksSoundAtOnce() {
    // 600 BPM, a beat of 4 800 frames. Every click has ended before the next one starts: the
    // frame before each start is silent. The 's' does not shorten the click before it, which
    // plays on past it, up to the next click that sounds.
    const char* pattern = "[abc, [b, c, c, c], [a, c], [b, s, c]]";
    const auto out = run(pattern, 600, 2 * 4 * 4800, 333);
    const std::size_t starts[] = {0, 4800, 6000, 7200, 8400, 9600, 12000, 14400, 17600};
    for (std::size_t bar = 0; bar < 2; ++bar) {
        for (std::size_t s : starts) {
            const std::size_t f = bar * 4 * 4800 + s;
            if (f > 0) {
                CHECK(out[f - 1] == 0.0f);
            }
            CHECK(out[f + 1] != 0.0f);
        }
        // From 14 400, 3 200 frames to the next click that sounds: the 1 800 version, which is
        // still sounding where the 's' is, at 16 000.
        CHECK(out[bar * 4 * 4800 + 16001] != 0.0f);
        CHECK(beatAt(out, bar * 4 * 4800 + 14400, 3));
    }
}

void testEveryClickSoundsInALargeBlock() {
    // 900 BPM with 16 clicks per beat, 240 clicks per second, rendered in one block of a second:
    // every one of them sounds, in the shortest version, alone.
    const char* pattern = "[[b, b, b, b, b, b, b, b, b, b, b, b, b, b, b, b]]";
    const auto out = run(pattern, 900, 48000, 48000);
    const std::size_t last = lib().getVersionCount(ClickType::Beat) - 1;
    bool all = true;
    for (std::size_t k = 0; k < 239; ++k) {
        all = all && beatAt(out, k * 200, last);
    }
    CHECK(all);
}

// A click at 60 BPM, cut at frame 3 200 by the next one, brought forward by a tempo change.
std::vector<float> cutScenario(std::size_t block) {
    Metronome m;
    m.setSound(longClick());
    m.setPattern(tickwave::Pattern::parse("[b]"));
    m.setTempo(tickwave::bpm(60));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 100, block);
    m.setTempo(tickwave::bpm(900));
    test::renderTo(m, out, 20000, block);
    return out;
}

void testASoonerClickCutsWithAFade() {
    // The first click took the whole sound, for a gap of 48 000. The tempo goes to 900 BPM, and
    // the next click comes at 3 200: the first fades out over 1.5 ms from there.
    const auto out = cutScenario(64);
    const float* whole = lib().getSamples(ClickType::Beat, 0);
    const float* next = lib().getSamples(ClickType::Beat, 3);
    const float g = lib().getGain(ClickType::Beat);
    bool before = true;
    for (std::size_t i = 0; i < 3200; ++i) {
        before = before && out[i] == g * whole[i];
    }
    CHECK(before);
    bool fading = true;
    for (std::size_t j = 0; j < kCutFade; ++j) {
        const float fade = 1.0f - static_cast<float>(j + 1) / static_cast<float>(kCutFade + 1);
        fading = fading && std::fabs(out[3200 + j] - g * (whole[3200 + j] * fade + next[j])) < 1e-6f;
    }
    CHECK(fading);
    bool after = true;
    for (std::size_t i = kCutFade; i < 1800; ++i) {
        after = after && out[3200 + i] == g * next[i];
    }
    CHECK(after);  // the first click has stopped: only the second sounds
    CHECK(beatAt(out, 6400, 3));
}

void testBlockSizeDoesNotChangeTheCuts() {
    const auto ref = cutScenario(1);
    CHECK(cutScenario(37) == ref);
    CHECK(cutScenario(4096) == ref);

    const char* pattern = "[abc, [b, c, c, c], [a, c], [b, s, c]]";
    const auto dense = run(pattern, 700, 60000, 1);
    CHECK(run(pattern, 700, 60000, 129) == dense);
    CHECK(run(pattern, 700, 60000, 60000) == dense);
}

void testSoundSetWhilePlayingWaitsForTheNextPlay() {
    Metronome m;
    m.setSound(longClick());
    m.setPattern(tickwave::Pattern::parse("[b]"));
    m.setTempo(tickwave::bpm(60));
    m.play();
    tickwave::SoundSet shorter = longClick();
    shorter.accent.lengthMs = shorter.beat.lengthMs = shorter.subdivision.lengthMs = 10.0f;
    m.setSound(shorter);
    const auto first = test::renderAll(m, 48000 * 2, 512);
    CHECK(beatAt(first, 48000, 0));  // still the 300 ms click
    m.stop();
    m.play();
    const auto second = test::renderAll(m, 1000, 512);
    CHECK(silentBetween(second, 480, 1000));  // now the 10 ms one
}

void testAnInvalidSoundKeepsThePreparedOne() {
    Metronome m;
    m.setSound(longClick());
    tickwave::SoundSet bad = longClick();
    bad.beat.lengthMs = 3.0f;  // neither 0 nor 5–2 000
    bool threw = false;
    try {
        m.setSound(bad);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(m.getSound().beat.lengthMs == 0.0f);
    CHECK(m.getSound().beat.sample == longClick().beat.sample);
    m.setPattern(tickwave::Pattern::parse("[b]"));
    m.setTempo(tickwave::bpm(60));
    m.play();
    CHECK(beatAt(test::renderAll(m, 20000, 512), 0, 0));
}

void testRenderAllocatesNothingWhileClicksCut() {
    // Dense patterns, tempo jumps that bring clicks forward, pauses and large blocks.
    Metronome m;
    m.setSound(longClick());
    m.setPattern(tickwave::Pattern::parse("[abc, [b, c, c, c], [a, c], [b, s, c]]"));
    m.setTempo(tickwave::bpm(200));
    const tickwave::Pattern dense =
        tickwave::Pattern::parse("[[b, c, b, c, b, c, b, c, b, c, b, c, b, c, b, c], abc]");
    std::vector<float> buf(4096);
    m.play();

    counting = true;
    for (int i = 0; i < 4000; ++i) {
        if (i % 13 == 0) m.setTempo(tickwave::bpm(i % 26 == 0 ? 900 : 90));
        if (i % 97 == 0) m.setPattern(dense);
        if (i % 300 == 150) m.pause();
        if (i % 300 == 170) m.resume();
        m.render(buf.data(), i % 5 == 0 ? buf.size() : 64);
    }
    counting = false;
    CHECK(allocations.load() == 0);
}

}  // namespace

int main() {
    testFitLengthLeavesAShortSoundAlone();
    testFitLengthSqueezesKeepingTheAttack();
    testFitLengthCutsWhatIsTooShortToSqueeze();
    testFitLengthRejectsBadInput();

    testVersionsHalveDownToTheShortestGap();
    testVersionForTakesTheLongestThatFits();
    testTheDefaultSoundHasItsVersions();

    testSlowTempoPlaysTheWholeSound();
    testFastTempoPlaysTheVersionThatFits();
    testNoTwoClicksSoundAtOnce();
    testEveryClickSoundsInALargeBlock();
    testASoonerClickCutsWithAFade();
    testBlockSizeDoesNotChangeTheCuts();
    testSoundSetWhilePlayingWaitsForTheNextPlay();
    testAnInvalidSoundKeepsThePreparedOne();
    testRenderAllocatesNothingWhileClicksCut();
    return test::finish("one_channel");
}
