#include "tickwave/Metronome.hpp"

#include <algorithm>

namespace tickwave {

namespace {

// Positions are kept in ticks. 720 720 ticks per beat (ADR-0003, DOMAIN.md §4)
// divides evenly by every subdivision count from 1 to 16, so every click falls on
// a whole tick.
constexpr std::int64_t kTicksPerBeat = 720720;

std::int64_t beatOf(std::int64_t tick) noexcept {
    return tick < 0 ? 0 : tick / kTicksPerBeat;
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

bool Metronome::setTempo(std::int64_t tempo) noexcept {
    if (tempo < kMinTempo || tempo > kMaxTempo) {
        return false;
    }
    requestedMicroBpm_ = tempo;
    publishTempo();
    return true;
}

bool Metronome::setTempoPercent(int percent) noexcept {
    if (percent < kMinTempoPercent || percent > kMaxTempoPercent) {
        return false;
    }
    tempoPercent_ = percent;
    publishTempo();
    return true;
}

std::int64_t Metronome::getTempoAfterPercent() const noexcept {
    // At most 900 000 000 × 200: far inside int64.
    const std::int64_t scaled = requestedMicroBpm_ * tempoPercent_ / 100;
    return std::clamp(scaled, kMinTempo, kMaxTempo);
}

void Metronome::publishTempo() noexcept {
    // Every change of the tempo or of the percentage goes through here, so the tempo that
    // sounds is always recalculated from both. The audio thread takes it at the next click.
    pendingMicroBpm_.store(getTempoAfterPercent(), std::memory_order_release);
}

void Metronome::setPattern(const Pattern& pattern) {
    requestedPattern_ = pattern;
    {
        std::lock_guard<std::mutex> lock(patternMutex_);
        pendingPattern_ = pattern;
    }
    patternDirty_.store(true, std::memory_order_release);
}

void Metronome::setSound(const ClickConfig& sound) {
    ClickLibrary check(sound);  // throws if the sound is invalid
    sound_ = sound;
}

bool Metronome::setCountIn(CountInUnit unit, int n) noexcept {
    if (n < kMinCountIn || n > kMaxCountIn) {
        return false;
    }
    countInEnabled_ = true;
    countInUnit_ = unit;
    countInLength_ = n;
    return true;
}

void Metronome::setCountIn(bool enabled) noexcept {
    countInEnabled_ = enabled;
}

void Metronome::play() {
    // The only allocation: done here, on the control thread, never in render().
    clicks_ = std::make_unique<ClickLibrary>(sound_);
    sampleRate_ = sound_.sampleRate;

    // Play what was requested, so nothing waiting from before is applied twice.
    pattern_ = requestedPattern_;
    microBpm_ = getTempoAfterPercent();
    pendingMicroBpm_.store(0, std::memory_order_relaxed);
    heldMicroBpm_ = 0;
    patternDirty_.store(false, std::memory_order_relaxed);
    hasHeldPattern_ = false;

    // The audio thread reads these copies, so setCountIn() is safe while it plays.
    countInBar_ = pattern_.getBeats();
    countInAccents_ = countInUnit_ == CountInUnit::Bars;
    countInBeats_ = !countInEnabled_ ? 0
                    : countInAccents_ ? countInLength_ * countInBar_
                                      : countInLength_;

    originBeat_ = countInBeats_;  // bar 1 starts after the count-in
    prevTick_ = -1;
    prevFrame_ = 0;
    anchorTick_ = 0;
    anchorFrame_ = 0;
    blockStart_ = 0;
    voiceCount_ = 0;
    paused_.store(false, std::memory_order_relaxed);
    running_ = true;
}

void Metronome::pause() noexcept {
    // Only a flag: render() keeps the position while it is set. Nothing to pause when
    // stopped, and play() and stop() clear it anyway.
    if (running_) {
        paused_.store(true, std::memory_order_release);
    }
}

void Metronome::resume() noexcept {
    paused_.store(false, std::memory_order_release);
}

void Metronome::stop() noexcept {
    running_ = false;
    paused_.store(false, std::memory_order_relaxed);
    voiceCount_ = 0;
}

void Metronome::takePending() noexcept {
    const std::int64_t tempo = pendingMicroBpm_.exchange(0, std::memory_order_acquire);
    if (tempo != 0) {
        heldMicroBpm_ = tempo;
    }

    // try_lock never waits. If the control thread is writing, the pattern is
    // taken in the next block.
    if (patternDirty_.load(std::memory_order_acquire) && patternMutex_.try_lock()) {
        heldPattern_ = pendingPattern_;
        hasHeldPattern_ = true;
        patternDirty_.store(false, std::memory_order_release);
        patternMutex_.unlock();
    }
}

void Metronome::switchPattern(std::int64_t beat) noexcept {
    // During the count-in no bar of the pattern is sounding: it starts from bar 1.
    if (beat < countInBeats_) {
        pattern_ = heldPattern_;
        hasHeldPattern_ = false;
        return;
    }

    // The bar that is sounding ends here. The new pattern counts its bars from the
    // start of that bar, so the bar boundaries stay where they were.
    const std::int64_t oldBeats = pattern_.getBeats();
    originBeat_ += ((beat - originBeat_) / oldBeats) * oldBeats;
    pattern_ = heldPattern_;
    hasHeldPattern_ = false;
}

Metronome::Click Metronome::nextClickAfter(std::int64_t last) const noexcept {
    // The first click strictly after `last`, under the current pattern. It is at
    // most one beat away, so the loop ends within two beats.
    for (std::int64_t beat = beatOf(last);; ++beat) {
        if (beat < countInBeats_) {
            const std::int64_t tick = beat * kTicksPerBeat;
            if (tick > last) {
                const bool accent = countInAccents_ && beat % countInBar_ == 0;
                return Click{tick, accent ? Pattern::kAccentBit : Pattern::kBeatBit};
            }
            continue;
        }
        const int cell = static_cast<int>((beat - originBeat_) % pattern_.getBeats());
        const int subs = pattern_.getSubdivisions(cell);
        for (int s = 0; s < subs; ++s) {
            const std::int64_t tick = beat * kTicksPerBeat + s * (kTicksPerBeat / subs);
            if (tick > last) {
                return Click{tick, pattern_.getSounds(cell, s)};
            }
        }
    }
}

void Metronome::addVoice(ClickType type, std::int64_t frame) noexcept {
    if (voiceCount_ == kMaxVoices) {
        // Out of slots: drop the oldest click rather than allocate.
        std::copy(voices_ + 1, voices_ + kMaxVoices, voices_);
        --voiceCount_;
    }
    voices_[voiceCount_++] = Voice{type, frame};
}

void Metronome::render(float* dst, std::size_t frames) noexcept {
    if (dst == nullptr) {
        return;
    }
    std::fill(dst, dst + frames, 0.0f);
    if (!running_ || !clicks_) {
        return;
    }

    if (paused_.load(std::memory_order_acquire)) {
        // Paused: the clicks that were sounding finish, and nothing new is scheduled.
        // The voices step back by the block instead of blockStart_ stepping forward,
        // so the position stays where it was and resume() goes on from it.
        mixVoices(dst, frames);
        for (std::size_t i = 0; i < voiceCount_; ++i) {
            voices_[i].frame -= static_cast<std::int64_t>(frames);
        }
        return;
    }

    takePending();
    const std::int64_t blockEnd = blockStart_ + static_cast<std::int64_t>(frames);

    for (;;) {
        // A new pattern applies to the next click. Close the bar that is sounding first.
        if (hasHeldPattern_) {
            switchPattern(beatOf(prevTick_));
        }
        const Click next = nextClickAfter(prevTick_);

        // A new tempo applies to the next click. The gap from the previous click uses
        // the new tempo, and the click cannot be earlier than the current block.
        if (heldMicroBpm_ != 0) {
            const std::int64_t gap =
                prevTick_ < 0 ? 0 : ticksToFrames(next.tick - prevTick_, heldMicroBpm_, sampleRate_);
            anchorFrame_ = std::max(prevFrame_ + gap, blockStart_);
            anchorTick_ = next.tick;
            microBpm_ = heldMicroBpm_;
            heldMicroBpm_ = 0;
        }

        const std::int64_t frame =
            anchorFrame_ + ticksToFrames(next.tick - anchorTick_, microBpm_, sampleRate_);
        if (frame >= blockEnd) {
            break;
        }

        // One click can play several sounds at the same moment. Their sum is
        // not limited: a loud combination can go past full scale.
        if ((next.bits & Pattern::kAccentBit) != 0) addVoice(ClickType::Accent, frame);
        if ((next.bits & Pattern::kBeatBit) != 0) addVoice(ClickType::Beat, frame);
        if ((next.bits & Pattern::kSubdivisionBit) != 0) addVoice(ClickType::Subdivision, frame);

        prevTick_ = next.tick;
        prevFrame_ = frame;
    }

    mixVoices(dst, frames);
    blockStart_ = blockEnd;
}

void Metronome::mixVoices(float* dst, std::size_t frames) noexcept {
    // Mix every click still sounding, including those that began in an earlier block,
    // and keep the ones that run past this block.
    const std::int64_t blockEnd = blockStart_ + static_cast<std::int64_t>(frames);
    std::size_t kept = 0;
    for (std::size_t i = 0; i < voiceCount_; ++i) {
        const Voice v = voices_[i];
        clicks_->mixClick(dst, frames, static_cast<std::ptrdiff_t>(v.frame - blockStart_),
                          v.type, 1.0f);
        if (v.frame + static_cast<std::int64_t>(clicks_->getLength(v.type)) > blockEnd) {
            voices_[kept++] = v;
        }
    }
    voiceCount_ = kept;
}

}  // namespace tickwave
