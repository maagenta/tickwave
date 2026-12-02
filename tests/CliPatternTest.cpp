// The CLI's pattern tools and tap tempo: the notation written back, the usual bar, the polyrhythm
// generator (DOMAIN §5.3) and the taps (TP-6). Pure logic: no engine, no output, no clock.

#include "PatternTools.hpp"
#include "TapTempo.hpp"
#include "TestSupport.hpp"

#include <stdexcept>
#include <string>

namespace {

using cli::TapTempo;
using tickwave::Pattern;

template <class Fn>
bool throws(Fn&& fn) {
    try {
        fn();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

void testTheNotationIsWrittenInOneForm() {
    CHECK(cli::toNotation(Pattern::parse("[a, b, b, b]")) == "[a, b, b, b]");
    CHECK(cli::toNotation(Pattern::parse("[A,B ,b,  b,]")) == "[a, b, b, b]");
    CHECK(cli::toNotation(Pattern::parse("[ba, [c,b,s], cba, s]")) == "[ab, [c,b,s], abc, s]");
    CHECK(cli::toNotation(Pattern::parse("[[a], [b, c]]")) == "[a, [b,c]]");
    // Written and read again, it is the same pattern.
    for (const char* text : {"[a]", "[abc, abc, ab, ab, ac]", "[a, [b,c,c], b, [b,s,c]]"}) {
        const Pattern p = Pattern::parse(text);
        CHECK(test::samePattern(p, Pattern::parse(cli::toNotation(p))));
    }
}

void testTheUsualBar() {
    CHECK(cli::toNotation(cli::barPattern(4, 1)) == "[a, b, b, b]");
    CHECK(cli::toNotation(cli::barPattern(3, 2)) == "[[a,c], [b,c], [b,c]]");
    CHECK(cli::toNotation(cli::barPattern(1, 1)) == "[a]");
    CHECK(cli::barPattern(16, 16).getBeats() == 16);
    CHECK(cli::barPattern(16, 16).getSubdivisions(15) == 16);
    CHECK(throws([] { cli::barPattern(0, 1); }));
    CHECK(throws([] { cli::barPattern(17, 1); }));
    CHECK(throws([] { cli::barPattern(4, 17); }));

    CHECK(cli::clicksPerBeatOf(Pattern::parse("[a, b, b]")) == 1);
    CHECK(cli::clicksPerBeatOf(Pattern::parse("[[a,c], [b,c]]")) == 2);
    CHECK(cli::clicksPerBeatOf(Pattern::parse("[a, [b,c]]")) == 0);  // they differ
}

void testAPolyrhythmIsOneRowPerVoice() {
    // 3 beats against 2 clicks: 6 cells, the pulse on every 2nd, B on every 3rd. A is the accent,
    // B the beat, and where they coincide the cell holds both.
    CHECK(cli::toNotation(cli::polyrhythm({3, 2, std::nullopt})) == "[[ab,s], [a,b], [a,s]]");
    // 2 beats against 3 clicks: three cells in a beat, A on every 3rd cell and B on every 2nd.
    CHECK(cli::toNotation(cli::polyrhythm({2, 3, std::nullopt})) == "[[ab,s,b], [a,b,s]]");
    // A third voice, on the subdivision: 4 beats, 3 and 5 clicks per bar, 15 clicks per beat.
    const Pattern p = cli::polyrhythm({4, 3, 5});
    CHECK(p.getBeats() == 4);
    CHECK(cli::clicksPerBeatOf(p) == 15);
    int accents = 0, beats = 0, subs = 0;
    for (int b = 0; b < p.getBeats(); ++b) {
        for (int c = 0; c < p.getSubdivisions(b); ++c) {
            const auto bits = p.getSounds(b, c);
            accents += (bits & Pattern::kAccentBit) != 0;
            beats += (bits & Pattern::kBeatBit) != 0;
            subs += (bits & Pattern::kSubdivisionBit) != 0;
        }
    }
    CHECK(accents == 4 && beats == 3 && subs == 5);
    CHECK((p.getSounds(0, 0) & 7) == 7);  // all three start the bar together
}

void testAPolyrhythmThatDoesNotFitIsRefused() {
    // 7 and 8 over 9 would need 56 clicks per beat; 5 and 7 over 1, 35.
    CHECK(throws([] { cli::polyrhythm({9, 7, 8}); }));
    CHECK(throws([] { cli::polyrhythm({1, 5, 7}); }));
    CHECK(throws([] { cli::polyrhythm({0, 3, std::nullopt}); }));
    CHECK(throws([] { cli::polyrhythm({4, 17, std::nullopt}); }));
    CHECK(cli::polyrhythm({1, 16, std::nullopt}).getSubdivisions(0) == 16);
}

void testThePolyrhythmIsWritten() {
    const auto two = cli::parsePolyrhythm("3:2");
    CHECK(two.beats == 3 && two.voiceB == 2 && !two.voiceC);
    const auto three = cli::parsePolyrhythm("4:3:5");
    CHECK(three.beats == 4 && three.voiceB == 3 && three.voiceC && *three.voiceC == 5);
    for (const char* bad : {"", "3", "3:", ":2", "3:x", "1:2:3:4", "3,2", "3:2.5"}) {
        CHECK(throws([&] { cli::parsePolyrhythm(bad); }));
    }
}

// ---- Tap tempo ----

int tapAll(TapTempo& tap, std::initializer_list<std::int64_t> times) {
    int last = 0;
    for (const auto t : times) {
        if (const auto bpm = tap.tap(t)) last = *bpm;
    }
    return last;
}

void testOneTapMakesNoTempoAndTheSecondGivesIt() {
    TapTempo tap;
    CHECK(!tap.tap(1000).has_value());
    const auto bpm = tap.tap(1500);
    CHECK(bpm && *bpm == 120);
}

void testTheTempoIsTheAverageOfTheLastFiveTaps() {
    TapTempo tap;
    // 500, 500, 500, 500 ms: 120 BPM; then four of 400: only the last four intervals count.
    CHECK(tapAll(tap, {0, 500, 1000, 1500, 2000}) == 120);
    CHECK(tapAll(tap, {2400, 2800, 3200}) != 120);
    TapTempo slow;
    CHECK(tapAll(slow, {0, 600, 1200, 1800}) == 100);
}

void testATapAfterTwoSecondsStartsOver() {
    TapTempo tap;
    CHECK(tapAll(tap, {0, 500, 1000}) == 120);
    CHECK(!tap.tap(4000).has_value());   // more than 2 s: the count starts over, the tempo stays
    const auto bpm = tap.tap(4400);      // 400 ms: 150
    CHECK(bpm && *bpm == 150);
}

void testATapOutOfTimeIsSetAside() {
    TapTempo tap;
    CHECK(tapAll(tap, {0, 500, 1000, 1500}) == 120);
    CHECK(!tap.tap(2200).has_value());  // 700 ms: 40 % away, set aside, changes nothing
    // The next tap is 500 ms after the one set aside: the count goes on as it was.
    const auto bpm = tap.tap(2700);
    CHECK(bpm && *bpm == 120);
}

void testTwoTapsOutOfTimeInTheSamePlaceMeanTheTempoChanged() {
    TapTempo tap;
    CHECK(tapAll(tap, {0, 500, 1000, 1500}) == 120);
    CHECK(!tap.tap(2300).has_value());   // 800: set aside
    const auto bpm = tap.tap(3100);      // 800 again: within 25 % of the one set aside: it changed on purpose
    CHECK(bpm && *bpm == 75);
}

void testTheTempoStaysInsideTheRange() {
    TapTempo fast;
    CHECK(fast.tap(0).has_value() == false);
    const auto bpm = fast.tap(10);  // 10 ms: 6000 BPM
    CHECK(bpm && *bpm == 900);
    TapTempo reset;
    reset.tap(0);
    reset.reset();
    CHECK(!reset.tap(100).has_value());  // a reset forgets the tap before
}

}  // namespace

int main() {
    testTheNotationIsWrittenInOneForm();
    testTheUsualBar();
    testAPolyrhythmIsOneRowPerVoice();
    testAPolyrhythmThatDoesNotFitIsRefused();
    testThePolyrhythmIsWritten();
    testOneTapMakesNoTempoAndTheSecondGivesIt();
    testTheTempoIsTheAverageOfTheLastFiveTaps();
    testATapAfterTwoSecondsStartsOver();
    testATapOutOfTimeIsSetAside();
    testTwoTapsOutOfTimeInTheSamePlaceMeanTheTempoChanged();
    testTheTempoStaysInsideTheRange();
    return test::finish("cli_pattern");
}
