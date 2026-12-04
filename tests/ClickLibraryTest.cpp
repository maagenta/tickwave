#include "tickwave/ClickLibrary.hpp"
#include "tickwave/Metronome.hpp"
#include "tickwave/Pattern.hpp"
#include "tickwave/SoundSet.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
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

// The default sound at 1000 Hz: each click is 30 frames long.
tickwave::SoundSet slowSound() {
    return tickwave::detail::defaultSoundSet(1000);
}

// Sample i of the click `type` as render() writes it: with its sound's gain.
float at(const tickwave::ClickLibrary& lib, tickwave::ClickType type, std::size_t i) {
    return lib.getGain(type) * lib.getSamples(type)[i];
}

// Sets sound, pattern and tempo on a metronome (sound at 1000 Hz).
void configure(tickwave::Metronome& m, const char* pattern, int bpm) {
    m.setSound(slowSound());
    m.setPattern(tickwave::Pattern::parse(pattern));
    m.setTempo(tickwave::bpm(bpm));
}

std::vector<float> renderAll(tickwave::Metronome& m, std::size_t total, std::size_t block) {
    std::vector<float> out;
    out.reserve(total);
    std::vector<float> buf(block);
    while (out.size() < total) {
        const std::size_t n = std::min(block, total - out.size());
        m.render(buf.data(), n);
        out.insert(out.end(), buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(n));
    }
    return out;
}

