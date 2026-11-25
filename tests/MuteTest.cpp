// Mute bars/beats (ENGINE §9, ADR-0025, TESTING §2.4). The silences are checked against the die
// of the ADR, written again in TestSupport.hpp.

#include "TestSupport.hpp"

#include <cstdint>
#include <vector>

namespace {

using tickwave::ClickType;
using tickwave::Mark;
using tickwave::MuteSpec;
using tickwave::State;

// Random bars at `percent`, with the seed given, and nothing else.
MuteSpec randomBars(int percent, std::uint64_t seed, int increaseOverSeconds = 0) {
    return MuteSpec{.enabled = true,
                    .randomBars = {.enabled = true,
                                   .percent = percent,
                                   .increaseOverSeconds = increaseOverSeconds},
                    .seed = seed};
}

MuteSpec regular(int play, int mute) {
    return MuteSpec{.enabled = true,
                    .regularBars = {.enabled = true, .playBars = play, .muteBars = mute}};
}

// Increase over: the chance at `played` frames of a rise that started at `riseStart`, at 1000 Hz.
std::int64_t rising(int percent, int seconds, std::int64_t played, std::int64_t riseStart) {
    const std::int64_t span = std::int64_t{seconds} * 1000;
    const std::int64_t elapsed = std::min(std::max<std::int64_t>(played - riseStart, 0), span);
    return std::int64_t{percent} * 100 * elapsed / span;
}

// ---- Random bars and Random beats ----

void testRandomBarsFollowTheDie() {
    // [a] at 600 BPM: a bar every 100 frames. Bar b is silent when the bars die for b is below
    // 30 % (3000).
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(m.setMute(randomBars(30, 42)));
    m.play();
    CHECK(m.getMuteSeed() == std::uint64_t{42});
    const auto out = test::renderAll(m, 2000 * 100, 4096);
    bool exact = true;
    int silent = 0;
    for (int b = 0; b < 2000; ++b) {
        const bool expected = test::roll(42, test::kBarsDie, 1, b) < 3000;
        exact = exact && test::soundsAt(out, 100 * b) == !expected;
        silent += expected ? 1 : 0;
    }
    CHECK(exact);
    CHECK(silent > 2000 * 26 / 100);  // the share tends to the percentage
    CHECK(silent < 2000 * 34 / 100);
}

void testRandomBeatsTakeTheirSubdivisions() {
    // [[a,c],[b,c],[b,c],[b,c]] at 300 BPM: a beat every 200 frames, its subdivision 100 later.
    // Beats are numbered one after another across bars, and a silent beat silences its
    // subdivision too.
    tickwave::Metronome m;
    test::configure(m, "[[a,c],[b,c],[b,c],[b,c]]", 300);
    CHECK(m.setMute(MuteSpec{.enabled = true, .randomBeats = {.enabled = true, .percent = 40}, .seed = 7}));
    m.play();
    const auto out = test::renderAll(m, 2000 * 200, 4096);
    bool exact = true;
    int silent = 0;
    for (int n = 0; n < 2000; ++n) {
        const bool expected = test::roll(7, test::kBeatsDie, 1, n) < 4000;
        exact = exact && test::soundsAt(out, 200 * n) == !expected;
        exact = exact && test::soundsAt(out, 200 * n + 100) == !expected;
        silent += expected ? 1 : 0;
    }
    CHECK(exact);
    CHECK(silent > 2000 * 36 / 100);
    CHECK(silent < 2000 * 44 / 100);
}

void testModesDoNotChangeEachOther() {
    // [a, b, b, b] at 600 BPM, seed 3. Random bars alone, Random beats alone and both: each beat
    // is silent where its own die says, and both together silence the union. Switching Random
    // beats on changes no bar that Random bars silences, and the other way round.
    auto run = [](bool bars, bool beats) {
        tickwave::Metronome m;
        test::configure(m, "[a, b, b, b]", 600);
        CHECK(m.setMute(MuteSpec{.enabled = true,
                                 .randomBars = {.enabled = bars, .percent = 40},
                                 .randomBeats = {.enabled = beats, .percent = 30},
                                 .seed = 3}));
        m.play();
        return test::renderAll(m, 4000 * 100, 4096);
    };
    const auto barsOnly = run(true, false);
    const auto beatsOnly = run(false, true);
    const auto both = run(true, true);
    bool exact = true;
    for (int n = 0; n < 4000; ++n) {
        const bool bar = test::roll(3, test::kBarsDie, 1, n / 4) < 4000;
        const bool beat = test::roll(3, test::kBeatsDie, 1, n) < 3000;
        exact = exact && test::soundsAt(barsOnly, 100 * n) == !bar;
        exact = exact && test::soundsAt(beatsOnly, 100 * n) == !beat;
        exact = exact && test::soundsAt(both, 100 * n) == !(bar || beat);
    }
    CHECK(exact);
}

void testSameSeedSameSilences() {
    auto run = [](std::uint64_t seed) {
        tickwave::Metronome m;
        test::configure(m, "[a, b, b, b]", 600);
        CHECK(m.setMute(MuteSpec{.enabled = true,
                                 .randomBars = {.enabled = true, .percent = 50},
                                 .randomBeats = {.enabled = true, .percent = 20},
                                 .seed = seed}));
        m.play();
        return test::renderAll(m, 100000, 333);
    };
    CHECK(run(99) == run(99));
    CHECK(run(99) != run(100));
}

void testIncreaseOverRises() {
    // 50 % reached over 30 s: at bar b, 100 b frames played, the chance is 50 % × 100 b / 30 000,
    // and 50 % from the 30th second on. Bar 1 is never silent: it rolls against 0 %.
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(m.setMute(randomBars(50, 5, 30)));
    m.play();
    const auto out = test::renderAll(m, 1000 * 100, 4096);
    bool exact = true;
    for (int b = 0; b < 1000; ++b) {
        const bool expected = test::roll(5, test::kBarsDie, 1, b) < rising(50, 30, 100 * b, 0);
        exact = exact && test::soundsAt(out, 100 * b) == !expected;
    }
    CHECK(exact);
    CHECK(test::soundsAt(out, 0));
}

void testIncreaseOverStartsAgainWhenSwitchedOnOrItsTimeChanges() {
    // [a] at 600 BPM, a bar every 100 frames.
    //   at 50 050, in bar 500: switched on, 50 % over 30 s: the rise starts at bar 501;
    //   at 60 050, in bar 600: 30 %, the same time: the rise goes on, towards 30 %;
    //   at 70 050, in bar 700: over 60 s instead: the rise starts again at bar 701.
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    MuteSpec spec = randomBars(50, 5, 30);
    spec.enabled = false;
    CHECK(m.setMute(spec));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 50050, 512);
    spec.enabled = true;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 60050, 512);
    spec.randomBars.percent = 30;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 70050, 512);
    spec.randomBars.increaseOverSeconds = 60;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 150000, 512);

    bool exact = true;
    for (int b = 0; b < 1500; ++b) {
        std::int64_t chance = 0;
        if (b > 700) {
            chance = rising(30, 60, 100 * b, 70100);
        } else if (b > 600) {
            chance = rising(30, 30, 100 * b, 50100);
        } else if (b > 500) {
            chance = rising(50, 30, 100 * b, 50100);
        }
        const bool expected = b > 500 && test::roll(5, test::kBarsDie, 1, b) < chance;
        exact = exact && test::soundsAt(out, 100 * b) == !expected;
    }
    CHECK(exact);
}

