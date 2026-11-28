// The sound: SoundSet, setSound() and how a sound is prepared (ADR-0028, ADR-0029, ADR-0030,
// ADR-0031; TESTING §3).

#include "TestSupport.hpp"
#include "tickwave/detail/Counters.hpp"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <thread>
#include <vector>

// Every allocation in this program is counted while `counting` is on, to show that play() after
// setSound() allocates nothing (TESTING §3).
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
using tickwave::ClickSound;
using tickwave::ClickType;
using tickwave::DecodedSound;
using tickwave::Metronome;
using tickwave::SoundSet;

constexpr double kPi = 3.141592653589793238462643383279502884;

std::shared_ptr<const DecodedSound> sine(double hz, int rate, std::size_t frames, double amp = 0.5) {
    auto s = std::make_shared<DecodedSound>();
    s->sampleRate = rate;
    for (std::size_t i = 0; i < frames; ++i) {
        s->samples.push_back(static_cast<float>(amp * std::sin(2 * kPi * hz * static_cast<double>(i) / rate)));
    }
    return s;
}

// `silence` frames of nothing, then a sharp 1000 Hz click that dies away over 10 ms.
std::shared_ptr<const DecodedSound> click(int rate, std::size_t silence, std::size_t frames) {
    auto s = std::make_shared<DecodedSound>();
    s->sampleRate = rate;
    s->samples.assign(silence, 0.0f);
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / rate;
        s->samples.push_back(static_cast<float>(0.8 * std::exp(-t / 0.01) * std::cos(2 * kPi * 1000 * t)));
    }
    return s;
}

SoundSet setOf(std::shared_ptr<const DecodedSound> s, int rate = 48000) {
    return SoundSet{.sampleRate = rate, .accent = {.sample = s}, .beat = {.sample = s}, .subdivision = {.sample = s}};
}

std::vector<float> whole(const ClickLibrary& lib, ClickType type) {
    const float* s = lib.getSamples(type);
    return std::vector<float>(s, s + lib.getLength(type));
}

// The frequency of a steady tone, from its upward zero crossings, away from both ends.
double frequency(const std::vector<float>& s, int rate) {
    const std::size_t from = s.size() / 4, to = s.size() * 3 / 4;
    int crossings = 0;
    std::size_t first = 0, last = 0;
    for (std::size_t i = from + 1; i < to; ++i) {
        if (s[i - 1] < 0.0f && s[i] >= 0.0f) {
            if (crossings == 0) first = i;
            last = i;
            ++crossings;
        }
    }
    return crossings < 2 ? 0.0 : (crossings - 1) * static_cast<double>(rate) / static_cast<double>(last - first);
}

// The first frame louder than a tenth of the peak.
std::size_t onset(const std::vector<float>& s) {
    float peak = 0.0f;
    for (float x : s) peak = std::fmax(peak, std::fabs(x));
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (std::fabs(s[i]) > peak / 10) return i;
    }
    return s.size();
}

double rms(const std::vector<float>& s, std::size_t from, std::size_t to) {
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) sum += static_cast<double>(s[i]) * s[i];
    return std::sqrt(sum / static_cast<double>(to - from));
}

