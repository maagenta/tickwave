// The speed trainer's step: setTempoAt() and cancelTempoAt() (ADR-0022, ENGINE §9, PROPERTIES §9.1).
//
// The sound is at 1000 Hz, so at 60 BPM a beat is 1000 frames and at 120 BPM it is 500. A step
// changes the base tempo as setTempo() does: its click comes at the new distance from the click
// before it.

#include "TestSupport.hpp"

#include <vector>

namespace {

using test::T;
using tickwave::ClickType;
using tickwave::Mark;
using tickwave::Metronome;

// The marks with this tempo.
std::vector<Mark> marksAt(const Metronome& m, std::int64_t microBpm) {
    std::vector<Mark> out;
    for (const Mark& k : test::marksOf(m)) {
        if (k.microBpm == microBpm) out.push_back(k);
    }
    return out;
}

// Playing [a, b, b, b] at 60 BPM, rendered up to frame 1500: beats 0 and 1 have been scheduled.
void start(Metronome& m, std::vector<float>& out) {
    test::configure(m, "[a, b, b, b]", 60);
    m.play();
    test::renderTo(m, out, 1500, 100);
}

void testAStepLandsOnItsBeat() {
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 4));
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 2000, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(test::clickAt(out, 3500, ClickType::Accent));  // beat 4, bar 2, at 120 BPM
    CHECK(test::clickAt(out, 4000, ClickType::Beat));
    CHECK(test::clickAt(out, 4500, ClickType::Beat));
    CHECK(test::silentAt(out, 3999 - 1));
    const auto marks = marksAt(m, tickwave::bpm(120));
    CHECK(marks.size() == 1);
    if (!marks.empty()) {
        CHECK(marks[0].frame == 3500);
        CHECK(marks[0].tick == 4 * T);
        CHECK(marks[0].bar == 1);
    }
    CHECK(m.getTempo() == tickwave::bpm(60));  // getTempo() is what setTempo asked for
}

void testTheTempoPercentAppliesOnTop() {
    Metronome m;
    std::vector<float> out;
    test::configure(m, "[a, b, b, b]", 120);
    m.setTempoPercent(50);  // 60 BPM sounds
    m.play();
    test::renderTo(m, out, 1500, 100);
    CHECK(m.setTempoAt(tickwave::bpm(240), 3));  // 120 BPM sounds
    test::renderTo(m, out, 5000, 100);
    CHECK(test::clickAt(out, 2500, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Accent));
    CHECK(marksAt(m, tickwave::bpm(120)).size() == 1);
    CHECK(marksAt(m, tickwave::bpm(240)).empty());
}

void testTheUsersTempoOnTheSameClickWins() {
    // Both land on beat 2: the user's 90 BPM sounds, and the step is dropped.
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 2));
    CHECK(m.setTempo(tickwave::bpm(90)));
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 1666, ClickType::Beat));
    CHECK(test::clickAt(out, 2332, ClickType::Beat));
    CHECK(marksAt(m, tickwave::bpm(120)).empty());
    CHECK(marksAt(m, tickwave::bpm(90)).size() == 1);

    // The same with the tempo %: it is the user's tempo too.
    Metronome p;
    std::vector<float> out2;
    start(p, out2);
    CHECK(p.setTempoAt(tickwave::bpm(120), 2));
    CHECK(p.setTempoPercent(150));
    test::renderTo(p, out2, 6000, 100);
    CHECK(marksAt(p, tickwave::bpm(120)).empty());
    CHECK(marksAt(p, tickwave::bpm(90)).size() == 1);
}

void testASetTempoDoesNotClearIt() {
    // 80 BPM by hand at beat 2; the step still lands at beat 4.
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 4));
    CHECK(m.setTempo(tickwave::bpm(80)));
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 1750, ClickType::Beat));
    CHECK(test::clickAt(out, 2500, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Accent));
    CHECK(marksAt(m, tickwave::bpm(80)).size() == 1);
    CHECK(marksAt(m, tickwave::bpm(120)).size() == 1);
}

void testCancelTempoAt() {
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 4));
    m.cancelTempoAt();
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 4000, ClickType::Accent));
    CHECK(test::clickAt(out, 5000, ClickType::Beat));
    CHECK(marksAt(m, tickwave::bpm(120)).empty());
}

void testALaterStepReplacesTheOneWaiting() {
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 3));
    CHECK(m.setTempoAt(tickwave::bpm(150), 5));
    test::renderTo(m, out, 7000, 100);
    CHECK(marksAt(m, tickwave::bpm(120)).empty());
    const auto marks = marksAt(m, tickwave::bpm(150));
    CHECK(marks.size() == 1 && marks[0].tick == 5 * T);
}

