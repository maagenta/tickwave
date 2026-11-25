// Presets inside one run (ADR-0020, TESTING §2.4).

#include "TestSupport.hpp"

#include <atomic>
#include <cstdlib>
#include <new>
#include <utility>
#include <vector>

// Every allocation in this program is counted while `counting` is on, to show that render() and
// the calls made while it runs allocate nothing (R2, TESTING §3).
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

using test::T;
using tickwave::At;
using tickwave::ClickType;
using tickwave::Mark;
using tickwave::Preset;
using tickwave::State;

void testDesignatedInitializersKeepTheDefaults() {
    const Preset p{.tempo = tickwave::bpm(74),
                   .countIn = {.enabled = true, .n = 2},
                   .timer = {.enabled = true, .bars = 12}};
    CHECK(p.pattern.getBeats() == 4);
    CHECK(p.pattern.getSounds(0, 0) == tickwave::Pattern::kAccentBit);
    CHECK(p.countIn.unit == tickwave::CountInUnit::Bars);
    CHECK(p.countIn.n == 2);
    CHECK(p.timer.unit == tickwave::TimerUnit::Bars);
    CHECK(p.timer.seconds == 0);
    CHECK(!p.mute.enabled);
    CHECK(!p.mute.seed);
    CHECK(p.mute.regularBars.playBars == 3 && p.mute.regularBars.muteBars == 1);
    CHECK(p.mute.randomBars.percent == 20 && p.mute.randomBeats.increaseOverSeconds == 0);

    const Preset d;
    CHECK(d.tempo == tickwave::bpm(120));
    CHECK(!d.countIn.enabled && d.countIn.n == 1);
    CHECK(!d.timer.enabled && d.timer.bars == 16);
}

// ---- When it starts ----

void testEndOfBarTakesTheNextDownbeat() {
    // [a, b, b, b] at 60 BPM, asked at 1500: the bar plays to its end, and the new preset's first
    // click takes the place of the downbeat at 4000. No gap, no double click.
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    CHECK(m.startPreset(test::presetOf("[b, s]", 120), At::EndOfBar));
    test::renderTo(m, out, 7000, 100);
    CHECK(test::clickAt(out, 2000, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(test::clickAt(out, 4000, ClickType::Beat));  // the new preset's, not the old accent
    CHECK(test::silentAt(out, 4500));                  // its 's'
    CHECK(test::clickAt(out, 5000, ClickType::Beat));
    CHECK(m.isRunning());

    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    const Mark& s = marks.back();
    CHECK(s.frame == 4000);
    CHECK(s.state == State::Playing);
    CHECK(s.preset == 2);
    CHECK(s.tick == 0);
    CHECK(s.bar == 0);
    CHECK(s.playedFrames == 0);
    CHECK(s.runPlayedFrames == 4000);
    CHECK(s.microBpm == tickwave::bpm(120));
    CHECK(s.pattern.getBeats() == 2);
    CHECK(m.getTempo() == tickwave::bpm(120));
}

void testEndOfBarDuringACountInIsItsEnd() {
    // A bar of count-in of [a, b], 2000 frames. Asked at 500, the next preset starts where bar 1
    // would have: its beat at 2000, not the accent of bar 1.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 1));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 500, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfBar));
    test::renderTo(m, out, 4000, 100);
    CHECK(test::clickAt(out, 1000, ClickType::Beat));  // the count-in goes on
    CHECK(test::clickAt(out, 2000, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].frame == 2000);
    CHECK(marks[1].preset == 2);
}

void testNowStartsAtTheNextBlock() {
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    CHECK(m.startPreset(test::presetOf("[b, s]", 60), At::Now));
    test::renderTo(m, out, 4000, 100);
    CHECK(test::clickAt(out, 1500, ClickType::Beat));
    CHECK(test::silentAt(out, 2000));  // the old preset's beat is gone
    CHECK(test::silentAt(out, 2500));  // the new one's 's'
    CHECK(test::clickAt(out, 3500, ClickType::Beat));
    const Mark s = test::marksOf(m).back();
    CHECK(s.frame == 1500);
    CHECK(s.preset == 2);
    CHECK(s.runPlayedFrames == 1500);
}

void testEndOfPresetAfterATimerInBars() {
    // The first preset has a 2-bar timer: instead of ending the run at 4000, the armed preset
    // starts there.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a, b]", 60);
    first.timer = {.enabled = true, .bars = 2};
    CHECK(m.startPreset(first, At::Now));  // stopped: what play() starts
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfPreset));
    const auto out = test::renderAll(m, 6000, 64);
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(test::clickAt(out, 4000, ClickType::Beat));
    CHECK(test::clickAt(out, 4500, ClickType::Beat));
    CHECK(m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].frame == 4000);
    CHECK(marks[1].preset == 2);
    CHECK(marks[1].runPlayedFrames == 4000);
}