// ---- Regular bars ----

void testRegularBarsCycle() {
    // 3 + 1 on [a, [b,c], b, b] at 600 BPM: bars of 400 frames. Bars 1 to 3 play, bar 4 is
    // silent, subdivision and all, and so on.
    tickwave::Metronome m;
    test::configure(m, "[a, [b,c], b, b]", 600);
    CHECK(m.setMute(regular(3, 1)));
    m.play();
    const auto out = test::renderAll(m, 12 * 400, 400);
    for (int b = 0; b < 12; ++b) {
        const bool silent = b % 4 == 3;
        for (int beat = 0; beat < 4; ++beat) {
            CHECK(test::soundsAt(out, 400 * b + 100 * beat) == !silent);
        }
        CHECK(test::soundsAt(out, 400 * b + 150) == !silent);  // the subdivision
    }
}

void testRegularBarsStartAgainWhenNOrMChanges() {
    // The ADR's example, bars of one beat: 3 + 1 from bar 1, then 2 + 2 asked for in the middle
    // of bar 10. It starts at bar 11 with its 2 bars that play, instead of being silent at once.
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(m.setMute(regular(3, 1)));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 950, 64);
    CHECK(m.setMute(regular(2, 2)));
    test::renderTo(m, out, 2000, 64);
    const bool expected[20] = {true, true, true, false, true, true, true, false, true, true,
                               true, true, false, false, true, true, false, false, true, true};
    for (int b = 0; b < 20; ++b) {
        CHECK(test::soundsAt(out, 100 * b) == expected[b]);
    }
}

