#ifndef TICKWAVE_CLICK_LIBRARY_HPP
#define TICKWAVE_CLICK_LIBRARY_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tickwave {

// The three sounds a metronome click can play (see docs/DOMAIN.md §3).
enum class ClickType {
    Accent,       // first beat of a bar
    Beat,         // other beats
    Subdivision,  // clicks between beats
};

// Parameters used to synthesise the three click sounds.
struct ClickConfig {
    int sampleRate = 48000;     // frames per second, must be > 0
    float accentHz = 1500.0f;   // pitch of the accent click
    float beatHz = 1000.0f;     // pitch of the beat click
    float subdivisionHz = 750.0f;
    float accentGain = 1.0f;
    float beatGain = 0.7f;
    float subdivisionGain = 0.45f;
    float lengthMs = 30.0f;     // duration of each click, must be > 0
    float attackMs = 1.0f;     // linear fade-in to avoid clicks in the click
};

// Object that owns the three click sounds, each pre-rendered in several lengths (ADR-0037).
//
// Version 0 of a sound is the whole of it; each version after it is half as long as the one
// before, made with fitLength(), down to the shortest gap between two clicks: 900 BPM with 16
// clicks per beat, kMaxClicksPerSecond. The metronome plays, for each click, the longest version
// that ends before the next one.
//
// Built by Metronome::setSound(), and kept while a run plays it. It is immutable after
// construction, so it can be shared for reading from any thread. It does no allocation while
// rendering: mixInto() and mixClick() only add samples into a buffer the caller already owns.
class ClickLibrary {
public:
    // 900 BPM (Metronome::kMaxTempo) × 16 clicks per beat (Pattern::kMaxSubdivisions) / 60.
    static constexpr int kMaxClicksPerSecond = 240;

    // When a click comes before the one sounding has ended, the one sounding fades out over
    // this long from there (ADR-0037).
    static constexpr float kCutFadeMs = 1.5f;

    // Throws std::invalid_argument if the configuration is not usable.
    explicit ClickLibrary(const ClickConfig& config = ClickConfig{});

    ClickLibrary(const ClickLibrary&) = delete;
    ClickLibrary& operator=(const ClickLibrary&) = delete;
    ClickLibrary(ClickLibrary&&) noexcept = default;
    ClickLibrary& operator=(ClickLibrary&&) noexcept = default;
    ~ClickLibrary() = default;

    int getSampleRate() const noexcept { return config_.sampleRate; }
    const ClickConfig& getConfig() const noexcept { return config_; }

    // Mono PCM for one click, whole (version 0), in the range [-1, 1].
    const float* getSamples(ClickType type) const noexcept;
    std::size_t getLength(ClickType type) const noexcept;

    // The versions of a sound, 0 being the whole of it. `version` must be below the count.
    std::size_t getVersionCount(ClickType type) const noexcept;
    const float* getSamples(ClickType type, std::size_t version) const noexcept;
    std::size_t getLength(ClickType type, std::size_t version) const noexcept;

    // The longest version that is at most `gapFrames` long; the shortest one if none is.
    std::size_t versionFor(ClickType type, std::int64_t gapFrames) const noexcept;

    // Frames of kCutFadeMs, at least 1.
    std::size_t getCutFadeFrames() const noexcept { return cutFade_; }

    // Frames that `version` sounds for when a click `cut` frames after its start cuts it: its
    // length, or up to the end of the fade if the cut comes first.
    std::size_t getPlayedLength(ClickType type, std::size_t version,
                                std::int64_t cut) const noexcept;

    // Adds one click into `dst` (mono), starting at `dstOffset` frames into
    // the buffer and scaled by `gain`. Frames that fall outside `dst` are
    // dropped, so a click can be split across two consecutive blocks by
    // calling this twice with different offsets.
    void mixInto(float* dst, std::size_t dstFrames, std::size_t dstOffset,
                 ClickType type, float gain = 1.0f) const noexcept;

    // Same as mixInto, but `clickStart` may be negative (the click began
    // before this block) or past the end (nothing is written). This is what
    // lets a click that spans two audio blocks be heard in full.
    void mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart,
                  ClickType type, float gain = 1.0f) const noexcept;

    // Same as mixClick, for one `version`, cut `cut` frames after its start: from there it
    // fades out over getCutFadeFrames() and then stops. A cut past its end changes nothing.
    void mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart, ClickType type,
                  std::size_t version, std::int64_t cut, float gain = 1.0f) const noexcept;

private:
    static std::vector<float> render(const ClickConfig& config, float hz, float gain);
    static std::vector<std::vector<float>> versionsOf(std::vector<float> whole, int sampleRate);
    const std::vector<std::vector<float>>& versions(ClickType type) const noexcept;

    ClickConfig config_;
    std::vector<std::vector<float>> accent_;
    std::vector<std::vector<float>> beat_;
    std::vector<std::vector<float>> subdivision_;
    std::size_t cutFade_ = 1;
};

}  // namespace tickwave

#endif  // TICKWAVE_CLICK_LIBRARY_HPP
