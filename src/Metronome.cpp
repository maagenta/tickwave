#include "tickwave/Metronome.hpp"

#include "MulDiv.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>
#include <random>
#include <stdexcept>
#include <thread>
#include <utility>

namespace tickwave {

// The shortest version of a sound is as long as the shortest gap between two clicks (ADR-0037).
static_assert(ClickLibrary::kMaxClicksPerSecond * 60 ==
                  Metronome::kMaxTempo / bpm(1) * Pattern::kMaxSubdivisions,
              "kMaxClicksPerSecond must follow kMaxTempo and kMaxSubdivisions");

namespace {

// Positions are kept in ticks, kTicksPerBeat to a beat (Mark.hpp).

// Frames to ticks: frames × kTicksPerBeat × microBpm / (60 000 000 × sampleRate), reduced by
// gcd(720 720, 60 000 000) = 240 to frames × 3003 × microBpm / (250 000 × sampleRate).
constexpr std::int64_t kReduce = std::gcd(kTicksPerBeat, std::int64_t{60000000});
constexpr std::int64_t kTickNum = kTicksPerBeat / kReduce;  // 3003
constexpr std::int64_t kTickDen = 60000000 / kReduce;       // 250 000

// The two dice of Mute bars/beats (ADR-0025).
constexpr std::uint64_t kBarsDie = 1;
constexpr std::uint64_t kBeatsDie = 2;

std::int64_t beatOf(std::int64_t tick) noexcept {
    return tick < 0 ? 0 : tick / kTicksPerBeat;
}

// Ticks in `frames` at a tempo, rounded down. Exact, and no overflow for any run.
std::int64_t framesToTicks(std::int64_t frames, std::int64_t microBpm,
                           std::int64_t sampleRate) noexcept {
    if (frames <= 0) {
        return 0;
    }
    return static_cast<std::int64_t>(detail::mulDiv(static_cast<std::uint64_t>(frames),
                                            static_cast<std::uint64_t>(kTickNum * microBpm),
                                            static_cast<std::uint64_t>(kTickDen * sampleRate)));
}

// splitmix64 (ADR-0025).
std::uint64_t mix(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15u;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9u;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBu;
    return x ^ (x >> 31);
}

// 0..9999. The same seed, die, preset and number always give the same roll, and keep no state.
std::int64_t roll(std::uint64_t seed, std::uint64_t die, std::int64_t preset,
                  std::int64_t n) noexcept {
    const std::uint64_t h = mix(seed ^ mix(die ^ mix(static_cast<std::uint64_t>(preset) ^
                                                     mix(static_cast<std::uint64_t>(n)))));
    return static_cast<std::int64_t>(h % 10000);
}

// A new seed for a run with none given. Control thread only: std::random_device can take a while.
// Mixed with the clock and a count, against a device that returns a fixed sequence.
std::uint64_t drawSeed() noexcept {
    static std::atomic<std::uint64_t> draws{0};
    std::uint64_t seed = mix(static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    seed ^= mix(draws.fetch_add(1, std::memory_order_relaxed));
    try {
        std::random_device device;
        seed ^= (static_cast<std::uint64_t>(device()) << 32) ^ device();
    } catch (...) {
        // No random device here: the clock and the count are enough to differ from run to run.
    }
    return mix(seed);
}

bool samePattern(const Pattern& a, const Pattern& b) noexcept {
    if (a.getBeats() != b.getBeats()) {
        return false;
    }
    for (int beat = 0; beat < a.getBeats(); ++beat) {
        const int subs = a.getSubdivisions(beat);
        if (subs != b.getSubdivisions(beat)) {
            return false;
        }
        for (int s = 0; s < subs; ++s) {
            if (a.getSounds(beat, s) != b.getSounds(beat, s)) {
                return false;
            }
        }
    }
    return true;
}

bool validTempo(std::int64_t tempo) noexcept {
    return tempo >= Metronome::kMinTempo && tempo <= Metronome::kMaxTempo;
}

bool validCountIn(const CountIn& c) noexcept {
    return c.n >= Metronome::kMinCountIn && c.n <= Metronome::kMaxCountIn;
}

bool validTimer(const Timer& t) noexcept {
    return t.bars >= Metronome::kMinTimerBars && t.bars <= Metronome::kMaxTimerBars &&
           t.seconds >= 0 && t.seconds <= Metronome::kMaxTimerSeconds;
}

bool validMuteBars(int n) noexcept {
    return n >= Metronome::kMinMuteBars && n <= Metronome::kMaxMuteBars;
}

bool validRandomMute(const RandomMute& r) noexcept {
    const int over = r.increaseOverSeconds;
    return r.percent >= Metronome::kMinMutePercent && r.percent <= Metronome::kMaxMutePercent &&
           r.percent % Metronome::kMutePercentStep == 0 &&
           (over == 0 || over == 30 || over == 60 || over == 120 || over == 300);
}

bool validMute(const MuteSpec& m) noexcept {
    return validMuteBars(m.regularBars.playBars) && validMuteBars(m.regularBars.muteBars) &&
           validRandomMute(m.randomBars) && validRandomMute(m.randomBeats);
}

bool validVolume(int percent) noexcept {
    return percent >= Metronome::kMinVolume && percent <= Metronome::kMaxVolume;
}

float gainOf(int percent) noexcept {
    return static_cast<float>(percent) / 100.0f;
}

std::size_t indexOf(ClickType type) noexcept {
    return static_cast<std::size_t>(type);
}

// The soft limiter: as it is up to the knee, then bent towards 1.0 along a tanh that leaves the
// knee at the same slope. Never past ±1.0; a NaN, which only an unchecked gain can bring, is 0.
float limit(float x) noexcept {
    const float a = std::fabs(x);
    if (a <= Metronome::kLimiterKnee) {
        return x;
    }
    if (std::isnan(a)) {
        return 0.0f;
    }
    constexpr float kRoom = 1.0f - Metronome::kLimiterKnee;
    const float bent = Metronome::kLimiterKnee + kRoom * std::tanh((a - Metronome::kLimiterKnee) / kRoom);
    return std::copysign(std::min(bent, 1.0f), x);
}

}  // namespace

std::int64_t Metronome::ticksToFrames(std::int64_t ticks, std::int64_t microBpm,
                                       std::int64_t sampleRate) noexcept {
    // The exact value is ticks * P / (kTicksPerBeat * microBpm), where P = 60 * sampleRate * 1e6.
    // It is split into whole beats and the rest so that no intermediate value overflows.
    const std::int64_t perMicroBpm = 60 * sampleRate * 1000000;  // P
    const std::int64_t whole = perMicroBpm / microBpm;
    const std::int64_t part = perMicroBpm % microBpm;
    const std::int64_t beats = ticks / kTicksPerBeat;
    const std::int64_t rest = ticks % kTicksPerBeat;

    // beats * part / microBpm, split into a quotient and a remainder.
    const std::int64_t scaled = beats * part;
    const std::int64_t carry = scaled / microBpm;
    const std::int64_t left = scaled % microBpm;

    // The fractional part of the result. Both terms stay below 2^63.
    const std::int64_t fraction =
        (left * kTicksPerBeat + rest * perMicroBpm) / (kTicksPerBeat * microBpm);

    return beats * whole + carry + fraction;
}

// ---- Control thread ----

bool Metronome::setTempo(std::int64_t tempo) noexcept {
    if (!validTempo(tempo)) {
        return false;
    }
    requestedMicroBpm_ = tempo;
    settings_.tempo = tempo;
    settings_.tempoOp = ++ops_;
    publishSettings();
    return true;
}

bool Metronome::setTempoPercent(int percent) noexcept {
    if (percent < kMinTempoPercent || percent > kMaxTempoPercent) {
        return false;
    }
    tempoPercent_ = percent;
    settings_.percent = percent;
    settings_.percentOp = ++ops_;
    publishSettings();
    return true;
}

std::int64_t Metronome::afterPercent(std::int64_t tempo, int percent) const noexcept {
    // At most 900 000 000 × 200: far inside int64.
    return std::clamp(tempo * percent / 100, kMinTempo, kMaxTempo);
}

std::int64_t Metronome::getTempoAfterPercent() const noexcept {
    return afterPercent(requestedMicroBpm_, tempoPercent_);
}

void Metronome::setPattern(const Pattern& pattern) noexcept {
    requestedPattern_ = pattern;
    settings_.pattern = pattern;
    settings_.patternOp = ++ops_;
    publishSettings();
}

std::shared_ptr<const ClickLibrary> Metronome::prepare(const SoundSet& sound) {
    // What the last setSound() and the last preview prepared can be taken again (ADR-0031 item
    // 3). Copied under the lock; the work is done outside it, so play() never waits for it.
    std::shared_ptr<const ClickLibrary> prepared;
    std::shared_ptr<const ClickLibrary> previewed;
    {
        const std::lock_guard<std::mutex> lock(soundMutex_);
        prepared = prepared_;
        previewed = previewHeld_;
    }
    return std::make_shared<const ClickLibrary>(
        sound, std::initializer_list<const ClickLibrary*>{prepared.get(), previewed.get()});
}

void Metronome::handOver(const SoundSet& sound, std::shared_ptr<const ClickLibrary> prepared) {
    // The next play() takes it. A run that is playing keeps the one it took. The one replaced is
    // let go here, after the lock, on this thread: never in render().
    std::shared_ptr<const ClickLibrary> old;
    SoundSet oldSound;
    {
        const std::lock_guard<std::mutex> lock(soundMutex_);
        old = std::exchange(prepared_, std::move(prepared));
        oldSound = std::exchange(sound_, sound);
    }
}

void Metronome::setSound(const SoundSet& sound) {
    // Every length of every sound, here and not at play() (ADR-0037). Throws before anything
    // changes if the sound is invalid.
    const std::lock_guard<std::mutex> one(prepareMutex_);
    handOver(sound, prepare(sound));
}

bool Metronome::setSound(const SoundSet& sound, std::span<const std::uint8_t> saved) {
    const std::lock_guard<std::mutex> one(prepareMutex_);
    std::shared_ptr<const ClickLibrary> restored = ClickLibrary::restore(sound, saved);
    const bool used = restored != nullptr;
    handOver(sound, used ? std::move(restored) : prepare(sound));
    return used;
}

std::vector<std::uint8_t> Metronome::savePrepared() const {
    std::shared_ptr<const ClickLibrary> prepared;
    {
        const std::lock_guard<std::mutex> lock(soundMutex_);
        prepared = prepared_;
    }
    return prepared->save();
}

SoundSet Metronome::getSound() const {
    const std::lock_guard<std::mutex> lock(soundMutex_);
    return sound_;
}

bool Metronome::setCountIn(CountInUnit unit, int n) noexcept {
    const CountIn next{.enabled = true, .unit = unit, .n = n};
    if (!validCountIn(next)) {
        return false;
    }
    countIn_ = next;
    return true;
}

void Metronome::setCountIn(bool enabled) noexcept {
    countIn_.enabled = enabled;
}

bool Metronome::setTimer(const Timer& timer) noexcept {
    if (!validTimer(timer)) {
        return false;
    }
    timer_ = timer;
    return true;
}

bool Metronome::setMute(const MuteSpec& mute) noexcept {
    if (!validMute(mute)) {
        return false;
    }
    mute_ = mute;
    settings_.mute = mute;
    settings_.muteOp = ++ops_;
    publishSettings();
    return true;
}

bool Metronome::setTempoAt(std::int64_t tempo, std::int64_t beat) noexcept {
    // The audio thread says which beat it has reached; a step for it or an earlier one would
    // never land where it was asked for.
    if (!validTempo(tempo) || !isRunning() || beat <= lastBeat_.load(std::memory_order_acquire)) {
        return false;
    }
    settings_.hasStep = true;
    settings_.stepTempo = tempo;
    settings_.stepBeat = beat;
    settings_.stepOp = ++ops_;
    publishSettings();
    return true;
}

void Metronome::cancelTempoAt() noexcept {
    settings_.hasStep = false;
    settings_.stepOp = ++ops_;
    publishSettings();
}

bool Metronome::setMasterVolume(int percent) noexcept {
    if (!validVolume(percent)) {
        return false;
    }
    mix_.master = percent;
    mixBox_.publish(mix_);
    return true;
}

bool Metronome::setMixerFader(ClickType type, int percent) noexcept {
    if (!validVolume(percent)) {
        return false;
    }
    mix_.fader[indexOf(type)] = percent;
    mixBox_.publish(mix_);
    return true;
}

int Metronome::getMixerFader(ClickType type) const noexcept {
    return mix_.fader[indexOf(type)];
}

void Metronome::publishSettings() noexcept {
    // The whole configuration at once: the audio thread takes it at its next block and applies
    // only the values whose number changed.
    settingsBox_.publish(settings_);
}

bool Metronome::startPreset(const Preset& preset, At when) noexcept {
    if (!validTempo(preset.tempo) || !validCountIn(preset.countIn) ||
        !validTimer(preset.timer) || !validMute(preset.mute)) {
        return false;
    }
    // What the getters and the next play() use. The setters' copy is left alone: a setter
    // changes what is sounding, never the preset waiting.
    requestedPattern_ = preset.pattern;
    requestedMicroBpm_ = preset.tempo;
    countIn_ = preset.countIn;
    timer_ = preset.timer;
    mute_ = preset.mute;
    if (isRunning()) {
        presetBox_.publish(PendingPreset{.preset = preset, .at = when, .op = ++ops_});
    }
    return true;
}

void Metronome::cancelPending() noexcept {
    // Through the same handoff as startPreset, so the audio thread sees them in order: the
    // newest of the two is what it takes, and a cancel after a startPreset wins.
    if (isRunning()) {
        presetBox_.publish(PendingPreset{.cancel = true});
    }
}

std::optional<std::uint64_t> Metronome::getMuteSeed() const noexcept {
    if (!hasSeed_.load(std::memory_order_acquire)) {
        return std::nullopt;
    }
    return seed_.load(std::memory_order_relaxed);
}

void Metronome::adoptSeed(std::uint64_t seed) noexcept {
    muteSeed_ = seed;
    seed_.store(seed, std::memory_order_relaxed);
    hasSeed_.store(true, std::memory_order_release);
}

bool Metronome::preview(const SoundSet& sound, ClickType type) {
    return startPreview(sound, &type, 1);
}

bool Metronome::previewSet(const SoundSet& sound) {
    constexpr ClickType kAll[3] = {ClickType::Accent, ClickType::Beat, ClickType::Subdivision};
    return startPreview(sound, kAll, 3);
}

bool Metronome::startPreview(const SoundSet& sound, const ClickType* types, std::size_t count) {
    if (isRunning() || isPaused()) {
        return false;  // a preview never sounds over a run (ADR-0023)
    }
    std::shared_ptr<const ClickLibrary> clicks;
    try {
        clicks = prepare(sound);
    } catch (const std::invalid_argument&) {
        return false;
    }

    // The sounds one after another, each in the longest length that ends before the next.
    PreviewVoice voices[3];
    const std::int64_t gap = std::int64_t{clicks->getSampleRate()} * kPreviewSetGapMs / 1000;
    for (std::size_t i = 0; i < count; ++i) {
        voices[i].type = types[i];
        voices[i].start = static_cast<std::int64_t>(i) * gap;
        voices[i].version = i + 1 < count ? clicks->versionFor(types[i], gap) : 0;
    }

    // The swap (ADR-0023 item 8). Once render() is not mixing, it leaves the preview alone until
    // `swapping_` is cleared, so these can be written here.
    swapping_.store(true);
    while (mixing_.load()) {
        std::this_thread::yield();
    }
    previewClicks_ = clicks.get();
    std::copy(voices, voices + count, previewVoices_);
    previewCount_ = count;
    previewPos_ = 0;
    previewRate_ = clicks->getSampleRate();
    previewing_.store(true, std::memory_order_release);
    swapping_.store(false);

    // render() no longer reads the sound before: it is let go here, on this thread.
    std::shared_ptr<const ClickLibrary> old;
    {
        const std::lock_guard<std::mutex> lock(soundMutex_);
        old = std::exchange(previewHeld_, std::move(clicks));
    }
    return true;
}

void Metronome::play() {
    // The sound setSound() prepared last; the one the last run played is let go here, on the
    // control thread, never in render().
    std::shared_ptr<const ClickLibrary> next;
    {
        const std::lock_guard<std::mutex> lock(soundMutex_);
        next = prepared_;
    }
    std::shared_ptr<const ClickLibrary> old = std::exchange(clicks_, std::move(next));
    sampleRate_ = clicks_->getSampleRate();
    mixRate_ = clicks_->getSampleRate();
    adoptSeed(mute_.seed ? *mute_.seed : drawSeed());

    // play() cuts a preview (ADR-0023). render() is not running, so nothing is mixing it.
    previewCount_ = 0;
    previewing_.store(false, std::memory_order_release);
    previewWasActive_ = false;

    // The volume and the faders as they are now, with no ramp: nothing was sounding.
    seenMix_ = mixBox_.getPublished();
    master_.snap(gainOf(mix_.master));
    for (std::size_t k = 0; k < 3; ++k) {
        fader_[k].snap(gainOf(mix_.fader[k]));
    }

    // What was requested before play() is what it plays: nothing waiting is applied twice, and
    // no preset waiting from an earlier run starts.
    seenSettings_ = settingsBox_.getPublished();
    seenTempoOp_ = settings_.tempoOp;
    seenPercentOp_ = settings_.percentOp;
    seenPatternOp_ = settings_.patternOp;
    seenMuteOp_ = settings_.muteOp;
    seenStepOp_ = settings_.stepOp;  // a step from an earlier run never lands in this one
    hasStep_ = false;
    userTempoHeld_ = false;
    seenPresets_ = presetBox_.getPublished();
    presetOp_ = ops_;
    hasPending_ = false;
    percent_ = tempoPercent_;

    blockStart_ = 0;
    pausedFrames_ = 0;
    voiceCount_ = 0;
    paused_.store(false, std::memory_order_relaxed);
    ended_.store(false, std::memory_order_relaxed);
    wasPaused_ = false;
    preset_ = 0;
    runPlayedBase_ = 0;
    bar1Known_ = false;
    marks_.clear();

    Preset first{.pattern = requestedPattern_,
                 .tempo = requestedMicroBpm_,
                 .countIn = countIn_,
                 .timer = timer_,
                 .mute = mute_};
    first.mute.seed.reset();  // already adopted above
    beginPreset(first, 0);
    running_ = true;
}

void Metronome::pause() noexcept {
    // Only a flag: render() keeps the position while it is set. Nothing to pause when
    // stopped, and play() and stop() clear it anyway.
    if (isRunning()) {
        paused_.store(true, std::memory_order_release);
    }
}

void Metronome::resume() noexcept {
    paused_.store(false, std::memory_order_release);
}

void Metronome::stop() noexcept {
    if (running_ && !ended_.load(std::memory_order_relaxed)) {
        writeMarkAt(blockStart_, State::Ended);
    }
    running_ = false;
    paused_.store(false, std::memory_order_relaxed);
    ended_.store(false, std::memory_order_relaxed);
    hasPending_ = false;
    hasStep_ = false;
    voiceCount_ = 0;
}

std::size_t Metronome::marks(Mark* out, std::size_t max) const noexcept {
    return marks_.copyNewest(out, max);
}

// ---- Audio thread ----

void Metronome::takeSettings() noexcept {
    Settings s;
    if (!settingsBox_.take(seenSettings_, s)) {
        return;  // nothing new, or being written: the next block takes it
    }
    // A value set before the preset in force started is not applied: the preset replaced it.
    bool tempoMoved = false;
    if (s.tempoOp != seenTempoOp_) {
        seenTempoOp_ = s.tempoOp;
        if (s.tempoOp > presetOp_) {
            baseMicroBpm_ = s.tempo;
            tempoMoved = true;
        }
    }
    if (s.percentOp != seenPercentOp_) {
        seenPercentOp_ = s.percentOp;
        percent_ = s.percent;  // not part of a preset: it always applies
        tempoMoved = true;
    }
    if (tempoMoved) {
        const std::int64_t tempo = afterPercent(baseMicroBpm_, percent_);
        heldMicroBpm_ = tempo != microBpm_ ? tempo : 0;
        userTempoHeld_ = true;  // a step that lands on the next click gives way to it
    }
    if (s.patternOp != seenPatternOp_) {
        seenPatternOp_ = s.patternOp;
        if (s.patternOp > presetOp_) {
            hasHeldPattern_ = !samePattern(s.pattern, pattern_);
            if (hasHeldPattern_) {
                heldPattern_ = s.pattern;
            }
        }
    }
    if (s.muteOp != seenMuteOp_) {
        seenMuteOp_ = s.muteOp;
        if (s.muteOp > presetOp_) {
            applyMute(s.mute);
        }
    }
    if (s.stepOp != seenStepOp_) {
        seenStepOp_ = s.stepOp;
        if (s.stepOp > presetOp_) {  // beats asked for in an earlier preset count from its bar 1
            hasStep_ = s.hasStep;
            stepTempo_ = s.stepTempo;
            stepBeat_ = s.stepBeat;
        }
    }
}

void Metronome::takePreset() noexcept {
    PendingPreset next;
    if (presetBox_.take(seenPresets_, next)) {
        if (next.cancel) {
            hasPending_ = false;  // withdrawn: the one waiting, if any, never starts
        } else {
            pending_ = next;  // one slot: it replaces the one waiting
            hasPending_ = true;
        }
    }
}

void Metronome::applyMute(const MuteSpec& next) noexcept {
    const MuteSpec was = muteInForce_;
    muteInForce_ = next;
    if (next.seed) {
        adoptSeed(*next.seed);  // used from the next bar or beat
    }

    // Switched off, or unticked: what it silenced sounds again at the next click. Switched on,
    // or changed: from the next bar or beat, as the dice are rolled where each one begins.
    const bool regularWas = was.enabled && was.regularBars.enabled;
    const bool regularNow = next.enabled && next.regularBars.enabled;
    if (!regularNow) {
        regularSilent_ = false;
    } else if (!regularWas || was.regularBars.playBars != next.regularBars.playBars ||
               was.regularBars.muteBars != next.regularBars.muteBars) {
        regularRestart_ = true;  // its N bars first, from the next bar
    }

    const bool barsWas = was.enabled && was.randomBars.enabled;
    const bool barsNow = next.enabled && next.randomBars.enabled;
    if (!barsNow) {
        barsSilent_ = false;
    } else if (!barsWas ||
               was.randomBars.increaseOverSeconds != next.randomBars.increaseOverSeconds) {
        barsRiseRestart_ = true;  // Increase over rises again from 0 %, from the next bar
    }

    const bool beatsWas = was.enabled && was.randomBeats.enabled;
    const bool beatsNow = next.enabled && next.randomBeats.enabled;
    if (!beatsNow) {
        beatsSilent_ = false;
    } else if (!beatsWas ||
               was.randomBeats.increaseOverSeconds != next.randomBeats.increaseOverSeconds) {
        beatsRiseRestart_ = true;
    }
}

void Metronome::beginPreset(const Preset& preset, std::int64_t frame) noexcept {
    // The run's played frames go on; the preset's start again (ADR-0020 item 8).
    runPlayedBase_ += playedAt(frame);
    ++preset_;

    pattern_ = preset.pattern;
    hasHeldPattern_ = false;
    baseMicroBpm_ = preset.tempo;
    microBpm_ = afterPercent(baseMicroBpm_, percent_);  // the tempo % stays as it is
    heldMicroBpm_ = 0;

    countInBar_ = pattern_.getBeats();
    countInAccents_ = preset.countIn.unit == CountInUnit::Bars;
    countInBeats_ = !preset.countIn.enabled ? 0
                    : countInAccents_       ? preset.countIn.n * countInBar_
                                            : preset.countIn.n;

    timerInForce_ = preset.timer;
    timerReached_ = false;

    // A step counts its beat from bar 1 of the preset it was asked in: one that waits is dropped.
    hasStep_ = false;
    lastBeat_.store(-countInBeats_ - 1, std::memory_order_release);

    // Mute bars/beats from bar 1 of the preset: the cycle and every rise start there.
    muteInForce_ = preset.mute;
    if (preset.mute.seed) {
        adoptSeed(*preset.mute.seed);  // with none, the run keeps its seed
    }
    regularStartBar_ = 0;
    regularRestart_ = false;
    barsRiseStart_ = 0;
    barsRiseRestart_ = false;
    beatsRiseStart_ = 0;
    beatsRiseRestart_ = false;
    regularSilent_ = false;
    barsSilent_ = false;
    beatsSilent_ = false;

    originBeat_ = countInBeats_;  // bar 1 starts after the count-in
    originBar_ = 0;
    prevTick_ = -1;
    prevFrame_ = frame;
    anchorTick_ = 0;
    anchorFrame_ = frame;
    bar1Known_ = countInBeats_ == 0;
    bar1Frame_ = frame;

    // With no count-in, bar 1 starts here, and the mark says whether Mute bars/beats silences it.
    muted_ = bar1Known_ && decideMute(plan());
    writeMark(frame, wasPaused_ ? State::Paused : State::Playing, 0);
}

void Metronome::beginPending(std::int64_t frame) noexcept {
    hasPending_ = false;
    presetOp_ = pending_.op;
    beginPreset(pending_.preset, frame);
}

void Metronome::Ramp::moveTo(float to, std::size_t frames) noexcept {
    if (to == target) {
        return;  // already going there, or there
    }
    target = to;
    left = std::max<std::size_t>(1, frames);
}

void Metronome::Ramp::advance(std::size_t frames) noexcept {
    if (left == 0) {
        return;
    }
    if (frames >= left) {
        current = target;
        left = 0;
        return;
    }
    current += (target - current) * (static_cast<float>(frames) / static_cast<float>(left));
    left -= frames;
}

void Metronome::render(float* dst, std::size_t frames) noexcept {
    if (dst == nullptr) {
        return;
    }
    std::fill(dst, dst + frames, 0.0f);

    // Held for the whole block: preview() waits for it to be cleared before it swaps the sound
    // of the preview, and while it swaps, this block leaves the preview alone (ADR-0023 item 8).
    mixing_.store(true);
    const bool previewFree = !swapping_.load();
    if (!running_ && previewFree && previewCount_ > 0) {
        mixRate_ = previewRate_;
    }
    takeMix();
    if (running_ && clicks_) {
        renderRun(dst, frames);
    }
    if (previewFree) {
        mixPreview(dst, frames);
    }
    finish(dst, frames);
    mixing_.store(false);
}

void Metronome::takeMix() noexcept {
    MixSettings m;
    const bool changed = mixBox_.take(seenMix_, m);
    if (!running_ && !previewWasActive_) {
        // Nothing was sounding: the new gains can be taken at once, with no pop to hide.
        if (changed) {
            master_.snap(gainOf(m.master));
            for (std::size_t k = 0; k < 3; ++k) {
                fader_[k].snap(gainOf(m.fader[k]));
            }
        }
        return;
    }
    if (changed) {
        const auto ramp = static_cast<std::size_t>(static_cast<float>(mixRate_) * kGainRampMs / 1000.0f);
        master_.moveTo(gainOf(m.master), ramp);
        for (std::size_t k = 0; k < 3; ++k) {
            fader_[k].moveTo(gainOf(m.fader[k]), ramp);
        }
    }
}

void Metronome::renderRun(float* dst, std::size_t frames) noexcept {
    const auto n = static_cast<std::int64_t>(frames);
    block_ = dst;  // for the clicks that a new click cuts inside this block (addClick)
    blockFrames_ = frames;

    if (ended_.load(std::memory_order_relaxed)) {
        // The timer ended the run: the clicks that were sounding finish, and nothing new sounds.
        mixVoices(dst, frames);
        blockStart_ += n;
        return;
    }

    takeSettings();
    takePreset();

    if (paused_.load(std::memory_order_acquire)) {
        if (!wasPaused_) {
            wasPaused_ = true;
            writeMarkAt(blockStart_, State::Paused);
        }
        // A pending preset waits, unless it is for now: then it is put at its start, paused.
        if (hasPending_ && pending_.at == At::Now) {
            beginPending(blockStart_);
        }
        // The clicks that were sounding finish, and nothing new is scheduled. The voices step
        // back by the block instead of blockStart_ stepping forward, so the position stays
        // where it was and resume() goes on from it.
        mixVoices(dst, frames);
        for (std::size_t i = 0; i < voiceCount_; ++i) {
            voices_[i].frame -= n;
        }
        pausedFrames_ += n;
        return;
    }
    if (wasPaused_) {
        wasPaused_ = false;
        writeMarkAt(blockStart_, State::Playing);
    }
    if (hasPending_ && pending_.at == At::Now) {
        beginPending(blockStart_);
    }
    // A change taken in this block that makes the next click sound later than the marks would
    // reach it is said at once, so whoever follows the sound waits for that click (C20).
    if (!holding_ && holdTick() != kNoHold) {
        writeMarkAt(blockStart_, State::Playing);
    }

    schedule(blockStart_ + n);
    mixVoices(dst, frames);
    blockStart_ += n;
}

void Metronome::mixPreview(float* dst, std::size_t frames) noexcept {
    if (previewCount_ == 0 || previewClicks_ == nullptr) {
        previewWasActive_ = false;
        return;
    }
    const ClickLibrary& clicks = *previewClicks_;
    std::int64_t end = 0;
    for (std::size_t i = 0; i < previewCount_; ++i) {
        const PreviewVoice& v = previewVoices_[i];
        clicks.mixClick(dst, frames, static_cast<std::ptrdiff_t>(v.start - previewPos_), v.type,
                        v.version, kNoCut, fader_[indexOf(v.type)].forBlock());
        end = std::max(end, v.start + static_cast<std::int64_t>(clicks.getLength(v.type, v.version)));
    }
    previewPos_ += static_cast<std::int64_t>(frames);
    if (previewPos_ >= end) {
        previewCount_ = 0;
        previewing_.store(false, std::memory_order_release);
    }
    previewWasActive_ = previewCount_ > 0;
}

void Metronome::finish(float* dst, std::size_t frames) noexcept {
    // The master volume, then the limiter (ENGINE §5). Then every ramp moves on by the block.
    const GainRamp master = master_.forBlock();
    if (master.frames == 0 && master.to == 1.0f) {
        for (std::size_t j = 0; j < frames; ++j) {
            dst[j] = limit(dst[j]);
        }
    } else {
        for (std::size_t j = 0; j < frames; ++j) {
            dst[j] = limit(dst[j] * master.at(j));
        }
    }
    master_.advance(frames);
    for (Ramp& f : fader_) {
        f.advance(frames);
    }
}

void Metronome::schedule(std::int64_t blockEnd) noexcept {
    for (;;) {
        const Plan p = plan();

        // A timer in seconds ends at its exact frame, even in the middle of a bar, unless a
        // preset is pending: then that preset starts at the end of the bar.
        const Timer& timer = timerInForce_;
        if (!timerReached_ && bar1Known_ && timer.enabled && timer.unit == TimerUnit::Time &&
            timer.seconds > 0) {
            const std::int64_t end = bar1Frame_ + timer.seconds * sampleRate_;
            if (end <= p.frame) {
                if (end >= blockEnd) {
                    return;
                }
                if (!hasPending_) {
                    endRun(end, tickAt(end));
                    return;
                }
                timerReached_ = true;
            }
        }
        if (p.frame >= blockEnd) {
            return;
        }

        if (p.barStart) {
            // A timer in bars ends where its last bar ends.
            const bool timerHere = timerReached_ || (timer.enabled &&
                                                     timer.unit == TimerUnit::Bars &&
                                                     p.bar >= timer.bars);
            if (hasPending_ && (pending_.at != At::EndOfPreset || timerHere)) {
                // The new preset's first click takes the place of this downbeat.
                beginPending(p.frame);
                continue;
            }
            if (timerHere) {
                applyPlan(p);
                endRun(p.frame, p.tick);
                return;
            }
        }
        commit(p);
    }
}

Metronome::Plan Metronome::plan() const noexcept {
    Plan p;

    // A new pattern applies to the next click, its bars counted from the start of the bar that
    // is sounding (ADR-0017). During the count-in no bar is sounding: it starts at bar 1.
    const Pattern* pattern = &pattern_;
    p.origin = originBeat_;
    p.originBar = originBar_;
    if (hasHeldPattern_) {
        p.newPattern = true;
        pattern = &heldPattern_;
        const std::int64_t beat = beatOf(prevTick_);
        if (beat >= countInBeats_) {
            const std::int64_t oldBeats = pattern_.getBeats();
            const std::int64_t bars = (beat - originBeat_) / oldBeats;
            p.origin = originBeat_ + bars * oldBeats;
            p.originBar = originBar_ + bars;
        }
    }

    const Click click = nextClickAfter(prevTick_, *pattern, p.origin);
    p.tick = click.tick;
    p.bits = click.bits;
    p.beat = click.tick / kTicksPerBeat;
    p.beatStart = click.tick % kTicksPerBeat == 0;
    p.countIn = p.beat < countInBeats_;
    if (!p.countIn) {
        const std::int64_t beats = pattern->getBeats();
        p.bar = p.originBar + (p.beat - p.origin) / beats;
        p.barStart = p.beatStart && (p.beat - p.origin) % beats == 0;
    }

    // A new tempo applies to the next click. The gap from the previous click uses the new
    // tempo, and the click cannot be earlier than the current block.
    p.anchorFrame = anchorFrame_;
    p.anchorTick = anchorTick_;
    p.microBpm = microBpm_;
    std::int64_t newMicroBpm = heldMicroBpm_;

    // The speed trainer's step lands on the first click of its beat, counted from bar 1, or of
    // the first beat after it if that has gone by. The user's own tempo, set for this same
    // click, wins: the step is dropped (ENGINE §9).
    if (hasStep_ && p.beatStart && !p.countIn && p.beat - countInBeats_ >= stepBeat_) {
        if (userTempoHeld_) {
            p.dropStep = true;
        } else {
            p.takeStep = true;
            newMicroBpm = afterPercent(stepTempo_, percent_);
        }
    }
    if (newMicroBpm != 0) {
        const std::int64_t gap =
            prevTick_ < 0 ? 0 : ticksToFrames(click.tick - prevTick_, newMicroBpm, sampleRate_);
        p.newTempo = true;
        p.anchorFrame = std::max(prevFrame_ + gap, blockStart_);
        p.anchorTick = click.tick;
        p.microBpm = newMicroBpm;
    }
    p.frame = p.anchorFrame + ticksToFrames(click.tick - p.anchorTick, p.microBpm, sampleRate_);
    return p;
}

void Metronome::applyPlan(const Plan& p) noexcept {
    if (p.newPattern) {
        pattern_ = heldPattern_;
        hasHeldPattern_ = false;
        originBeat_ = p.origin;
        originBar_ = p.originBar;
    }
    if (p.newTempo) {
        anchorFrame_ = p.anchorFrame;
        anchorTick_ = p.anchorTick;
        microBpm_ = p.microBpm;
        heldMicroBpm_ = 0;
    }
    if (p.takeStep) {
        baseMicroBpm_ = stepTempo_;  // as setTempo() does: the tempo % applies on top
    }
    if (p.takeStep || p.dropStep) {
        hasStep_ = false;
    }
    userTempoHeld_ = false;  // whatever the user set has had its click
}

void Metronome::commit(const Plan& p) noexcept {
    // A step always writes its mark, even to the tempo that was sounding: the app waits for it to
    // plan the next one (ADR-0022).
    bool mark = p.newPattern || p.takeStep || (p.newTempo && p.microBpm != microBpm_);
    // The click a mark held the position back for: from here the position moves again (C20).
    mark = mark || holding_;
    applyPlan(p);
    lastBeat_.store(p.beat - countInBeats_, std::memory_order_release);

    bool silent = false;
    if (!p.countIn) {
        if (!bar1Known_) {  // bar 1 after a count-in
            bar1Known_ = true;
            bar1Frame_ = p.frame;
            mark = true;
        }
        silent = decideMute(p);
    }
    if (silent != muted_) {
        muted_ = silent;
        mark = true;
    }
    prevTick_ = p.tick;
    prevFrame_ = p.frame;
    // The next click already sounds later than the tempo in force would put it (a step down
    // waiting for it): this click's mark says so (C20).
    mark = mark || holdTick() != kNoHold;
    if (mark) {
        writeMark(p.frame, State::Playing, p.tick);
    }
    if (silent) {
        return;
    }

    // One click can play several sounds at the same moment. Their sum is not limited here: the
    // limiter keeps the output within full scale (finish()).
    if (p.bits != 0) {
        addClick(p.bits, p.frame, gapAfter(p), p.countIn);
    }
}

bool Metronome::decideMute(const Plan& p) noexcept {
    // Each bar and each beat is decided as it begins; the subdivisions follow their beat.
    // The count-in never reaches here.
    const MuteSpec& m = muteInForce_;
    const std::int64_t played = p.frame - bar1Frame_;
    if (p.barStart) {
        if (regularRestart_) {
            regularStartBar_ = p.bar;
            regularRestart_ = false;
        }
        if (barsRiseRestart_) {
            barsRiseStart_ = played;
            barsRiseRestart_ = false;
        }
        const RegularMute& regular = m.regularBars;
        regularSilent_ = m.enabled && regular.enabled &&
                         (p.bar - regularStartBar_) % (regular.playBars + regular.muteBars) >=
                             regular.playBars;
        barsSilent_ = m.enabled && m.randomBars.enabled &&
                      roll(muteSeed_, kBarsDie, preset_, p.bar) <
                          chance(m.randomBars, played - barsRiseStart_);
    }
    if (p.beatStart) {
        if (beatsRiseRestart_) {
            beatsRiseStart_ = played;
            beatsRiseRestart_ = false;
        }
        beatsSilent_ = m.enabled && m.randomBeats.enabled &&
                       roll(muteSeed_, kBeatsDie, preset_, p.beat - countInBeats_) <
                           chance(m.randomBeats, played - beatsRiseStart_);
    }
    return regularSilent_ || barsSilent_ || beatsSilent_;
}

std::int64_t Metronome::chance(const RandomMute& mode, std::int64_t played) const noexcept {
    // In hundredths of a percent: 20 % is 2000. With Increase over, a straight rise to it from
    // 0 % over that much played time.
    const std::int64_t full = std::int64_t{mode.percent} * 100;
    if (mode.increaseOverSeconds == 0) {
        return full;
    }
    const std::int64_t span = std::int64_t{mode.increaseOverSeconds} * sampleRate_;
    return full * std::clamp<std::int64_t>(played, 0, span) / span;
}

void Metronome::endRun(std::int64_t frame, std::int64_t tick) noexcept {
    writeMark(frame, State::Ended, tick);
    hasPending_ = false;
    ended_.store(true, std::memory_order_release);
}

Metronome::Click Metronome::nextClickAfter(std::int64_t last, const Pattern& pattern,
                                           std::int64_t origin) const noexcept {
    // The first click strictly after `last`. It is at most one beat away, so the loop ends
    // within two beats.
    for (std::int64_t beat = beatOf(last);; ++beat) {
        if (beat < countInBeats_) {
            const std::int64_t tick = beat * kTicksPerBeat;
            if (tick > last) {
                const bool accent = countInAccents_ && beat % countInBar_ == 0;
                return Click{tick, accent ? Pattern::kAccentBit : Pattern::kBeatBit};
            }
            continue;
        }
        const int cell = static_cast<int>((beat - origin) % pattern.getBeats());
        const int subs = pattern.getSubdivisions(cell);
        for (int s = 0; s < subs; ++s) {
            const std::int64_t tick = beat * kTicksPerBeat + s * (kTicksPerBeat / subs);
            if (tick > last) {
                return Click{tick, pattern.getSounds(cell, s)};
            }
        }
    }
}

std::int64_t Metronome::tickAt(std::int64_t frame) const noexcept {
    // Between two clicks, the position moves at the tempo in force from the last one, and does
    // not reach the next click before it sounds. When a change taken since moves that click later,
    // it does not reach the next cell of the pattern in force either (C20).
    if (prevTick_ < 0) {
        return 0;  // nothing has sounded yet: the preset is at its start
    }
    const Plan next = plan();
    std::int64_t last = std::max(prevTick_, next.tick);
    if (frame < next.frame) {
        const std::int64_t cell = nextClickAfter(prevTick_, pattern_, originBeat_).tick;
        last = std::max(prevTick_, std::min(next.tick, cell) - 1);
    }
    const std::int64_t tick =
        anchorTick_ + framesToTicks(frame - anchorFrame_, microBpm_, sampleRate_);
    return std::clamp(tick, prevTick_, last);
}

std::int64_t Metronome::holdTick() const noexcept {
    // The marks move the position at `microBpm_` through `pattern_`. When the next click, as it is
    // planned now, sounds later than that reaches the next cell after the last click, a change
    // taken since has moved it (a slower tempo, a step down, fewer cells): the position waits
    // before that cell until the click writes its own mark (C20). Otherwise kNoHold.
    if (prevTick_ < 0) {
        return kNoHold;  // the first click is at the mark itself
    }
    const std::int64_t cell = nextClickAfter(prevTick_, pattern_, originBeat_).tick;
    const std::int64_t reached =
        anchorFrame_ + ticksToFrames(cell - anchorTick_, microBpm_, sampleRate_);
    return plan().frame > reached ? cell : kNoHold;
}

std::int64_t Metronome::playedAt(std::int64_t frame) const noexcept {
    return bar1Known_ && frame > bar1Frame_ ? frame - bar1Frame_ : 0;
}

void Metronome::writeMark(std::int64_t frame, State state, std::int64_t tick) noexcept {
    Mark m;
    m.frame = frame + pausedFrames_;
    m.state = state;
    m.microBpm = microBpm_;
    m.pattern = pattern_;
    const std::int64_t countInTicks = countInBeats_ * kTicksPerBeat;
    m.tick = tick - countInTicks;
    const std::int64_t beat = beatOf(tick);
    if (beat >= countInBeats_) {  // during the count-in, bar 1 (0) starts at tick 0
        const std::int64_t beats = pattern_.getBeats();
        const std::int64_t bars = (beat - originBeat_) / beats;
        m.bar = originBar_ + bars;
        m.barTick = (originBeat_ + bars * beats) * kTicksPerBeat - countInTicks;
    }
    m.countInBar = countInBeats_ > 0 && countInAccents_ ? static_cast<int>(countInBar_) : 0;
    m.playedFrames = playedAt(frame);
    m.muted = muted_;
    m.preset = preset_;
    m.runPlayedFrames = runPlayedBase_ + m.playedFrames;
    // Only a mark that moves can run ahead of a click.
    const std::int64_t hold = state == State::Playing ? holdTick() : kNoHold;
    m.holdTick = hold == kNoHold ? kNoHold : hold - countInTicks;
    holding_ = hold != kNoHold;
    marks_.push(m);
}

void Metronome::writeMarkAt(std::int64_t frame, State state) noexcept {
    writeMark(frame, state, tickAt(frame));
}

namespace {

constexpr ClickType kTypes[3] = {ClickType::Accent, ClickType::Beat, ClickType::Subdivision};
constexpr std::uint8_t kBits[3] = {Pattern::kAccentBit, Pattern::kBeatBit,
                                   Pattern::kSubdivisionBit};

}  // namespace

std::int64_t Metronome::gapAfter(const Plan& p) const noexcept {
    // Frames from the click `p`, just committed, to the next click that has a sound, as things
    // stand: the tempo and the pattern held for the next click count. What is not known yet is
    // left out: a Mute that silences that click makes this one shorter than it could be, and a
    // change made later can bring the next click sooner, which then cuts this one (ADR-0037).
    const Plan next = plan();
    const Pattern& pattern = next.newPattern ? heldPattern_ : pattern_;
    Click click{next.tick, next.bits};
    constexpr int kLook = Pattern::kMaxBeats * Pattern::kMaxSubdivisions;  // a whole bar
    for (int i = 0; click.bits == 0 && i < kLook; ++i) {
        click = nextClickAfter(click.tick, pattern, next.origin);
    }
    if (click.bits == 0) {
        return kNoCut;  // a bar with nothing to play: the whole sound
    }
    return next.anchorFrame +
           ticksToFrames(click.tick - next.anchorTick, next.microBpm, sampleRate_) - p.frame;
}

std::int64_t Metronome::voiceEnd(const Voice& v) const noexcept {
    std::size_t longest = 0;
    for (int k = 0; k < 3; ++k) {
        if ((v.bits & kBits[k]) != 0) {
            longest = std::max(longest, clicks_->getPlayedLength(kTypes[k], v.version[k], v.cut));
        }
    }
    return v.frame + static_cast<std::int64_t>(longest);
}

void Metronome::mixVoice(const Voice& v, float* dst, std::size_t frames) const noexcept {
    // The count-in plays whatever the faders say, so it is always heard: only the master volume,
    // and mute with it, apply to it (C7).
    for (int k = 0; k < 3; ++k) {
        if ((v.bits & kBits[k]) != 0) {
            clicks_->mixClick(dst, frames, static_cast<std::ptrdiff_t>(v.frame - blockStart_),
                              kTypes[k], v.version[k], v.cut,
                              v.countIn ? GainRamp{} : fader_[k].forBlock());
        }
    }
}

void Metronome::addClick(std::uint8_t bits, std::int64_t frame, std::int64_t gap,
                         bool countIn) noexcept {
    // One channel (ADR-0037): whatever is still sounding stops here, with a short fade. A click
    // whose end is now known and falls inside this block is mixed now and its slot freed, so a
    // few slots are enough at any block size.
    const std::int64_t blockEnd = blockStart_ + static_cast<std::int64_t>(blockFrames_);
    std::size_t kept = 0;
    for (std::size_t i = 0; i < voiceCount_; ++i) {
        Voice v = voices_[i];
        v.cut = std::min(v.cut, frame - v.frame);
        if (block_ != nullptr && voiceEnd(v) <= blockEnd) {
            mixVoice(v, block_, blockFrames_);
        } else {
            voices_[kept++] = v;
        }
    }
    voiceCount_ = kept;
    if (voiceCount_ == kMaxVoices) {
        // Out of slots: drop the oldest rather than allocate. Only clicks closer together than
        // the fade get here.
        std::copy(voices_ + 1, voices_ + kMaxVoices, voices_);
        --voiceCount_;
    }

    // Each sound in the longest version that ends before the next click.
    Voice v{.frame = frame, .cut = kNoCut, .bits = bits, .countIn = countIn};
    for (int k = 0; k < 3; ++k) {
        if ((bits & kBits[k]) != 0) {
            v.version[k] = static_cast<std::uint8_t>(clicks_->versionFor(kTypes[k], gap));
        }
    }
    voices_[voiceCount_++] = v;
}

void Metronome::mixVoices(float* dst, std::size_t frames) noexcept {
    // Mix every click still sounding, including those that began in an earlier block,
    // and keep the ones that run past this block.
    const std::int64_t blockEnd = blockStart_ + static_cast<std::int64_t>(frames);
    std::size_t kept = 0;
    for (std::size_t i = 0; i < voiceCount_; ++i) {
        const Voice v = voices_[i];
        mixVoice(v, dst, frames);
        if (voiceEnd(v) > blockEnd) {
            voices_[kept++] = v;
        }
    }
    voiceCount_ = kept;
}

}  // namespace tickwave
