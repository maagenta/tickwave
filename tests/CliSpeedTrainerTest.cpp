// The speed trainer, the app's part (ADR-0022, PROPERTIES §9.2): which tempo plays and when,
// planned from the marks against the real engine. The sound is at 1000 Hz, so at 60 BPM a beat is
// 1000 frames; the trainer is called every 100 frames, as the CLI calls it every few milliseconds.

#include "SpeedTrainer.hpp"
#include "TestSupport.hpp"

#include <vector>

namespace {

using cli::Shape;
using cli::SpeedTrainer;
using cli::SpeedTrainerSpec;
using cli::TriggerUnit;
using test::T;
using tickwave::Mark;
using tickwave::Metronome;

constexpr int kRate = 1000;

// A run of the engine with a trainer beside it.
struct Run {
    Metronome met;
    SpeedTrainer trainer;
    std::int64_t frame = 0;
    std::vector<float> buf = std::vector<float>(100);

    Run(const char* pattern, int bpm, const SpeedTrainerSpec& spec, int percent = 100) {
        test::configure(met, pattern, bpm);
        if (percent != 100) met.setTempoPercent(percent);
        met.play();
        trainer.begin(met, spec, tickwave::bpm(bpm), tickwave::Pattern::parse(pattern), percent, kRate);
    }

    cli::RunView view(std::vector<Mark>& marks) {
        marks = test::marksOf(met);
        return {marks.data(), marks.size(), frame, kRate};
    }