bool throwsInvalid(Metronome& m, const SoundSet& set) {
    try {
        m.setSound(set);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// ---- Validation (ADR-0028 item 6, ADR-0029, ADR-0030) ----

void testInvalidSoundsThrowAndChangeNothing() {
    Metronome m;
    const SoundSet good = setOf(click(48000, 0, 480));
    m.setSound(good);

    std::vector<SoundSet> bad;
    auto with = [&](auto change) {
        SoundSet s = good;
        change(s);
        bad.push_back(s);
    };
    with([](SoundSet& s) { s.sampleRate = 0; });
    with([](SoundSet& s) { s.sampleRate = 192001; });
    with([](SoundSet& s) { s.accent.sample = nullptr; });
    with([](SoundSet& s) { s.beat.sample = std::make_shared<DecodedSound>(DecodedSound{48000, {}}); });
    with([](SoundSet& s) { s.subdivision.sample = std::make_shared<DecodedSound>(DecodedSound{0, {0.5f}}); });
    with([](SoundSet& s) { s.accent.hz = 32.0f; });
    with([](SoundSet& s) { s.accent.hz = 2094.0f; });
    with([](SoundSet& s) { s.beat.hz = std::numeric_limits<float>::quiet_NaN(); });
    with([](SoundSet& s) { s.beat.lengthMs = 4.0f; });
    with([](SoundSet& s) { s.subdivision.lengthMs = 2001.0f; });
    with([](SoundSet& s) { s.subdivision.lengthMs = -1.0f; });
    with([](SoundSet& s) { s.accent.lengthMs = std::numeric_limits<float>::quiet_NaN(); });

    for (const SoundSet& s : bad) {
        CHECK(throwsInvalid(m, s));
        CHECK(!m.preview(s, ClickType::Accent));  // the same cases (TESTING §3)
        CHECK(!m.previewSet(s));
        CHECK(!m.isPreviewing());
    }
    // Nothing changed: the good sound is still the one prepared.
    CHECK(m.getSound().accent.sample == good.accent.sample);
    CHECK(m.getSound().sampleRate == 48000);
}

void testTheEdgesOfEachRangeAreValid() {
    Metronome m;
    SoundSet s = setOf(click(48000, 0, 480));
    s.accent.hz = tickwave::kMinPitchHz;
    s.beat.hz = tickwave::kMaxPitchHz;
    s.accent.lengthMs = tickwave::kMinLengthMs;
    s.beat.lengthMs = tickwave::kMaxLengthMs;
    CHECK(!throwsInvalid(m, s));
    s.sampleRate = tickwave::kMinSampleRate;
    CHECK(!throwsInvalid(m, s));
    s.sampleRate = tickwave::kMaxSampleRate;
    CHECK(!throwsInvalid(m, s));
    s.accent.gain = 7.5f;  // gains are not validated
    CHECK(!throwsInvalid(m, s));
}

// ---- The three steps (ADR-0030 item 4) ----

void testC4AtTheOutputRateIsUsedAsDecoded() {
    const auto s = click(48000, 0, 4800);
    const ClickLibrary lib(setOf(s));
    CHECK(whole(lib, ClickType::Accent) == s->samples);
}

void testAnOctaveUpKeepsTheLength() {
    const auto s = sine(440, 48000, 48000);
    SoundSet set = setOf(s);
    set.accent.hz = 2 * tickwave::kC4Hz;
    const ClickLibrary lib(set);
    const auto up = whole(lib, ClickType::Accent);
    CHECK(up.size() == 48000);
    CHECK(std::fabs(frequency(up, 48000) - 880) < 8.8);
    CHECK(whole(lib, ClickType::Beat) == s->samples);  // the beat stays at C4
}

void testPitchedAtItsOwnRateThenConverted() {
    // A 44.1 kHz file on a 48 kHz output, an octave up: 880 Hz, and as long as recorded.
    const auto s = sine(440, 44100, 44100);
    SoundSet set = setOf(s);
    set.accent.hz = 2 * tickwave::kC4Hz;
    const ClickLibrary lib(set);
    const auto out = whole(lib, ClickType::Accent);
    CHECK(out.size() == 48000);
    CHECK(std::fabs(frequency(out, 48000) - 880) < 8.8);
    // At C4 it is only converted: still 440 Hz, at 48 kHz.
    const auto beat = whole(lib, ClickType::Beat);
    CHECK(beat.size() == 48000);
    CHECK(std::fabs(frequency(beat, 48000) - 440) < 4.4);
}

void testEachSoundIsCutAtItsOwnLength() {
    // 10, 20 and 40 ms at 48 kHz: 480, 960 and 1 920 frames, each ending on a straight fade of
    // 2 ms, 96 frames, down to 0. Before the fade, the sound as it was.
    const auto s = click(48000, 0, 4800);
    SoundSet set = setOf(s);
    set.accent.lengthMs = 10.0f;
    set.beat.lengthMs = 20.0f;
    set.subdivision.lengthMs = 40.0f;
    const ClickLibrary lib(set);
    const std::size_t lengths[3] = {480, 960, 1920};
    const ClickType types[3] = {ClickType::Accent, ClickType::Beat, ClickType::Subdivision};
    constexpr std::size_t kFade = 96;
    for (int k = 0; k < 3; ++k) {
        const auto out = whole(lib, types[k]);
        const std::size_t n = lengths[k];
        CHECK(out.size() == n);
        CHECK(out.back() == 0.0f);
        bool before = true;
        for (std::size_t i = 0; i < n - kFade; ++i) before = before && out[i] == s->samples[i];
        CHECK(before);
        bool fade = true;
        for (std::size_t i = 0; i < kFade; ++i) {
            const float f = 1.0f - static_cast<float>(i + 1) / static_cast<float>(kFade);
            fade = fade && out[n - kFade + i] == s->samples[n - kFade + i] * f;
        }
        CHECK(fade);
    }
    // Three different lengths, three different clicks.
    CHECK(whole(lib, ClickType::Accent) != whole(lib, ClickType::Beat));
}

void testUncutOrLongerLeavesItWhole() {
    const auto s = click(48000, 0, 1440);  // 30 ms
    SoundSet set = setOf(s);
    set.accent.lengthMs = 0.0f;
    set.beat.lengthMs = 2000.0f;
    set.subdivision.lengthMs = 30.0f;  // exactly its length
    const ClickLibrary lib(set);
    CHECK(whole(lib, ClickType::Accent) == s->samples);
    CHECK(whole(lib, ClickType::Beat) == s->samples);
    CHECK(whole(lib, ClickType::Subdivision) == s->samples);
}

void testTheOnsetDoesNotMove() {
    // A click on its first frame stays on its first frame; one after 10 ms of silence at 44.1 kHz
    // (frame 441) starts at frame 480 at 48 kHz, within a frame (EN-6, ADR-0028 item 3).
    const auto first = click(44100, 0, 2000);
    const auto later = click(44100, 441, 2000);
    SoundSet set = setOf(first);
    set.beat.sample = later;
    const ClickLibrary lib(set);
    const auto a = whole(lib, ClickType::Accent);
    const auto b = whole(lib, ClickType::Beat);
    CHECK(onset(a) <= 1);
    CHECK(std::fabs(a[0] - first->samples[0]) < 0.05f);
    const long moved = static_cast<long>(onset(b)) - 480;
    CHECK(std::labs(moved) <= 1);
    // Pitched three octaves up and converted, the onset moves less than 2 ms (ADR-0030).
    SoundSet up = setOf(later);
    up.accent.hz = tickwave::kMaxPitchHz;
    const ClickLibrary pitched(up);
    CHECK(std::labs(static_cast<long>(onset(whole(pitched, ClickType::Accent))) - 480) < 96);
}

void testWhatWouldFoldBackIsFilteredOut() {
    // A 23 kHz sine in a 48 kHz file, converted to 44.1 kHz, would fold back to 21.1 kHz: it
    // comes out below −60 dB. A 10 kHz sine passes as it is, within 0.1 dB.
    const auto high = sine(23000, 48000, 24000);
    const auto mid = sine(10000, 48000, 24000);
    SoundSet set = setOf(high, 44100);
    set.beat.sample = mid;
    const ClickLibrary lib(set);
    const auto folded = whole(lib, ClickType::Accent);
    const auto passed = whole(lib, ClickType::Beat);
    CHECK(folded.size() == 22050);
    const double in = rms(high->samples, 6000, 18000);
    const double out = rms(folded, 5000, 17000);
    const double kept = rms(passed, 5000, 17000) / rms(mid->samples, 6000, 18000);
    std::printf("23 kHz to 44.1 kHz: %.1f dB; 10 kHz: %.3f dB\n", 20 * std::log10(out / in),
                20 * std::log10(kept));
    CHECK(out / in < 1e-3);
    CHECK(std::fabs(20 * std::log10(kept)) < 0.1);
}

void testAnyRateIsConverted() {
    // The default click, made at 48 kHz, on a 96 kHz output: twice as many frames.
    SoundSet set = tickwave::defaultSoundSet(48000);
    set.sampleRate = 96000;
    const ClickLibrary lib(set);
    CHECK(lib.getLength(ClickType::Accent) == 2880);
    CHECK(lib.getSampleRate() == 96000);
}

// ---- The Metronome ----

void testWithNoSetSoundTheDefaultSetPlays() {
    Metronome m;
    m.setPattern(tickwave::Pattern::parse("[a, b]"));
    m.setTempo(tickwave::bpm(60));
    m.play();
    const auto out = test::renderAll(m, 48000 + 100, 4096);
    const ClickLibrary ref(tickwave::defaultSoundSet());
    CHECK(out[1] == test::played(ref, ClickType::Accent, 1));
    CHECK(out[48001] == test::played(ref, ClickType::Beat, 1));
    CHECK(m.getSound().sampleRate == 48000);
}

void testGetSoundIsWhatWasSet() {
    Metronome m;
    SoundSet s = setOf(click(48000, 0, 480));
    s.beat.hz = 400.0f;
    s.subdivision.lengthMs = 7.0f;
    s.accent.gain = 0.25f;
    m.setSound(s);
    const SoundSet got = m.getSound();
    CHECK(got.beat.hz == 400.0f);
    CHECK(got.subdivision.lengthMs == 7.0f);
    CHECK(got.accent.gain == 0.25f);
    CHECK(got.accent.sample == s.accent.sample);
}

void testWhatDidNotChangeIsNotPitchedAgain() {
    // ADR-0031 item 3, TESTING §3.
    Metronome m;
    const auto clave = click(48000, 0, 4800);
    const auto wood = sine(700, 48000, 4800);
    SoundSet s = setOf(clave);
    s.beat = {.sample = wood, .hz = 800.0f};
    const auto shifts = [] { return tickwave::detail::getShiftPitchCount(); };

    std::uint64_t before = shifts();
    m.setSound(s);
    CHECK(shifts() - before == 1);  // only the beat is pitched

    before = shifts();
    s.beat.lengthMs = 30.0f;  // only a new length: cut again, not pitched again
    m.setSound(s);
    CHECK(shifts() - before == 0);

    before = shifts();
    s.accent = {.sample = wood, .hz = 800.0f};  // the same sound at the same pitch in two roles
    s.subdivision = {.sample = wood, .hz = 800.0f, .lengthMs = 12.0f};
    m.setSound(s);
    CHECK(shifts() - before == 0);  // all three take the pitched beat

    before = shifts();
    s.subdivision.hz = 600.0f;
    s.accent.hz = 600.0f;
    m.setSound(s);
    CHECK(shifts() - before == 1);  // one sound at one new pitch in two roles: pitched once

    before = shifts();
    CHECK(m.preview(m.getSound(), ClickType::Beat));  // the sound prepared: nothing to do
    CHECK(shifts() - before == 0);

    before = shifts();
    SoundSet tried = m.getSound();
    tried.beat.hz = 900.0f;
    CHECK(m.preview(tried, ClickType::Beat));
    CHECK(shifts() - before == 1);
    before = shifts();
    m.setSound(tried);  // the slider let go where it was tried: the preview's work is taken
    CHECK(shifts() - before == 0);
}

void testASharedSampleLivesWhileInUseAndGoesAtPlay() {
    // Two SoundSets share one sample. It lives while either is in use, render() never lets it go,
    // and play() does, on the control thread, when the run no longer plays it (TESTING §3).
    Metronome m;
    std::weak_ptr<const DecodedSound> watch;
    {
        const auto shared = click(48000, 0, 4800);
        watch = shared;
        SoundSet a = setOf(shared);
        SoundSet b = setOf(click(48000, 0, 480));
        b.beat.sample = shared;  // both use it
        m.setSound(a);
        m.play();
        m.setSound(b);
    }
    CHECK(!watch.expired());  // b holds it
    m.setSound(setOf(click(48000, 0, 960)));
    CHECK(!watch.expired());  // the run still plays a
    test::renderDiscard(m, 48000);
    CHECK(!watch.expired());  // render() never lets it go
    m.stop();
    m.play();
    CHECK(watch.expired());  // gone at play(), when the run took the new sound
}

void testPlayAfterSetSoundAllocatesNothing() {
    Metronome m;
    m.setSound(setOf(click(48000, 0, 4800)));
    m.setPattern(tickwave::Pattern::parse("[a, b, [b, c]]"));
    m.play();
    test::renderDiscard(m, 10000);
    m.stop();
    m.setSound(setOf(sine(500, 44100, 4410)));
    counting = true;
    m.play();
    counting = false;
    CHECK(allocations.load() == 0);
}

void testSetSoundOnAnotherThreadWhilePlayRuns() {
    // ADR-0031 item 4: setSound() on a loading thread while play() runs on the control thread.
    // Each run plays one whole sound, the last fully prepared, never a mix of two.
    const auto low = sine(500, 48000, 2400);
    const auto high = sine(1500, 48000, 2400);
    const SoundSet a = setOf(low);
    const SoundSet b = setOf(high);
    const ClickLibrary refA(a);
    const ClickLibrary refB(b);

    Metronome m;
    m.setPattern(tickwave::Pattern::parse("[a]"));
    std::atomic<bool> done{false};
    std::thread loader([&] {
        for (int i = 0; !done.load(); ++i) {
            m.setSound(i % 2 == 0 ? a : b);
        }
    });

    // Until the loader has prepared one, a run can still play the default sound.
    const ClickLibrary def(tickwave::defaultSoundSet());
    std::vector<float> buf(2400);
    int whole = 0;
    int asA = 0;
    int asB = 0;
    for (int run = 0; run < 300; ++run) {
        m.play();
        m.render(buf.data(), buf.size());
        m.stop();
        bool isA = true;
        bool isB = true;
        bool isDefault = true;
        for (std::size_t i = 0; i < 1000; ++i) {
            isA = isA && buf[i] == test::played(refA, ClickType::Accent, i);
            isB = isB && buf[i] == test::played(refB, ClickType::Accent, i);
            isDefault = isDefault && buf[i] == test::played(def, ClickType::Accent, i);
        }
        whole += (isA || isB || isDefault) ? 1 : 0;
        asA += isA ? 1 : 0;
        asB += isB ? 1 : 0;
    }
    done = true;
    loader.join();
    std::printf("300 runs while setSound() ran on another thread: %d whole (%d a, %d b)\n", whole,
                asA, asB);
    CHECK(whole == 300);
    CHECK(asA + asB > 0);
}

}  // namespace

int main() {
    testInvalidSoundsThrowAndChangeNothing();
    testTheEdgesOfEachRangeAreValid();
    testC4AtTheOutputRateIsUsedAsDecoded();
    testAnOctaveUpKeepsTheLength();
    testPitchedAtItsOwnRateThenConverted();
    testEachSoundIsCutAtItsOwnLength();
    testUncutOrLongerLeavesItWhole();
    testTheOnsetDoesNotMove();
    testWhatWouldFoldBackIsFilteredOut();
    testAnyRateIsConverted();
    testWithNoSetSoundTheDefaultSetPlays();
    testGetSoundIsWhatWasSet();
    testWhatDidNotChangeIsNotPitchedAgain();
    testASharedSampleLivesWhileInUseAndGoesAtPlay();
    testPlayAfterSetSoundAllocatesNothing();
    testSetSoundOnAnotherThreadWhilePlayRuns();
    return test::finish("sound");
}