void testEndOfPresetAfterATimerInSeconds() {
    // [a, b, b, b] at 50 BPM, bars of 4800 frames, with a 3-second timer. It is reached at 3000,
    // in the middle of a beat; the armed preset starts at the end of that bar, 4800.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a, b, b, b]", 50);
    first.timer = {.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 3};
    CHECK(m.startPreset(first, At::Now));
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfPreset));
    const auto out = test::renderAll(m, 7000, 64);
    CHECK(test::clickAt(out, 3600, ClickType::Beat));  // the bar plays to its end
    CHECK(test::clickAt(out, 4800, ClickType::Beat));
    CHECK(test::clickAt(out, 5800, ClickType::Beat));
    CHECK(m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].frame == 4800);
    CHECK(marks[1].runPlayedFrames == 4800);
}

void testEndOfPresetWaitsForATimer() {
    // With no timer, a preset armed at the end of the one sounding never starts.
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 600), At::EndOfPreset));
    test::renderAll(m, 20000, 256);
    CHECK(test::marksOf(m).back().preset == 1);
}

// ---- One slot ----

void testALaterPresetReplacesThePendingOne() {
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1000, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfBar));
    test::renderTo(m, out, 2000, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    test::renderTo(m, out, 6000, 100);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].frame == 4000);
    CHECK(marks[1].preset == 2);
    CHECK(marks[1].microBpm == tickwave::bpm(120));
}

void testStopDropsThePendingPreset() {
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    test::renderTo(m, out, 2000, 100);
    m.stop();
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].state == State::Ended);
    CHECK(marks[1].preset == 1);
    std::vector<float> after(10);
    m.render(after.data(), after.size());
    CHECK(test::marksOf(m).size() == 2);  // stopped: nothing starts

    // The next play() starts what was asked for last.
    m.play();
    CHECK(test::marksOf(m)[0].microBpm == tickwave::bpm(120));
    CHECK(test::marksOf(m)[0].preset == 1);
}

// ---- Withdrawing the pending preset ----

void testCancelAtATimerInBarsEndsTheRun() {
    // [a, b] at 60 BPM, a 2-bar timer: the end is at 4000. A preset is armed for it and then
    // withdrawn at 1500, so nothing takes over and the run ends there, as with no preset at all.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a, b]", 60);
    first.timer = {.enabled = true, .bars = 2};
    CHECK(m.startPreset(first, At::Now));
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfPreset));
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    m.cancelPending();
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(test::silentAt(out, 4000));  // no new preset, no click of the old one
    CHECK(!m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].state == State::Ended);
    CHECK(marks[1].frame == 4000);
    CHECK(marks[1].preset == 1);
}

void testCancelAtATimerInSecondsEndsAtItsFrame() {
    // [a, b, b, b] at 50 BPM, bars of 4800 frames, a 3-second timer. Withdrawn at 1000, before it
    // is reached: the run ends at its exact frame, 3000, in the middle of a beat, and not at the
    // end of the bar as it would with a preset waiting.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a, b, b, b]", 50);
    first.timer = {.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 3};
    CHECK(m.startPreset(first, At::Now));
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfPreset));
    std::vector<float> out;
    test::renderTo(m, out, 1000, 100);
    m.cancelPending();
    test::renderTo(m, out, 7000, 100);
    CHECK(test::clickAt(out, 2400, ClickType::Beat));
    CHECK(test::silentAt(out, 3600));  // the bar does not play to its end
    CHECK(!m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].state == State::Ended);
    CHECK(marks[1].frame == 3000);
    CHECK(marks[1].preset == 1);
}