bool throwsInvalid(const std::string& text) {
    try {
        (void)tickwave::Pattern::parse(text);
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// ---- ClickLibrary ----

void testLengthIsTheSound() {
    // The default sound at 48 kHz: 30 ms, 1 440 frames, prepared as it is.
    tickwave::ClickLibrary lib(tickwave::detail::defaultSoundSet(48000));
    CHECK(lib.getLength(tickwave::ClickType::Accent) == 1440);
    CHECK(lib.getLength(tickwave::ClickType::Beat) == 1440);
    CHECK(lib.getLength(tickwave::ClickType::Subdivision) == 1440);
    CHECK(lib.getSampleRate() == 48000);
}

void testSamplesAreBoundedAndNonSilent() {
    tickwave::ClickLibrary lib;
    for (auto type : {tickwave::ClickType::Accent, tickwave::ClickType::Beat,
                      tickwave::ClickType::Subdivision}) {
        const float* s = lib.getSamples(type);
        float peak = 0.0f;
        for (std::size_t i = 0; i < lib.getLength(type); ++i) {
            CHECK(std::fabs(s[i]) <= 1.0f);
            peak = std::fmax(peak, std::fabs(s[i]));
        }
        CHECK(peak > 0.1f);
    }
}

void testAccentIsLouderThanSubdivision() {
    // The gains of the default set: 1.0, 0.7 and 0.45. They are applied when mixing.
    tickwave::ClickLibrary lib;
    CHECK(lib.getGain(tickwave::ClickType::Accent) == 1.0f);
    CHECK(lib.getGain(tickwave::ClickType::Beat) == 0.7f);
    CHECK(lib.getGain(tickwave::ClickType::Subdivision) == 0.45f);
    auto peak = [&](tickwave::ClickType t) {
        std::vector<float> block(lib.getLength(t), 0.0f);
        lib.mixInto(block.data(), block.size(), 0, t);
        float p = 0.0f;
        for (float x : block) {
            p = std::fmax(p, std::fabs(x));
        }
        return p;
    };
    CHECK(peak(tickwave::ClickType::Accent) > peak(tickwave::ClickType::Beat));
    CHECK(peak(tickwave::ClickType::Beat) > peak(tickwave::ClickType::Subdivision));
}

void testMixIntoPlacesClickAtOffset() {
    tickwave::ClickLibrary lib;
    std::vector<float> block(1000, 0.0f);
    lib.mixInto(block.data(), block.size(), 100, tickwave::ClickType::Beat, 1.0f);
    CHECK(block[99] == 0.0f);
    CHECK(block[101] == at(lib, tickwave::ClickType::Beat, 1));
}

void testMixIntoClipsAtBlockEnd() {
    tickwave::ClickLibrary lib;
    std::vector<float> block(50, 0.0f);
    // Click starts inside the block and runs past its end: must not overflow.
    lib.mixInto(block.data(), block.size(), 40, tickwave::ClickType::Accent, 1.0f);
    CHECK(block[49] == at(lib, tickwave::ClickType::Accent, 9));
    // Offset past the end is a no-op.
    lib.mixInto(block.data(), block.size(), 50, tickwave::ClickType::Accent, 1.0f);
}

void testMixIntoAddsAndScales() {
    tickwave::ClickLibrary lib;
    std::vector<float> block(200, 0.0f);
    lib.mixInto(block.data(), block.size(), 0, tickwave::ClickType::Subdivision, 0.5f);
    lib.mixInto(block.data(), block.size(), 0, tickwave::ClickType::Subdivision, 0.5f);
    // Two mixes of the same click at the same spot add up.
    CHECK(std::fabs(block[5] - at(lib, tickwave::ClickType::Subdivision, 5)) < 1e-6f);
}

void testGainUpTo150PercentIsNotClipped() {
    // A mixer fader at 150 % (SN-3) is a gain of 1.5: the click comes out 1.5 times
    // louder, and the library does not cap it at 1.0. The limiter is the Metronome's.
    tickwave::ClickLibrary lib;
    const auto type = tickwave::ClickType::Accent;
    const float* src = lib.getSamples(type);
    const std::size_t n = lib.getLength(type);
    std::vector<float> block(n, 0.0f);
    lib.mixInto(block.data(), n, 0, type, 1.5f);
    bool scaled = true;
    float peak = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        scaled = scaled && std::fabs(block[i] - 1.5f * src[i]) < 1e-6f;
        peak = std::max(peak, std::fabs(block[i]));
    }
    CHECK(scaled);
    CHECK(peak > 1.0f);
}

void testInvalidConfigThrows() {
    tickwave::SoundSet bad = tickwave::detail::defaultSoundSet();
    bad.sampleRate = 0;
    bool threw = false;
    try {
        tickwave::ClickLibrary lib(bad);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

// ---- Pattern ----

void testPatternParses() {
    const tickwave::Pattern p = tickwave::Pattern::parse("[a, [b,c,c], b, [b,s,c]]");
    CHECK(p.getBeats() == 4);
    CHECK(p.getSubdivisions(0) == 1);
    CHECK(p.getSubdivisions(1) == 3);
    CHECK(p.getSounds(0, 0) == tickwave::Pattern::kAccentBit);
    CHECK(p.getSounds(1, 0) == tickwave::Pattern::kBeatBit);
    CHECK(p.getSounds(1, 1) == tickwave::Pattern::kSubdivisionBit);
    CHECK(p.getSounds(3, 0) == tickwave::Pattern::kBeatBit);
    CHECK(p.getSounds(3, 1) == 0);  // silence

    const tickwave::Pattern spaced = tickwave::Pattern::parse("  [ a , [ b ] ]  ");
    CHECK(spaced.getBeats() == 2);
}

void testSimultaneousLettersInOneBeat() {
    // [abc, abc, ab, ab, ac]: a beat plays several sounds at the same moment.
    const tickwave::Pattern p = tickwave::Pattern::parse("[abc, abc, ab, ab, ac]");
    CHECK(p.getBeats() == 5);
    CHECK(p.getSounds(0, 0) == (tickwave::Pattern::kAccentBit | tickwave::Pattern::kBeatBit |
                               tickwave::Pattern::kSubdivisionBit));
    CHECK(p.getSounds(2, 0) == (tickwave::Pattern::kAccentBit | tickwave::Pattern::kBeatBit));
    CHECK(p.getSounds(4, 0) == (tickwave::Pattern::kAccentBit | tickwave::Pattern::kSubdivisionBit));
}

void testPatternRejectsBadText() {
    const char* bad[] = {
        "",
        "a, b",
        "[a b]",       // a group cannot contain spaces
        "[]",
        "[a",
        "[x]",         // unknown letter
        "[aa]",        // repeated sound in one click
        "[as]",        // silence cannot be mixed with other sounds
        "[, a]",       // empty group
        "[a,,b]",      // empty group
        "[a, [b, [c]]]",  // nested sublist
        "[a] b",
        "[a, [b,b,b,b,b,b,b,b,b,b,b,b,b,b,b,b,b]]",  // 17 clicks in one beat
        "[a, b, b, b, b, b, b, b, b, b, b, b, b, b, b, b, b]",  // 17 beats
    };
    for (const char* text : bad) {
        CHECK(throwsInvalid(text));
    }
}

void testPatternLimitsMatchDocs() {
    // 16 beats per bar and 16 clicks per beat are allowed (ME-1, ME-2).
    std::string sixteenBeats = "[";
    for (int i = 0; i < 16; ++i) {
        sixteenBeats += (i == 0 ? "b" : ", b");
    }
    sixteenBeats += "]";
    CHECK(tickwave::Pattern::parse(sixteenBeats).getBeats() == 16);

    std::string sixteenClicks = "[a, [";
    for (int i = 0; i < 16; ++i) {
        sixteenClicks += (i == 0 ? "c" : ", c");
    }
    sixteenClicks += "]]";
    CHECK(tickwave::Pattern::parse(sixteenClicks).getSubdivisions(1) == 16);

    // A silent beat is allowed.
    CHECK(tickwave::Pattern::parse("[s]").getSounds(0, 0) == 0);
}

void testDefaultPattern() {
    const tickwave::Pattern p;
    CHECK(p.getBeats() == 4);
    CHECK(p.getSounds(0, 0) == tickwave::Pattern::kAccentBit);
    CHECK(p.getSounds(1, 0) == tickwave::Pattern::kBeatBit);
}

// ---- Metronome ----

void testBeatsAtTempo() {
    // 60 bpm at 1000 Hz: one beat every 1000 frames.
    tickwave::Metronome m;
    configure(m, "[a, b]", 60);
    m.play();
    const auto out = renderAll(m, 2500, 2500);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));
    CHECK(out[1001] == at(ref, tickwave::ClickType::Beat, 1));
    CHECK(out[2001] == at(ref, tickwave::ClickType::Accent, 1));
    CHECK(out[500] == 0.0f);
}

void testNoAutomaticAccent() {
    // Nothing is accented unless the pattern says so.
    tickwave::Metronome m;
    configure(m, "[b, b, b]", 60);
    m.play();
    const auto out = renderAll(m, 2001, 2001);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[1] == at(ref, tickwave::ClickType::Beat, 1));
    CHECK(out[1001] == at(ref, tickwave::ClickType::Beat, 1));
    CHECK(out[1] != at(ref, tickwave::ClickType::Accent, 1));
}

