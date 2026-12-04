#ifndef TICKWAVE_METRONOME_HPP
#define TICKWAVE_METRONOME_HPP

#include "tickwave/ClickLibrary.hpp"
#include "tickwave/Mark.hpp"
#include "tickwave/Pattern.hpp"
#include "tickwave/Preset.hpp"
#include "tickwave/SoundSet.hpp"
#include "tickwave/detail/DefaultSound.hpp"
#include "tickwave/detail/Seqlock.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

namespace tickwave {

// Plays a Pattern at a tempo, on one channel: a click starts as the one before it ends (ADR-0037).
// setSound() prepares the ClickLibrary, each sound in several lengths, and play() takes the one
// last prepared; each click plays the longest length that ends before the next click.
//
// A run goes from play() to stop(), or to the end of its timer. Inside it, startPreset() starts
// another preset without a stop (ADR-0020). What sounds from which frame is told by the marks.
//
// Threads:
//   - Control thread: the setters, startPreset, cancelPending, setTempoAt, cancelTempoAt, play,
//     pause, resume, stop, preview, previewSet, getters.
//   - Loading thread, or any thread but the audio one: setSound, savePrepared (ADR-0031). They can
//     run while play() and preview() do.
//   - Audio thread: render().
//   - Any thread: marks(), isPreviewing().
// The tempo, the tempo % and the pattern apply at the next click; the pattern's bars are counted
// from the bar that is sounding. Mute bars/beats as ENGINE §9 says: switched on or changed, at the
// next bar or beat; switched off, at the next click. The master volume and the mixer apply at the
// next block, with a short ramp. setSound, setCountIn and setTimer apply at the next play(). Every
// setter is safe while render() runs, and so are startPreset, cancelPending, setTempoAt,
// cancelTempoAt, pause, resume and preview. play() and stop() must not run while render() is
// running.
class Metronome {
public:
    // Tempo limits from DOMAIN.md (Tempo.MIN and Tempo.ABSOLUTE_MAX). The app's
    // default ceiling is 300 BPM; the app applies its own preference on top.
    static constexpr std::int64_t kMinTempo = bpm(1);
    static constexpr std::int64_t kMaxTempo = bpm(900);

    // Tempo % buttons (TP-9).
    static constexpr int kMinTempoPercent = 10;
    static constexpr int kMaxTempoPercent = 200;

    // Count-in length, in bars or beats (TM-5).
    static constexpr int kMinCountIn = 1;
    static constexpr int kMaxCountIn = 99;

    // Timer (TM-1, TM-2): 1 to 9999 bars, or up to 99:59.
    static constexpr int kMinTimerBars = 1;
    static constexpr int kMaxTimerBars = 9999;
    static constexpr int kMaxTimerSeconds = 5999;

    // Mute bars/beats (ST-7 to ST-9): N and M of Regular bars, and the percentage of the random
    // modes, in steps of kMutePercentStep. Increase over is 0, 30, 60, 120 or 300 seconds.
    static constexpr int kMinMuteBars = 1;
    static constexpr int kMaxMuteBars = 99;
    static constexpr int kMinMutePercent = 5;
    static constexpr int kMaxMutePercent = 95;
    static constexpr int kMutePercentStep = 5;

    // Master volume (SN-4) and the mixer's faders (SN-3), in percent: 100 plays the sound as it
    // is, 0 is silence.
    static constexpr int kMinVolume = 0;
    static constexpr int kMaxVolume = 150;

    // A change of volume or of a fader goes to the new gain over this long, so that a change in
    // the middle of a click is not heard as a pop.
    static constexpr float kGainRampMs = 5.0f;

    // The soft limiter: below this the output is left as it is; above it, it bends towards 1.0
    // and never passes it.
    static constexpr float kLimiterKnee = 0.9f;

    // previewSet() plays the accent, the beat and the subdivision this far apart (ADR-0023).
    static constexpr int kPreviewSetGapMs = 250;

    // The marks kept: marks() copies at most this many, and a new one is written over the oldest.
    static constexpr std::size_t kMaxMarks = 64;

    // Defaults: 120 BPM, pattern [a, b, b, b], the default sound (defaultSoundSet()), already
    // prepared, master volume and faders at 100 %.
    Metronome() = default;

    Metronome(const Metronome&) = delete;
    Metronome& operator=(const Metronome&) = delete;

    // Tempo in micro-BPM, 1..900 BPM: setTempo(bpm(120)), or setTempo(123300000) for 123.3.
    // Returns false and changes nothing if out of range.
    bool setTempo(std::int64_t tempo) noexcept;