void testCancelAfterTheTimerInSecondsWasReachedEndsTheBar() {
    // The same, withdrawn at 3500, after the timer was reached with a preset waiting: the bar
    // plays to its end and the run ends there, 4800, since it is past the timer's own frame.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a, b, b, b]", 50);
    first.timer = {.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 3};
    CHECK(m.startPreset(first, At::Now));
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfPreset));
    std::vector<float> out;
    test::renderTo(m, out, 3500, 100);
    m.cancelPending();
    test::renderTo(m, out, 7000, 100);
    CHECK(test::clickAt(out, 3600, ClickType::Beat));  // the bar plays to its end
    CHECK(test::silentAt(out, 4800));
    CHECK(!m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].state == State::Ended);
    CHECK(marks[1].frame == 4800);
    CHECK(marks[1].preset == 1);
}

void testCancelDropsTheWholeSlot() {
    // Two presets asked for, the second replacing the first, then one withdrawal: nothing is left.
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1000, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfBar));
    test::renderTo(m, out, 2000, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    m.cancelPending();
    test::renderTo(m, out, 9000, 100);
    CHECK(test::clickAt(out, 4000, ClickType::Accent));  // the old preset's bar 2
    CHECK(m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 1);
    CHECK(marks[0].preset == 1);
}

void testCancelBeforeTheAudioThreadTookIt() {
    // Asked for now and withdrawn with no block rendered between them: the newest of the two is
    // what the audio thread takes, so the preset never starts.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    CHECK(m.startPreset(test::presetOf("[b, s]", 120), At::Now));
    m.cancelPending();
    test::renderTo(m, out, 4000, 100);
    CHECK(test::clickAt(out, 2000, ClickType::Accent));
    CHECK(test::clickAt(out, 3000, ClickType::Accent));
    CHECK(test::marksOf(m).size() == 1);
}

void testCancelWithNothingPendingChangesNothing() {
    // The same run, with and without a withdrawal in the middle: the same sound and the same marks.
    auto run = [](bool cancel) {
        tickwave::Metronome m;
        test::configure(m, "[a, [b, c], b]", 90);
        m.play();
        std::vector<float> out;
        test::renderTo(m, out, 1300, 64);
        if (cancel) {
            m.cancelPending();
        }
        test::renderTo(m, out, 6000, 64);
        return std::make_pair(out, test::marksOf(m));
    };
    const auto with = run(true);
    const auto without = run(false);
    CHECK(with.first == without.first);
    CHECK(with.second.size() == without.second.size());
    for (std::size_t i = 0; i < with.second.size() && i < without.second.size(); ++i) {
        CHECK(with.second[i].frame == without.second[i].frame);
        CHECK(with.second[i].preset == without.second[i].preset);
    }
}

void testCancelAfterThePresetStartedLeavesIt() {
    // A preset that has started cannot be undone: it is the one in force, and the mark says so.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    CHECK(m.startPreset(test::presetOf("[b, s]", 120), At::Now));
    test::renderTo(m, out, 2000, 100);
    CHECK(test::marksOf(m).back().preset == 2);
    m.cancelPending();
    test::renderTo(m, out, 4000, 100);
    CHECK(test::marksOf(m).size() == 2);
    CHECK(test::marksOf(m).back().preset == 2);
    CHECK(m.isRunning());
}

void testCancelWhilePausedKeepsThePresetFromStarting() {
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 500, 100);
    m.pause();
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    test::renderTo(m, out, 1500, 100);
    m.cancelPending();
    test::renderTo(m, out, 2500, 100);
    m.resume();
    test::renderTo(m, out, 7000, 100);
    CHECK(test::marksOf(m).back().preset == 1);
    CHECK(m.isRunning());
}

void testCancelWhileStoppedKeepsWhatPlayStarts() {
    // Stopped, a preset is not waiting: it is loaded for the next play(), and a withdrawal leaves it.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    CHECK(m.startPreset(test::presetOf("[b, s]", 120), At::EndOfBar));
    m.cancelPending();
    CHECK(m.getTempo() == tickwave::bpm(120));
    m.play();
    CHECK(test::marksOf(m)[0].microBpm == tickwave::bpm(120));
    CHECK(test::marksOf(m)[0].pattern.getBeats() == 2);
    m.stop();
    m.cancelPending();  // after a stop: nothing to withdraw, and nothing breaks
    m.play();
    CHECK(test::marksOf(m)[0].microBpm == tickwave::bpm(120));
}

