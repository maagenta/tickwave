#include "tickwave/detail/DefaultSound.hpp"

#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

namespace tickwave {

namespace {

constexpr double kTwoPi = 6.283185307179586476925286766559;
constexpr double kLengthMs = 30.0;
constexpr double kAttackMs = 1.0;

// A sine at `hz` that rises over 1 ms and dies away exponentially: practically silent at the end
// of its 30 ms. At full scale: the gain is the ClickSound's.
std::shared_ptr<const DecodedSound> synthesise(int rate, double hz) {
    auto sound = std::make_shared<DecodedSound>();
    sound->sampleRate = rate;
    if (rate <= 0) {
        return sound;
    }
    const auto frames = static_cast<std::size_t>(static_cast<double>(rate) * kLengthMs / 1000.0);
    const auto attack = static_cast<std::size_t>(static_cast<double>(rate) * kAttackMs / 1000.0);
    const double step = kTwoPi * hz / static_cast<double>(rate);
    const double decay = std::log(1000.0) / static_cast<double>(frames > 0 ? frames : 1);
    sound->samples.resize(frames);
    for (std::size_t n = 0; n < frames; ++n) {
        double env = std::exp(-decay * static_cast<double>(n));
        if (attack > 0 && n < attack) {
            env *= static_cast<double>(n) / static_cast<double>(attack);
        }
        sound->samples[n] = static_cast<float>(env * std::sin(step * static_cast<double>(n)));
    }
    return sound;
}

}  // namespace

SoundSet detail::defaultSoundSet(int sampleRate) {
    return SoundSet{
        .sampleRate = sampleRate,
        .accent = {.sample = synthesise(sampleRate, 1500.0), .gain = 1.0f},
        .beat = {.sample = synthesise(sampleRate, 1000.0), .gain = 0.7f},
        .subdivision = {.sample = synthesise(sampleRate, 750.0), .gain = 0.45f},
    };
}

}  // namespace tickwave
