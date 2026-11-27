#include "tickwave/FitLength.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "signalsmith-stretch.h"

namespace tickwave {

namespace {

constexpr float kBlockMs = 30.0f;    // as PitchShift.cpp: the attack of a click stays sharp
constexpr int kOverlap = 4;
constexpr float kAttackMs = 12.0f;   // left as recorded
constexpr float kJoinMs = 3.0f;      // crossfade from the attack to the squeezed rest
constexpr float kEndFadeMs = 4.0f;
constexpr float kMaxJoinGain = 4.0f;

std::size_t framesOf(int rate, float ms) {
    return static_cast<std::size_t>(static_cast<double>(rate) * ms / 1000.0);
}

// The last `frames` frames go down to 0 on half a cosine.
void fadeOut(std::vector<float>& s, std::size_t frames) {
    frames = std::min(frames, s.size());
    const std::size_t start = s.size() - frames;
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i + 1) / static_cast<double>(frames);
        s[start + i] *= static_cast<float>(0.5 + 0.5 * std::cos(t * 3.14159265358979323846));
    }
}

// `in` played in `outLength` frames, at the same pitch. Empty when `outLength` is too short for
// Signalsmith's blocks: it needs its latency in output, and the input to cover it.
std::vector<float> squeeze(const std::vector<float>& in, int rate, std::size_t outLength) {
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    const int block = std::max(4, static_cast<int>(framesOf(rate, kBlockMs)));
    stretch.configure(1, block, std::max(1, block / kOverlap));

    const int outFrames = static_cast<int>(outLength);
    const int inFrames = static_cast<int>(in.size());
    const float speed = static_cast<float>(inFrames) / static_cast<float>(outFrames);
    const int seek = stretch.outputSeekLength(speed);
    if (inFrames < seek ||
        static_cast<float>(outFrames) - static_cast<float>(seek) / speed <
            static_cast<float>(stretch.intervalSamples())) {
        return {};
    }
    std::vector<float> out(outLength, 0.0f);
    const float* inPtr = in.data();
    float* outPtr = out.data();
    if (!stretch.exact(&inPtr, inFrames, &outPtr, outFrames)) {
        return {};
    }
    return out;
}

}  // namespace

DecodedSound fitLength(const DecodedSound& sound, std::size_t frames) {
    if (sound.sampleRate <= 0 || sound.samples.empty()) {
        throw std::invalid_argument("fitLength: the sound is empty or has no sample rate");
    }
    if (frames == 0) {
        throw std::invalid_argument("fitLength: frames must be > 0");
    }
    if (sound.samples.size() <= frames) {
        return sound;
    }

    const int rate = sound.sampleRate;
    const std::vector<float>& in = sound.samples;
    const std::size_t attack = framesOf(rate, kAttackMs);
    const std::size_t join = std::max<std::size_t>(1, framesOf(rate, kJoinMs));
    const std::size_t endFade = std::min(framesOf(rate, kEndFadeMs), frames / 4);

    DecodedSound out;
    out.sampleRate = rate;

    if (attack > join && frames > attack) {
        // The rest, from just before the end of the attack, squeezed into what is left.
        const std::vector<float> restIn(in.begin() + static_cast<std::ptrdiff_t>(attack - join),
                                        in.end());
        const std::vector<float> rest = squeeze(restIn, rate, frames - attack + join);
        if (!rest.empty()) {
            // At the join the squeezed rest is as loud as the recording there.
            const std::size_t window = std::min(rest.size(), join * 4);
            double was = 0.0;
            double now = 0.0;
            for (std::size_t i = 0; i < window; ++i) {
                was += static_cast<double>(restIn[i]) * restIn[i];
                now += static_cast<double>(rest[i]) * rest[i];
            }
            const float gain =
                now > 0.0 ? std::min(kMaxJoinGain, static_cast<float>(std::sqrt(was / now))) : 1.0f;

            out.samples.assign(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(attack));
            for (std::size_t i = 0; i < join; ++i) {
                const float w = static_cast<float>(i) / static_cast<float>(join);
                float& s = out.samples[attack - join + i];
                s = s * (1.0f - w) + rest[i] * gain * w;
            }
            for (std::size_t i = join; i < rest.size(); ++i) {
                out.samples.push_back(rest[i] * gain);
            }
            out.samples.resize(frames, 0.0f);
            fadeOut(out.samples, endFade);
            return out;
        }
    }

    out.samples.assign(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(frames));
    fadeOut(out.samples, endFade);
    return out;
}

}  // namespace tickwave
