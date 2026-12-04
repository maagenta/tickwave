#ifndef TICKWAVE_CLICK_LIBRARY_HPP
#define TICKWAVE_CLICK_LIBRARY_HPP

#include "tickwave/SoundSet.hpp"
#include "tickwave/detail/DefaultSound.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <vector>

namespace tickwave {

// The three sounds a metronome click can play (see docs/DOMAIN.md §3).
enum class ClickType {
    Accent,       // first beat of a bar
    Beat,         // other beats
    Subdivision,  // clicks between beats
};

// A gain for one block that moves in a straight line from `from` to `to` over its first `frames`
// frames and stays at `to` after them. With `frames` 0 it is `to` from the first frame.
struct GainRamp {
    float from = 1.0f;
    float to = 1.0f;
    std::size_t frames = 0;

    // The gain at frame `frame` of the block.
    float at(std::size_t frame) const noexcept {
        return frame < frames
                   ? from + (to - from) * (static_cast<float>(frame + 1) / static_cast<float>(frames))
                   : to;
    }
};

// The three sounds of a SoundSet, prepared to play (ADR-0028, ADR-0030, ADR-0037).
//
// Each sound is prepared in three steps: its pitch is changed with shiftPitch, keeping its length,
// unless it is kC4Hz; it is converted to the output's rate with a windowed sinc, unless the rates
// are equal; and it is cut at its lengthMs, with a straight fade of kCutFadeMs (2 ms) down to 0,
// unless that is 0. Then it is made in several lengths: version 0 is the whole of it, and each
// version after it is half as long as the one before, made with fitLength(), down to the shortest
// gap between two clicks (900 BPM with 16 clicks per beat, kMaxClicksPerSecond). The metronome
// plays, for each click, the longest version that ends before the next one.
//
// The gain of each sound is not part of the preparation: the mixing functions apply it, so a
// change of gain prepares nothing again.
//
// Built by Metronome::setSound() and preview(), and kept while a run plays it. It is immutable
// after construction, so it can be shared for reading from any thread. It does no allocation while
// rendering: mixInto() and mixClick() only add samples into a buffer the caller already owns.
class ClickLibrary {
public:
    // 900 BPM (Metronome::kMaxTempo) × 16 clicks per beat (Pattern::kMaxSubdivisions) / 60.
    static constexpr int kMaxClicksPerSecond = 240;

    // When a click comes before the one sounding has ended, the one sounding fades out over
    // this long from there (ADR-0037). Not the fade at the end of a cut sound: that is the
    // namespace's kCutFadeMs, 2 ms.
    static constexpr float kCutFadeMs = 1.5f;

    // Prepares the three sounds of `sound`. Allocates and can take a few milliseconds per sound.
    // Throws std::invalid_argument if `sound` is not valid: the output rate is not between 1 and
    // 192 000; a sample is null, empty or has no rate; an hz is outside kMinPitchHz–kMaxPitchHz;
    // or a lengthMs is neither 0 nor kMinLengthMs–kMaxLengthMs.
    explicit ClickLibrary(const SoundSet& sound = detail::defaultSoundSet());

    // The same, taking from `reuse` (null entries are skipped) what does not have to be done
    // again (ADR-0031 item 3). A sound with the same sample, pitch, length and output rate is
    // shared as it is; one with the same sample, pitch and output rate keeps its pitched and
    // converted samples and is only cut again. One sample at one pitch in two roles of `sound`
    // is pitched once. A sample is the same when it is the same object, not equal samples.
    ClickLibrary(const SoundSet& sound, std::initializer_list<const ClickLibrary*> reuse);

    // The library save() gave as bytes, if they were made from this same `sound`, by this same
    // preparation (kPrepareVersion), and are whole: their mark, format, fingerprint, CRC-32 and
    // every length match (ADR-0038). nullptr otherwise. Bad bytes never throw, and nothing larger
    // than what they hold is allocated for them. Throws std::invalid_argument if `sound` is not
    // valid, as the constructor does.
    static std::shared_ptr<const ClickLibrary> restore(const SoundSet& sound,
                                                       std::span<const std::uint8_t> saved);