void testAPresetCanBeAskedForAgainAfterACancel() {
    // [a, b] at 60 BPM, a 2-bar timer. Armed, withdrawn, armed with another: the other starts at 4000.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a, b]", 60);
    first.timer = {.enabled = true, .bars = 2};
    CHECK(m.startPreset(first, At::Now));
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 60), At::EndOfPreset));
    std::vector<float> out;
    test::renderTo(m, out, 500, 100);
    m.cancelPending();
    test::renderTo(m, out, 1500, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfPreset));
    test::renderTo(m, out, 6000, 100);
    CHECK(test::clickAt(out, 4000, ClickType::Beat));
    CHECK(test::clickAt(out, 4500, ClickType::Beat));
    CHECK(m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].frame == 4000);
    CHECK(marks[1].preset == 2);
    CHECK(marks[1].microBpm == tickwave::bpm(120));
}

void testCancelKeepsTheValuesAskedFor() {
    // The getters keep the values of the preset withdrawn: they are what was last asked for.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    m.play();
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    m.cancelPending();
    CHECK(m.getTempo() == tickwave::bpm(120));
    CHECK(m.getPattern().getBeats() == 1);
}

void testCancelWorksWithTheRunSplitIntoTwo() {
    // What live mode does with a pause between items: with the next item armed, a pause longer
    // than 0 seconds is asked for, so it is withdrawn; the run ends at the timer, and the app
    // starts the next item by play().
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset slowBlues = test::presetOf("[a, b]", 60);
    slowBlues.timer = {.enabled = true, .bars = 2};
    const Preset funk = test::presetOf("[a, b, b]", 90);
    CHECK(m.startPreset(slowBlues, At::Now));
    m.play();
    CHECK(m.startPreset(funk, At::EndOfPreset));  // the item starts, with a pause of 0
    test::renderAll(m, 1000, 64);
    m.cancelPending();                            // the pause is changed to 5 s
    test::renderAll(m, 4000, 64);
    CHECK(!m.isRunning());
    CHECK(test::marksOf(m).back().state == State::Ended);
    CHECK(test::marksOf(m).back().preset == 1);
    CHECK(m.startPreset(funk, At::Now));          // the pause is over: the next item, loaded
    m.play();
    CHECK(m.isRunning());
    CHECK(test::marksOf(m)[0].microBpm == tickwave::bpm(90));
    CHECK(test::marksOf(m)[0].preset == 1);
    CHECK(test::marksOf(m)[0].runPlayedFrames == 0);
}

// ---- Setters while a preset is pending ----

void testAPatternSetWhilePendingChangesWhatSounds() {
    // [a, b, b, b] at 60 BPM. At 500 a preset is armed for the end of the bar, and the pattern is
    // set to [b, s, s, b]: the bar that is sounding takes it from the next click, and the preset
    // starts at 4000 with its own pattern.
    tickwave::Metronome m;
    test::configure(m, "[a, b, b, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 500, 100);
    CHECK(m.startPreset(test::presetOf("[a, s]", 120), At::EndOfBar));
    m.setPattern(tickwave::Pattern::parse("[b, s, s, b]"));
    test::renderTo(m, out, 6000, 100);
    CHECK(test::silentAt(out, 1000));
    CHECK(test::silentAt(out, 2000));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(test::clickAt(out, 4000, ClickType::Accent));
    CHECK(test::silentAt(out, 4500));
    CHECK(test::clickAt(out, 5000, ClickType::Accent));
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 3);
    CHECK(marks[1].frame == 1000 && marks[1].pattern.getBeats() == 4);
    CHECK(marks[2].frame == 4000 && marks[2].pattern.getBeats() == 2 && marks[2].preset == 2);
    CHECK(m.getPattern().getBeats() == 4);  // the last thing asked for was the setter
}

