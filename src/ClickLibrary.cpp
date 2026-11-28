#include "tickwave/ClickLibrary.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

#include "Resample.hpp"
#include "tickwave/FitLength.hpp"
#include "tickwave/PitchShift.hpp"

namespace tickwave {

namespace {

std::size_t index(ClickType type) noexcept {
    return static_cast<std::size_t>(type);
}

const ClickSound& roleOf(const SoundSet& set, std::size_t k) noexcept {
    return k == 0 ? set.accent : k == 1 ? set.beat : set.subdivision;
}

std::size_t framesOf(double ms, int rate) noexcept {
    return static_cast<std::size_t>(static_cast<double>(rate) * ms / 1000.0);
}

void validate(const SoundSet& set) {
    if (!(set.sampleRate >= kMinSampleRate && set.sampleRate <= kMaxSampleRate)) {
        throw std::invalid_argument("SoundSet: sampleRate must be between 1 and 192000");
    }
    for (std::size_t k = 0; k < 3; ++k) {
        const ClickSound& s = roleOf(set, k);
        if (!s.sample || s.sample->samples.empty() || s.sample->sampleRate <= 0) {
            throw std::invalid_argument("SoundSet: a sample is null, empty or has no sample rate");
        }
        if (!(s.hz >= kMinPitchHz && s.hz <= kMaxPitchHz)) {
            throw std::invalid_argument("SoundSet: hz must be between C1 and C7 (32.70 to 2093.00)");
        }
        if (!(s.lengthMs == 0.0f || (s.lengthMs >= kMinLengthMs && s.lengthMs <= kMaxLengthMs))) {
            throw std::invalid_argument("SoundSet: lengthMs must be 0, or between 5 and 2000");
        }
    }
}

// ---- The preparation (ADR-0030 item 4, ADR-0037) ----

// The length of a sound cut at `lengthMs`: the whole of it when that is 0 or longer.
std::size_t cutLength(std::size_t length, float lengthMs, int rate) noexcept {
    return lengthMs == 0.0f ? length : std::min(length, framesOf(lengthMs, rate));
}

// Cuts `s` at `lengthMs`, with a straight fade over the last kCutFadeMs that ends at 0.
void cut(std::vector<float>& s, float lengthMs, int rate) {
    const std::size_t n = cutLength(s.size(), lengthMs, rate);
    if (n >= s.size()) {
        return;
    }
    s.resize(n);
    const std::size_t fade = std::min(n, std::max<std::size_t>(1, framesOf(tickwave::kCutFadeMs, rate)));
    for (std::size_t i = 0; i < fade; ++i) {
        s[n - fade + i] *= 1.0f - static_cast<float>(i + 1) / static_cast<float>(fade);
    }
}

// The lengths of the versions of a sound `whole` frames long: each half as long as the one
// before, down to the shortest gap between two clicks.
std::vector<std::size_t> versionLengths(std::size_t whole, int rate) {
    const auto shortestGap =
        std::max<std::size_t>(1, static_cast<std::size_t>(rate / ClickLibrary::kMaxClicksPerSecond));
    std::vector<std::size_t> out{whole};
    if (whole == 0) {
        return out;
    }
    for (std::size_t length = whole; length > shortestGap;) {
        length = std::max<std::size_t>(1, length / 2);
        out.push_back(length);
    }
    return out;
}

// Each version is made from the whole sound, not from the version before it.
std::vector<std::vector<float>> versionsOf(std::vector<float> whole, int rate) {
    const std::vector<std::size_t> lengths = versionLengths(whole.size(), rate);
    std::vector<std::vector<float>> out;
    out.reserve(lengths.size());
    out.push_back(std::move(whole));
    if (lengths.size() > 1) {
        const DecodedSound sound{rate, out[0]};
        for (std::size_t v = 1; v < lengths.size(); ++v) {
            out.push_back(fitLength(sound, lengths[v]).samples);
        }
    }
    return out;
}

// The sound at its pitch and at the output's rate: steps 1 and 2.
std::vector<float> tune(const DecodedSound& sample, float hz, int rate) {
    if (hz == kC4Hz) {
        return detail::resample(sample.samples, sample.sampleRate, rate);
    }
    DecodedSound pitched = shiftPitch(sample, hz);
    if (pitched.sampleRate == rate) {
        return std::move(pitched.samples);
    }
    return detail::resample(pitched.samples, pitched.sampleRate, rate);
}

// How long the whole sound of a role comes out, worked out without preparing it.
std::size_t wholeLength(const ClickSound& s, int rate) noexcept {
    // The pitch keeps the length; the conversion and the cut set it.
    return cutLength(detail::resampledLength(s.sample->samples.size(), s.sample->sampleRate, rate),
                     s.lengthMs, rate);
}

bool sameSound(const ClickSound& a, const ClickSound& b) noexcept {
    return a.sample == b.sample && a.hz == b.hz;
}

// ---- Bytes (ADR-0038) ----

constexpr std::uint8_t kMark[4] = {'T', 'W', 'P', 'S'};
constexpr std::uint32_t kFormat = 1;
constexpr std::size_t kMaxVersions = 64;

constexpr std::array<std::uint32_t, 256> kCrcTable = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        t[i] = c;
    }
    return t;
}();