    // Every length of the three sounds, as bytes for the app to keep between launches
    // (ADR-0038). Little-endian on every target. Allocates.
    std::vector<std::uint8_t> save() const;

    ClickLibrary(const ClickLibrary&) = delete;
    ClickLibrary& operator=(const ClickLibrary&) = delete;
    ClickLibrary(ClickLibrary&&) noexcept = default;
    ClickLibrary& operator=(ClickLibrary&&) noexcept = default;
    ~ClickLibrary() = default;

    // The output's rate.
    int getSampleRate() const noexcept { return sound_.sampleRate; }

    // The sound it was prepared from.
    const SoundSet& getSound() const noexcept { return sound_; }

    // The gain of that sound, as the SoundSet gives it. The mixing functions apply it.
    float getGain(ClickType type) const noexcept;

    // Mono PCM for one click, whole (version 0), prepared, without its gain.
    const float* getSamples(ClickType type) const noexcept;
    std::size_t getLength(ClickType type) const noexcept;

    // The versions of a sound, 0 being the whole of it. `version` must be below the count.
    std::size_t getVersionCount(ClickType type) const noexcept;
    const float* getSamples(ClickType type, std::size_t version) const noexcept;
    std::size_t getLength(ClickType type, std::size_t version) const noexcept;

    // The longest version that is at most `gapFrames` long; the shortest one if none is.
    std::size_t versionFor(ClickType type, std::int64_t gapFrames) const noexcept;

    // Frames of ClickLibrary::kCutFadeMs, at least 1.
    std::size_t getCutFadeFrames() const noexcept { return cutFade_; }

    // Frames that `version` sounds for when a click `cut` frames after its start cuts it: its
    // length, or up to the end of the fade if the cut comes first.
    std::size_t getPlayedLength(ClickType type, std::size_t version,
                                std::int64_t cut) const noexcept;

    // Adds one click into `dst` (mono), starting at `dstOffset` frames into the buffer, scaled
    // by its sound's gain and by `gain`. Frames that fall outside `dst` are dropped, so a click
    // can be split across two consecutive blocks by calling this twice with different offsets.
    void mixInto(float* dst, std::size_t dstFrames, std::size_t dstOffset,
                 ClickType type, float gain = 1.0f) const noexcept;

    // Same as mixInto, but `clickStart` may be negative (the click began before this block) or
    // past the end (nothing is written). This is what lets a click that spans two audio blocks
    // be heard in full.
    void mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart,
                  ClickType type, float gain = 1.0f) const noexcept;

    // Same as mixClick, for one `version`, cut `cut` frames after its start: from there it
    // fades out over getCutFadeFrames() and then stops. A cut past its end changes nothing.
    void mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart, ClickType type,
                  std::size_t version, std::int64_t cut, float gain = 1.0f) const noexcept;

    // Same, with a gain that can change along the block: at frame j of `dst`, gain.at(j).
    void mixClick(float* dst, std::size_t dstFrames, std::ptrdiff_t clickStart, ClickType type,
                  std::size_t version, std::int64_t cut, const GainRamp& gain) const noexcept;

private:
    // One sound, prepared. `tuned` is the sound pitched and converted, before the cut, kept to be
    // cut again; it is null in a library restored from bytes.
    struct Role {
        std::shared_ptr<const std::vector<float>> tuned;
        std::vector<std::vector<float>> versions;
    };
    struct Restored {};

    ClickLibrary(Restored, const SoundSet& sound, std::shared_ptr<const Role> roles[3]);

    const std::vector<std::vector<float>>& versions(ClickType type) const noexcept;

    SoundSet sound_;
    std::shared_ptr<const Role> roles_[3];  // accent, beat, subdivision; may share one Role
    float gains_[3] = {1.0f, 1.0f, 1.0f};
    std::size_t cutFade_ = 1;
};

}  // namespace tickwave

#endif  // TICKWAVE_CLICK_LIBRARY_HPP