    // Scales the tempo for practice, 10..200 %; 100 plays the tempo as set. The tempo that
    // sounds is the tempo times the percentage, recalculated whenever either changes, also when
    // a preset starts: the percentage is not part of a preset. Applied at the next click.
    // Returns false and changes nothing if out of range.
    bool setTempoPercent(int percent) noexcept;

    // Rhythm of one bar. Copies the pattern; the audio thread does not allocate.
    void setPattern(const Pattern& pattern) noexcept;

    // Prepares the sound for the next play(): each of its three sounds pitched, converted to the
    // output's rate and cut, and then in every length (ADR-0028, ADR-0030, ADR-0037). It allocates
    // and can take a few milliseconds, so the app calls it as soon as the sound changes, not at
    // Play. Until it is called, the default sound is ready. What did not change since the sound
    // prepared before, or the one a preview prepared, is not done again (ADR-0031).
    // Any thread but the audio one, also while play() runs: play() takes the last sound fully
    // prepared. Two calls at once run one after the other, and the last one wins.
    // Throws std::invalid_argument if the sound is not valid (see ClickLibrary); the sound
    // prepared before stays.
    void setSound(const SoundSet& sound);

    // As setSound(sound), but first looks at `saved`, bytes savePrepared() gave before. If they
    // were made from this same `sound`, by this same preparation, and are whole, it uses them and
    // prepares nothing: returns true. Otherwise it prepares as setSound(sound) does and returns
    // false, and the app saves the new bytes (ADR-0038). Bad bytes never throw; an invalid
    // `sound` throws as setSound() does.
    bool setSound(const SoundSet& sound, std::span<const std::uint8_t> saved);

    // The sound setSound() last prepared, every length of the three, as bytes for the app to
    // keep in its cache (ADR-0038). Allocates: off the audio thread.
    std::vector<std::uint8_t> savePrepared() const;

    // Clicks played before bar 1, off by default. In bars, the first beat of each bar is
    // accented and the rest are plain beats, whatever the pattern says; a bar is as long
    // as the pattern at play(). In beats, all are plain beats. Counts 1..99.
    // Turns the count-in on. Returns false and changes nothing if n is out of range.
    bool setCountIn(CountInUnit unit, int n) noexcept;

    // Turns the count-in off or back on, keeping its unit and length (at first, 1 bar).
    void setCountIn(bool enabled) noexcept;

    // The timer that ends the run: 1..9999 bars, or 0..5999 seconds, 0 being no time set.
    // Applies at the next play(). Returns false and changes nothing if a value is out of range.
    bool setTimer(const Timer& timer) noexcept;

    // Mute bars/beats, whole: what is left out goes back to its default, so send the whole of it
    // each time. With no seed while playing, the run keeps its seed. Returns false and changes
    // nothing if N or M is out of 1..99, a percentage out of 5..95 or not a multiple of 5, or
    // Increase over is not 0, 30, 60, 120 or 300.
    bool setMute(const MuteSpec& mute) noexcept;

    // The speed trainer's step (ADR-0022, ENGINE §9): the base tempo `tempo` starts at the first
    // click of beat `beat`, counted from bar 1 of the preset that is sounding as in the marks
    // (tick ÷ 720 720), wherever the app's thread is by then. It changes the base tempo as
    // setTempo() does, so the tempo % applies on top, and it writes a mark. There is one step
    // waiting: a later call replaces it. A setTempo() or setTempoPercent() does not clear it, but
    // if one lands on the same click, it wins and the step is dropped. It waits through a pause;
    // play(), stop() and a preset that starts clear it. Returns false and changes nothing if the
    // tempo is out of range, nothing is playing or paused, or the beat has already been reached.
    bool setTempoAt(std::int64_t tempo, std::int64_t beat) noexcept;

    // Clears the step setTempoAt() left waiting. The tempo stays where it is.
    void cancelTempoAt() noexcept;

    // Master volume, 0..150 %: the gain of every block, before the limiter. 0 is how the app
    // mutes (SN-5): render() goes on, and so do the marks. Applies at the next block, with a ramp
    // of kGainRampMs. Returns false and changes nothing if out of range.
    bool setMasterVolume(int percent) noexcept;

    // The mixer: the gain of one click type, 0..150 %, on top of its sound's own gain. Applies at
    // the next block, with a ramp of kGainRampMs; the count-in's clicks follow it too. Returns
    // false and changes nothing if out of range.
    bool setMixerFader(ClickType type, int percent) noexcept;