void testSilentBeat() {
    tickwave::Metronome m;
    configure(m, "[a, s, b]", 60);
    m.play();
    const auto out = renderAll(m, 2500, 2500);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));
    CHECK(out[1001] == 0.0f);  // the 's' beat makes no sound
    CHECK(out[2001] == at(ref, tickwave::ClickType::Beat, 1));
}

void testSimultaneousSoundsAddUp() {
    // [abc, b]: the first beat plays accent, beat and subdivision at frame 0.
    tickwave::Metronome m;
    configure(m, "[abc, b]", 60);
    m.play();
    const auto out = renderAll(m, 1500, 1500);
    const tickwave::ClickLibrary ref(slowSound());

    const float expected = at(ref, tickwave::ClickType::Accent, 1) +
                           at(ref, tickwave::ClickType::Beat, 1) +
                           at(ref, tickwave::ClickType::Subdivision, 1);
    CHECK(std::fabs(out[1] - expected) < 1e-6f);
    CHECK(out[1001] == at(ref, tickwave::ClickType::Beat, 1));
}

void testSublistSplitsBeat() {
    // [a, [b,c]]: the second beat is split in two, so its subdivision is at 1500.
    tickwave::Metronome m;
    configure(m, "[a, [b,c]]", 60);
    m.play();
    const auto out = renderAll(m, 2100, 2100);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[1001] == at(ref, tickwave::ClickType::Beat, 1));
    CHECK(out[1501] == at(ref, tickwave::ClickType::Subdivision, 1));
    CHECK(out[2001] == at(ref, tickwave::ClickType::Accent, 1));
}

void testNoDriftOverLongRun() {
    // 240 bpm at 1000 Hz: a beat is 250 frames. Pattern [a, [b,c,c]] has 2 beats.
    // Beat 239 starts at 59750. Its subdivisions are at 59750 + 83 and 59750 + 166.
    tickwave::Metronome m;
    configure(m, "[a, [b,c,c]]", 240);
    m.play();
    const auto out = renderAll(m, 60000, 60000);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[59751] == at(ref, tickwave::ClickType::Beat, 1));
    CHECK(out[59834] == at(ref, tickwave::ClickType::Subdivision, 1));
    CHECK(out[59917] == at(ref, tickwave::ClickType::Subdivision, 1));
}

void testFramesForTicksIsExact() {
    const std::int64_t sr = 48000;
    const std::int64_t perBeatTicks = 720720;
    // Small values can be checked directly with 64-bit arithmetic.
    const std::int64_t mbs[] = {1000000, 137000000, 900000000};
    for (std::int64_t mb : mbs) {
        for (std::int64_t t : {std::int64_t{1}, std::int64_t{240240}, std::int64_t{480480},
                               std::int64_t{720719}, 3 * perBeatTicks + 5}) {
            const std::int64_t direct = t * (60 * sr * 1000000) / (perBeatTicks * mb);
            CHECK(tickwave::Metronome::ticksToFrames(t, mb, sr) == direct);
        }
    }
    // One million beats at 137 BPM (TESTING.md: exactness after a million bars).
    const std::int64_t beats = 1000000;
    const std::int64_t expected = beats * (60 * sr * 1000000) / 137000000;
    CHECK(tickwave::Metronome::ticksToFrames(beats * perBeatTicks, 137000000, sr) == expected);
}