void testATempoSetWhilePendingChangesWhatSounds() {
    // [a] at 60 BPM. At 500 a preset at 120 BPM is armed for the end of the bar; at 600 the tempo
    // is set to 30 BPM. The next downbeat moves to 2000, and the preset starts there, at its own
    // 120 BPM.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 500, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    test::renderTo(m, out, 600, 100);
    CHECK(m.setTempo(tickwave::bpm(30)));
    test::renderTo(m, out, 4000, 100);
    CHECK(test::silentAt(out, 1000));
    CHECK(test::clickAt(out, 2000, ClickType::Beat));
    CHECK(test::clickAt(out, 2500, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    const Mark s = test::marksOf(m).back();
    CHECK(s.frame == 2000);
    CHECK(s.preset == 2);
    CHECK(s.microBpm == tickwave::bpm(120));
}

void testTheTempoPercentStaysAcrossASwitch() {
    // At 50 %, [a] at 60 BPM sounds at 30. A preset at 120 BPM started at 1000 sounds at 60; the
    // percentage back to 100 at 3500 makes it 120 from the next click.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    CHECK(m.setTempoPercent(50));
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1000, 100);
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::Now));
    test::renderTo(m, out, 3500, 100);
    CHECK(m.setTempoPercent(100));
    test::renderTo(m, out, 5000, 100);
    CHECK(test::clickAt(out, 0, ClickType::Accent));
    CHECK(test::clickAt(out, 1000, ClickType::Beat));
    CHECK(test::clickAt(out, 2000, ClickType::Beat));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(test::clickAt(out, 3500, ClickType::Beat));
    CHECK(test::clickAt(out, 4000, ClickType::Beat));
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 3);
    CHECK(marks[1].frame == 1000 && marks[1].microBpm == tickwave::bpm(60));
    CHECK(marks[2].frame == 3500 && marks[2].microBpm == tickwave::bpm(120));
}

// ---- Stopped and paused ----

void testWhileStoppedItIsWhatPlayStarts() {
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset p = test::presetOf("[b, s]", 120);
    p.countIn = {.enabled = true, .unit = tickwave::CountInUnit::Beats, .n = 1};
    CHECK(m.startPreset(p, At::EndOfBar));  // whatever the moment
    CHECK(m.getTempo() == tickwave::bpm(120));
    CHECK(m.getPattern().getBeats() == 2);
    CHECK(test::marksOf(m).empty());
    m.play();
    const auto out = test::renderAll(m, 2000, 64);
    CHECK(test::clickAt(out, 0, ClickType::Beat));    // its count-in
    CHECK(test::clickAt(out, 500, ClickType::Beat));  // bar 1
    CHECK(test::silentAt(out, 1000));
    CHECK(test::clickAt(out, 1500, ClickType::Beat));
    const auto marks = test::marksOf(m);
    CHECK(marks[0].tick == -T);
    CHECK(marks[0].preset == 1);
    CHECK(marks[0].microBpm == tickwave::bpm(120));
}

void testNowWhilePausedPutsThePresetAtItsStart() {
    // Paused at 1500; at 2000, still paused, a preset with a beat of count-in for now: it is put
    // at its start, paused. Resumed at 2500, its count-in sounds at once, then its bar 1.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 1500, 100);
    m.pause();
    test::renderTo(m, out, 2000, 100);
    Preset p = test::presetOf("[a]", 60);
    p.countIn = {.enabled = true, .unit = tickwave::CountInUnit::Beats, .n = 1};
    CHECK(m.startPreset(p, At::Now));
    test::renderTo(m, out, 2500, 100);
    Mark s = test::marksOf(m).back();
    CHECK(s.state == State::Paused);
    CHECK(s.preset == 2);
    CHECK(s.frame == 2000);
    CHECK(s.tick == -T);
    m.resume();
    test::renderTo(m, out, 5000, 100);
    CHECK(test::silentAt(out, 2000));
    CHECK(test::clickAt(out, 2500, ClickType::Beat));    // its count-in
    CHECK(test::silentAt(out, 3000));                    // nothing of the old preset
    CHECK(test::clickAt(out, 3500, ClickType::Accent));  // its bar 1
    const auto marks = test::marksOf(m);
    CHECK(marks[marks.size() - 2].frame == 2500);
    CHECK(marks[marks.size() - 2].state == State::Playing);
    CHECK(marks.back().frame == 3500);  // bar 1 after the count-in
}

void testAPendingPresetWaitsWhilePaused() {
    // [a, b] at 60 BPM, paused at 500 for 3000 frames with a preset armed for the end of the bar:
    // nothing starts while paused; resumed, the bar plays its last beat and the preset starts at
    // its end.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 500, 100);
    m.pause();
    CHECK(m.startPreset(test::presetOf("[b]", 120), At::EndOfBar));
    test::renderTo(m, out, 3500, 100);
    CHECK(test::marksOf(m).back().preset == 1);
    m.resume();
    test::renderTo(m, out, 7000, 100);
    CHECK(test::silentAt(out, 1000));
    CHECK(test::clickAt(out, 4000, ClickType::Beat));
    CHECK(test::clickAt(out, 5000, ClickType::Beat));
    CHECK(test::clickAt(out, 5500, ClickType::Beat));
    const Mark s = test::marksOf(m).back();
    CHECK(s.frame == 5000);
    CHECK(s.preset == 2);
}

