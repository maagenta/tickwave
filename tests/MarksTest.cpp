// The marks (ADR-0021), the timer and the played frames (ENGINE §3, §9; TESTING §2.4).

#include "TestSupport.hpp"

#include <atomic>
#include <thread>
#include <vector>

namespace {

using test::T;
using tickwave::ClickType;
using tickwave::Mark;
using tickwave::State;

// ---- Marks ----

void testStartMark() {
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    CHECK(test::marksOf(m).empty());  // nothing before the first play()
    m.play();
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 1);
    const Mark& s = marks[0];
    CHECK(s.frame == 0);
    CHECK(s.state == State::Playing);
    CHECK(s.microBpm == tickwave::bpm(60));
    CHECK(s.pattern.getBeats() == 2);
    CHECK(s.tick == 0);
    CHECK(s.bar == 0);
    CHECK(s.barTick == 0);
    CHECK(s.countInBar == 0);
    CHECK(s.playedFrames == 0);
    CHECK(!s.muted);
    CHECK(s.preset == 1);
    CHECK(s.runPlayedFrames == 0);

    test::renderAll(m, 5000, 64);
    CHECK(test::marksOf(m).size() == 1);  // nothing changed: no new mark
}

void testCountInMarks() {
    // Two bars of [a, b] before bar 1: 4 beats, 4000 frames at 60 BPM. The position is below zero
    // until bar 1, which writes its own mark.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 2));
    m.play();
    test::renderAll(m, 6000, 64);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[0].frame == 0);
    CHECK(marks[0].tick == -4 * T);
    CHECK(marks[0].countInBar == 2);
    CHECK(marks[0].bar == 0);
    CHECK(marks[0].barTick == 0);
    CHECK(marks[0].playedFrames == 0);
    CHECK(marks[1].frame == 4000);
    CHECK(marks[1].tick == 0);
    CHECK(marks[1].bar == 0);
    CHECK(marks[1].playedFrames == 0);

    // In beats there are no accents to count between.
    tickwave::Metronome b;
    test::configure(b, "[a, b]", 60);
    CHECK(b.setCountIn(tickwave::CountInUnit::Beats, 3));
    b.play();
    const auto start = test::marksOf(b);
    CHECK(start.size() == 1);
    CHECK(start[0].tick == -3 * T);
    CHECK(start[0].countInBar == 0);
}

void testTempoChangeMark() {
    // [a] at 60 BPM: clicks at 0 and 1000. At 1500 the tempo goes to 120 BPM, so the next click
    // is at 1500, and the mark is there, with the click's tick.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    test::renderAll(m, 1500, 100);
    CHECK(m.setTempo(tickwave::bpm(120)));
    test::renderAll(m, 1000, 100);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    const Mark& t = marks.back();
    CHECK(t.frame == 1500);
    CHECK(t.microBpm == tickwave::bpm(120));
    CHECK(t.tick == 2 * T);
    CHECK(t.bar == 2);
    CHECK(t.barTick == 2 * T);
    CHECK(t.playedFrames == 1500);

    // The same tempo again changes nothing, so it writes nothing.
    CHECK(m.setTempo(tickwave::bpm(120)));
    test::renderAll(m, 1000, 100);
    CHECK(test::marksOf(m).size() == 2);
}

void testRhythmChangeMark() {
    // 7 beats, changed at 5000 to [a, s, b]. The new bars count from the start of the bar that
    // was sounding, beat 0 (ADR-0017), so beat 5 is the 3rd of bar index 1, which starts at beat 3.
    tickwave::Metronome m;
    test::configure(m, "[a,b,b,b,b,b,b]", 60);
    m.play();
    test::renderAll(m, 5000, 1000);
    m.setPattern(tickwave::Pattern::parse("[a, s, b]"));
    test::renderAll(m, 3000, 1000);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    const Mark& r = marks.back();
    CHECK(r.frame == 5000);
    CHECK(r.pattern.getBeats() == 3);
    CHECK(r.tick == 5 * T);
    CHECK(r.bar == 1);
    CHECK(r.barTick == 3 * T);
    // The visual render's arithmetic (ENGINE §7) from this mark: beat 6 starts bar index 2.
    CHECK(r.bar + (6 * T - r.barTick) / (3 * T) == 2);
}

void testPauseAndResumeMarks() {
    // Paused at 1500 for 1000 frames. The marks' frames count the paused ones too; the position
    // and the played frames stand still.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    test::renderAll(m, 1500, 500);
    m.pause();
    test::renderAll(m, 1000, 500);
    m.resume();
    test::renderAll(m, 1000, 500);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 3);
    CHECK(marks[1].state == State::Paused);
    CHECK(marks[1].frame == 1500);
    CHECK(marks[1].tick == 3 * T / 2);
    CHECK(marks[1].playedFrames == 1500);
    CHECK(marks[2].state == State::Playing);
    CHECK(marks[2].frame == 2500);
    CHECK(marks[2].tick == marks[1].tick);
    CHECK(marks[2].playedFrames == 1500);
}