void testFractionalTempo() {
    // 1.5 BPM at 1000 Hz: a beat every 40 000 frames.
    tickwave::Metronome m;
    m.setSound(slowSound());
    m.setPattern(tickwave::Pattern::parse("[a]"));
    CHECK(m.setTempo(1500000));
    m.play();
    const auto out = renderAll(m, 40002, 40002);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));
    CHECK(out[40001] == at(ref, tickwave::ClickType::Accent, 1));
}

void testTempoPercentScalesTheTempo() {
    // 120 BPM at 50 %: 60 BPM, one beat every 1000 frames at 1000 Hz.
    tickwave::Metronome m;
    configure(m, "[a]", 120);
    CHECK(m.setTempoPercent(50));
    CHECK(m.getTempo() == 120000000);            // the tempo as set does not change
    CHECK(m.getTempoAfterPercent() == 60000000);
    m.play();
    const auto out = renderAll(m, 1002, 1002);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));
    CHECK(out[501] == 0.0f);                     // no click at 500, as 120 BPM would give
    CHECK(out[1001] == at(ref, tickwave::ClickType::Accent, 1));
}

void testTempoPercentKeepsDecimals() {
    // 90 % of 137 BPM is 123.3 BPM exactly.
    tickwave::Metronome m;
    CHECK(m.setTempo(tickwave::bpm(137)));
    CHECK(m.setTempoPercent(90));
    CHECK(m.getTempoAfterPercent() == 123300000);
}

void testTempoChangeIsRecalculatedWithThePercent() {
    // With 50 % on, a new tempo plays at half: 240 BPM → 120 BPM, as the speed trainer needs.
    tickwave::Metronome m;
    configure(m, "[a]", 120);
    CHECK(m.setTempoPercent(50));
    CHECK(m.setTempo(tickwave::bpm(240)));
    CHECK(m.getTempoAfterPercent() == 120000000);
    m.play();
    const auto out = renderAll(m, 502, 502);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[501] == at(ref, tickwave::ClickType::Accent, 1));   // a beat every 500 frames
}

void testTempoPercentChangeLandsOnNextClick() {
    // As testTempoChangeLandsOnNextClick, through the percentage: 60 BPM, then 200 % at 1500.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1500, 1500);
    CHECK(m.setTempoPercent(200));
    const auto out = renderAll(m, 1000, 1000);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));    // click at 1500
    CHECK(out[501] == at(ref, tickwave::ClickType::Accent, 1));  // click at 2000
}

void testTempoPercentLimits() {
    tickwave::Metronome m;
    CHECK(m.getTempoPercent() == 100);
    CHECK(!m.setTempoPercent(9));
    CHECK(!m.setTempoPercent(201));
    CHECK(m.getTempoPercent() == 100);
    CHECK(m.setTempoPercent(10));
    CHECK(m.setTempoPercent(200));

    // It may pass the app's maximum BPM, but never what the engine can play.
    CHECK(m.setTempo(tickwave::bpm(300)));
    CHECK(m.getTempoAfterPercent() == 600000000);     // 600 BPM, above a 300 BPM maximum
    CHECK(m.setTempo(tickwave::bpm(900)));
    CHECK(m.getTempoAfterPercent() == tickwave::Metronome::kMaxTempo);
    CHECK(m.setTempoPercent(10));
    CHECK(m.setTempo(tickwave::bpm(1)));
    CHECK(m.getTempoAfterPercent() == tickwave::Metronome::kMinTempo);
}

void testTempoChangeLandsOnNextClick() {
    // [a] at 60 bpm: clicks at 0, 1000, 2000... At frame 1500 the tempo goes to 120 bpm.
    // The next click is 500 frames after the one at 1000, so it lands at 1500, not 2000.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1500, 1500);
    CHECK(m.setTempo(tickwave::bpm(120)));
    const auto out = renderAll(m, 1000, 1000);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));    // click at 1500
    CHECK(out[501] == at(ref, tickwave::ClickType::Accent, 1));  // click at 2000
}