void testItWaitsThroughAPause() {
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 3));
    m.pause();
    test::renderTo(m, out, 5000, 100);
    CHECK(m.setTempoAt(tickwave::bpm(130), 4));  // asked for while paused: it replaces it
    m.resume();
    test::renderTo(m, out, 12000, 100);
    CHECK(marksAt(m, tickwave::bpm(120)).empty());
    const auto marks = marksAt(m, tickwave::bpm(130));
    CHECK(marks.size() == 1 && marks[0].tick == 4 * T);
}

void testPlayStopAndAPresetClearIt() {
    Metronome m;
    std::vector<float> out;
    start(m, out);
    CHECK(m.setTempoAt(tickwave::bpm(120), 4));
    m.stop();
    m.play();
    test::renderDiscard(m, 8000);
    CHECK(marksAt(m, tickwave::bpm(120)).empty());

    // A preset that starts counts its beats from its own bar 1: the step waiting is dropped.
    Metronome p;
    std::vector<float> out2;
    start(p, out2);
    CHECK(p.setTempoAt(tickwave::bpm(120), 6));
    CHECK(p.startPreset(test::presetOf("[a, b]", 60), tickwave::At::Now));
    test::renderTo(p, out2, 12000, 100);
    CHECK(marksAt(p, tickwave::bpm(120)).empty());
}

void testWhenItIsRefused() {
    Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    CHECK(!m.setTempoAt(tickwave::bpm(120), 4));  // stopped: no run for the beat to be in
    m.play();
    CHECK(!m.setTempoAt(0, 4));
    CHECK(!m.setTempoAt(tickwave::bpm(901), 4));
    std::vector<float> out;
    test::renderTo(m, out, 2500, 100);  // beats 0, 1 and 2 have been scheduled
    CHECK(!m.setTempoAt(tickwave::bpm(120), 1));
    CHECK(!m.setTempoAt(tickwave::bpm(120), 2));
    CHECK(m.setTempoAt(tickwave::bpm(120), 3));
    m.pause();
    CHECK(m.setTempoAt(tickwave::bpm(120), 5));  // paused: still a run
}

void testDuringTheCountInBar1CanBeAskedFor() {
    // A bar of count-in, 4 beats; at frame 1500 its second beat has sounded. Bar 1's first beat
    // is beat 0: the step lands there, at the new distance from the count-in's last beat.
    Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    m.setCountIn(tickwave::CountInUnit::Bars, 1);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    CHECK(m.setTempoAt(tickwave::bpm(120), 0));
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 3500, ClickType::Accent));
    CHECK(test::clickAt(out, 4000, ClickType::Beat));
    const auto marks = marksAt(m, tickwave::bpm(120));
    CHECK(marks.size() == 1 && marks[0].tick == 0 && marks[0].frame == 3500);
}

void testAStepToTheSameTempoStillWritesItsMark() {
    // The app waits for the step's mark to plan the next one.
    Metronome m;
    std::vector<float> out;
    start(m, out);
    const std::size_t before = marksAt(m, tickwave::bpm(60)).size();
    CHECK(m.setTempoAt(tickwave::bpm(60), 3));
    test::renderTo(m, out, 6000, 100);
    const auto marks = marksAt(m, tickwave::bpm(60));
    CHECK(marks.size() == before + 1);
    CHECK(marks.back().tick == 3 * T);
    CHECK(marks.back().frame == 3000);
}

void testBlockSizeDoesNotChangeTheOutput() {
    auto scenario = [](std::size_t block) {
        Metronome m;
        std::vector<float> out;
        test::configure(m, "[a, [b, c], b, [b, c, c]]", 100);
        m.play();
        test::renderTo(m, out, 700, block);
        m.setTempoAt(tickwave::bpm(160), 3);
        test::renderTo(m, out, 3000, block);
        m.setTempoAt(tickwave::bpm(70), 9);
        test::renderTo(m, out, 12000, block);
        return out;
    };
    const auto ref = scenario(1);
    CHECK(scenario(7) == ref);
    CHECK(scenario(700) == ref);
}

}  // namespace

int main() {
    testAStepLandsOnItsBeat();
    testTheTempoPercentAppliesOnTop();
    testTheUsersTempoOnTheSameClickWins();
    testASetTempoDoesNotClearIt();
    testCancelTempoAt();
    testALaterStepReplacesTheOneWaiting();
    testItWaitsThroughAPause();
    testPlayStopAndAPresetClearIt();
    testWhenItIsRefused();
    testDuringTheCountInBar1CanBeAskedFor();
    testAStepToTheSameTempoStillWritesItsMark();
    testBlockSizeDoesNotChangeTheOutput();
    return test::finish("tempo_step");
}