void testStopWritesAnEndedMark() {
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    test::renderAll(m, 1500, 500);
    m.stop();
    auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    CHECK(marks[1].state == State::Ended);
    CHECK(marks[1].frame == 1500);
    CHECK(marks[1].tick == 3 * T / 2);
    CHECK(marks[1].playedFrames == 1500);

    m.stop();  // already stopped: nothing more
    CHECK(test::marksOf(m).size() == 2);

    m.play();  // a new run starts from zero
    marks = test::marksOf(m);
    CHECK(marks.size() == 1);
    CHECK(marks[0].frame == 0);
    CHECK(marks[0].state == State::Playing);
}

void testRingKeepsTheNewest() {
    // The start mark and 80 more, from 40 pauses and resumes: the ring keeps the newest 64.
    // Pauses are at frames 0, 20, 40 …, resumes 10 frames after each.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    std::vector<float> buf(10);
    for (int i = 0; i < 40; ++i) {
        m.pause();
        m.render(buf.data(), buf.size());
        m.resume();
        m.render(buf.data(), buf.size());
    }
    std::vector<Mark> all(100);
    const std::size_t n = m.marks(all.data(), all.size());
    CHECK(n == tickwave::Metronome::kMaxMarks);
    // The oldest kept is mark 17, the 9th pause, at 160; the newest the last resume, at 790.
    CHECK(all[0].state == State::Paused);
    CHECK(all[0].frame == 160);
    CHECK(all[n - 1].state == State::Playing);
    CHECK(all[n - 1].frame == 790);
    bool inOrder = true;
    for (std::size_t i = 1; i < n; ++i) {
        inOrder = inOrder && all[i].frame >= all[i - 1].frame;
    }
    CHECK(inOrder);

    // Fewer asked for: the newest of them.
    Mark few[3];
    CHECK(m.marks(few, 3) == 3);
    CHECK(few[0].frame == 770);
    CHECK(few[1].frame == 780);
    CHECK(few[2].frame == 790);
    CHECK(m.marks(nullptr, 3) == 0);
    CHECK(m.marks(few, 0) == 0);
}

void testReaderNeverSeesHalfAMark() {
    // A mark at every click: the pattern goes from [a] to [b] and back at each one, at 60 BPM, so
    // mark k is at frame 1000 k, at beat k, bar k, with [b] when k is odd. A reader on another
    // thread checks every mark it copies against that while the marks are being written.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    m.play();
    const tickwave::Pattern a = tickwave::Pattern::parse("[a]");
    const tickwave::Pattern b = tickwave::Pattern::parse("[b]");
    std::vector<float> buf(1000);
    m.render(buf.data(), buf.size());  // beat 0, with [a]

    std::atomic<bool> done{false};
    std::atomic<long> seen{0};
    std::atomic<long> broken{0};
    std::thread reader([&] {
        std::vector<Mark> marks(tickwave::Metronome::kMaxMarks);
        while (!done.load()) {
            const std::size_t n = m.marks(marks.data(), marks.size());
            for (std::size_t i = 0; i < n; ++i) {
                const Mark& k = marks[i];
                const std::int64_t beat = k.frame / 1000;
                const std::uint8_t sound =
                    beat % 2 == 1 ? tickwave::Pattern::kBeatBit : tickwave::Pattern::kAccentBit;
                const bool whole = k.frame % 1000 == 0 && k.tick == beat * T && k.bar == beat &&
                                   k.barTick == beat * T && k.playedFrames == k.frame &&
                                   k.runPlayedFrames == k.frame && k.state == State::Playing &&
                                   k.microBpm == tickwave::bpm(60) && k.preset == 1 &&
                                   k.pattern.getBeats() == 1 && k.pattern.getSounds(0, 0) == sound;
                if (!whole) {
                    ++broken;
                }
                ++seen;
            }
        }
    });
    for (int k = 1; k <= 20000; ++k) {
        m.setPattern(k % 2 == 1 ? b : a);
        m.render(buf.data(), buf.size());
    }
    done = true;
    reader.join();
    CHECK(broken.load() == 0);
    CHECK(seen.load() > 0);
    CHECK(test::marksOf(m).back().frame == 20000 * 1000);
}