void testTempoChangeIsNotLaterThanNow() {
    // Last click at 1000; at 400 bpm the next one would be at 1150. Changing the
    // tempo while the block starts at 1200 must play it at 1200, not in the past.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1200, 1200);
    CHECK(m.setTempo(tickwave::bpm(400)));
    const auto out = renderAll(m, 1000, 1000);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));    // click at 1200
    CHECK(out[151] == at(ref, tickwave::ClickType::Accent, 1));  // click at 1350
}

void testPatternChangeLandsOnNextClick() {
    // [a, [b,c,c]] at 60 bpm. Clicks: 0, 1000, 1333, 1666 (the beat splits in 3).
    // At frame 1400 the pattern changes to [a, [b,c]]. The next click is no longer
    // 1666: the beat is split in 2, so the next click is at 1500 (its 'c').
    tickwave::Metronome m;
    configure(m, "[a, [b,c,c]]", 60);
    m.play();
    renderAll(m, 1400, 1400);
    m.setPattern(tickwave::Pattern::parse("[a, [b,c]]"));
    const auto out = renderAll(m, 2000, 2000);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[101] == at(ref, tickwave::ClickType::Subdivision, 1));  // click at 1500
    CHECK(out[266] == 0.0f);                                              // old click at 1666: gone
    CHECK(out[601] == at(ref, tickwave::ClickType::Accent, 1));       // beat at 2000
}

void testPatternChangeRegroupsFromBarStart() {
    // 7 beats changed to [a, s, b] (3 beats). Bars are counted from beat 0, so the
    // beat at 5000 is the 3rd of its new bar (5 mod 3 = 2).
    tickwave::Metronome m;
    configure(m, "[a,b,b,b,b,b,b]", 60);
    m.play();
    renderAll(m, 5000, 5000);
    m.setPattern(tickwave::Pattern::parse("[a, s, b]"));
    const auto out = renderAll(m, 3000, 3000);
    const tickwave::ClickLibrary ref(slowSound());

    CHECK(out[1] == at(ref, tickwave::ClickType::Beat, 1));       // beat 5: 'b'
    CHECK(out[1001] == at(ref, tickwave::ClickType::Accent, 1));  // beat 6: new bar
    CHECK(out[2001] == 0.0f);                                         // beat 7: 's'
}

void testBlockSizeDoesNotChangeOutput() {
    const char* pattern = "[a, [b,c,c], [abc, b], [b,s,c]]";
    tickwave::Metronome whole;
    configure(whole, pattern, 240);
    whole.play();
    const auto a = renderAll(whole, 4000, 4000);

    tickwave::Metronome split;
    configure(split, pattern, 240);
    split.play();
    const auto b = renderAll(split, 4000, 7);

    bool same = a.size() == b.size();
    for (std::size_t i = 0; same && i < a.size(); ++i) {
        same = a[i] == b[i];
    }
    CHECK(same);
}

void testStopSilences() {
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    std::vector<float> buf(10);
    m.render(buf.data(), 10);  // the first click is sounding
    m.stop();
    m.render(buf.data(), 10);
    bool silent = true;
    for (float s : buf) silent = silent && (s == 0.0f);
    CHECK(silent);
    CHECK(!m.isRunning());
}

void testPlayResetsToFirstBeat() {
    tickwave::Metronome m;
    configure(m, "[a, s]", 60);
    m.play();
    renderAll(m, 1500, 1500);
    m.stop();
    m.play();
    const auto out = renderAll(m, 500, 500);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));
}

void testPatternSetBeforePlay() {
    tickwave::Metronome m;
    m.setSound(slowSound());
    m.setPattern(tickwave::Pattern::parse("[a, s]"));
    m.setTempo(tickwave::bpm(60));
    m.play();
    const auto out = renderAll(m, 2001, 2001);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[1] == at(ref, tickwave::ClickType::Accent, 1));
    CHECK(out[1001] == 0.0f);
    CHECK(out[2000] == 0.0f);
}

void testTempoLimitsMatchDocs() {
    tickwave::Metronome m;
    CHECK(!m.setTempo(tickwave::bpm(0)));
    CHECK(!m.setTempo(tickwave::bpm(901)));
    CHECK(m.setTempo(tickwave::bpm(900)));
    CHECK(m.getTempo() == 900000000);
    CHECK(!m.setTempo(999999));           // below 1 BPM
    CHECK(!m.setTempo(900000001));        // above 900 BPM
    CHECK(m.setTempo(1000000));
    CHECK(m.getTempo() == 1000000);
}

