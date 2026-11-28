// Previews: a click to hear a sound while adjusting it, only while stopped (ADR-0023, ENGINE §8,
// TESTING §3).

#include "TestSupport.hpp"

#include <atomic>
#include <cmath>
#include <memory>
#include <thread>
#include <vector>

namespace {

using tickwave::ClickLibrary;
using tickwave::ClickType;
using tickwave::DecodedSound;
using tickwave::Metronome;
using tickwave::SoundSet;

constexpr std::size_t kGap = 12000;  // 250 ms at 48 kHz

std::shared_ptr<const DecodedSound> tone(double hz, std::size_t frames, double amp = 0.5) {
    auto d = std::make_shared<DecodedSound>();
    d->sampleRate = 48000;
    for (std::size_t i = 0; i < frames; ++i) {
        d->samples.push_back(static_cast<float>(amp * std::sin(6.283185307179586 * hz * static_cast<double>(i) / 48000.0)));
    }
    return d;
}

// Three tones a run never plays by default: 300 ms, 100 ms and 20 ms.
SoundSet trial() {
    static const auto a = tone(500, 14400);
    static const auto b = tone(900, 4800);
    static const auto c = tone(1300, 960);
    return SoundSet{.accent = {.sample = a}, .beat = {.sample = b, .gain = 0.7f},
                    .subdivision = {.sample = c, .gain = 0.45f}};
}

// `type` of `lib`, version `version`, from `frame` on, alone, scaled by `gain` on top of its own.
bool soundAt(const std::vector<float>& out, std::size_t frame, const ClickLibrary& lib, ClickType type,
             std::size_t version = 0, float gain = 1.0f) {
    const std::size_t n = lib.getLength(type, version);
    if (frame + n > out.size()) return false;
    for (std::size_t i = 0; i < n; ++i) {
        if (std::fabs(out[frame + i] - gain * test::played(lib, type, i, version)) > 1e-6f) return false;
    }
    return true;
}

bool silent(const std::vector<float>& out, std::size_t from, std::size_t to) {
    for (std::size_t i = from; i < to && i < out.size(); ++i) {
        if (out[i] != 0.0f) return false;
    }
    return true;
}

void testAPreviewPlaysTheSoundGivenOnce() {
    Metronome m;
    const SoundSet before = m.getSound();
    CHECK(!m.isPreviewing());
    CHECK(m.preview(trial(), ClickType::Beat));
    CHECK(m.isPreviewing());
    const auto out = test::renderAll(m, 48000, 512);
    const ClickLibrary ref(trial());
    CHECK(soundAt(out, 0, ref, ClickType::Beat));
    CHECK(silent(out, 4800, 48000));
    CHECK(!m.isPreviewing());
    // It does not change the sound of the next run.
    CHECK(m.getSound().beat.sample == before.beat.sample);
}

void testIsPreviewingUntilItsLastSample() {
    // The beat of trial() is 4 800 frames: previewing while any is left to write.
    Metronome m;
    CHECK(m.preview(trial(), ClickType::Beat));
    test::renderDiscard(m, 4799);
    CHECK(m.isPreviewing());
    test::renderDiscard(m, 1);
    CHECK(!m.isPreviewing());
    // Asked for while nothing calls render(): it waits, still previewing, until the output does.
    CHECK(m.preview(trial(), ClickType::Subdivision));
    CHECK(m.isPreviewing());
    const auto out = test::renderAll(m, 2000, 2000);
    CHECK(soundAt(out, 0, ClickLibrary(trial()), ClickType::Subdivision));
    CHECK(!m.isPreviewing());
}

void testOnlyWhileStopped() {
    Metronome m;
    m.setPattern(tickwave::Pattern::parse("[a]"));
    m.setTempo(tickwave::bpm(60));
    m.play();
    CHECK(!m.preview(trial(), ClickType::Accent));
    CHECK(!m.previewSet(trial()));
    CHECK(!m.isPreviewing());
    test::renderDiscard(m, 1000);
    m.pause();
    CHECK(!m.preview(trial(), ClickType::Accent));
    CHECK(!m.isPreviewing());
    m.stop();
    CHECK(m.preview(trial(), ClickType::Accent));

    // After the timer has ended the run, it is stopped too.
    Metronome t;
    test::configure(t, "[a]", 60);
    t.setTimer({.enabled = true, .bars = 1});
    t.play();
    test::renderDiscard(t, 1100);
    CHECK(!t.isRunning());
    CHECK(t.preview(trial(), ClickType::Accent));
}

void testTheVolumeTheFaderAndTheLimiterApply() {
    const ClickLibrary ref(trial());
    Metronome m;
    m.setMasterVolume(50);
    m.setMixerFader(ClickType::Beat, 40);
    CHECK(m.preview(trial(), ClickType::Beat));
    auto out = test::renderAll(m, 4800, 4800);
    CHECK(soundAt(out, 0, ref, ClickType::Beat, 0, 0.5f * 0.4f));

    // At 150 % with its fader at 150 %, a full-scale sound would be 2.25 times too loud: the
    // limiter keeps it within ±1.0.
    Metronome loud;
    loud.setMasterVolume(150);
    loud.setMixerFader(ClickType::Accent, 150);
    SoundSet s = trial();
    s.accent.sample = tone(500, 14400, 1.0);
    CHECK(loud.preview(s, ClickType::Accent));
    out = test::renderAll(loud, 14400, 1024);
    float peak = 0.0f;
    for (float x : out) peak = std::fmax(peak, std::fabs(x));
    CHECK(peak <= 1.0f);
    CHECK(peak > 0.95f);
}

void testANewPreviewCutsTheOneSounding() {
    // The accent lasts 300 ms; at frame 1000 a tap on the subdivision cuts it, with no fade.
    const ClickLibrary ref(trial());
    Metronome m;
    CHECK(m.preview(trial(), ClickType::Accent));
    auto out = test::renderAll(m, 1000, 250);
    CHECK(m.preview(trial(), ClickType::Subdivision));
    test::renderTo(m, out, 20000, 250);
    for (std::size_t i = 0; i < 1000; ++i) CHECK(out[i] == test::played(ref, ClickType::Accent, i));
    CHECK(soundAt(out, 1000, ref, ClickType::Subdivision));
    CHECK(silent(out, 1000 + 960, 20000));
}

void testPlayCutsIt() {
    Metronome run;
    run.setPattern(tickwave::Pattern::parse("[b]"));
    run.setTempo(tickwave::bpm(60));
    run.play();
    const auto plain = test::renderAll(run, 20000, 512);

    Metronome m;
    m.setPattern(tickwave::Pattern::parse("[b]"));
    m.setTempo(tickwave::bpm(60));
    CHECK(m.preview(trial(), ClickType::Accent));
    test::renderDiscard(m, 1000);
    m.play();
    CHECK(!m.isPreviewing());
    CHECK(test::renderAll(m, 20000, 512) == plain);  // only the run
}

void testItWritesNoMark() {
    Metronome m;
    CHECK(m.preview(trial(), ClickType::Accent));
    test::renderDiscard(m, 20000);
    CHECK(test::marksOf(m).empty());
    CHECK(m.previewSet(trial()));
    test::renderDiscard(m, 48000);
    CHECK(test::marksOf(m).empty());
}

void testPreviewSetPlaysTheThreeApart() {
    // Accent at 0, beat at 250 ms, subdivision at 500 ms, each in the longest length that ends
    // before the next: the 300 ms accent plays its 150 ms version, the beat whole (100 ms).
    const ClickLibrary ref(trial());
    Metronome m;
    CHECK(m.previewSet(trial()));
    auto out = test::renderAll(m, 2 * kGap + 959, 700);
    CHECK(m.isPreviewing());  // the last frame of the subdivision is still to come
    test::renderTo(m, out, 3 * kGap, 700);
    CHECK(!m.isPreviewing());
    const std::size_t accentVersion = ref.versionFor(ClickType::Accent, kGap);
    CHECK(ref.getLength(ClickType::Accent, accentVersion) == 7200);
    CHECK(soundAt(out, 0, ref, ClickType::Accent, accentVersion));
    CHECK(silent(out, 7200, kGap));
    CHECK(soundAt(out, kGap, ref, ClickType::Beat));
    CHECK(silent(out, kGap + 4800, 2 * kGap));
    CHECK(soundAt(out, 2 * kGap, ref, ClickType::Subdivision));
    CHECK(silent(out, 2 * kGap + 960, 3 * kGap));
}

void testANewPreviewCutsTheRestOfASet() {
    Metronome m;
    CHECK(m.previewSet(trial()));
    auto out = test::renderAll(m, 5000, 500);
    CHECK(m.preview(trial(), ClickType::Subdivision));
    test::renderTo(m, out, 3 * kGap, 500);
    CHECK(soundAt(out, 5000, ClickLibrary(trial()), ClickType::Subdivision));
    CHECK(silent(out, 5000 + 960, 3 * kGap));  // no beat, no second subdivision
}

void testABurstFromAnotherThreadWhileRenderRuns() {
    // Taps on another thread while the output renders: every preview swaps its sound safely, and
    // render() never reads one that was freed (run it under ThreadSanitizer and AddressSanitizer).
    Metronome m;
    std::atomic<bool> done{false};
    std::thread taps([&] {
        SoundSet s = trial();
        for (int i = 0; i < 400; ++i) {
            s.accent.sample = tone(400 + i, 2400);  // a new sound each time: the old one is freed
            if (i % 3 == 0) {
                m.previewSet(s);
            } else {
                m.preview(s, i % 2 == 0 ? ClickType::Accent : ClickType::Beat);
            }
        }
        done = true;
    });
    std::vector<float> buf(64);
    bool finite = true;
    while (!done.load()) {
        m.render(buf.data(), buf.size());
        for (float x : buf) finite = finite && std::isfinite(x) && std::fabs(x) <= 1.0f;
    }
    taps.join();
    CHECK(finite);
}

}  // namespace

int main() {
    testAPreviewPlaysTheSoundGivenOnce();
    testIsPreviewingUntilItsLastSample();
    testOnlyWhileStopped();
    testTheVolumeTheFaderAndTheLimiterApply();
    testANewPreviewCutsTheOneSounding();
    testPlayCutsIt();
    testItWritesNoMark();
    testPreviewSetPlaysTheThreeApart();
    testANewPreviewCutsTheRestOfASet();
    testABurstFromAnotherThreadWhileRenderRuns();
    return test::finish("preview");
}
