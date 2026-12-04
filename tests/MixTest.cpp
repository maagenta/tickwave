// The master volume, the mixer and the limiter (SN-3, SN-4, SN-5, VI-5; ENGINE §5; TESTING §3).

#include "TestSupport.hpp"

#include <cmath>
#include <limits>
#include <memory>
#include <vector>

namespace {

using tickwave::ClickLibrary;
using tickwave::ClickType;
using tickwave::DecodedSound;
using tickwave::Metronome;
using tickwave::SoundSet;

constexpr std::size_t kRamp = 240;  // 5 ms at 48 kHz

// A loud 1000 Hz tone, 100 ms, near full scale: the limiter has work to do with it.
std::shared_ptr<const DecodedSound> loud() {
    static const auto s = [] {
        auto d = std::make_shared<DecodedSound>();
        d->sampleRate = 48000;
        for (int i = 0; i < 4800; ++i) {
            d->samples.push_back(static_cast<float>(0.95 * std::sin(6.283185307179586 * 1000 * i / 48000.0)));
        }
        return d;
    }();
    return s;
}

// The same tone at half scale: below the limiter's knee whatever its gain up to 1.
std::shared_ptr<const DecodedSound> soft() {
    static const auto s = [] {
        auto d = std::make_shared<DecodedSound>(*loud());
        for (float& x : d->samples) x *= 0.5f / 0.95f;
        return d;
    }();
    return s;
}

SoundSet softSet() {
    return SoundSet{.accent = {.sample = soft()}, .beat = {.sample = soft(), .gain = 0.7f},
                    .subdivision = {.sample = soft(), .gain = 0.45f}};
}

SoundSet loudSet() {
    return SoundSet{.accent = {.sample = loud()}, .beat = {.sample = loud(), .gain = 0.7f},
                    .subdivision = {.sample = loud(), .gain = 0.45f}};
}

std::vector<float> run(Metronome& m, const char* pattern, int bpm, std::size_t total, std::size_t block = 512) {
    m.setPattern(tickwave::Pattern::parse(pattern));
    m.setTempo(tickwave::bpm(bpm));
    m.play();
    return test::renderAll(m, total, block);
}

float peakOf(const std::vector<float>& s, std::size_t from = 0, std::size_t to = SIZE_MAX) {
    float p = 0.0f;
    for (std::size_t i = from; i < std::min(to, s.size()); ++i) p = std::fmax(p, std::fabs(s[i]));
    return p;
}

// The largest jump from one sample to the next.
float largestStep(const std::vector<float>& s, std::size_t from, std::size_t to) {
    float step = 0.0f;
    for (std::size_t i = from + 1; i < to; ++i) step = std::fmax(step, std::fabs(s[i] - s[i - 1]));
    return step;
}

// ---- Ranges ----

void testRangesMatchTheDocs() {
    Metronome m;
    CHECK(m.getMasterVolume() == 100);
    CHECK(m.getMixerFader(ClickType::Beat) == 100);
    CHECK(!m.setMasterVolume(-1));
    CHECK(!m.setMasterVolume(151));
    CHECK(m.getMasterVolume() == 100);
    CHECK(m.setMasterVolume(0));
    CHECK(m.setMasterVolume(150));
    CHECK(m.getMasterVolume() == 150);
    CHECK(!m.setMixerFader(ClickType::Accent, -1));
    CHECK(!m.setMixerFader(ClickType::Accent, 151));
    CHECK(m.setMixerFader(ClickType::Subdivision, 0));
    CHECK(m.setMixerFader(ClickType::Accent, 150));
    CHECK(m.getMixerFader(ClickType::Accent) == 150);
    CHECK(m.getMixerFader(ClickType::Subdivision) == 0);
    CHECK(m.getMixerFader(ClickType::Beat) == 100);
}

// ---- Master volume ----

void testVolumeSetBeforePlayScalesEverything() {
    // Set while stopped, it is in place from the first frame: half of everything at 50 %.
    Metronome full;
    const auto ref = run(full, "[a, b, [b, c]]", 120, 96000);
    Metronome half;
    CHECK(half.setMasterVolume(50));
    const auto out = run(half, "[a, b, [b, c]]", 120, 96000);
    bool scaled = true;
    for (std::size_t i = 0; i < out.size(); ++i) scaled = scaled && out[i] == ref[i] * 0.5f;
    CHECK(scaled);
}

void testVolumeChangeRampsWithNoPop() {
    // At 100 % mid-click, then 0: the output goes down to silence over 5 ms with no jump, and
    // stays silent; the marks go on (VI-5: mute is a volume of 0).
    Metronome m;
    m.setSound(loudSet());
    auto out = run(m, "[a]", 60, 1000, 100);
    const std::size_t marksBefore = test::marksOf(m).size();
    CHECK(m.setMasterVolume(0));
    test::renderTo(m, out, 48000 * 3, 100);
    const float steadyStep = largestStep(out, 100, 1000);
    CHECK(largestStep(out, 990, 1000 + kRamp + 10) <= steadyStep * 1.01f);
    CHECK(out[999] != 0.0f);
    CHECK(out[1000 + kRamp / 2] != 0.0f);
    CHECK(peakOf(out, 1000 + kRamp) == 0.0f);
    CHECK(m.isRunning());
    CHECK(test::marksOf(m).size() == marksBefore);  // no change of tempo or rhythm: no mark
    m.setTempo(tickwave::bpm(120));
    test::renderTo(m, out, 48000 * 5, 100);
    CHECK(test::marksOf(m).size() == marksBefore + 1);  // muted, it still writes its marks

    // Back to 100 %: it ramps up again, and then plays as before.
    CHECK(m.setMasterVolume(100));
    std::vector<float> again;
    test::renderTo(m, again, 48000, 100);
    CHECK(peakOf(again) > 0.5f);
}

void testRampedBlockSizesAgree() {
    // A ramp that starts at a block boundary sounds the same whatever the block size after it.
    auto scenario = [](std::size_t block) {
        Metronome m;
        m.setSound(loudSet());
        auto out = run(m, "[a, [b, c]]", 200, 960, 960);
        m.setMasterVolume(30);
        m.setMixerFader(ClickType::Accent, 140);
        test::renderTo(m, out, 30000, block);
        return out;
    };
    const auto a = scenario(1);
    const auto b = scenario(37);
    const auto c = scenario(4096);
    float worst = 0.0f;
    for (std::size_t i = 0; i < a.size(); ++i) {
        worst = std::fmax(worst, std::fabs(a[i] - b[i]));
        worst = std::fmax(worst, std::fabs(a[i] - c[i]));
    }
    CHECK(worst < 1e-5f);
}

// ---- Mixer ----

void testAFaderScalesOnlyItsSound() {
    // [a, b] at 60 BPM: the accent at 0, the beat at 48 000, the accent again at 96 000.
    Metronome m;
    m.setSound(softSet());
    CHECK(m.setMixerFader(ClickType::Beat, 40));
    const auto out = run(m, "[a, b]", 60, 96000 + 4800);
    const ClickLibrary ref(softSet());
    bool accent = true;
    bool beat = true;
    for (std::size_t i = 0; i < 4800; ++i) {
        accent = accent && out[i] == test::played(ref, ClickType::Accent, i) &&
                 out[96000 + i] == test::played(ref, ClickType::Accent, i);
        beat = beat && std::fabs(out[48000 + i] - 0.4f * test::played(ref, ClickType::Beat, i)) < 1e-6f;
    }
    CHECK(accent);
    CHECK(beat);
    CHECK(peakOf(out, 48000, 52800) > 0.13f);  // 0.5 × 0.7 × 0.4 = 0.14
}

void testAFaderChangeWhilePlayingRamps() {
    // The accent at 100 %, then 0 mid-click: down over 5 ms, with no jump; the beat sounds on.
    Metronome m;
    m.setSound(loudSet());
    auto out = run(m, "[a, b]", 60, 1000, 100);
    m.setMixerFader(ClickType::Accent, 0);
    test::renderTo(m, out, 96000, 100);
    CHECK(largestStep(out, 990, 1000 + kRamp + 10) <= largestStep(out, 100, 1000) * 1.01f);
    CHECK(peakOf(out, 1000 + kRamp, 48000) == 0.0f);  // the rest of the accent: silent
    CHECK(peakOf(out, 48000, 48000 + 4800) > 0.5f);   // the beat
}

void testTheCountInIgnoresTheFaders() {
    // The count-in plays the accent and beat sounds, but not through their faders, so it is always
    // heard (C7): with both at 0 % it plays as it is, and bar 1 is silent. A count-in in bars of
    // [a, b] at 60 BPM: its accent at 0 s and its beat at 1 s, then bar 1 at 2 s and 3 s.
    const ClickLibrary lib(softSet());
    Metronome m;
    m.setSound(softSet());
    m.setCountIn(tickwave::CountInUnit::Bars, 1);
    m.setMixerFader(ClickType::Accent, 0);
    m.setMixerFader(ClickType::Beat, 0);
    const auto out = run(m, "[a, b]", 60, 4 * 48000);
    CHECK(out[1] == test::played(lib, ClickType::Accent, 1));          // the count-in's accent
    CHECK(out[48001] == test::played(lib, ClickType::Beat, 1));        // and its beat
    CHECK(out[1] != 0.0f && out[48001] != 0.0f);
    CHECK(peakOf(out, 2 * 48000, 4 * 48000) == 0.0f);                  // bar 1: silent

    // A fader below 100 % does not soften it either, and one above does not raise it.
    Metronome soft;
    soft.setSound(softSet());
    soft.setCountIn(tickwave::CountInUnit::Beats, 2);
    soft.setMixerFader(ClickType::Beat, 40);
    const auto beats = run(soft, "[b]", 60, 3 * 48000);
    CHECK(beats[1] == test::played(lib, ClickType::Beat, 1));
    CHECK(beats[48001] == test::played(lib, ClickType::Beat, 1));
    CHECK(std::fabs(beats[2 * 48000 + 1] - 0.4f * test::played(lib, ClickType::Beat, 1)) < 1e-6f);

    // The master volume, and mute with it, still apply.
    Metronome quiet;
    quiet.setSound(softSet());
    quiet.setCountIn(tickwave::CountInUnit::Beats, 1);
    quiet.setMasterVolume(50);
    const auto half = run(quiet, "[b]", 60, 48000);
    CHECK(std::fabs(half[1] - 0.5f * test::played(lib, ClickType::Beat, 1)) < 1e-6f);
    Metronome muted;
    muted.setSound(softSet());
    muted.setCountIn(tickwave::CountInUnit::Beats, 1);
    muted.setMasterVolume(0);
    CHECK(peakOf(run(muted, "[b]", 60, 48000)) == 0.0f);
}

// ---- Limiter ----

void testTheLimiterKeepsEverythingWithinOne() {
    // Every sound at once, at 150 % with its fader at 150 %: 6.3 times full scale before the
    // limiter. Nothing comes out past ±1.0, and the sign is kept.
    Metronome m;
    m.setSound(loudSet());
    m.setMasterVolume(150);
    for (auto t : {ClickType::Accent, ClickType::Beat, ClickType::Subdivision}) m.setMixerFader(t, 150);
    const auto out = run(m, "[abc, [abc, abc]]", 300, 48000);
    CHECK(peakOf(out) <= 1.0f);
    CHECK(peakOf(out) > 0.95f);
    // The loud sine goes up first: the limited output too.
    CHECK(out[3] > 0.0f);
}

void testBelowTheKneeNothingChanges() {
    // At 100 %, the default clicks peak below 0.9: the limiter leaves them as they are.
    Metronome m;
    const auto out = run(m, "[a, b, c]", 60, 96000 + 1440);
    const ClickLibrary ref(tickwave::detail::defaultSoundSet());
    bool same = true;
    for (std::size_t i = 0; i < 1440; ++i) {
        same = same && out[i] == test::played(ref, ClickType::Accent, i) &&
               out[96000 + i] == test::played(ref, ClickType::Subdivision, i);
    }
    CHECK(same);
    CHECK(peakOf(out, 0, 1440) > 0.5f);
    // And bends what is above it smoothly: 1.0 in comes out below 1.0, above the knee.
    Metronome loudOne;
    loudOne.setSound(SoundSet{.accent = {.sample = loud(), .gain = 1.0f / 0.95f},
                              .beat = {.sample = loud()}, .subdivision = {.sample = loud()}});
    const auto bent = run(loudOne, "[a]", 60, 4800);
    CHECK(peakOf(bent) < 1.0f);
    CHECK(peakOf(bent) > Metronome::kLimiterKnee);
}

void testNoNaNOrInfUnderAnyConfig() {
    // Tempos, rhythms, volumes, pitches and cuts, and gains no one should send: the output stays
    // finite and within ±1.0.
    const char* patterns[] = {"[a]", "[abc, s, [b, c, c]]", "[[a, b, c, a, b, c, a, b, c, a, b, c, a, b, c, a]]"};
    const int tempos[] = {1, 60, 333, 900};
    const float gains[] = {0.0f, 1.0f, 40.0f, std::numeric_limits<float>::infinity(),
                           std::numeric_limits<float>::quiet_NaN()};
    bool finite = true;
    float peak = 0.0f;
    for (const char* p : patterns) {
        for (int bpm : tempos) {
            for (float g : gains) {
                Metronome m;
                SoundSet s = loudSet();
                s.accent.gain = g;
                s.beat.hz = 900.0f;
                s.subdivision.lengthMs = 7.0f;
                m.setSound(s);
                m.setMasterVolume(bpm % 2 == 0 ? 150 : 0);
                const auto out = run(m, p, bpm, 9600, 333);
                for (float x : out) {
                    finite = finite && std::isfinite(x);
                    peak = std::fmax(peak, std::fabs(x));
                }
            }
        }
    }
    CHECK(finite);
    CHECK(peak <= 1.0f);
}

}  // namespace

int main() {
    testRangesMatchTheDocs();
    testVolumeSetBeforePlayScalesEverything();
    testVolumeChangeRampsWithNoPop();
    testRampedBlockSizesAgree();
    testAFaderScalesOnlyItsSound();
    testAFaderChangeWhilePlayingRamps();
    testTheCountInIgnoresTheFaders();
    testTheLimiterKeepsEverythingWithinOne();
    testBelowTheKneeNothingChanges();
    testNoNaNOrInfUnderAnyConfig();
    return test::finish("mix");
}
