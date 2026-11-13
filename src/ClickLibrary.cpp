#include "tickwave/ClickLibrary.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace tickwave {

namespace {

constexpr double kTwoPi = 6.283185307179586476925286766559;

void validate(const ClickConfig& c) {
    if (c.sampleRate <= 0) {
        throw std::invalid_argument("ClickConfig: sampleRate must be > 0");
    }
    if (!(c.lengthMs > 0.0f)) {
        throw std::invalid_argument("ClickConfig: lengthMs must be > 0");
    }
    if (c.attackMs < 0.0f) {
        throw std::invalid_argument("ClickConfig: attackMs must be >= 0");
    }
    if (!(c.accentHz > 0.0f) || !(c.beatHz > 0.0f) || !(c.subdivisionHz > 0.0f)) {
        throw std::invalid_argument("ClickConfig: frequencies must be > 0");
    }
}

}  // namespace

ClickLibrary::ClickLibrary(const ClickConfig& config) : config_(config) {
    validate(config_);
    accent_ = render(config_, config_.accentHz, config_.accentGain);
    beat_ = render(config_, config_.beatHz, config_.beatGain);
    subdivision_ = render(config_, config_.subdivisionHz, config_.subdivisionGain);
}

std::vector<float> ClickLibrary::render(const ClickConfig& config, float hz, float gain) {
    const auto frames = static_cast<std::size_t>(
        static_cast<double>(config.sampleRate) * config.lengthMs / 1000.0);
    const auto attackFrames = static_cast<std::size_t>(
        static_cast<double>(config.sampleRate) * config.attackMs / 1000.0);

    std::vector<float> out(frames, 0.0f);
    const double rate = static_cast<double>(config.sampleRate);
    const double step = kTwoPi * static_cast<double>(hz) / rate;
    // Exponential decay: the click is practically silent at the end of its length.
    const double decay = std::log(1000.0) / static_cast<double>(frames > 0 ? frames : 1);

    for (std::size_t n = 0; n < frames; ++n) {
        double env = std::exp(-decay * static_cast<double>(n));
        if (attackFrames > 0 && n < attackFrames) {
            env *= static_cast<double>(n) / static_cast<double>(attackFrames);
        }
        out[n] = static_cast<float>(gain * env * std::sin(step * static_cast<double>(n)));
    }
    return out;
}

const float* ClickLibrary::getSamples(ClickType type) const noexcept {
    switch (type) {
        case ClickType::Accent: return accent_.data();
        case ClickType::Beat: return beat_.data();
        case ClickType::Subdivision: return subdivision_.data();
    }
    return nullptr;
}

std::size_t ClickLibrary::getLength(ClickType type) const noexcept {
    switch (type) {
        case ClickType::Accent: return accent_.size();
        case ClickType::Beat: return beat_.size();
        case ClickType::Subdivision: return subdivision_.size();
    }
    return 0;
}

void ClickLibrary::mixInto(float* dst, std::size_t dstFrames, std::size_t dstOffset,
                           ClickType type, float gain) const noexcept {
    mixClick(dst, dstFrames, static_cast<std::ptrdiff_t>(dstOffset), type, gain);
}

void ClickLibrary::mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart,
                            ClickType type, float gain) const noexcept {
    if (dst == nullptr) {
        return;
    }
    const auto block = static_cast<std::ptrdiff_t>(dstFrames);
    const auto clickFrames = static_cast<std::ptrdiff_t>(getLength(type));
    // Visible part of the click: frames i in [first, last) with 0 <= clickStart + i < block.
    const std::ptrdiff_t first = clickStart < 0 ? -clickStart : 0;
    const std::ptrdiff_t last = std::min(clickFrames, block - clickStart);
    if (first >= last) {
        return;
    }
    const float* src = getSamples(type);
    for (std::ptrdiff_t i = first; i < last; ++i) {
        dst[clickStart + i] += gain * src[i];
    }
}

}  // namespace tickwave