void testRhythmChangeDoesNotRestartRegularBars() {
    // 3 + 1 on [a, b, b, b] at 600 BPM. At 2150, in bar 6 (beats 20 to 23), the rhythm goes to
    // [a, b, b]: its bars count from beat 20, so bar 8, the silent one, is beats 26 to 28.
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 600);
    CHECK(m.setMute(regular(3, 1)));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 2150, 50);
    m.setPattern(tickwave::Pattern::parse("[a, b, b]"));
    test::renderTo(m, out, 3500, 50);
    CHECK(test::soundsAt(out, 2200));  // bar 6
    CHECK(test::soundsAt(out, 2300));  // bar 7
    CHECK(test::soundsAt(out, 2500));
    CHECK(!test::soundsAt(out, 2600));  // bar 8
    CHECK(!test::soundsAt(out, 2700));
    CHECK(!test::soundsAt(out, 2800));
    CHECK(test::soundsAt(out, 2900));  // bar 9
}

// ---- When a change applies ----

void testSwitchingOffSoundsAtTheNextClickAndOnAtTheNextBar() {
    // 1 + 1 on [a, b, b, b] at 600 BPM: bar 2 (400 to 800) is silent. Switched off at 450, the
    // click at 500 sounds. Switched on again at 850, in bar 3, it waits for bar 4, which starts a
    // new cycle with its bar that plays: bar 5 is the silent one.
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 600);
    MuteSpec spec = regular(1, 1);
    CHECK(m.setMute(spec));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 450, 50);
    spec.enabled = false;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 850, 50);
    spec.enabled = true;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 2400, 50);

    CHECK(!test::soundsAt(out, 400));
    CHECK(test::soundsAt(out, 500));
    CHECK(test::soundsAt(out, 600));
    CHECK(test::soundsAt(out, 900));
    CHECK(test::soundsAt(out, 1100));
    CHECK(test::soundsAt(out, 1200));  // bar 4 plays
    CHECK(!test::soundsAt(out, 1600));  // bar 5 is silent
    CHECK(!test::soundsAt(out, 1900));
    CHECK(test::soundsAt(out, 2000));

    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 5);
    CHECK(marks[1].frame == 400 && marks[1].muted);
    CHECK(marks[2].frame == 500 && !marks[2].muted);
    CHECK(marks[3].frame == 1600 && marks[3].muted);
    CHECK(marks[4].frame == 2000 && !marks[4].muted);
}

void testUntickingTheModeThatSilences() {
    // 1 + 1 and Random bars on [a, b, b, b] at 600 BPM. In the silent bar 2, unticking Random
    // bars leaves it silent, as Regular bars still silences it; unticking Regular bars then
    // sounds the next click.
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 600);
    MuteSpec spec = regular(1, 1);
    spec.randomBars = {.enabled = true, .percent = 5};
    spec.seed = 1;
    CHECK(m.setMute(spec));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 450, 50);
    spec.randomBars.enabled = false;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 550, 50);
    spec.regularBars.enabled = false;
    CHECK(m.setMute(spec));
    test::renderTo(m, out, 800, 50);
    CHECK(!test::soundsAt(out, 500));
    CHECK(test::soundsAt(out, 600));
    CHECK(test::soundsAt(out, 700));
}

