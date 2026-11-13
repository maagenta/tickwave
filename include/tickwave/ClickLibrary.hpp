#ifndef TICKWAVE_CLICK_LIBRARY_HPP
#define TICKWAVE_CLICK_LIBRARY_HPP

#include <cstddef>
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

// Object that owns three pre-rendered mono click buffers.
//
// Create one instance and keep it for the lifetime of the metronome. It is
// immutable after construction, so it can be shared for reading from any
// thread. It does no allocation while rendering: mixInto() only adds samples
// into a buffer the caller already owns.
class ClickLibrary {
public:
    // Throws std::invalid_argument if the configuration is not usable.
    explicit ClickLibrary(const ClickConfig& config = ClickConfig{});

    ClickLibrary(const ClickLibrary&) = delete;
    ClickLibrary& operator=(const ClickLibrary&) = delete;
    ClickLibrary(ClickLibrary&&) noexcept = default;
    ClickLibrary& operator=(ClickLibrary&&) noexcept = default;
    ~ClickLibrary() = default;

    int getSampleRate() const noexcept { return config_.sampleRate; }
    const ClickConfig& getConfig() const noexcept { return config_; }

    // Mono PCM for one click, in the range [-1, 1].
    const float* getSamples(ClickType type) const noexcept;
    std::size_t getLength(ClickType type) const noexcept;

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

private:
    static std::vector<float> render(const ClickConfig& config, float hz, float gain);

    ClickConfig config_;
    std::vector<float> accent_;
    std::vector<float> beat_;
    std::vector<float> subdivision_;
};

}  // namespace tickwave

#endif  // TICKWAVE_CLICK_LIBRARY_HPP