    // Another preset, from its beginning, with its count-in, at `when`, without a stop. The
    // position, the played frames and the timer start again there; the tempo % and the sound stay.
    // There is one pending preset: a later call replaces it, and stop() drops it. A setter called
    // meanwhile changes what is sounding, not the preset waiting. While paused, a pending preset
    // waits; with At::Now it is put at its start, still paused. While stopped, it is the preset
    // that the next play() starts, whatever `when`. Returns false and changes nothing if a value
    // of the preset is out of range, as the setters do.
    bool startPreset(const Preset& preset, At when) noexcept;

    // Withdraws the preset that is waiting, so that nothing starts at its `At` and the run goes
    // on as if startPreset had not been called: with the timer of the preset in force, and no
    // preset to take over, the run ends there (ENGINE §9). Does nothing if no preset is waiting,
    // and while stopped, where a preset is not waiting but loaded for the next play(). Safe while
    // render() runs. A preset that has already started stays: the call cannot undo it, and the
    // mark with the next `preset` number says it did. If the timer in seconds was already reached
    // with the preset waiting, the run ends at the end of that bar. The values asked for (the
    // getters, and what the next play() starts) are not changed: they stay those of the preset
    // withdrawn, until something asks for others.
    void cancelPending() noexcept;

    // Values as last requested, by a setter or by startPreset. What sounds may still be the
    // previous value, or the preset in force if a setter was called while one was pending.
    std::int64_t getTempo() const noexcept { return requestedMicroBpm_; }  // the tempo as set
    int getTempoPercent() const noexcept { return tempoPercent_; }

    // getTempo() × getTempoPercent() / 100, in micro-BPM. It can pass the app's maximum BPM; it
    // only stays inside what the engine can play, 1..900 BPM.
    std::int64_t getTempoAfterPercent() const noexcept;
    const Pattern& getPattern() const noexcept { return requestedPattern_; }

    // The sound setSound() last prepared. A copy: setSound() can change it from another thread.
    SoundSet getSound() const;

    int getMasterVolume() const noexcept { return mix_.master; }
    int getMixerFader(ClickType type) const noexcept;

    // The seed of Mute bars/beats in use: the one given, or the one drawn at play(). Kept after
    // stop(), so a run can be repeated. Empty before the first play(); 0 is a valid seed.
    std::optional<std::uint64_t> getMuteSeed() const noexcept;

    // Takes the sound setSound() last prepared fully and plays from the first beat, or from the
    // count-in if it is on. Always from the beginning, also when paused. Cuts a preview.
    void play();

    // Keeps the position: nothing new sounds, and the clicks that were sounding finish.
    // Does nothing when stopped. Safe while render() runs.
    void pause() noexcept;

    // Goes on from where pause() left it, with no count-in. Does nothing unless paused.
    // Safe while render() runs.
    void resume() noexcept;

    // Ends the run, drops the pending preset and the tempo step, and discards the clicks that are
    // sounding. Writes an Ended mark. Silent until the next play().
    void stop() noexcept;

    // true between play() and stop() or the end of the timer, paused or not.
    bool isRunning() const noexcept { return running_ && !ended_.load(std::memory_order_acquire); }

    // true between pause() and resume(), play() or stop().
    bool isPaused() const noexcept { return paused_.load(std::memory_order_acquire); }

    // Only while stopped (ADR-0023): plays sound `type` of `sound` once, now, prepared as
    // setSound() prepares it, through render(), so the master volume, the fader of that sound and
    // the limiter apply. It does not change getSound() and writes no mark. A new preview cuts the
    // one sounding, with no fade, and play() cuts it. Safe while render() runs: if it is mixing,
    // this waits for it, one block at most. Returns false and does nothing while playing or
    // paused, or if `sound` is not valid (where setSound() throws).
    bool preview(const SoundSet& sound, ClickType type);

    // As preview(), but plays the accent, the beat and the subdivision of `sound` in that order,
    // kPreviewSetGapMs apart: one preview, for a tap on a sound set. Each plays the longest of its
    // lengths that ends before the next, as in a run.
    bool previewSet(const SoundSet& sound);

    // Any thread. true while a preview still has samples to write, up to the end of the last of
    // the three for previewSet(). While it is true, the output calls render() even when stopped.
    bool isPreviewing() const noexcept { return previewing_.load(std::memory_order_acquire); }