void testInvalidSoundThrows() {
    tickwave::Metronome m;
    tickwave::SoundSet bad = tickwave::detail::defaultSoundSet();
    bad.sampleRate = 0;
    bool threw = false;
    try {
        m.setSound(bad);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

// ---- Count-in ----

// Checks the click at a frame position that starts on a beat.
void checkClick(const std::vector<float>& out, std::size_t frame, tickwave::ClickType type) {
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[frame + 1] == at(ref, type, 1));
}

void testCountInIsOffByDefault() {
    tickwave::Metronome m;
    configure(m, "[a, b]", 60);
    m.play();
    const auto out = renderAll(m, 1500, 1500);
    checkClick(out, 0, tickwave::ClickType::Accent);
    checkClick(out, 1000, tickwave::ClickType::Beat);
}

void testCountInInBarsAccentsEachBar() {
    // 2 bars of 2 beats, then the pattern, which has no accent and a silent beat.
    tickwave::Metronome m;
    configure(m, "[b, s]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 2));
    m.play();
    const auto out = renderAll(m, 6000, 6000);
    checkClick(out, 0, tickwave::ClickType::Accent);
    checkClick(out, 1000, tickwave::ClickType::Beat);
    checkClick(out, 2000, tickwave::ClickType::Accent);
    checkClick(out, 3000, tickwave::ClickType::Beat);
    checkClick(out, 4000, tickwave::ClickType::Beat);  // bar 1: 'b'
    CHECK(out[5001] == 0.0f);                          // bar 1: 's'
}

void testCountInInBeatsHasNoAccent() {
    tickwave::Metronome m;
    configure(m, "[a, b]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 3));
    m.play();
    const auto out = renderAll(m, 4500, 4500);
    checkClick(out, 0, tickwave::ClickType::Beat);
    checkClick(out, 1000, tickwave::ClickType::Beat);
    checkClick(out, 2000, tickwave::ClickType::Beat);
    checkClick(out, 3000, tickwave::ClickType::Accent);  // bar 1
    checkClick(out, 4000, tickwave::ClickType::Beat);
}

void testCountInIgnoresThePatternClicks() {
    // Silences and subdivisions belong to the pattern, not to the count-in.
    tickwave::Metronome m;
    configure(m, "[s, [b,c]]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 1));
    m.play();
    const auto out = renderAll(m, 2000, 2000);
    checkClick(out, 0, tickwave::ClickType::Accent);
    checkClick(out, 1000, tickwave::ClickType::Beat);
    CHECK(out[501] == 0.0f);
    CHECK(out[1501] == 0.0f);
}

void testCountInSwitchKeepsItsLength() {
    tickwave::Metronome m;
    configure(m, "[a, b]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 2));
    m.setCountIn(false);
    m.play();
    auto out = renderAll(m, 500, 500);
    checkClick(out, 0, tickwave::ClickType::Accent);  // off: bar 1 at once
    m.stop();

    m.setCountIn(true);
    m.play();
    out = renderAll(m, 2500, 2500);
    checkClick(out, 0, tickwave::ClickType::Beat);  // on: the same 2 beats
    checkClick(out, 1000, tickwave::ClickType::Beat);
    checkClick(out, 2000, tickwave::ClickType::Accent);
}

void testCountInSwitchOnStartsWithOneBar() {
    tickwave::Metronome m;
    configure(m, "[b, b]", 60);
    m.setCountIn(true);
    m.play();
    const auto out = renderAll(m, 2500, 2500);
    checkClick(out, 0, tickwave::ClickType::Accent);
    checkClick(out, 1000, tickwave::ClickType::Beat);
    checkClick(out, 2000, tickwave::ClickType::Beat);  // bar 1
}

void testCountInLimitsMatchDocs() {
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 1));
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 99));

    // Out of range: false, and the 99 beats stay.
    CHECK(!m.setCountIn(tickwave::CountInUnit::Bars, 0));
    CHECK(!m.setCountIn(tickwave::CountInUnit::Bars, 100));
    m.play();
    const auto out = renderAll(m, 99500, 99500);
    checkClick(out, 98000, tickwave::ClickType::Beat);
    checkClick(out, 99000, tickwave::ClickType::Accent);  // bar 1
}

void testCountInAppliesAtNextPlay() {
    tickwave::Metronome m;
    configure(m, "[a, b]", 60);
    m.play();
    renderAll(m, 500, 500);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 2));
    auto out = renderAll(m, 1000, 1000);
    checkClick(out, 500, tickwave::ClickType::Beat);  // beat 2 of the pattern, as before

    m.stop();
    m.play();
    out = renderAll(m, 2500, 2500);
    checkClick(out, 0, tickwave::ClickType::Beat);
    checkClick(out, 2000, tickwave::ClickType::Accent);  // bar 1
}

