#ifndef TICKWAVE_CLI_SESSION_HPP
#define TICKWAVE_CLI_SESSION_HPP

// The program as the app: it holds the settings, turns each command into calls to tickwave, runs
// the speed trainer, measures the taps and tells what is sounding. Everything that in Metronomy
// belongs to the app and not to the engine (PROPERTIES-CLI.md) is here, so it can be tested
// without a speaker or a terminal.
//
// Control thread only. The output, the keys and the terminal are main.cpp's and Console's.

#include "AudioShared.hpp"
#include "Properties.hpp"
#include "SpeedTrainer.hpp"
#include "TapTempo.hpp"
#include "tickwave/Mark.hpp"
#include "tickwave/Metronome.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace cli {

// What the Alt keys do (COMMANDS.md §11).
enum class Key {
    TempoUp1, TempoDown1, TempoUp5, TempoDown5,
    PlayStop, PauseResume, TapTempo, Silence,
    VolumeDown, VolumeUp, PercentDown, PercentUp,
};

class Session {
public:
    // Milliseconds on a steady clock: the taps are measured with it.
    using Clock = std::function<std::int64_t()>;
    static Clock steadyClock();

    struct Reply {
        std::vector<std::string> lines;  // what to print, in order
        bool quit = false;
    };
    // Where a command comes from: typed at the prompt, or by a key, which leaves out its `ok`.
    enum class From { Typed, Key };

    // `sampleRate` is the output's. The default sound is prepared with it.
    Session(tickwave::Metronome& met, AudioShared& audio, int sampleRate, Clock clock = steadyClock());

    // Prepares Knock, the sound without `--sound`. Says how.
    std::string prepareDefaultSound();

    // One line, as typed or as a key types it. Never throws: a mistake is an `error:` line and
    // changes nothing.
    Reply run(const std::string& line, From from = From::Typed);

    // At launch, `--path value`. Throws Error. The lines are what it would print.
    void launch(const std::string& path, const std::string& value, std::vector<std::string>& lines);

    // The command a key types, or empty if there is nothing to type (COMMANDS.md §11).
    std::string keyCommand(Key key) const;

    struct Tick {
        bool ended = false;       // the timer ended the run
        std::string message;      // what to say when it did
        std::string status;       // the status line
    };
    // Call often while the program runs: reads the marks, runs the speed trainer, sees the end of
    // the run and writes the status line.
    Tick tick();

    // Ends a run that is still going (the program is quitting). Says how long it played.
    std::string finish();

    bool running() const { return running_; }
    bool paused() const { return met_.isPaused(); }
    const State& state() const { return state_; }
    // The base tempo that sounds now: the speed trainer moves it during a run.
    std::int64_t currentTempo() const;
    // The output's buffer, in ms, if one was asked for. It is chosen before the output opens, so
    // main reads it with parseBuffer and tells the session.
    std::optional<int> bufferMs() const { return bufferMs_; }
    void setBufferMs(std::optional<int> ms) { bufferMs_ = ms; }
    static int parseBuffer(const std::string& text);  // 1 to 500; throws Error

private:
    // What to say after `ok`: a note on when the change takes effect, or a warning that a switch
    // that is on cannot act.
    struct Outcome {
        std::string note;
        std::string warning;
    };

    void word(const std::string& name, const std::string& arg, From from, Reply& reply);
    Outcome write(const std::string& path, const std::string& text);
    std::string readText(const std::string& path) const;
    void loadPreset(const std::string& path);

    // Gives tickwave what changed, and keeps `next` as the state. `tempoGiven`: the tempo was set,
    // even if to what it was, because the speed trainer may be somewhere else. Throws Error.
    Outcome commit(State next, bool tempoGiven = false);

    void play();
    void stop(Reply& reply, From from);
    std::string prepare(const tickwave::SoundSet& set, const std::string& name);
    void setSound(const std::string& text, std::string& line);
    std::string playedText() const;
    RunView view();
    State viewState() const;
    std::string statusLine();
    std::vector<std::string> showLines(bool all) const;
    std::vector<std::string> helpLines(const std::string& topic) const;
    void ok(Reply& reply, From from, const Outcome& outcome = {}) const;
    void setVolume(int percent);

    tickwave::Metronome& met_;
    AudioShared& audio_;
    int sampleRate_;
    Clock clock_;

    State state_;
    SpeedTrainer trainer_;
    TapTempo tap_;
    std::string soundArg_;            // what `sound` was given; empty is Knock
    std::optional<int> bufferMs_;
    int volumeBeforeSilence_ = -1;    // SN-5: where the volume goes back to; -1 when not silenced
    bool running_ = false;            // between play() and stop() or the end of the timer
    std::array<tickwave::Mark, tickwave::Metronome::kMaxMarks> marks_{};
    std::size_t markCount_ = 0;
};

}  // namespace cli

#endif  // TICKWAVE_CLI_SESSION_HPP