    // Any thread. Copies the newest marks into `out`, oldest first, at most `max` and at most
    // kMaxMarks; returns how many. Every mark copied is whole.
    std::size_t marks(Mark* out, std::size_t max) const noexcept;

    // Audio thread. Overwrites dst with `frames` mono samples: the clicks of the run and of a
    // preview, through the faders, the master volume and the limiter, so no sample is outside
    // ±1.0. Silent when stopped and not previewing. Never waits, allocates or frees.
    void render(float* dst, std::size_t frames) noexcept;

    // Frame of a position `ticks` after the reference point, rounded down. Exact:
    // it does not accumulate rounding errors and does not overflow for sample rates
    // up to 192 kHz and runs of more than a billion beats.
    static std::int64_t ticksToFrames(std::int64_t ticks, std::int64_t microBpm,
                                       std::int64_t sampleRate) noexcept;

private:
    // A click sounding: its sounds, each in the version chosen for it. Up to the cut, where the
    // next click starts, it plays as it is; from there it fades out (ADR-0037).
    struct Voice {
        std::int64_t frame = 0;
        std::int64_t cut = 0;     // frames after `frame`; kNoCut until a click cuts it
        std::uint8_t bits = 0;    // Pattern::kAccentBit | kBeatBit | kSubdivisionBit
        std::uint8_t version[3] = {};  // per ClickType: accent, beat, subdivision
        bool countIn = false;     // a click of the count-in: the faders do not apply (C7)
    };
    static constexpr std::int64_t kNoCut = std::numeric_limits<std::int64_t>::max();
    struct Click {
        std::int64_t tick;
        std::uint8_t bits;  // Pattern::kAccentBit | kBeatBit | kSubdivisionBit, 0 = silence
    };
    // The next click, worked out without changing anything: commit() applies it.
    struct Plan {
        std::int64_t tick = 0;
        std::int64_t frame = 0;
        std::int64_t beat = 0;
        std::uint8_t bits = 0;
        bool beatStart = false;   // the first click of its beat
        bool barStart = false;    // the first click of a bar, from bar 1 on
        bool countIn = false;
        std::int64_t bar = 0;     // from bar 1 on: its index, 0 for bar 1
        bool newPattern = false;  // the held pattern applies at this click
        std::int64_t origin = 0;
        std::int64_t originBar = 0;
        bool newTempo = false;    // the held tempo, or the step, applies at this click
        bool takeStep = false;    // the step of setTempoAt applies at this click
        bool dropStep = false;    // the step lands with the user's own tempo: dropped
        std::int64_t anchorFrame = 0;
        std::int64_t anchorTick = 0;
        std::int64_t microBpm = 0;
    };
    // What the setters publish, whole (ADR-0020 item 2). Each value carries the number of the
    // call that last set it, so the audio thread applies only what changed, and nothing older
    // than the preset in force.
    struct Settings {
        std::int64_t tempo = bpm(120);
        std::uint64_t tempoOp = 0;
        int percent = 100;
        std::uint64_t percentOp = 0;
        Pattern pattern;
        std::uint64_t patternOp = 0;
        MuteSpec mute;
        std::uint64_t muteOp = 0;
        bool hasStep = false;           // setTempoAt; false after cancelTempoAt
        std::int64_t stepTempo = 0;
        std::int64_t stepBeat = 0;
        std::uint64_t stepOp = 0;
    };
    struct PendingPreset {
        Preset preset;
        At at = At::EndOfBar;
        std::uint64_t op = 0;
        bool cancel = false;  // withdraws the waiting preset instead of replacing it
    };
    // The master volume and the faders, in percent: published apart from Settings, because they
    // apply also while stopped, to a preview.
    struct MixSettings {
        int master = 100;
        int fader[3] = {100, 100, 100};  // accent, beat, subdivision
    };
    // A gain on the audio thread that moves to its target in a straight line.
    struct Ramp {
        float current = 1.0f;
        float target = 1.0f;
        std::size_t left = 0;  // frames until it gets there

        GainRamp forBlock() const noexcept { return GainRamp{current, target, left}; }
        void moveTo(float to, std::size_t frames) noexcept;
        void snap(float to) noexcept { current = target = to; left = 0; }
        void advance(std::size_t frames) noexcept;
    };
    // A sound of a preview: where it starts, in frames from the start of the preview.
    struct PreviewVoice {
        ClickType type = ClickType::Accent;
        std::int64_t start = 0;
        std::size_t version = 0;
    };
    // One channel: the click sounding, and those still fading out where a click cut them.
    static constexpr std::size_t kMaxVoices = 4;

