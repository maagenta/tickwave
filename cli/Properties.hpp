#ifndef TICKWAVE_CLI_PROPERTIES_HPP
#define TICKWAVE_CLI_PROPERTIES_HPP

// The properties the CLI can read and set (MANUAL.md, OPTIONS), with their ranges and defaults.
//
// One table describes each of them: its path (`mute.randomBars.percent`), what kind of value it
// takes, its range, its default, and how to read and write it in the CLI's own copy of the
// settings, `State`. The commands, `show`, `help` and the reader of the `.tickwave` file all go
// through it, so a value is checked by the same rule wherever it comes from, and a mistake says the
// same thing: the path, and the range.

#include "SpeedTrainer.hpp"
#include "nlohmann/json.hpp"
#include "tickwave/Pattern.hpp"
#include "tickwave/Preset.hpp"

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cli {

// Keeps the order of the keys as they are written, so `mute` prints as the file has it.
using Json = nlohmann::ordered_json;

// A mistake of the user: said as it is, and nothing changes.
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Everything the CLI keeps a copy of, because tickwave has no getter for it or because it is the
// CLI's own (COMMANDS.md §3). `tempo` is the base tempo in micro-BPM, as tickwave takes it.
struct State {
    std::int64_t tempo = tickwave::bpm(120);
    tickwave::Pattern pattern;
    tickwave::CountIn countIn;
    tickwave::Timer timer;
    tickwave::MuteSpec mute;
    SpeedTrainerSpec speedTrainer;

    int tempoPercent = 100;
    int masterVolume = 100;
    int mixerFader[3] = {100, 100, 100};  // accent, beat, subdivision
    int pan = 0;                          // -100 left, 0 centre, 100 right
    bool startOnTapTempo = true;          // TP-7
};

enum class Kind {
    Whole,    // a whole number, in a range
    Bool,     // true or false
    Word,     // one of a list: Bars, Beats…
    Bpm,      // a tempo in BPM, with decimals
    Pattern,  // the notation of PROPERTIES §4.1
    Seed,     // a number, or `none`
};

struct Field {
    std::string path;
    Kind kind = Kind::Whole;
    std::int64_t lo = 0;
    std::int64_t hi = 0;
    std::int64_t step = 1;                          // Whole: only lo, lo + step, …
    std::vector<int> allowed;                       // Whole: only these, if there are any
    std::vector<std::string> words;                 // Word
    std::vector<std::pair<std::string, int>> aliases;  // Whole: words that stand for a number
    std::string defaultText;
    std::string help;
    bool inFile = false;     // it is in a `.tickwave`
    bool inGroup = true;     // it is in the object of its group (`mute.seed` is not)
    bool readOnly = false;
    std::function<Json(const State&)> get;
    std::function<void(State&, const Json&)> set;  // takes a value already checked
};

// Every property: one table for the commands, `show`, `help` and the file.
const std::vector<Field>& fields();

// The property at `path`, or nullptr.
const Field* findField(std::string_view path);

// True if `path` is a group of properties: `mute`, `mute.randomBars`.
bool isGroup(std::string_view path);

// What a property is when nothing is said (MANUAL.md, OPTIONS).
State defaultState();

// The preset tickwave plays from the state: tempo, pattern, countIn, timer and mute.
tickwave::Preset presetOf(const State& state);

// A preset replaces what a preset holds, and leaves the rest of the state: the tempo percentage,
// the volume, the mixer and the pan are not part of a preset.
void takePreset(State& state, const tickwave::Preset& preset, const SpeedTrainerSpec& speedTrainer);

// Where a value comes from decides how strict it is: a person at a prompt may write `bars`, a file
// must write `Bars`.
enum class Mode { Command, File };

// Sets a property, or a group from a JSON object (only the fields written change), checking each
// value. All or nothing: a mistake leaves `state` as it was. Throws Error saying what is wrong.
void setFromJson(State& state, std::string_view path, const Json& value, Mode mode = Mode::Command);

// As setFromJson, from what the user typed after the path: a value for a property, JSON for a group.
void setFromText(State& state, std::string_view path, const std::string& text);

// The value of a property as JSON; for a group, an object with its fields.
Json valueOf(const State& state, std::string_view path);

// The value as it is printed: a word or a pattern bare, a group on one line.
std::string valueText(const State& state, std::string_view path);

// The range of a property, in words: `1 to 9999`, `5 to 95, in steps of 5`, `Bars, Beats`.
std::string rangeText(const Field& field);

// The lines `help <path>` prints: a property, or every property of a group, with its range and
// default. Empty if `path` is neither.
std::vector<std::string> describe(std::string_view path);

// The names inside a group, in order: `mute` has enabled, regularBars, randomBars, randomBeats.
std::vector<std::string> childrenOf(std::string_view path);

}  // namespace cli

#endif  // TICKWAVE_CLI_PROPERTIES_HPP
