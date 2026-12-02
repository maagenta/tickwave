#include "SpeedTrainer.hpp"

#include "tickwave/Sync.hpp"

#include <algorithm>
#include <cmath>

namespace cli {

namespace {

using tickwave::kTicksPerBeat;

std::int64_t floorDiv(std::int64_t a, std::int64_t b) {
    std::int64_t q = a / b;
    if (a % b != 0 && ((a < 0) != (b < 0))) --q;
    return q;
}

std::int64_t ceilDiv(std::int64_t a, std::int64_t b) { return -floorDiv(-a, b); }

// The tempo that sounds: the base tempo times the percentage, inside what tickwave plays.
std::int64_t afterPercent(std::int64_t tempo, int percent) {
    return std::clamp(tempo * percent / 100, tickwave::Metronome::kMinTempo, tickwave::Metronome::kMaxTempo);
}

bool samePattern(const tickwave::Pattern& a, const tickwave::Pattern& b) {
    if (a.getBeats() != b.getBeats()) return false;
    for (int beat = 0; beat < a.getBeats(); ++beat) {
        if (a.getSubdivisions(beat) != b.getSubdivisions(beat)) return false;
        for (int click = 0; click < a.getSubdivisions(beat); ++click) {
            if (a.getSounds(beat, click) != b.getSounds(beat, click)) return false;
        }
    }
    return true;
}

}  // namespace

// Where the run is, as far as the marks say.
struct SpeedTrainer::Anchor {
    double beatPos = 0;              // the position, in beats from bar 1 (negative in a count-in)
    std::int64_t reached = -1;       // the last beat whose first click may already be scheduled
    std::int64_t barBeat0 = 0;       // a beat where a bar starts; bars are `len` beats from there
    int len = 4;                     // beats per bar
    std::int64_t microBpm = 0;       // the tempo that sounds, after the percentage
    std::int64_t played = 0;         // frames played inside bars, up to now
};

std::optional<std::pair<std::int64_t, std::int64_t>> SpeedTrainer::pending() const noexcept {
    if (pendingBeat_ < 0) return std::nullopt;
    return std::make_pair(pendingTempo_, pendingBeat_);
}

SpeedTrainer::Anchor SpeedTrainer::anchorOf(const RunView& view) const {
    Anchor a;
    a.len = pattern_.getBeats();
    a.microBpm = afterPercent(current_, percent_);
    if (view.count == 0) return a;  // nothing has sounded: bar 1 is still ahead
    const tickwave::Mark& mark = view.marks[view.count - 1];
    const tickwave::Position pos = tickwave::positionAt(mark, view.frame, view.sampleRate);
    a.beatPos = static_cast<double>(pos.tick) / static_cast<double>(kTicksPerBeat);
    a.reached = floorDiv(pos.tick, kTicksPerBeat);
    a.barBeat0 = floorDiv(mark.barTick, kTicksPerBeat);
    a.len = mark.pattern.getBeats();
    a.microBpm = mark.microBpm;
    a.played = pos.playedFrames;
    return a;
}

void SpeedTrainer::begin(tickwave::Metronome& met, const SpeedTrainerSpec& spec, std::int64_t tempo,
                         const tickwave::Pattern& pattern, int tempoPercent, int sampleRate) {
    spec_ = spec;
    sampleRate_ = sampleRate;
    percent_ = tempoPercent;
    pattern_ = pattern;
    current_ = startTempo_ = userTempo_ = tempo;
    down_ = false;
    lastStepBeat_ = 0;
    lastStepPlayed_ = 0;
    pendingBeat_ = -1;
    userChanged_ = false;
    awaitTempo_.reset();
    awaitPattern_.reset();
    active_ = spec.enabled;
    needSchedule_ = false;
    if (active_) schedule(met, anchorOf({}));
}

void SpeedTrainer::end(tickwave::Metronome& met) noexcept {
    if (active_ || pendingBeat_ >= 0) met.cancelTempoAt();
    active_ = false;
    pendingBeat_ = -1;
    needSchedule_ = false;
    awaitTempo_.reset();
    awaitPattern_.reset();
}

// The tempo of the next step, or nothing when the trainer has gone as far as its shape goes.
std::optional<std::int64_t> SpeedTrainer::nextTempo() {
    const std::int64_t step = tickwave::bpm(spec_.stepBpm);
    const std::int64_t ceiling =
        spec_.maximumTempoOn ? tickwave::bpm(spec_.maximumBpm) : tickwave::Metronome::kMaxTempo;
    switch (spec_.shape) {
        case Shape::Up:
            if (current_ >= ceiling) return std::nullopt;
            return std::min(current_ + step, ceiling);
        case Shape::Down:
            if (current_ <= tickwave::Metronome::kMinTempo) return std::nullopt;
            return std::max(current_ - step, tickwave::Metronome::kMinTempo);
        case Shape::UpThenDown:
            if (current_ >= ceiling) down_ = true;
            if (!down_) return std::min(current_ + step, ceiling);
            // Coming back down, to the tempo the run started at, and no further.
            if (current_ <= startTempo_) return std::nullopt;
            return std::max(current_ - step, startTempo_);
    }
    return std::nullopt;
}

// The beat of the next step: N bars after the last one, on the first beat of a bar, or the beat
// where N played seconds are reached. Never before the next beat to sound.
std::int64_t SpeedTrainer::targetBeat(const Anchor& a) const {
    const bool bars = spec_.trigger.unit == TriggerUnit::Bars;
    const std::int64_t len = std::max(a.len, 1);
    auto onBar = [&](std::int64_t beat) { return a.barBeat0 + ceilDiv(beat - a.barBeat0, len) * len; };

    std::int64_t beat;
    if (bars) {
        beat = onBar(lastStepBeat_ + static_cast<std::int64_t>(spec_.trigger.bars) * len);
    } else {
        // Beats last 60 000 000 / micro-BPM seconds, so N seconds are N × micro-BPM / 60 000 000
        // beats. The sample rate only turns the played frames into seconds.
        const double remaining = static_cast<double>(
            lastStepPlayed_ + static_cast<std::int64_t>(spec_.trigger.seconds) * sampleRate_ - a.played);
        const double ahead =
            remaining > 0 ? remaining * static_cast<double>(a.microBpm) / (60e6 * sampleRate_) : 0.0;
        beat = static_cast<std::int64_t>(std::ceil(a.beatPos + ahead - 1e-9));
    }
    beat = std::max({beat, a.reached + 1, lastStepBeat_ + 1});
    return bars ? onBar(beat) : beat;
}

void SpeedTrainer::schedule(tickwave::Metronome& met, const Anchor& anchor) {
    needSchedule_ = false;
    pendingBeat_ = -1;
    userChanged_ = false;
    const auto next = nextTempo();
    if (!next) {
        met.cancelTempoAt();
        return;
    }
    const std::int64_t stride = spec_.trigger.unit == TriggerUnit::Bars ? std::max(anchor.len, 1) : 1;
    std::int64_t beat = targetBeat(anchor);
    // The run may have passed the beat since the marks were read: try the next one.
    for (int attempt = 0; attempt < 8; ++attempt, beat += stride) {
        if (met.setTempoAt(*next, beat)) {
            pendingBeat_ = beat;
            pendingTempo_ = *next;
            return;
        }
        if (!met.isRunning()) break;
    }
    needSchedule_ = met.isRunning();  // look again with a newer position
}

// The mark of the step has arrived: its tempo is the base now, and the next one counts from here.
void SpeedTrainer::takeStep(const tickwave::Mark& mark) {
    // If the user's own tempo landed on the same click, tickwave kept it and dropped the step.
    const bool dropped = userChanged_ && mark.microBpm != afterPercent(pendingTempo_, percent_);
    current_ = dropped ? userTempo_ : pendingTempo_;
    lastStepBeat_ = pendingBeat_;
    lastStepPlayed_ = mark.playedFrames;
    pendingBeat_ = -1;
    needSchedule_ = true;
}

void SpeedTrainer::waitForTempo(std::int64_t tempo, const RunView& view) {
    awaitTempo_ = afterPercent(tempo, percent_);
    awaitSince_ = view.frame;
    // If the mark already says it, nothing is coming.
    if (view.count > 0 && view.marks[view.count - 1].microBpm == *awaitTempo_) awaitTempo_.reset();
}

void SpeedTrainer::update(tickwave::Metronome& met, const RunView& view) {
    if (!active_ || view.count == 0) return;

    if (pendingBeat_ >= 0) {
        for (std::size_t i = 0; i < view.count; ++i) {
            const tickwave::Mark& mark = view.marks[i];
            if (mark.state == tickwave::State::Playing && mark.tick >= pendingBeat_ * kTicksPerBeat) {
                takeStep(mark);
                break;
            }
        }
    }

    const Anchor anchor = anchorOf(view);
    const tickwave::Mark& newest = view.marks[view.count - 1];
    const std::int64_t expiry = view.frame - awaitSince_ > 3LL * sampleRate_;
    if (awaitTempo_ && (newest.microBpm == *awaitTempo_ || expiry)) {
        awaitTempo_.reset();
        // Moving a step that is about to sound could make two: leave that one.
        if (pendingBeat_ > anchor.reached + 1) needSchedule_ = true;
    }
    if (awaitPattern_ && (samePattern(newest.pattern, *awaitPattern_) || expiry)) {
        awaitPattern_.reset();
        if (pendingBeat_ > anchor.reached + 1) needSchedule_ = true;
    }
    if (needSchedule_) schedule(met, anchor);
}

void SpeedTrainer::tempoChanged(tickwave::Metronome& met, const RunView& view, std::int64_t tempo) {
    if (!active_) return;
    current_ = userTempo_ = tempo;
    waitForTempo(tempo, view);
    if (pendingBeat_ < 0) {
        needSchedule_ = true;  // it had gone as far as it could; a new tempo may let it go on
        return;
    }
    // The step stays on the same beat, with the new tempo as its base.
    userChanged_ = true;
    if (const auto next = nextTempo()) {
        if (met.setTempoAt(*next, pendingBeat_)) pendingTempo_ = *next;
    } else {
        met.cancelTempoAt();
        pendingBeat_ = -1;
    }
}

void SpeedTrainer::patternChanged(const tickwave::Pattern& pattern) {
    pattern_ = pattern;
    if (active_) awaitPattern_ = pattern;
}

void SpeedTrainer::percentChanged(int percent, const RunView& view) {
    percent_ = percent;
    if (active_) waitForTempo(current_, view);
}

void SpeedTrainer::specChanged(tickwave::Metronome& met, const RunView& view, const SpeedTrainerSpec& spec,
                               std::int64_t tempo) {
    const bool wasActive = active_;
    if (!spec.enabled) {
        spec_ = spec;
        end(met);
        return;
    }
    if (wasActive && spec.shape != spec_.shape) down_ = false;
    spec_ = spec;
    active_ = true;
    if (!wasActive) {
        // Switched on in the middle of a run: it starts from the tempo it is at, counting from now.
        current_ = startTempo_ = userTempo_ = tempo;
        down_ = false;
        const Anchor a = anchorOf(view);
        lastStepBeat_ = std::max<std::int64_t>(a.reached, 0);
        lastStepPlayed_ = a.played;
    }
    needSchedule_ = true;
}

}  // namespace cli