    // Renders on to `to` frames, calling the trainer after each block.
    void until(std::int64_t to) {
        std::vector<Mark> marks;
        while (frame < to) {
            met.render(buf.data(), buf.size());
            frame += static_cast<std::int64_t>(buf.size());
            trainer.update(met, view(marks));
        }
    }
};

// The tempos the run went through, in BPM, in order, and the beat each one began at.
struct Step {
    std::int64_t microBpm;
    std::int64_t beat;
};
std::vector<Step> stepsOf(const Metronome& m) {
    std::vector<Step> steps;
    for (const Mark& mark : test::marksOf(m)) {
        if (mark.state != tickwave::State::Playing) continue;
        if (steps.empty() || steps.back().microBpm != mark.microBpm) {
            steps.push_back({mark.microBpm, mark.tick / T});
        }
    }
    return steps;
}

SpeedTrainerSpec every(int bars, int step, Shape shape = Shape::Up) {
    SpeedTrainerSpec spec;
    spec.enabled = true;
    spec.stepBpm = step;
    spec.trigger = {TriggerUnit::Bars, bars, 30};
    spec.shape = shape;
    return spec;
}

SpeedTrainerSpec everySeconds(int seconds, int step) {
    SpeedTrainerSpec spec = every(4, step);
    spec.trigger = {TriggerUnit::Seconds, 4, seconds};
    return spec;
}

void expectSteps(const std::vector<Step>& got, std::initializer_list<Step> want, int line) {
    bool same = got.size() == want.size();
    std::size_t i = 0;
    for (const Step& w : want) {
        if (i < got.size() && (got[i].microBpm != w.microBpm || got[i].beat != w.beat)) same = false;
        ++i;
    }
    if (!same) {
        std::printf("line %d: the steps are", line);
        for (const Step& s : got) std::printf(" %g@%lld", static_cast<double>(s.microBpm) / 1e6, static_cast<long long>(s.beat));
        std::printf("\n");
    }
    CHECK(same);
}

void testItStepsUpEveryNBarsOnTheFirstBeatOfABar() {
    // +5 BPM every 2 bars of 4 beats: the example of PROPERTIES §9.2.
    Run run("[a, b, b, b]", 60, every(2, 5));
    CHECK(run.trainer.active());
    CHECK(run.trainer.pending() && run.trainer.pending()->second == 8);
    // Each bar of 4 beats lasts less as it goes up: 8000, 7385, 6857 and 6400 frames, so the step
    // to 80 falls at frame 28642, after this.
    run.until(28000);
    expectSteps(stepsOf(run.met),
                {{tickwave::bpm(60), 0}, {tickwave::bpm(65), 8}, {tickwave::bpm(70), 16}, {tickwave::bpm(75), 24}},
                __LINE__);
    CHECK(run.trainer.tempo() == tickwave::bpm(75));
    CHECK(run.trainer.pending() && run.trainer.pending()->first == tickwave::bpm(80) &&
          run.trainer.pending()->second == 32);
}

void testItStopsAtTheMaximum() {
    SpeedTrainerSpec spec = every(1, 5);
    spec.maximumTempoOn = true;
    spec.maximumBpm = 72;
    Run run("[a, b]", 60, spec);
    run.until(40000);
    expectSteps(stepsOf(run.met),
                {{tickwave::bpm(60), 0}, {tickwave::bpm(65), 2}, {tickwave::bpm(70), 4}, {tickwave::bpm(72), 6}},
                __LINE__);
    CHECK(run.trainer.tempo() == tickwave::bpm(72));
    CHECK(!run.trainer.pending());  // nothing more to schedule at the top
}

void testItGoesDown() {
    Run run("[a, b, b, b]", 60, every(1, 10, Shape::Down));
    run.until(16000);
    const auto steps = stepsOf(run.met);
    CHECK(steps.size() >= 3);
    CHECK(steps.size() >= 3 && steps[1].microBpm == tickwave::bpm(50) && steps[1].beat == 4);
    CHECK(steps.size() >= 3 && steps[2].microBpm == tickwave::bpm(40) && steps[2].beat == 8);
}

void testItStopsAtTheMinimumGoingDown() {
    Run run("[a, b]", 60, every(1, 20, Shape::Down));
    // 60, 40, 20 and then 1: at 20 BPM a beat is 3000 frames, and the click after the step comes a
    // beat of 1 BPM (60 000 frames) after the one before it.
    run.until(80000);
    const auto steps = stepsOf(run.met);
    CHECK(steps.back().microBpm == tickwave::bpm(1));
    CHECK(run.trainer.tempo() == tickwave::bpm(1));
}

void testUpThenDownComesBackToWhereItStarted() {
    SpeedTrainerSpec spec = every(1, 5, Shape::UpThenDown);
    spec.maximumTempoOn = true;
    spec.maximumBpm = 70;
    Run run("[a, b]", 60, spec);
    run.until(60000);
    expectSteps(stepsOf(run.met),
                {{tickwave::bpm(60), 0}, {tickwave::bpm(65), 2}, {tickwave::bpm(70), 4}, {tickwave::bpm(65), 6},
                 {tickwave::bpm(60), 8}},
                __LINE__);
    CHECK(run.trainer.tempo() == tickwave::bpm(60));
}

void testTheTempoPercentAppliesOnTop() {
    // 120 BPM at 50 % sounds as 60: the steps are of the base tempo, and the mark has the one that sounds.
    Run run("[a, b, b, b]", 120, every(1, 10), 50);
    run.until(12000);
    const auto steps = stepsOf(run.met);
    CHECK(steps.size() >= 2);
    CHECK(steps.size() >= 2 && steps[0].microBpm == tickwave::bpm(60));
    CHECK(steps.size() >= 2 && steps[1].microBpm == tickwave::bpm(65) && steps[1].beat == 4);  // 130 BPM base
    CHECK(run.trainer.tempo() >= tickwave::bpm(130));
}

void testASecondsTriggerFallsOnTheBeatWhereTheSecondsAreReached() {
    // Every 3 seconds at 60 BPM: beat 3. Then 65 BPM: 3 s from there is 3.25 beats on, so beat 7.
    Run run("[a, b, b, b]", 60, everySeconds(3, 5));
    CHECK(run.trainer.pending() && run.trainer.pending()->second == 3);
    run.until(12000);
    const auto steps = stepsOf(run.met);
    CHECK(steps.size() >= 3);
    CHECK(steps.size() >= 3 && steps[1].microBpm == tickwave::bpm(65) && steps[1].beat == 3);
    CHECK(steps.size() >= 3 && steps[2].microBpm == tickwave::bpm(70) && steps[2].beat == 7);
}

void testASecondsTriggerShorterThanABeatStepsOnEveryBeat() {
    // At 30 BPM a beat is 2 s: with 1 s it goes up on every beat, and never more than once a beat.
    Run run("[a, b]", 30, everySeconds(1, 5));
    run.until(8000);
    const auto steps = stepsOf(run.met);
    CHECK(steps.size() >= 4);
    for (std::size_t i = 1; i < steps.size(); ++i) CHECK(steps[i].beat == static_cast<std::int64_t>(i));
}

void testAChangeOfTempoKeepsTheStepOnItsBeat() {
    // 100 BPM +5 every 2 bars; at beat 12 of 16 the user plays at 130: the step stays on beat 16, 130 + 5.
    Run run("[a, b, b, b]", 60, every(2, 5));
    run.until(9500);  // past the step at beat 8: 65 BPM, the next one waits for beat 16
    CHECK(run.trainer.pending() && run.trainer.pending()->second == 16);
    CHECK(run.met.setTempo(tickwave::bpm(100)));
    std::vector<Mark> marks;
    run.trainer.tempoChanged(run.met, run.view(marks), tickwave::bpm(100));
    CHECK(run.trainer.pending() && run.trainer.pending()->first == tickwave::bpm(105) &&
          run.trainer.pending()->second == 16);
    CHECK(run.trainer.tempo() == tickwave::bpm(100));
    run.until(20000);
    const auto steps = stepsOf(run.met);
    bool saw105 = false;
    for (const Step& s : steps) {
        if (s.microBpm == tickwave::bpm(105)) {
            saw105 = true;
            CHECK(s.beat == 16);
        }
    }
    CHECK(saw105);
}

void testTheUsersTempoOnTheStepsClickWinsAndTheNextCycleCountsFromThere() {
    Run run("[a, b, b, b]", 60, every(1, 5));
    run.until(3500);  // the step is on beat 4 (frame 4000)
    CHECK(run.trainer.pending() && run.trainer.pending()->first == tickwave::bpm(65) &&
          run.trainer.pending()->second == 4);
    // The user's 90 lands on the same click: tickwave plays the 90 and drops the step. The trainer
    // takes 90 as the tempo and schedules the next cycle from it, 90 + 5.
    CHECK(run.met.setTempo(tickwave::bpm(90)));
    std::vector<Mark> marks;
    run.trainer.tempoChanged(run.met, run.view(marks), tickwave::bpm(90));
    CHECK(run.trainer.pending() && run.trainer.pending()->first == tickwave::bpm(95) &&
          run.trainer.pending()->second == 4);
    run.until(9000);
    expectSteps(stepsOf(run.met),
                {{tickwave::bpm(60), 0}, {tickwave::bpm(90), 4}, {tickwave::bpm(95), 8}, {tickwave::bpm(100), 12}},
                __LINE__);
    CHECK(run.trainer.tempo() == tickwave::bpm(100));
}

void testAChangeOfRhythmCountsTheBarsAgain() {
    // Every 2 bars. The rhythm goes from 4 beats to 2 while beat 1 sounds: the step that was for
    // beat 8 is counted again, 2 bars of 2 beats from the last step, which is beat 4.
    Run run("[a, b, b, b]", 60, every(2, 5));
    run.until(1500);
    CHECK(run.trainer.pending() && run.trainer.pending()->second == 8);
    const auto two = tickwave::Pattern::parse("[a, b]");
    run.met.setPattern(two);
    run.trainer.patternChanged(two);
    run.until(2600);  // the new rhythm has started: its mark is there
    CHECK(run.trainer.pending() && run.trainer.pending()->first == tickwave::bpm(65) &&
          run.trainer.pending()->second == 4);
    run.until(12000);
    expectSteps(stepsOf(run.met),
                {{tickwave::bpm(60), 0}, {tickwave::bpm(65), 4}, {tickwave::bpm(70), 8}, {tickwave::bpm(75), 12}},
                __LINE__);
}

void testSwitchingItOffKeepsTheTempoItGotTo() {
    Run run("[a, b, b, b]", 60, every(1, 5));
    run.until(4500);  // one step has been taken: 65
    CHECK(run.trainer.tempo() == tickwave::bpm(65));
    CHECK(run.trainer.pending());
    SpeedTrainerSpec off = every(1, 5);
    off.enabled = false;
    std::vector<Mark> marks;
    run.trainer.specChanged(run.met, run.view(marks), off, tickwave::bpm(65));
    CHECK(!run.trainer.active());
    const std::size_t before = stepsOf(run.met).size();
    run.until(30000);
    CHECK(stepsOf(run.met).size() == before);  // nothing more
}

void testSwitchingItOnInTheMiddleStartsFromTheTempoItIsAt() {
    SpeedTrainerSpec off = every(1, 5);
    off.enabled = false;
    Run run("[a, b, b, b]", 60, off);
    CHECK(!run.trainer.active());
    run.until(5000);  // beat 5
    SpeedTrainerSpec on = every(1, 5);
    std::vector<Mark> marks;
    run.trainer.specChanged(run.met, run.view(marks), on, tickwave::bpm(60));
    CHECK(run.trainer.active());
    run.until(20000);
    const auto steps = stepsOf(run.met);
    CHECK(steps.size() >= 2);
    // It went on at beat 5: a bar later is beat 9, and the step falls on the first beat of the next bar.
    CHECK(steps.size() >= 2 && steps[1].microBpm == tickwave::bpm(65) && steps[1].beat == 12);
}

void testAnEndedRunClearsTheStep() {
    Run run("[a, b, b, b]", 60, every(4, 5));
    CHECK(run.trainer.pending());
    run.trainer.end(run.met);
    CHECK(!run.trainer.active() && !run.trainer.pending());
    run.until(20000);  // the step would have fallen on beat 16
    CHECK(stepsOf(run.met).size() == 1);
}

}  // namespace

int main() {
    testItStepsUpEveryNBarsOnTheFirstBeatOfABar();
    testItStopsAtTheMaximum();
    testItGoesDown();
    testItStopsAtTheMinimumGoingDown();
    testUpThenDownComesBackToWhereItStarted();
    testTheTempoPercentAppliesOnTop();
    testASecondsTriggerFallsOnTheBeatWhereTheSecondsAreReached();
    testASecondsTriggerShorterThanABeatStepsOnEveryBeat();
    testAChangeOfTempoKeepsTheStepOnItsBeat();
    testTheUsersTempoOnTheStepsClickWinsAndTheNextCycleCountsFromThere();
    testAChangeOfRhythmCountsTheBarsAgain();
    testSwitchingItOffKeepsTheTempoItGotTo();
    testSwitchingItOnInTheMiddleStartsFromTheTempoItIsAt();
    testAnEndedRunClearsTheStep();
    return test::finish("cli_speed_trainer");
}