// ---- The marks ----

void testThePlayedFramesOfTheRun() {
    // [a] at 60 BPM, then at 3000 a preset with 2 beats of count-in, paused at 6500 for 1000
    // frames. The preset's played frames start again at its bar 1; the run's go on, without
    // count-ins or pauses.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> out;
    test::renderTo(m, out, 2500, 100);
    Preset p = test::presetOf("[a]", 60);
    p.countIn = {.enabled = true, .unit = tickwave::CountInUnit::Beats, .n = 2};
    CHECK(m.startPreset(p, At::EndOfBar));
    test::renderTo(m, out, 6500, 100);
    m.pause();
    test::renderTo(m, out, 7500, 100);
    m.resume();
    test::renderTo(m, out, 9000, 100);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 5);
    CHECK(marks[1].frame == 3000);  // the switch, into its count-in
    CHECK(marks[1].tick == -2 * T);
    CHECK(marks[1].playedFrames == 0);
    CHECK(marks[1].runPlayedFrames == 3000);
    CHECK(marks[2].frame == 5000);  // its bar 1
    CHECK(marks[2].tick == 0);
    CHECK(marks[2].runPlayedFrames == 3000);
    CHECK(marks[3].state == State::Paused);
    CHECK(marks[3].playedFrames == 1500);
    CHECK(marks[3].runPlayedFrames == 4500);
    CHECK(marks[4].frame == 7500);
    CHECK(marks[4].runPlayedFrames == 4500);
}

void testEachPresetRollsItsOwnDice() {
    // Random bars at 50 % with seed 11 in two presets. The second keeps the run's seed and rolls
    // with its number, 2, so it does not repeat the silences of the run's start.
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    Preset first = test::presetOf("[a]", 600);
    first.timer = {.enabled = true, .bars = 100};
    first.mute = {.enabled = true, .randomBars = {.enabled = true, .percent = 50}, .seed = 11};
    Preset second = test::presetOf("[a]", 600);
    second.mute = {.enabled = true, .randomBars = {.enabled = true, .percent = 50}};
    CHECK(m.startPreset(first, At::Now));
    m.play();
    CHECK(m.startPreset(second, At::EndOfPreset));
    const auto out = test::renderAll(m, 20000, 512);
    bool exact = true;
    bool differ = false;
    for (int b = 0; b < 100; ++b) {
        const bool one = test::roll(11, test::kBarsDie, 1, b) < 5000;
        const bool two = test::roll(11, test::kBarsDie, 2, b) < 5000;
        exact = exact && test::soundsAt(out, 100 * b) == !one;
        exact = exact && test::soundsAt(out, 10000 + 100 * b) == !two;
        differ = differ || one != two;
    }
    CHECK(exact);
    CHECK(differ);
    CHECK(m.getMuteSeed() == std::uint64_t{11});
}

// ---- Validation ----

void testOutOfRangeChangesNothing() {
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    auto rejects = [&](void (*spoil)(Preset&)) {
        Preset p = test::presetOf("[a, b]", 90);
        spoil(p);
        return !m.startPreset(p, At::Now);
    };
    CHECK(rejects([](Preset& p) { p.tempo = 0; }));
    CHECK(rejects([](Preset& p) { p.tempo = tickwave::bpm(901); }));
    CHECK(rejects([](Preset& p) { p.countIn.n = 0; }));
    CHECK(rejects([](Preset& p) { p.countIn.n = 100; }));
    CHECK(rejects([](Preset& p) { p.timer.bars = 0; }));
    CHECK(rejects([](Preset& p) { p.timer.bars = 10000; }));
    CHECK(rejects([](Preset& p) { p.timer.seconds = 6000; }));
    CHECK(rejects([](Preset& p) { p.mute.randomBeats.percent = 3; }));
    CHECK(rejects([](Preset& p) { p.mute.regularBars.muteBars = 0; }));
    CHECK(m.getTempo() == tickwave::bpm(60));
    CHECK(m.getPattern().getBeats() == 1);

    m.play();
    test::renderAll(m, 100, 100);
    CHECK(rejects([](Preset& p) { p.tempo = 0; }));
    test::renderAll(m, 2000, 100);
    CHECK(test::marksOf(m).back().preset == 1);
}