// ---- The seed ----

void testSeeds() {
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(!m.getMuteSeed());  // nothing before the first play()

    // With none given, each run draws its own, and it is kept after stop().
    m.play();
    const auto first = m.getMuteSeed();
    CHECK(first.has_value());
    m.stop();
    CHECK(m.getMuteSeed() == first);
    m.play();
    const auto second = m.getMuteSeed();
    CHECK(second.has_value() && second != first);

    // A change with no seed while playing draws nothing again.
    MuteSpec spec{.enabled = true, .randomBars = {.enabled = true, .percent = 50}};
    CHECK(m.setMute(spec));
    test::renderAll(m, 64, 64);
    CHECK(m.getMuteSeed() == second);

    // A seed given is used, and at every play() after it, until a setMute() with none.
    spec.seed = 5;
    CHECK(m.setMute(spec));
    test::renderAll(m, 64, 64);
    CHECK(m.getMuteSeed() == std::uint64_t{5});
    m.stop();
    m.play();
    CHECK(m.getMuteSeed() == std::uint64_t{5});
    spec.seed.reset();
    CHECK(m.setMute(spec));
    test::renderAll(m, 64, 64);
    CHECK(m.getMuteSeed() == std::uint64_t{5});  // playing: the run keeps its seed
    m.stop();
    m.play();
    CHECK(m.getMuteSeed().has_value() && m.getMuteSeed() != std::uint64_t{5});
}

void testSeedGivenWhilePlayingAppliesFromTheNextBar() {
    // Seed 1 until bar 501, seed 2 from there: given at 50 050, in the middle of bar 501.
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(m.setMute(randomBars(50, 1)));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 50050, 512);
    CHECK(m.setMute(randomBars(50, 2)));
    test::renderTo(m, out, 100000, 512);
    bool exact = true;
    for (int b = 0; b < 1000; ++b) {
        const bool expected = test::roll(b <= 500 ? 1 : 2, test::kBarsDie, 1, b) < 5000;
        exact = exact && test::soundsAt(out, 100 * b) == !expected;
    }
    CHECK(exact);
}

// ---- Validation ----

void testSetMuteRejectsOutOfRange() {
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 600);
    const MuteSpec good = regular(1, 1);
    CHECK(m.setMute(good));

    auto rejects = [&](void (*spoil)(MuteSpec&)) {
        MuteSpec bad = good;
        spoil(bad);
        return !m.setMute(bad);
    };
    CHECK(rejects([](MuteSpec& s) { s.regularBars.playBars = 0; }));
    CHECK(rejects([](MuteSpec& s) { s.regularBars.playBars = 100; }));
    CHECK(rejects([](MuteSpec& s) { s.regularBars.muteBars = 0; }));
    CHECK(rejects([](MuteSpec& s) { s.regularBars.muteBars = 100; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBars.percent = 0; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBars.percent = 4; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBars.percent = 96; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBars.percent = 23; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBeats.percent = 100; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBars.increaseOverSeconds = 45; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBars.increaseOverSeconds = -30; }));
    CHECK(rejects([](MuteSpec& s) { s.randomBeats.increaseOverSeconds = 600; }));
    // Even switched off, a value out of range is refused.
    CHECK(rejects([](MuteSpec& s) {
        s.enabled = false;
        s.randomBeats.percent = 3;
    }));

    // The limits themselves are accepted.
    tickwave::Metronome limits;
    CHECK(limits.setMute(MuteSpec{.regularBars = {.playBars = 99, .muteBars = 99},
                                  .randomBars = {.percent = 5, .increaseOverSeconds = 300},
                                  .randomBeats = {.percent = 95, .increaseOverSeconds = 120}}));

    // Nothing changed: the run plays 1 + 1.
    m.play();
    const auto out = test::renderAll(m, 800, 100);
    CHECK(test::soundsAt(out, 0));
    CHECK(!test::soundsAt(out, 200));
    CHECK(!test::soundsAt(out, 300));
    CHECK(test::soundsAt(out, 400));
}