void testSettingsCrossWhole() {
    // One thread sets the pattern over and over, 16 beats or 3, while another renders. Every
    // pattern that sounds is one of the two, whole: never 16 beats with the other's cells.
    const tickwave::Pattern sixteen = tickwave::Pattern::parse("[a,b,b,b,b,b,b,b,b,b,b,b,b,b,b,c]");
    const tickwave::Pattern three = tickwave::Pattern::parse("[[b,c],[b,c,c],[a,c,c,c]]");
    const tickwave::Pattern first = tickwave::Pattern::parse("[a]");
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    m.play();

    std::atomic<bool> done{false};
    std::thread control([&] {
        for (int i = 0; !done.load(); ++i) {
            m.setPattern(i % 2 == 0 ? sixteen : three);
            m.setTempo(tickwave::bpm(i % 2 == 0 ? 600 : 300));
        }
    });
    std::vector<float> buf(64);
    std::vector<Mark> marks(tickwave::Metronome::kMaxMarks);
    long checked = 0;
    bool whole = true;
    for (int i = 0; i < 20000; ++i) {
        m.render(buf.data(), buf.size());
        const std::size_t n = m.marks(marks.data(), marks.size());
        for (std::size_t j = 0; j < n; ++j) {
            const tickwave::Pattern& p = marks[j].pattern;
            whole = whole && (test::samePattern(p, sixteen) || test::samePattern(p, three) ||
                              test::samePattern(p, first));
            whole = whole && (marks[j].microBpm == tickwave::bpm(600) ||
                              marks[j].microBpm == tickwave::bpm(300));
            ++checked;
        }
    }
    done = true;
    control.join();
    CHECK(whole);
    CHECK(checked > 0);
}

// ---- Timer ----

void testTimerInBars() {
    // 2 bars of [a, b] at 60 BPM: the run ends where bar 3 would start, at 4000, and an Ended
    // mark is written there. The click at 3000 still finishes.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    CHECK(m.setTimer({.enabled = true, .bars = 2}));
    m.play();
    const auto out = test::renderAll(m, 6000, 64);
    CHECK(test::clickAt(out, 0, ClickType::Accent));
    CHECK(test::clickAt(out, 2000, ClickType::Accent));
    CHECK(test::clickAt(out, 3000, ClickType::Beat));
    CHECK(out[3029] != 0.0f);
    CHECK(test::silentAt(out, 4000));  // no bar 3
    CHECK(!m.isRunning());
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 2);
    const Mark& e = marks.back();
    CHECK(e.state == State::Ended);
    CHECK(e.frame == 4000);
    CHECK(e.tick == 4 * T);
    CHECK(e.bar == 2);
    CHECK(e.playedFrames == 4000);

    m.stop();  // after the end: no second Ended mark
    CHECK(test::marksOf(m).size() == 2);
}

void testTimerInSeconds() {
    // 3 s at 50 BPM, a beat every 1200 frames: clicks at 0, 1200 and 2400, and the end at 3000
    // exactly, in the middle of a beat.
    tickwave::Metronome m;
    test::configure(m, "[a]", 50);
    CHECK(m.setTimer({.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 3}));
    m.play();
    const auto out = test::renderAll(m, 5000, 64);
    CHECK(test::clickAt(out, 2400, ClickType::Accent));
    CHECK(test::silentAt(out, 3600));
    CHECK(!m.isRunning());
    const Mark e = test::marksOf(m).back();
    CHECK(e.state == State::Ended);
    CHECK(e.frame == 3000);
    CHECK(e.playedFrames == 3000);  // exactly 3 s
    CHECK(e.tick == 5 * T / 2);
}