// CRC-32 (IEEE 802.3, as zlib's).
std::uint32_t crc32(const std::uint8_t* data, std::size_t size) noexcept {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        c = kCrcTable[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

std::uint32_t bitsOf(float f) noexcept {
    std::uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}

float floatOf(std::uint32_t u) noexcept {
    float f;
    std::memcpy(&f, &u, sizeof f);
    return f;
}

// 64-bit FNV-1a, fed little-endian words.
class Fnv1a {
public:
    void add(std::uint64_t value, int bytes) noexcept {
        for (int i = 0; i < bytes; ++i) {
            hash_ ^= (value >> (8 * i)) & 0xFFu;
            hash_ *= 0x100000001B3u;
        }
    }
    std::uint64_t get() const noexcept { return hash_; }

private:
    std::uint64_t hash_ = 0xCBF29CE484222325u;
};

// Everything the preparation reads, and the version of the preparation: not the gains, which
// the preparation does not use.
std::uint64_t fingerprint(const SoundSet& set) noexcept {
    Fnv1a h;
    h.add(kPrepareVersion, 4);
    h.add(static_cast<std::uint32_t>(set.sampleRate), 4);
    for (std::size_t k = 0; k < 3; ++k) {
        const ClickSound& s = roleOf(set, k);
        h.add(static_cast<std::uint32_t>(s.sample->sampleRate), 4);
        h.add(s.sample->samples.size(), 8);
        for (const float x : s.sample->samples) {
            h.add(bitsOf(x), 4);
        }
        h.add(bitsOf(s.hz), 4);
        h.add(bitsOf(s.lengthMs), 4);
    }
    return h.get();
}

class Writer {
public:
    void bytes(const std::uint8_t* p, std::size_t n) { out_.insert(out_.end(), p, p + n); }
    void u32(std::uint32_t v) { word(v, 4); }
    void u64(std::uint64_t v) { word(v, 8); }
    std::vector<std::uint8_t>& out() { return out_; }

private:
    void word(std::uint64_t v, int n) {
        for (int i = 0; i < n; ++i) {
            out_.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
        }
    }
    std::vector<std::uint8_t> out_;
};

// Reads little-endian words; once it runs past the end, every read fails.
class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) : data_(data) {}

    bool u32(std::uint32_t& v) noexcept {
        std::uint64_t w = 0;
        if (!word(w, 4)) return false;
        v = static_cast<std::uint32_t>(w);
        return true;
    }
    bool u64(std::uint64_t& v) noexcept { return word(v, 8); }
    std::size_t left() const noexcept { return data_.size() - at_; }
    const std::uint8_t* here() const noexcept { return data_.data() + at_; }
    void skip(std::size_t n) noexcept { at_ += n; }

private:
    bool word(std::uint64_t& v, int n) noexcept {
        if (left() < static_cast<std::size_t>(n)) return false;
        v = 0;
        for (int i = 0; i < n; ++i) {
            v |= static_cast<std::uint64_t>(data_[at_ + i]) << (8 * i);
        }
        at_ += static_cast<std::size_t>(n);
        return true;
    }
    std::span<const std::uint8_t> data_;
    std::size_t at_ = 0;
};

}  // namespace

