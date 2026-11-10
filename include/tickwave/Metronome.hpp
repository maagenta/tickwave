#ifndef TICKWAVE_METRONOME_HPP
#define TICKWAVE_METRONOME_HPP

#include "tickwave/ClickLibrary.hpp"
#include "tickwave/Pattern.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

namespace tickwave {

// What a count-in is measured in.
enum class CountInUnit { Bars, Beats };

// Plays a Pattern at a tempo. It creates the ClickLibrary it uses in play().
//
// Threads:
//   - Control thread: setBpm, setMicroBpm, setPattern, setSound, setCountIn, play, pause,
//     resume, stop, getters.
//   - Audio thread: render().
// The tempo applies at the next click. The pattern also applies at the next click,
// and the bar grouping is counted from the bar that is sounding. setSound applies at
// the next play(), because play() creates a new ClickLibrary. setCountIn also applies
// at the next play(), because a count-in only happens there.
// play() and stop() must not run while render() is running. pause() and resume() may.
class Metronome {
public:
    // Tempo limits from DOMAIN.md (Tempo.MIN and Tempo.ABSOLUTE_MAX). The app's
    // default ceiling is 300 BPM; the app applies its own preference on top.
    static constexpr int kMinBpm = 1;
    static constexpr int kMaxBpm = 900;
    static constexpr std::int64_t kMinMicroBpm = 1000000;    // 1 BPM
    static constexpr std::int64_t kMaxMicroBpm = 900000000;  // 900 BPM

    // Count-in length, in bars or beats (TM-5).
    static constexpr int kMinCountIn = 1;
    static constexpr int kMaxCountIn = 99;

    // Defaults: 120 BPM, pattern [a, b, b, b], default sound.
    Metronome() = default;

    Metronome(const Metronome&) = delete;
    Metronome& operator=(const Metronome&) = delete;

    // Whole beats per minute, 1..900. Returns false and changes nothing if out of range.
    bool setBpm(int bpm) noexcept;

    // Tempo in micro-BPM (BPM × 1 000 000), for fractional tempos such as tempo %.
    // Returns false and changes nothing if the value is outside 1..900 BPM.
    bool setMicroBpm(std::int64_t microBpm) noexcept;

    // Rhythm of one bar. Copies the pattern; the audio thread does not allocate.
    void setPattern(const Pattern& pattern);

    // Throws std::invalid_argument if the sound is not valid.
    void setSound(const ClickConfig& sound);

    // Clicks played before bar 1, off by default. In bars, the first beat of each bar is
    // accented and the rest are plain beats, whatever the pattern says; a bar is as long
    // as the pattern at play(). In beats, all are plain beats. Counts 1..99.
    // Turns the count-in on. Returns false and changes nothing if n is out of range.
    bool setCountIn(CountInUnit unit, int n) noexcept;

    // Turns the count-in off or back on, keeping its unit and length (at first, 1 bar).
    void setCountIn(bool enabled) noexcept;

    // Values as last requested. The sound in use may still be the previous one.
    std::int64_t microBpm() const noexcept { return requestedMicroBpm_; }
    const Pattern& pattern() const noexcept { return requestedPattern_; }
    const ClickConfig& sound() const noexcept { return sound_; }

    // Creates a ClickLibrary from the current sound and plays from the first beat, or
    // from the count-in if it is on. Always from the beginning, also when paused.
    void play();

    // Keeps the position: nothing new sounds, and the clicks that were sounding finish.
    // Does nothing when stopped. Safe while render() runs.
    void pause() noexcept;

    // Goes on from where pause() left it, with no count-in. Does nothing unless paused.
    // Safe while render() runs.
    void resume() noexcept;

    // Stops and discards the clicks that are sounding. Silent until the next play().
    void stop() noexcept;

    // true between play() and stop(), paused or not.
    bool isRunning() const noexcept { return running_; }

    // true between pause() and resume(), play() or stop().
    bool isPaused() const noexcept { return paused_.load(std::memory_order_acquire); }

    // Audio thread. Overwrites dst with `frames` mono samples. Silent when stopped.
    void render(float* dst, std::size_t frames) noexcept;

    // Frame of a position `ticks` after the reference point, rounded down. Exact:
    // it does not accumulate rounding errors and does not overflow for sample rates
    // up to 192 kHz and runs of more than a billion beats.
    static std::int64_t framesForTicks(std::int64_t ticks, std::int64_t microBpm,
                                       std::int64_t sampleRate) noexcept;

private:
    struct Voice {
        ClickType type;
        std::int64_t frame;
    };
    struct Click {
        std::int64_t tick;
        std::uint8_t bits;  // Pattern::kAccentBit | kBeatBit | kSubdivisionBit, 0 = silence
    };
    static constexpr std::size_t kMaxVoices = 64;

    Click nextClickAfter(std::int64_t last) const noexcept;
    void takePending() noexcept;
    void switchPattern(std::int64_t beat) noexcept;
    void addVoice(ClickType type, std::int64_t frame) noexcept;
    void mixVoices(float* dst, std::size_t frames) noexcept;

    // Control thread.
    std::int64_t requestedMicroBpm_ = 120000000;
    Pattern requestedPattern_;
    ClickConfig sound_;
    bool countInEnabled_ = false;
    CountInUnit countInUnit_ = CountInUnit::Bars;
    int countInLength_ = 1;

    // Control -> audio handoff. 0 = nothing pending.
    std::atomic<std::int64_t> pendingMicroBpm_{0};
    std::mutex patternMutex_;
    Pattern pendingPattern_;  // guarded by patternMutex_
    std::atomic<bool> patternDirty_{false};
    std::atomic<bool> paused_{false};  // read once per block

    // Audio thread.
    std::unique_ptr<ClickLibrary> clicks_;
    std::int64_t sampleRate_ = 48000;
    bool running_ = false;
    std::int64_t microBpm_ = 120000000;  // tempo in use
    std::int64_t heldMicroBpm_ = 0;      // waiting for the next click (0 = none)
    Pattern pattern_;                    // pattern in use
    Pattern heldPattern_;                // waiting for the next click
    bool hasHeldPattern_ = false;
    std::int64_t countInBeats_ = 0;      // beats before bar 1 (0 = no count-in)
    std::int64_t countInBar_ = 1;        // beats in a bar of the count-in
    bool countInAccents_ = false;        // accent the first beat of each of those bars
    std::int64_t originBeat_ = 0;        // first beat of the current bar grouping
    std::int64_t prevTick_ = -1;         // last click scheduled (-1 = none yet)
    std::int64_t prevFrame_ = 0;
    std::int64_t anchorTick_ = 0;        // reference point for frame positions
    std::int64_t anchorFrame_ = 0;
    std::int64_t blockStart_ = 0;        // absolute frame at the start of the next render
    Voice voices_[kMaxVoices]{};
    std::size_t voiceCount_ = 0;
};

}  // namespace tickwave

#endif  // TICKWAVE_METRONOME_HPP