void testCountInRunsOnEveryPlay() {
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 1));
    for (int i = 0; i < 2; ++i) {
        m.play();
        const auto out = renderAll(m, 1500, 1500);
        checkClick(out, 0, tickwave::ClickType::Beat);
        checkClick(out, 1000, tickwave::ClickType::Accent);
        m.stop();
    }
}

void testPatternChangeDuringCountInStartsAtBarOne() {
    // The count-in keeps the bars of 2 beats it started with.
    tickwave::Metronome m;
    configure(m, "[b, b]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 2));
    m.play();
    renderAll(m, 500, 500);
    m.setPattern(tickwave::Pattern::parse("[a, s, s]"));
    const auto out = renderAll(m, 5000, 5000);
    checkClick(out, 500, tickwave::ClickType::Beat);     // beat 2
    checkClick(out, 1500, tickwave::ClickType::Accent);  // beat 3: 2nd bar of 2 beats
    checkClick(out, 2500, tickwave::ClickType::Beat);    // beat 4
    checkClick(out, 3500, tickwave::ClickType::Accent);  // bar 1, new pattern
    CHECK(out[4501] == 0.0f);                            // 's'
}

void testTempoChangeDuringCountIn() {
    // 60 to 120 BPM after 500 frames: the next click is due now, then every 500.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 2));
    m.play();
    renderAll(m, 500, 500);
    m.setTempo(tickwave::bpm(120));
    const auto out = renderAll(m, 600, 600);
    checkClick(out, 0, tickwave::ClickType::Beat);
    checkClick(out, 500, tickwave::ClickType::Accent);  // bar 1
}

void testCountInBlockSizeDoesNotChangeOutput() {
    auto run = [](std::size_t block) {
        tickwave::Metronome m;
        configure(m, "[a, b]", 60);
        m.setCountIn(tickwave::CountInUnit::Bars, 2);
        m.play();
        return renderAll(m, 6000, block);
    };
    const auto whole = run(6000);
    CHECK(whole == run(64));
    CHECK(whole == run(1));
}

// ---- Pause ----

void testPauseFreezesThePosition() {
    // [a] at 60 bpm: clicks at 0, 1000, 2000. Paused at 1500, the output is silent for
    // as long as the pause lasts; resumed, the click at 2000 comes 500 frames later.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1500, 1500);
    m.pause();
    CHECK(m.isRunning());
    CHECK(m.isPaused());
    auto out = renderAll(m, 3000, 64);
    bool silent = true;
    for (float s : out) silent = silent && (s == 0.0f);
    CHECK(silent);

    m.resume();
    CHECK(!m.isPaused());
    out = renderAll(m, 1000, 1000);
    CHECK(out[1] == 0.0f);                              // nothing is replayed or hurried
    checkClick(out, 500, tickwave::ClickType::Accent);  // the click at 2000
}

void testPauseLetsTheSoundingClickFinish() {
    // The click at 1000 has played 10 of its 30 frames when the pause comes. It finishes
    // during the pause, across blocks of 7 frames, and nothing new sounds.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1010, 1010);
    m.pause();
    auto out = renderAll(m, 100, 7);
    const tickwave::ClickLibrary ref(slowSound());
    CHECK(out[0] == at(ref, tickwave::ClickType::Accent, 10));
    CHECK(out[19] == at(ref, tickwave::ClickType::Accent, 29));
    CHECK(out[20] == 0.0f);
    CHECK(out[99] == 0.0f);

    m.resume();
    out = renderAll(m, 1000, 1000);  // the position is still 1010: the next click is at 2000
    CHECK(out[0] == 0.0f);
    checkClick(out, 990, tickwave::ClickType::Accent);
}

void testPauseOnABeatPlaysItOnce() {
    // Paused exactly where the click at 1000 is due: it does not sound during the pause,
    // and sounds once, first thing, on resume (REQUIREMENTS EN-7).
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1000, 1000);
    m.pause();
    auto out = renderAll(m, 500, 500);
    CHECK(out[1] == 0.0f);

    m.resume();
    out = renderAll(m, 1500, 1500);
    checkClick(out, 0, tickwave::ClickType::Accent);     // the click at 1000, once
    CHECK(out[501] == 0.0f);
    checkClick(out, 1000, tickwave::ClickType::Accent);  // then 2000, at the same pace
}