// ---- Construction ----

ClickLibrary::ClickLibrary(const SoundSet& sound) : ClickLibrary(sound, {}) {}

ClickLibrary::ClickLibrary(const SoundSet& sound, std::initializer_list<const ClickLibrary*> reuse)
    : sound_(sound) {
    validate(sound_);
    const int rate = sound_.sampleRate;

    // What can be taken as it is, or cut again: the roles of the libraries given, and the roles
    // of this one as they are made.
    struct Candidate {
        const ClickSound* sound;
        int rate;
        std::shared_ptr<const Role> role;
    };
    std::vector<Candidate> candidates;
    for (const ClickLibrary* lib : reuse) {
        if (lib != nullptr) {
            for (std::size_t k = 0; k < 3; ++k) {
                candidates.push_back({&roleOf(lib->sound_, k), lib->sound_.sampleRate, lib->roles_[k]});
            }
        }
    }

    for (std::size_t k = 0; k < 3; ++k) {
        const ClickSound& s = roleOf(sound_, k);
        std::shared_ptr<const Role> role;
        std::shared_ptr<const std::vector<float>> tuned;
        for (const Candidate& c : candidates) {
            if (c.rate == rate && sameSound(*c.sound, s)) {
                if (c.sound->lengthMs == s.lengthMs) {
                    role = c.role;  // the same in every way: shared as it is
                    break;
                }
                if (!tuned && c.role->tuned) {
                    tuned = c.role->tuned;  // the same but for the cut
                }
            }
        }
        if (!role) {
            if (!tuned) {
                tuned = std::make_shared<const std::vector<float>>(tune(*s.sample, s.hz, rate));
            }
            auto made = std::make_shared<Role>();
            made->tuned = tuned;
            std::vector<float> whole = *tuned;
            cut(whole, s.lengthMs, rate);
            made->versions = versionsOf(std::move(whole), rate);
            role = std::move(made);
        }
        roles_[k] = role;
        gains_[k] = s.gain;
        candidates.push_back({&s, rate, std::move(role)});
    }
    cutFade_ = std::max<std::size_t>(1, framesOf(kCutFadeMs, rate));
}

ClickLibrary::ClickLibrary(Restored, const SoundSet& sound, std::shared_ptr<const Role> roles[3])
    : sound_(sound) {
    for (std::size_t k = 0; k < 3; ++k) {
        roles_[k] = std::move(roles[k]);
        gains_[k] = roleOf(sound_, k).gain;
    }
    cutFade_ = std::max<std::size_t>(1, framesOf(kCutFadeMs, sound_.sampleRate));
}

// ---- Bytes ----

std::vector<std::uint8_t> ClickLibrary::save() const {
    Writer w;
    w.bytes(kMark, sizeof kMark);
    w.u32(kFormat);
    w.u64(fingerprint(sound_));
    w.u32(static_cast<std::uint32_t>(sound_.sampleRate));
    for (std::size_t k = 0; k < 3; ++k) {
        const auto& all = roles_[k]->versions;
        w.u32(static_cast<std::uint32_t>(all.size()));
        for (const auto& v : all) {
            w.u32(static_cast<std::uint32_t>(v.size()));
            for (const float x : v) {
                w.u32(bitsOf(x));
            }
        }
    }
    std::vector<std::uint8_t>& out = w.out();
    const std::uint32_t crc = crc32(out.data(), out.size());
    w.u32(crc);
    return std::move(out);
}