// ---- The whole ----

void testTheLiveModeExample() {
    // The example of ADR-0020, in order.
    const Preset slowBlues{.pattern = tickwave::Pattern::parse("[a, b, s, b]"),
                           .tempo = tickwave::bpm(74),
                           .countIn = {.enabled = true, .n = 2},
                           .timer = {.enabled = true, .bars = 12}};
    const Preset funkGroove{.pattern = tickwave::Pattern::parse("[a, [b, c], b, [b, c]]"),
                            .tempo = tickwave::bpm(96),
                            .countIn = {.enabled = true, .n = 1}};
    const Preset encore{.pattern = tickwave::Pattern::parse("[a, b, b]"),
                        .tempo = tickwave::bpm(120)};
    tickwave::Metronome m;
    m.setSound(test::slowClickConfig());
    CHECK(m.startPreset(slowBlues, At::Now));  // stopped: the preset that play() starts
    m.play();
    CHECK(m.startPreset(funkGroove, At::EndOfPreset));  // armed for when the 12 bars are up
    test::renderAll(m, 3000, 128);                       // in Slow blues' count-in
    CHECK(m.startPreset(funkGroove, At::EndOfBar));      // ⏭: at the end of the count-in instead
    for (int i = 0; i < 200 && test::marksOf(m).back().preset == 1; ++i) {
        test::renderAll(m, 100, 100);
    }
    Mark s = test::marksOf(m).back();
    CHECK(s.preset == 2);
    CHECK(s.tick < 0);                                   // Funk groove's count-in
    CHECK(s.microBpm == tickwave::bpm(96));
    CHECK(m.startPreset(encore, At::Now));               // ⏭ again, during it: at once
    test::renderAll(m, 100, 100);
    s = test::marksOf(m).back();
    CHECK(s.preset == 3);
    CHECK(s.tick == 0);
    CHECK(s.microBpm == tickwave::bpm(120));
    m.stop();                                            // whatever is pending is dropped
    s = test::marksOf(m).back();
    CHECK(s.state == State::Ended);
    CHECK(s.preset == 3);
}

void testBlockSizeDoesNotChangeTheOutput() {
    // A preset at the end of the bar, with a count-in and a 2-bar timer, then one armed for the
    // end of that timer, with a 4-second timer of its own that ends the run.
    auto run = [](std::size_t block) {
        tickwave::Metronome m;
        test::configure(m, "[a, [b, c]]", 60);
        m.play();
        std::vector<float> out;
        test::renderTo(m, out, 1700, block);
        CHECK(m.startPreset(Preset{.pattern = tickwave::Pattern::parse("[a, b, b]"),
                                   .tempo = tickwave::bpm(90),
                                   .countIn = {.enabled = true, .n = 1},
                                   .timer = {.enabled = true, .bars = 2}},
                            At::EndOfBar));
        test::renderTo(m, out, 4100, block);
        CHECK(m.startPreset(Preset{.pattern = tickwave::Pattern::parse("[[a, c, c], b]"),
                                   .tempo = tickwave::bpm(75),
                                   .timer = {.enabled = true,
                                             .unit = tickwave::TimerUnit::Time,
                                             .seconds = 4}},
                            At::EndOfPreset));
        test::renderTo(m, out, 20000, block);
        CHECK(!m.isRunning());
        return std::make_pair(out, test::marksOf(m));
    };
    const auto whole = run(1000);
    bool same = true;
    for (std::size_t block : {std::size_t{7}, std::size_t{64}}) {
        const auto other = run(block);
        same = same && other.first == whole.first && other.second.size() == whole.second.size();
        for (std::size_t i = 0; same && i < whole.second.size(); ++i) {
            const Mark& a = whole.second[i];
            const Mark& b = other.second[i];
            same = a.frame == b.frame && a.state == b.state && a.tick == b.tick &&
                   a.bar == b.bar && a.barTick == b.barTick && a.microBpm == b.microBpm &&
                   a.playedFrames == b.playedFrames && a.runPlayedFrames == b.runPlayedFrames &&
                   a.preset == b.preset;
        }
    }
    CHECK(same);
    // The start; the switch at 2000; that preset's bar 1 at 4000, after its bar of count-in; the
    // switch at 8000, after its 2 bars; and the end at 12 000, 4 s later.
    CHECK(whole.second.size() == 5);
    CHECK(whole.second[1].frame == 2000);
    CHECK(whole.second[2].frame == 4000);
    CHECK(whole.second[3].frame == 8000);
    CHECK(whole.second.back().frame == 12000);
    CHECK(whole.second.back().state == State::Ended);
    CHECK(whole.second.back().preset == 3);
}