void testTempoChangeWhilePausedAppliesOnResume() {
    // As testTempoChangeLandsOnNextClick, with the change made during a pause at 1500: the
    // next click is 500 frames after the one at 1000, so it is due at once on resume.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.play();
    renderAll(m, 1500, 1500);
    m.pause();
    CHECK(m.setTempo(tickwave::bpm(120)));
    renderAll(m, 800, 800);
    m.resume();
    const auto out = renderAll(m, 1000, 1000);
    checkClick(out, 0, tickwave::ClickType::Accent);    // click at 1500
    checkClick(out, 500, tickwave::ClickType::Accent);  // click at 2000
}

void testPauseDuringCountInContinuesIt() {
    // Two count-in beats at 60 bpm, paused after 500 frames: on resume the second beat
    // comes 500 frames later and bar 1 after it, as if nothing had happened.
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 2));
    m.play();
    renderAll(m, 500, 500);
    m.pause();
    renderAll(m, 1000, 1000);
    m.resume();
    const auto out = renderAll(m, 2000, 2000);
    checkClick(out, 500, tickwave::ClickType::Beat);     // count-in beat 2, at 1000
    checkClick(out, 1500, tickwave::ClickType::Accent);  // bar 1, at 2000
}

void testPlayWhilePausedStartsOver() {
    tickwave::Metronome m;
    configure(m, "[a, s]", 60);
    m.play();
    renderAll(m, 1500, 1500);
    m.pause();
    m.play();
    CHECK(!m.isPaused());
    const auto out = renderAll(m, 1500, 1500);
    checkClick(out, 0, tickwave::ClickType::Accent);  // bar 1 again
    CHECK(out[1001] == 0.0f);                         // its 's'
}

void testPauseAndResumeOnlyWhileRunning() {
    tickwave::Metronome m;
    configure(m, "[a]", 60);
    m.pause();  // stopped: nothing to pause
    CHECK(!m.isPaused());
    m.resume();  // stopped: does not play
    CHECK(!m.isRunning());
    auto out = renderAll(m, 100, 100);
    CHECK(out[1] == 0.0f);

    m.play();
    m.pause();
    m.stop();  // ends the pause too
    CHECK(!m.isRunning());
    CHECK(!m.isPaused());
    out = renderAll(m, 100, 100);
    CHECK(out[1] == 0.0f);
}

}  // namespace

int main() {
    testLengthIsTheSound();
    testSamplesAreBoundedAndNonSilent();
    testAccentIsLouderThanSubdivision();
    testMixIntoPlacesClickAtOffset();
    testMixIntoClipsAtBlockEnd();
    testMixIntoAddsAndScales();
    testGainUpTo150PercentIsNotClipped();
    testInvalidConfigThrows();

    testPatternParses();
    testSimultaneousLettersInOneBeat();
    testPatternRejectsBadText();
    testPatternLimitsMatchDocs();
    testDefaultPattern();

    testBeatsAtTempo();
    testNoAutomaticAccent();
    testSilentBeat();
    testSimultaneousSoundsAddUp();
    testSublistSplitsBeat();
    testNoDriftOverLongRun();
    testFramesForTicksIsExact();
    testFractionalTempo();
    testTempoPercentScalesTheTempo();
    testTempoPercentKeepsDecimals();
    testTempoChangeIsRecalculatedWithThePercent();
    testTempoPercentChangeLandsOnNextClick();
    testTempoPercentLimits();
    testTempoChangeLandsOnNextClick();
    testTempoChangeIsNotLaterThanNow();
    testPatternChangeLandsOnNextClick();
    testPatternChangeRegroupsFromBarStart();
    testBlockSizeDoesNotChangeOutput();
    testStopSilences();
    testPlayResetsToFirstBeat();
    testPatternSetBeforePlay();
    testTempoLimitsMatchDocs();
    testInvalidSoundThrows();

    testCountInIsOffByDefault();
    testCountInInBarsAccentsEachBar();
    testCountInInBeatsHasNoAccent();
    testCountInIgnoresThePatternClicks();
    testCountInSwitchKeepsItsLength();
    testCountInSwitchOnStartsWithOneBar();
    testCountInLimitsMatchDocs();
    testCountInAppliesAtNextPlay();
    testCountInRunsOnEveryPlay();
    testPatternChangeDuringCountInStartsAtBarOne();
    testTempoChangeDuringCountIn();
    testCountInBlockSizeDoesNotChangeOutput();

    testPauseFreezesThePosition();
    testPauseLetsTheSoundingClickFinish();
    testPauseOnABeatPlaysItOnce();
    testTempoChangeWhilePausedAppliesOnResume();
    testPauseDuringCountInContinuesIt();
    testPlayWhilePausedStartsOver();
    testPauseAndResumeOnlyWhileRunning();

    if (failures == 0) {
        std::printf("All tickwave tests passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
