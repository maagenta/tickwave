#include "tickwave/ClickLibrary.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

#include "tickwave/FitLength.hpp"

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
    const int rate = config_.sampleRate;
    accent_ = versionsOf(render(config_, config_.accentHz, config_.accentGain), rate);
    beat_ = versionsOf(render(config_, config_.beatHz, config_.beatGain), rate);
    subdivision_ =
        versionsOf(render(config_, config_.subdivisionHz, config_.subdivisionGain), rate);
    cutFade_ = std::max<std::size_t>(
        1, static_cast<std::size_t>(static_cast<double>(rate) * kCutFadeMs / 1000.0));
}

std::vector<std::vector<float>> ClickLibrary::versionsOf(std::vector<float> whole,
                                                          int sampleRate) {
    // Each version half as long as the one before, down to the shortest gap between two clicks.
    // Each is made from the whole sound, not from the version before it.
    const auto shortestGap =
        std::max<std::size_t>(1, static_cast<std::size_t>(sampleRate / kMaxClicksPerSecond));
    std::vector<std::vector<float>> out;
    out.push_back(std::move(whole));
    if (out[0].empty()) {
        return out;
    }
    const DecodedSound sound{sampleRate, out[0]};
    for (std::size_t length = out[0].size(); length > shortestGap;) {
        length = std::max<std::size_t>(1, length / 2);
        out.push_back(fitLength(sound, length).samples);
    }
    return out;
}

const std::vector<std::vector<float>>& ClickLibrary::versions(ClickType type) const noexcept {
    switch (type) {
        case ClickType::Accent: return accent_;
        case ClickType::Beat: return beat_;
        case ClickType::Subdivision: return subdivision_;
    }
    return beat_;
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
    return getSamples(type, 0);
}

std::size_t ClickLibrary::getLength(ClickType type) const noexcept {
    return getLength(type, 0);
}

std::size_t ClickLibrary::getVersionCount(ClickType type) const noexcept {
    return versions(type).size();
}

const float* ClickLibrary::getSamples(ClickType type, std::size_t version) const noexcept {
    return versions(type)[version].data();
}

std::size_t ClickLibrary::getLength(ClickType type, std::size_t version) const noexcept {
    return versions(type)[version].size();
}

std::size_t ClickLibrary::versionFor(ClickType type, std::int64_t gapFrames) const noexcept {
    // Longest first: the first one that fits.
    const auto& all = versions(type);
    for (std::size_t v = 0; v < all.size(); ++v) {
        if (static_cast<std::int64_t>(all[v].size()) <= gapFrames) {
            return v;
        }
    }
    return all.size() - 1;
}

std::size_t ClickLibrary::getPlayedLength(ClickType type, std::size_t version,
                                          std::int64_t cut) const noexcept {
    const std::size_t length = getLength(type, version);
    if (cut < 0 || static_cast<std::uint64_t>(cut) >= length) {
        return cut < 0 ? 0 : length;
    }
    return std::min(length, static_cast<std::size_t>(cut) + cutFade_);
}

void ClickLibrary::mixInto(float* dst, std::size_t dstFrames, std::size_t dstOffset,
                           ClickType type, float gain) const noexcept {
    mixClick(dst, dstFrames, static_cast<std::ptrdiff_t>(dstOffset), type, gain);
}

void ClickLibrary::mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart,
                            ClickType type, float gain) const noexcept {
    mixClick(dst, dstFrames, clickStart, type, 0, std::numeric_limits<std::int64_t>::max(), gain);
}

void ClickLibrary::mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart,
                            ClickType type, std::size_t version, std::int64_t cut,
                            float gain) const noexcept {
    if (dst == nullptr) {
        return;
    }
    const auto block = static_cast<std::ptrdiff_t>(dstFrames);
    const auto clickFrames = static_cast<std::ptrdiff_t>(getPlayedLength(type, version, cut));
    // Visible part of the click: frames i in [first, last) with 0 <= clickStart + i < block.
    const std::ptrdiff_t first = clickStart < 0 ? -clickStart : 0;
    const std::ptrdiff_t last = std::min(clickFrames, block - clickStart);
    if (first >= last) {
        return;
    }
    const float* src = getSamples(type, version);
    // Frames before the cut as they are; from the cut on, down to 0 over the fade.
    const std::ptrdiff_t whole = std::clamp<std::ptrdiff_t>(
        cut < 0 ? 0 : static_cast<std::ptrdiff_t>(std::min<std::int64_t>(cut, clickFrames)),
        first, last);
    for (std::ptrdiff_t i = first; i < whole; ++i) {
        dst[clickStart + i] += gain * src[i];
    }
    const float step = 1.0f / static_cast<float>(cutFade_ + 1);
    for (std::ptrdiff_t i = whole; i < last; ++i) {
        const float fade = 1.0f - static_cast<float>(i - cut + 1) * step;
        dst[clickStart + i] += gain * fade * src[i];
    }
}

}  // namespace tickwave