    std::int64_t afterPercent(std::int64_t tempo, int percent) const noexcept;
    void publishSettings() noexcept;
    void adoptSeed(std::uint64_t seed) noexcept;
    std::shared_ptr<const ClickLibrary> prepare(const SoundSet& sound);
    void handOver(const SoundSet& sound, std::shared_ptr<const ClickLibrary> prepared);
    bool startPreview(const SoundSet& sound, const ClickType* types, std::size_t count);

    // Audio thread, and play() and stop() while render() is not running.
    void renderRun(float* dst, std::size_t frames) noexcept;
    void takeMix() noexcept;
    void mixPreview(float* dst, std::size_t frames) noexcept;
    void finish(float* dst, std::size_t frames) noexcept;
    void takeSettings() noexcept;
    void takePreset() noexcept;
    void applyMute(const MuteSpec& next) noexcept;
    void beginPreset(const Preset& preset, std::int64_t frame) noexcept;
    void beginPending(std::int64_t frame) noexcept;
    void schedule(std::int64_t blockEnd) noexcept;
    Plan plan() const noexcept;
    void applyPlan(const Plan& p) noexcept;
    void commit(const Plan& p) noexcept;
    bool decideMute(const Plan& p) noexcept;
    std::int64_t chance(const RandomMute& mode, std::int64_t played) const noexcept;
    void endRun(std::int64_t frame, std::int64_t tick) noexcept;
    Click nextClickAfter(std::int64_t last, const Pattern& pattern,
                         std::int64_t origin) const noexcept;
    std::int64_t tickAt(std::int64_t frame) const noexcept;
    std::int64_t holdTick() const noexcept;
    std::int64_t playedAt(std::int64_t frame) const noexcept;
    void writeMark(std::int64_t frame, State state, std::int64_t tick) noexcept;
    void writeMarkAt(std::int64_t frame, State state) noexcept;
    std::int64_t gapAfter(const Plan& p) const noexcept;
    void addClick(std::uint8_t bits, std::int64_t frame, std::int64_t gap, bool countIn) noexcept;
    std::int64_t voiceEnd(const Voice& v) const noexcept;
    void mixVoice(const Voice& v, float* dst, std::size_t frames) const noexcept;
    void mixVoices(float* dst, std::size_t frames) noexcept;

    // Control thread: what was requested, by a setter or by startPreset.
    std::int64_t requestedMicroBpm_ = bpm(120);
    int tempoPercent_ = 100;
    Pattern requestedPattern_;
    CountIn countIn_;
    Timer timer_;
    MuteSpec mute_;
    MixSettings mix_;

    // The sound (ADR-0031): setSound() prepares under prepareMutex_, one call at a time, and
    // hands the result over under soundMutex_, which play() and preview() also take to read it.
    // render() never takes either.
    std::mutex prepareMutex_;
    mutable std::mutex soundMutex_;
    SoundSet sound_ = detail::defaultSoundSet();
    std::shared_ptr<const ClickLibrary> prepared_ = std::make_shared<const ClickLibrary>(sound_);
    std::shared_ptr<const ClickLibrary> previewHeld_;  // the preview's sound, kept alive here

    // Control -> audio handoff (ADR-0020 item 2): the setters' copy of the configuration,
    // published whole, the pending preset, and the mix.
    Settings settings_;
    std::uint64_t ops_ = 0;  // numbers every setter call and startPreset
    detail::Handoff<Settings> settingsBox_;
    detail::Handoff<PendingPreset> presetBox_;
    detail::Handoff<MixSettings> mixBox_;
    std::atomic<bool> paused_{false};  // read once per block

    // The preview's swap (ADR-0023 item 8): preview() sets `swapping_` and waits while
    // `mixing_`, which render() holds for each block, is set. While `swapping_` is set, render()
    // leaves the preview alone. Sequentially consistent, so a render() that starts during the
    // swap always sees `swapping_`.
    std::atomic<bool> swapping_{false};
    std::atomic<bool> mixing_{false};
    std::atomic<bool> previewing_{false};
    const ClickLibrary* previewClicks_ = nullptr;  // owned by previewHeld_
    PreviewVoice previewVoices_[3];
    std::size_t previewCount_ = 0;     // 0: no preview
    std::int64_t previewPos_ = 0;      // frames rendered since the preview began
    int previewRate_ = 48000;