void testTimerCountsFromBarOne() {
    // A bar of count-in, 2000 frames, then 3 s: the end at 5000, with 3000 frames played.
    tickwave::Metronome m;
    test::configure(m, "[a, b]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Bars, 1));
    CHECK(m.setTimer({.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 3}));
    m.play();
    test::renderAll(m, 7000, 100);
    const Mark e = test::marksOf(m).back();
    CHECK(e.state == State::Ended);
    CHECK(e.frame == 5000);
    CHECK(e.playedFrames == 3000);
}

void testTimerArmedOnlyWhenSet() {
    // Off, or in time with 00:00, it ends nothing.
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    CHECK(m.setTimer({.enabled = false, .bars = 1}));
    m.play();
    test::renderAll(m, 5000, 256);
    CHECK(m.isRunning());

    CHECK(m.setTimer({.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 0}));
    m.play();
    test::renderAll(m, 5000, 256);
    CHECK(m.isRunning());
}

void testTimerAppliesAtNextPlay() {
    // Set while playing, it waits for the next play().
    tickwave::Metronome m;
    test::configure(m, "[a]", 600);
    m.play();
    test::renderAll(m, 50, 50);
    CHECK(m.setTimer({.enabled = true, .bars = 3}));
    test::renderAll(m, 1000, 100);
    CHECK(m.isRunning());
    m.play();
    test::renderAll(m, 1000, 100);
    CHECK(!m.isRunning());
    CHECK(test::marksOf(m).back().frame == 300);
}

void testTimerLimits() {
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    CHECK(!m.setTimer({.enabled = true, .bars = 0}));
    CHECK(!m.setTimer({.enabled = true, .bars = 10000}));
    CHECK(!m.setTimer({.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = -1}));
    CHECK(!m.setTimer({.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 6000}));
    CHECK(m.setTimer({.enabled = true, .bars = 9999}));
    CHECK(m.setTimer({.enabled = true, .unit = tickwave::TimerUnit::Time, .seconds = 5999}));
    CHECK(!m.setTimer({.enabled = true, .bars = 0}));  // and the 99:59 stays

    m.play();
    test::renderDiscard(m, 5999000 - 1);
    CHECK(m.isRunning());
    test::renderDiscard(m, 1000);
    CHECK(!m.isRunning());
    const Mark e = test::marksOf(m).back();
    CHECK(e.frame == 5999000);
    CHECK(e.playedFrames == 5999000);

    // 9999 bars of one beat at 600 BPM, 100 frames each.
    tickwave::Metronome bars;
    test::configure(bars, "[a]", 600);
    CHECK(bars.setTimer({.enabled = true, .bars = 9999}));
    bars.play();
    test::renderDiscard(bars, 999900 + 100);
    CHECK(!bars.isRunning());
    const Mark last = test::marksOf(bars).back();
    CHECK(last.state == State::Ended);
    CHECK(last.frame == 999900);
    CHECK(last.bar == 9999);
}

void testPauseOnABeatDoesNotAdvanceTheTimer() {
    // 2 bars of [a] at 60 BPM end at 2000. Paused for 5000 frames exactly on the beat at 1000:
    // the beat sounds once on resume, and the end comes 1000 played frames later.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    CHECK(m.setTimer({.enabled = true, .bars = 2}));
    m.play();
    test::renderAll(m, 1000, 250);
    m.pause();
    test::renderAll(m, 5000, 250);
    m.resume();
    const auto out = test::renderAll(m, 3000, 250);
    CHECK(test::clickAt(out, 0, ClickType::Accent));  // the beat at 1000, once
    CHECK(test::silentAt(out, 1000));                 // the end
    CHECK(!m.isRunning());
    const Mark e = test::marksOf(m).back();
    CHECK(e.state == State::Ended);
    CHECK(e.frame == 7000);
    CHECK(e.playedFrames == 2000);
}

// ---- Played frames ----

void testPlayedFrames() {
    // A beat of count-in, then [a] at 60 BPM. At 2500 the tempo doubles: the click due then
    // writes its mark with 1500 frames played. A pause at 3000 holds 2000.
    tickwave::Metronome m;
    test::configure(m, "[a]", 60);
    CHECK(m.setCountIn(tickwave::CountInUnit::Beats, 1));
    m.play();
    test::renderAll(m, 2500, 100);
    CHECK(m.setTempo(tickwave::bpm(120)));
    test::renderAll(m, 500, 100);
    m.pause();
    test::renderAll(m, 700, 100);
    m.resume();
    test::renderAll(m, 500, 100);
    const auto marks = test::marksOf(m);
    CHECK(marks.size() == 5);
    CHECK(marks[0].playedFrames == 0);   // start, in the count-in
    CHECK(marks[1].frame == 1000);       // bar 1
    CHECK(marks[1].playedFrames == 0);
    CHECK(marks[2].frame == 2500);       // the tempo
    CHECK(marks[2].playedFrames == 1500);
    CHECK(marks[3].frame == 3000);       // the pause
    CHECK(marks[3].playedFrames == 2000);
    CHECK(marks[4].frame == 3700);       // the resume
    CHECK(marks[4].playedFrames == 2000);
    CHECK(marks[4].runPlayedFrames == 2000);
}

}  // namespace

int main() {
    testStartMark();
    testCountInMarks();
    testTempoChangeMark();
    testRhythmChangeMark();
    testPauseAndResumeMarks();
    testStopWritesAnEndedMark();
    testRingKeepsTheNewest();
    testReaderNeverSeesHalfAMark();
    testSettingsCrossWhole();

    testTimerInBars();
    testTimerInSeconds();
    testTimerCountsFromBarOne();
    testTimerArmedOnlyWhenSet();
    testTimerAppliesAtNextPlay();
    testTimerLimits();
    testPauseOnABeatDoesNotAdvanceTheTimer();

    testPlayedFrames();

    return test::finish("tickwave_marks_tests");
}
