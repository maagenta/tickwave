#include "tickwave/PitchShift.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "signalsmith-stretch.h"
#include "tickwave/detail/Counters.hpp"

namespace tickwave {

namespace {

constexpr float kBlockMs = 30.0f;          // short blocks: the attack of a click stays sharp
constexpr int kOverlap = 4;                // a new block every quarter block
constexpr float kTonalityLimitHz = 8000.0f;  // above this, treated as noise rather than tone

std::atomic<std::uint64_t> shifts{0};

}  // namespace

std::uint64_t detail::getShiftPitchCount() noexcept {
    return shifts.load(std::memory_order_relaxed);
}

DecodedSound shiftPitch(const DecodedSound& sound, float hz) {
    if (!(hz >= kMinPitchHz && hz <= kMaxPitchHz)) {
        throw std::invalid_argument("shiftPitch: hz must be between C1 and C7 (32.70 to 2093.00)");
    }
    if (sound.sampleRate <= 0 || sound.samples.empty()) {
        throw std::invalid_argument("shiftPitch: the sound is empty or has no sample rate");
    }
    if (hz == kC4Hz) {
        return sound;
    }
    shifts.fetch_add(1, std::memory_order_relaxed);

    const int rate = sound.sampleRate;
    const int length = static_cast<int>(sound.samples.size());

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    const int block = static_cast<int>(rate * kBlockMs / 1000.0f);
    stretch.configure(1, block, block / kOverlap);
    stretch.setTransposeFactor(hz / kC4Hz, kTonalityLimitHz / rate);

    // As Signalsmith's own tool does: start already inside the sound, process up to just
    // before its end, and let flush() finish it without a click. Zeros pad what the stretcher
    // reads past the end. Same length in and out, so the time ratio is 1.
    std::vector<float> in(sound.samples);
    const int seek = stretch.outputSeekLength(1.0f);
    const int outputIndex = length - stretch.intervalSamples();
    const int inputIndex = outputIndex + stretch.outputLatency() + stretch.inputLatency();
    if (static_cast<int>(in.size()) < std::max(inputIndex, seek)) {
        in.resize(std::max(inputIndex, seek), 0.0f);
    }

    DecodedSound out;
    out.sampleRate = rate;
    out.samples.assign(length, 0.0f);

    const float* inPtr = in.data();
    float* outPtr = out.samples.data();
    stretch.outputSeek(&inPtr, seek);
    if (outputIndex > 0) {
        const float* from = inPtr + seek;
        stretch.process(&from, inputIndex - seek, &outPtr, outputIndex);
        float* rest = outPtr + outputIndex;
        stretch.flush(&rest, length - outputIndex);
    } else {
        stretch.flush(&outPtr, length);
    }
    return out;
}

}  // namespace tickwave