    // Audio -> any thread.
    std::atomic<bool> ended_{false};  // the timer ended the run
    std::atomic<bool> hasSeed_{false};
    std::atomic<std::uint64_t> seed_{0};
    std::atomic<std::int64_t> lastBeat_{std::numeric_limits<std::int64_t>::min()};  // from bar 1
    detail::Ring<Mark, kMaxMarks> marks_;

    // Audio thread.
    std::shared_ptr<const ClickLibrary> clicks_;  // set by play() only
    float* block_ = nullptr;             // the block render() is writing, while it does
    std::size_t blockFrames_ = 0;
    std::int64_t sampleRate_ = 48000;
    bool running_ = false;
    bool wasPaused_ = false;             // the last block was paused
    std::uint64_t seenSettings_ = 0;     // values published and taken
    std::uint64_t seenTempoOp_ = 0;
    std::uint64_t seenPercentOp_ = 0;
    std::uint64_t seenPatternOp_ = 0;
    std::uint64_t seenMuteOp_ = 0;
    std::uint64_t seenStepOp_ = 0;
    std::uint64_t seenPresets_ = 0;
    std::uint64_t presetOp_ = 0;         // the call that started the preset in force
    std::uint64_t seenMix_ = 0;
    Ramp master_;
    Ramp fader_[3];
    int mixRate_ = 48000;                // the rate the ramps are timed at
    bool previewWasActive_ = false;      // a preview was sounding at the end of the last block

    // The preset in force.
    int preset_ = 0;                     // 1 after play(), one more at each switch
    std::int64_t baseMicroBpm_ = bpm(120);  // the tempo as set, before the percentage
    int percent_ = 100;
    std::int64_t microBpm_ = bpm(120);   // tempo in use
    std::int64_t heldMicroBpm_ = 0;      // waiting for the next click (0 = none)
    bool userTempoHeld_ = false;         // a setTempo or setTempoPercent waits for the next click
    Pattern pattern_;                    // pattern in use
    Pattern heldPattern_;                // waiting for the next click
    bool hasHeldPattern_ = false;
    bool hasStep_ = false;               // setTempoAt: a base tempo waits for its beat
    std::int64_t stepTempo_ = 0;
    std::int64_t stepBeat_ = 0;          // from bar 1
    std::int64_t countInBeats_ = 0;      // beats before bar 1 (0 = no count-in)
    std::int64_t countInBar_ = 1;        // beats in a bar of the count-in
    bool countInAccents_ = false;        // accent the first beat of each of those bars
    Timer timerInForce_;
    bool timerReached_ = false;          // reached while a preset was pending
    MuteSpec muteInForce_;
    std::uint64_t muteSeed_ = 0;

    // The next preset.
    bool hasPending_ = false;
    PendingPreset pending_;

    // Mute bars/beats (ENGINE §9, ADR-0025).
    std::int64_t regularStartBar_ = 0;   // where the Regular bars cycle starts
    bool regularRestart_ = false;        // restart it at the next bar
    std::int64_t barsRiseStart_ = 0;     // played frames where Increase over starts rising
    bool barsRiseRestart_ = false;
    std::int64_t beatsRiseStart_ = 0;
    bool beatsRiseRestart_ = false;
    bool regularSilent_ = false;         // what silences the bar or beat that is sounding
    bool barsSilent_ = false;
    bool beatsSilent_ = false;
    bool muted_ = false;                 // as in the newest mark
    bool holding_ = false;               // the newest mark holds the position back (C20)

    // Position. Ticks count from the first beat of the preset's count-in; frames are stream
    // frames, which stand still while paused.
    std::int64_t originBeat_ = 0;        // first beat of the current bar grouping
    std::int64_t originBar_ = 0;         // its bar index, 0 for bar 1
    std::int64_t prevTick_ = -1;         // last click scheduled (-1 = none yet)
    std::int64_t prevFrame_ = 0;
    std::int64_t anchorTick_ = 0;        // reference point for frame positions
    std::int64_t anchorFrame_ = 0;
    std::int64_t blockStart_ = 0;        // stream frame at the start of the next render
    std::int64_t pausedFrames_ = 0;      // frames rendered while paused, for the marks' `frame`
    bool bar1Known_ = false;             // bar 1 of the preset has started
    std::int64_t bar1Frame_ = 0;
    std::int64_t runPlayedBase_ = 0;     // played frames of the presets before this one
    Voice voices_[kMaxVoices]{};
    std::size_t voiceCount_ = 0;
};

}  // namespace tickwave

#endif  // TICKWAVE_METRONOME_HPP
