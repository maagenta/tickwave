#ifndef TICKWAVE_CLI_SPEED_TRAINER_HPP
#define TICKWAVE_CLI_SPEED_TRAINER_HPP

// The speed trainer: the app's part of ST-1 to ST-5 (PROPERTIES §9.2, ADR-0022). tickwave places a
// step on its exact beat (`setTempoAt`); deciding which tempo and which beat is the app's, and in
// the CLI the CLI is the app.
//
// It always keeps one step ahead: it starts from the tempo the run starts at, schedules the next
// step, and when the mark of that step arrives, schedules the following one. It reads the run only
// through the marks, as the apps do, and writes only `setTempoAt` and `cancelTempoAt`.
//
// Control thread only. Nothing here touches a clock: the caller says how many frames the run has
// rendered.

#include "tickwave/Mark.hpp"
#include "tickwave/Metronome.hpp"
#include "tickwave/Pattern.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace cli {

enum class TriggerUnit { Bars, Seconds };
enum class Shape { Up, Down, UpThenDown };

// "Every N bars" or "every N seconds"; each unit keeps its own number.
struct Trigger {
    TriggerUnit unit = TriggerUnit::Bars;
    int bars = 4;
    int seconds = 30;
    bool operator==(const Trigger&) const = default;
};

// The values of the speed trainer, with the names and defaults of PROPERTIES §9.2 and the
// `speedTrainer` object of the `.tickwave` file.
struct SpeedTrainerSpec {
    bool enabled = false;
    bool maximumTempoOn = false;  // off: the ceiling is the highest tempo tickwave plays, 900 BPM
    int maximumBpm = 135;
    int stepBpm = 5;
    Trigger trigger;
    Shape shape = Shape::Up;
    bool operator==(const SpeedTrainerSpec&) const = default;
};

inline constexpr int kMinTriggerBars = 1;
inline constexpr int kMaxTriggerBars = 99;
inline constexpr int kMinTriggerSeconds = 1;
inline constexpr int kMaxTriggerSeconds = 600;

// What the trainer sees of the run each time it looks.
struct RunView {
    const tickwave::Mark* marks = nullptr;  // oldest first, as Metronome::marks() copies them
    std::size_t count = 0;
    std::int64_t frame = 0;                 // frames rendered since play(): where the run is now
    int sampleRate = 48000;
};

class SpeedTrainer {
public:
    // A run has just started with play(), and nothing has sounded. `tempo` is the base tempo it
    // starts at, in micro-BPM. Not enabled: it only keeps what it needs if it is switched on later.
    void begin(tickwave::Metronome& met, const SpeedTrainerSpec& spec, std::int64_t tempo,
               const tickwave::Pattern& pattern, int tempoPercent, int sampleRate);

    // The run is over (stop, or the timer), or the trainer was switched off: clears the step.
    void end(tickwave::Metronome& met) noexcept;

    // Call often, with the newest marks. Takes the step that arrived and schedules the next.
    void update(tickwave::Metronome& met, const RunView& view);

    // What the user changed during the run (PROPERTIES §9.2).
    void tempoChanged(tickwave::Metronome& met, const RunView& view, std::int64_t tempo);
    void patternChanged(const tickwave::Pattern& pattern);
    void percentChanged(int percent, const RunView& view);
    // Switched on or off, or a value changed. When it goes on, it starts from `tempo`.
    void specChanged(tickwave::Metronome& met, const RunView& view, const SpeedTrainerSpec& spec,
                     std::int64_t tempo);

    bool active() const noexcept { return active_; }
    // The base tempo the run is at, in micro-BPM: the one it started with, or the last step's.
    std::int64_t tempo() const noexcept { return current_; }
    // The step waiting: its tempo and its beat, counted from bar 1.
    std::optional<std::pair<std::int64_t, std::int64_t>> pending() const noexcept;

private:
    struct Anchor;
    std::optional<std::int64_t> nextTempo();
    std::int64_t targetBeat(const Anchor& anchor) const;
    Anchor anchorOf(const RunView& view) const;
    void schedule(tickwave::Metronome& met, const Anchor& anchor);
    void takeStep(const tickwave::Mark& mark);
    void waitForTempo(std::int64_t tempo, const RunView& view);

    bool active_ = false;
    SpeedTrainerSpec spec_;
    int sampleRate_ = 48000;
    int percent_ = 100;
    tickwave::Pattern pattern_;

    std::int64_t current_ = 0;       // base tempo now
    std::int64_t startTempo_ = 0;    // where UpThenDown comes back to
    std::int64_t userTempo_ = 0;     // the base tempo the user last set
    bool down_ = false;              // UpThenDown has turned
    std::int64_t lastStepBeat_ = 0;  // where the last step fell, from bar 1
    std::int64_t lastStepPlayed_ = 0;

    std::int64_t pendingBeat_ = -1;  // -1: no step waiting
    std::int64_t pendingTempo_ = 0;
    bool userChanged_ = false;       // the user set a tempo while this step waited
    bool needSchedule_ = false;

    // After a change by the user, the mark that shows it taking effect: the beat of a step in
    // seconds depends on how long beats last, and the bars of the bars trigger on the rhythm.
    std::optional<std::int64_t> awaitTempo_;
    std::optional<tickwave::Pattern> awaitPattern_;
    std::int64_t awaitSince_ = 0;
};

}  // namespace cli

#endif  // TICKWAVE_CLI_SPEED_TRAINER_HPP