void testRenderAllocatesNothing() {
    // 10 000 blocks with presets switching at the end of the bar and now, setters, Mute bars/beats
    // in all three modes, pauses and marks read: no allocation.
    tickwave::Metronome m;
    test::configure(m, "[a, [b, c], b, [b, c, c]]", 240);
    const tickwave::MuteSpec mute{.enabled = true,
                                  .regularBars = {.enabled = true, .playBars = 2, .muteBars = 1},
                                  .randomBars = {.enabled = true, .percent = 30, .increaseOverSeconds = 30},
                                  .randomBeats = {.enabled = true, .percent = 20},
                                  .seed = 9};
    Preset p = test::presetOf("[a, b, [b, c]]", 180);
    p.countIn = {.enabled = true, .n = 1};
    p.mute = mute;
    const tickwave::Pattern pattern = tickwave::Pattern::parse("[abc, b, s, [b, c]]");
    std::vector<float> buf(256);
    std::vector<Mark> marks(tickwave::Metronome::kMaxMarks);
    CHECK(m.setMute(mute));
    m.play();

    counting = true;
    for (int i = 0; i < 10000; ++i) {
        if (i % 100 == 10) m.startPreset(p, i % 300 == 10 ? At::Now : At::EndOfBar);
        if (i % 100 == 60) m.cancelPending();
        if (i % 37 == 0) m.setTempo(tickwave::bpm(120 + i % 7 * 20));
        if (i % 53 == 0) m.setPattern(pattern);
        if (i % 71 == 0) m.setMute(mute);
        if (i % 89 == 0) m.setTempoPercent(80 + i % 3 * 10);
        if (i % 500 == 250) m.pause();
        if (i % 500 == 300) m.resume();
        m.render(buf.data(), buf.size());
        (void)m.marks(marks.data(), marks.size());
    }
    counting = false;
    CHECK(allocations.load() == 0);
    CHECK(m.isRunning());
}

}  // namespace

int main() {
    testDesignatedInitializersKeepTheDefaults();

    testEndOfBarTakesTheNextDownbeat();
    testEndOfBarDuringACountInIsItsEnd();
    testNowStartsAtTheNextBlock();
    testEndOfPresetAfterATimerInBars();
    testEndOfPresetAfterATimerInSeconds();
    testEndOfPresetWaitsForATimer();

    testALaterPresetReplacesThePendingOne();
    testStopDropsThePendingPreset();

    testCancelAtATimerInBarsEndsTheRun();
    testCancelAtATimerInSecondsEndsAtItsFrame();
    testCancelAfterTheTimerInSecondsWasReachedEndsTheBar();
    testCancelDropsTheWholeSlot();
    testCancelBeforeTheAudioThreadTookIt();
    testCancelWithNothingPendingChangesNothing();
    testCancelAfterThePresetStartedLeavesIt();
    testCancelWhilePausedKeepsThePresetFromStarting();
    testCancelWhileStoppedKeepsWhatPlayStarts();
    testAPresetCanBeAskedForAgainAfterACancel();
    testCancelKeepsTheValuesAskedFor();
    testCancelWorksWithTheRunSplitIntoTwo();

    testAPatternSetWhilePendingChangesWhatSounds();
    testATempoSetWhilePendingChangesWhatSounds();
    testTheTempoPercentStaysAcrossASwitch();

    testWhileStoppedItIsWhatPlayStarts();
    testNowWhilePausedPutsThePresetAtItsStart();
    testAPendingPresetWaitsWhilePaused();

    testThePlayedFramesOfTheRun();
    testEachPresetRollsItsOwnDice();

    testOutOfRangeChangesNothing();

    testTheLiveModeExample();
    testBlockSizeDoesNotChangeTheOutput();
    testRenderAllocatesNothing();

    return test::finish("tickwave_preset_tests");
}