// ---- What it leaves alone ----

void testCountInIsNeverMuted() {
    // 1 + 1 on [a, b] at 600 BPM, after 2 bars of count-in: the count-in sounds, bar 1 plays and
    // bar 2 is silent.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 600);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 2));
    CHECK(m.setMute(regular(1, 1)));
    m.play();
    const auto out = test::renderAll(m, 1000, 100);
    CHECK(test::clickAt(out, 0, ClickType::Accent));
    CHECK(test::clickAt(out, 100, ClickType::Beat));
    CHECK(test::clickAt(out, 200, ClickType::Accent));
    CHECK(test::clickAt(out, 300, ClickType::Beat));
    CHECK(test::soundsAt(out, 400));
    CHECK(!test::soundsAt(out, 600));
    CHECK(!test::soundsAt(out, 700));
    CHECK(test::soundsAt(out, 800));
}

void testMutedMarksAndTheTimer() {
    // 1 + 1 on [a, b] at 600 BPM with a 4-bar timer: a mark where the silence starts and one
    // where it stops, and the timer ends at bar 5 as if nothing were silent.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 600);
    CHECK(m.setMute(regular(1, 1)));
    CHECK(m.setTimer({.enabled = true, .bars = 4}));
    m.play();
    const auto out = test::renderAll(m, 1200, 64);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 5);
    CHECK(marks[0].frame == 0 && !marks[0].muted);
    CHECK(marks[1].frame == 200 && marks[1].muted);
    CHECK(marks[2].frame == 400 && !marks[2].muted);
    CHECK(marks[3].frame == 600 && marks[3].muted);
    CHECK(marks[4].frame == 800 && marks[4].state == State::Ended && marks[4].bar == 4);
    CHECK(marks[4].playedFrames == 800);
    CHECK(test::soundsAt(out, 100));
    CHECK(!test::soundsAt(out, 300));
    CHECK(!m.isRunning());
}

void testSilentFirstBarIsInTheStartMark() {
    // With no count-in, bar 1 starts at play(): the start mark says whether it is silent, and no
    // second mark is written at frame 0.
    std::uint64_t seed = 1;
    while (test::roll(seed, test::kBarsDie, 1, 0) >= 9500) {
        ++seed;
    }
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(m.setMute(randomBars(95, seed)));
    m.play();
    auto marks = test::marksOf(m);
    CHECK(marks.size() == 1 && marks[0].muted);
    const auto out = test::renderAll(m, 50, 50);
    CHECK(!test::soundsAt(out, 0));
    marks = test::marksOf(m);
    CHECK(marks.size() == 1);
}

}  // namespace

int main() {
    testRandomBarsFollowTheDie();
    testRandomBeatsTakeTheirSubdivisions();
    testModesDoNotChangeEachOther();
    testSameSeedSameSilences();
    testIncreaseOverRises();
    testIncreaseOverStartsAgainWhenSwitchedOnOrItsTimeChanges();

    testRegularBarsCycle();
    testRegularBarsStartAgainWhenNOrMChanges();
    testRhythmChangeDoesNotRestartRegularBars();

    testSwitchingOffSoundsAtTheNextClickAndOnAtTheNextBar();
    testUntickingTheModeThatSilences();

    testSeeds();
    testSeedGivenWhilePlayingAppliesFromTheNextBar();

    testSetMuteRejectsOutOfRange();

    testCountInIsNeverMuted();
    testMutedMarksAndTheTimer();
    testSilentFirstBarIsInTheStartMark();

    return test::finish("tickwave_mute_tests");
}