std::shared_ptr<const ClickLibrary> ClickLibrary::restore(const SoundSet& sound,
                                                          std::span<const std::uint8_t> saved) {
    validate(sound);

    // Whole: the CRC-32 of everything before it.
    if (saved.size() < sizeof kMark + 4) {
        return nullptr;
    }
    const std::size_t body = saved.size() - 4;
    std::uint32_t crc = 0;
    Reader tail(saved.subspan(body));
    if (!tail.u32(crc) || crc != crc32(saved.data(), body)) {
        return nullptr;
    }

    // Made by this preparation, from this sound.
    Reader r(saved.first(body));
    if (r.left() < sizeof kMark || std::memcmp(r.here(), kMark, sizeof kMark) != 0) {
        return nullptr;
    }
    r.skip(sizeof kMark);
    std::uint32_t format = 0;
    std::uint64_t print = 0;
    std::uint32_t rate = 0;
    if (!r.u32(format) || format != kFormat || !r.u64(print) || print != fingerprint(sound) ||
        !r.u32(rate) || rate != static_cast<std::uint32_t>(sound.sampleRate)) {
        return nullptr;
    }

    // Every length is the one the rule gives: nothing is allocated before the bytes are known
    // to hold it.
    std::shared_ptr<const Role> roles[3];
    for (std::size_t k = 0; k < 3; ++k) {
        const std::vector<std::size_t> lengths =
            versionLengths(wholeLength(roleOf(sound, k), sound.sampleRate), sound.sampleRate);
        std::uint32_t count = 0;
        if (!r.u32(count) || count != lengths.size() || count > kMaxVersions) {
            return nullptr;
        }
        auto role = std::make_shared<Role>();
        role->versions.reserve(count);
        for (std::size_t v = 0; v < count; ++v) {
            std::uint32_t length = 0;
            if (!r.u32(length) || length != lengths[v] || r.left() / 4 < length) {
                return nullptr;
            }
            std::vector<float> samples(length);
            const std::uint8_t* p = r.here();
            for (std::size_t i = 0; i < length; ++i, p += 4) {
                samples[i] = floatOf(static_cast<std::uint32_t>(p[0]) |
                                     static_cast<std::uint32_t>(p[1]) << 8 |
                                     static_cast<std::uint32_t>(p[2]) << 16 |
                                     static_cast<std::uint32_t>(p[3]) << 24);
            }
            r.skip(4 * static_cast<std::size_t>(length));
            role->versions.push_back(std::move(samples));
        }
        // One sound in two roles, with the same cut, is kept once.
        for (std::size_t j = 0; j < k; ++j) {
            const ClickSound& a = roleOf(sound, j);
            const ClickSound& b = roleOf(sound, k);
            if (sameSound(a, b) && a.lengthMs == b.lengthMs) {
                roles[k] = roles[j];
                break;
            }
        }
        if (!roles[k]) {
            roles[k] = std::move(role);
        }
    }
    if (r.left() != 0) {
        return nullptr;
    }
    return std::shared_ptr<const ClickLibrary>(new ClickLibrary(Restored{}, sound, roles));
}

// ---- Reading ----

const std::vector<std::vector<float>>& ClickLibrary::versions(ClickType type) const noexcept {
    return roles_[index(type)]->versions;
}

float ClickLibrary::getGain(ClickType type) const noexcept {
    return gains_[index(type)];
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

// ---- Mixing ----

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
    mixClick(dst, dstFrames, clickStart, type, version, cut, GainRamp{gain, gain, 0});
}

void ClickLibrary::mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart,
                            ClickType type, std::size_t version, std::int64_t cut,
                            const GainRamp& gain) const noexcept {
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
    const float base = gains_[index(type)];
    // Frames before the cut as they are; from the cut on, down to 0 over the fade.
    const std::ptrdiff_t whole = std::clamp<std::ptrdiff_t>(
        cut < 0 ? 0 : static_cast<std::ptrdiff_t>(std::min<std::int64_t>(cut, clickFrames)),
        first, last);
    for (std::ptrdiff_t i = first; i < whole; ++i) {
        const auto j = static_cast<std::size_t>(clickStart + i);
        dst[j] += base * gain.at(j) * src[i];
    }
    const float step = 1.0f / static_cast<float>(cutFade_ + 1);
    for (std::ptrdiff_t i = whole; i < last; ++i) {
        const auto j = static_cast<std::size_t>(clickStart + i);
        const float fade = 1.0f - static_cast<float>(i - cut + 1) * step;
        dst[j] += base * gain.at(j) * fade * src[i];
    }
}

}  // namespace tickwave
