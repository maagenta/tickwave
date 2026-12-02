#include "Properties.hpp"

#include "PatternTools.hpp"
#include "tickwave/Metronome.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace cli {

namespace {

using tickwave::Metronome;

using Get = std::function<Json(const State&)>;
using Set = std::function<void(State&, const Json&)>;

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// A tempo as JSON: a whole number of BPM as an integer (120), the rest as it is (123.3).
Json bpmJson(std::int64_t microBpm) {
    if (microBpm % 1'000'000 == 0) return Json(microBpm / 1'000'000);
    return Json(static_cast<double>(microBpm) / 1'000'000.0);
}

std::int64_t microBpmOf(double bpm) { return std::llround(bpm * 1'000'000.0); }

Field whole(std::string path, std::int64_t lo, std::int64_t hi, std::string def, std::string help,
            bool inFile, Get get, Set set) {
    Field f;
    f.path = std::move(path);
    f.kind = Kind::Whole;
    f.lo = lo;
    f.hi = hi;
    f.defaultText = std::move(def);
    f.help = std::move(help);
    f.inFile = inFile;
    f.get = std::move(get);
    f.set = std::move(set);
    return f;
}

Field boolean(std::string path, std::string def, std::string help, bool inFile, Get get, Set set) {
    Field f;
    f.path = std::move(path);
    f.kind = Kind::Bool;
    f.defaultText = std::move(def);
    f.help = std::move(help);
    f.inFile = inFile;
    f.get = std::move(get);
    f.set = std::move(set);
    return f;
}

Field word(std::string path, std::vector<std::string> words, std::string def, std::string help, bool inFile,
           int (*index)(const State&), void (*setIndex)(State&, int)) {
    Field f;
    f.path = std::move(path);
    f.kind = Kind::Word;
    f.words = words;
    f.defaultText = std::move(def);
    f.help = std::move(help);
    f.inFile = inFile;
    f.get = [words, index](const State& s) { return Json(words[static_cast<std::size_t>(index(s))]); };
    f.set = [words, setIndex](State& s, const Json& v) {
        const auto found = std::find(words.begin(), words.end(), v.get<std::string>());
        setIndex(s, static_cast<int>(found - words.begin()));
    };
    return f;
}

// Reads and writes an int member of the state.
#define INT_OF(MEMBER)                                                    \
    [](const State& s) { return Json(s.MEMBER); },                        \
        [](State& s, const Json& v) { s.MEMBER = v.get<int>(); }
#define BOOL_OF(MEMBER)                                                   \
    [](const State& s) { return Json(s.MEMBER); },                        \
        [](State& s, const Json& v) { s.MEMBER = v.get<bool>(); }

std::vector<Field> makeFields() {
    using namespace tickwave;
    std::vector<Field> f;

    // ---- Of a preset: the same names, units and values as the `.tickwave` file ----
    {
        Field tempo;
        tempo.path = "tempo";
        tempo.kind = Kind::Bpm;
        tempo.lo = 1;
        tempo.hi = 900;
        tempo.defaultText = "120";
        tempo.help = "The tempo, in BPM, with decimals: 123.3";
        tempo.inFile = true;
        tempo.get = [](const State& s) { return bpmJson(s.tempo); };
        tempo.set = [](State& s, const Json& v) { s.tempo = microBpmOf(v.get<double>()); };
        f.push_back(std::move(tempo));
    }
    {
        Field pattern;
        pattern.path = "pattern";
        pattern.kind = Kind::Pattern;
        pattern.defaultText = "[a, b, b, b]";
        pattern.help = "The rhythm of one bar: a accent, b beat, c subdivision, s silence; [b,c] splits a beat";
        pattern.inFile = true;
        pattern.get = [](const State& s) { return Json(toNotation(s.pattern)); };
        pattern.set = [](State& s, const Json& v) { s.pattern = Pattern::parse(v.get<std::string>()); };
        f.push_back(std::move(pattern));
    }

    f.push_back(boolean("countIn.enabled", "false", "Clicks before bar 1", true, BOOL_OF(countIn.enabled)));
    f.push_back(word("countIn.unit", {"Bars", "Beats"}, "Bars", "What the count-in is counted in", true,
                     [](const State& s) { return static_cast<int>(s.countIn.unit); },
                     [](State& s, int i) { s.countIn.unit = static_cast<CountInUnit>(i); }));
    f.push_back(whole("countIn.n", Metronome::kMinCountIn, Metronome::kMaxCountIn, "1",
                      "How many bars or beats", true, INT_OF(countIn.n)));

    f.push_back(boolean("timer.enabled", "false", "Ends the run by itself", true, BOOL_OF(timer.enabled)));
    f.push_back(word("timer.unit", {"Bars", "Time"}, "Bars", "What the timer counts", true,
                     [](const State& s) { return static_cast<int>(s.timer.unit); },
                     [](State& s, int i) { s.timer.unit = static_cast<TimerUnit>(i); }));
    f.push_back(whole("timer.bars", Metronome::kMinTimerBars, Metronome::kMaxTimerBars, "16",
                      "The timer in bars (unit Bars)", true, INT_OF(timer.bars)));
    f.push_back(whole("timer.seconds", 0, Metronome::kMaxTimerSeconds, "0",
                      "The timer in seconds (unit Time); 0 is no time set, and the timer is not armed", true,
                      INT_OF(timer.seconds)));

    f.push_back(boolean("mute.enabled", "false", "The switch of Mute bars/beats: nothing is muted without it", true,
                        BOOL_OF(mute.enabled)));
    f.push_back(boolean("mute.regularBars.enabled", "false", "Play N bars, silence M", true,
                        BOOL_OF(mute.regularBars.enabled)));
    f.push_back(whole("mute.regularBars.playBars", Metronome::kMinMuteBars, Metronome::kMaxMuteBars, "3",
                      "Bars played", true, INT_OF(mute.regularBars.playBars)));
    f.push_back(whole("mute.regularBars.muteBars", Metronome::kMinMuteBars, Metronome::kMaxMuteBars, "1",
                      "Bars silenced", true, INT_OF(mute.regularBars.muteBars)));
    for (const char* mode : {"randomBars", "randomBeats"}) {
        const std::string base = std::string("mute.") + mode;
        const bool bars = std::string(mode) == "randomBars";
        const std::string what = bars ? "bars" : "beats";
        auto percent = bars ? whole(base + ".percent", Metronome::kMinMutePercent, Metronome::kMaxMutePercent, "20",
                                    "Chance of silencing each bar", true, INT_OF(mute.randomBars.percent))
                            : whole(base + ".percent", Metronome::kMinMutePercent, Metronome::kMaxMutePercent, "20",
                                    "Chance of silencing each beat", true, INT_OF(mute.randomBeats.percent));
        percent.step = Metronome::kMutePercentStep;
        auto increase = bars ? whole(base + ".increaseOverSeconds", 0, 300, "0",
                                     "The chance rises from 0 over this many seconds; 0 is off", true,
                                     INT_OF(mute.randomBars.increaseOverSeconds))
                             : whole(base + ".increaseOverSeconds", 0, 300, "0",
                                     "The chance rises from 0 over this many seconds; 0 is off", true,
                                     INT_OF(mute.randomBeats.increaseOverSeconds));
        increase.allowed = {0, 30, 60, 120, 300};
        f.push_back(bars ? boolean(base + ".enabled", "false", "Silence bars at random", true,
                                   BOOL_OF(mute.randomBars.enabled))
                         : boolean(base + ".enabled", "false", "Silence beats at random", true,
                                   BOOL_OF(mute.randomBeats.enabled)));
        f.push_back(std::move(percent));
        f.push_back(std::move(increase));
    }
    {
        Field seed;
        seed.path = "mute.seed";
        seed.kind = Kind::Seed;
        seed.defaultText = "none";
        seed.help = "With the same seed the same bars are always muted; none: one is drawn at each play";
        seed.inGroup = false;  // the file does not write it
        seed.get = [](const State& s) { return s.mute.seed ? Json(*s.mute.seed) : Json("none"); };
        seed.set = [](State& s, const Json& v) {
            if (v.is_string()) {
                s.mute.seed.reset();
            } else {
                s.mute.seed = v.get<std::uint64_t>();
            }
        };
        f.push_back(std::move(seed));
    }

    f.push_back(boolean("speedTrainer.enabled", "false", "The speed trainer: the tempo steps by itself", true,
                        BOOL_OF(speedTrainer.enabled)));
    f.push_back(boolean("speedTrainer.maximumTempoOn", "false", "Use maximumBpm as the ceiling", true,
                        BOOL_OF(speedTrainer.maximumTempoOn)));
    f.push_back(whole("speedTrainer.maximumBpm", 1, 900, "135", "The trainer's own ceiling, in BPM", true,
                      INT_OF(speedTrainer.maximumBpm)));
    f.push_back(whole("speedTrainer.stepBpm", 1, 900, "5", "The size of each step, in BPM", true,
                      INT_OF(speedTrainer.stepBpm)));
    f.push_back(word("speedTrainer.trigger.unit", {"Bars", "Seconds"}, "Bars", "A step every N bars or N seconds", true,
                     [](const State& s) { return static_cast<int>(s.speedTrainer.trigger.unit); },
                     [](State& s, int i) { s.speedTrainer.trigger.unit = static_cast<TriggerUnit>(i); }));
    f.push_back(whole("speedTrainer.trigger.bars", kMinTriggerBars, kMaxTriggerBars, "4", "N, in bars", true,
                      INT_OF(speedTrainer.trigger.bars)));
    f.push_back(whole("speedTrainer.trigger.seconds", kMinTriggerSeconds, kMaxTriggerSeconds, "30", "N, in seconds",
                      true, INT_OF(speedTrainer.trigger.seconds)));
    f.push_back(word("speedTrainer.shape", {"Up", "Down", "UpThenDown"}, "Up",
                     "Go up, go down, or go up and come back to where it started", true,
                     [](const State& s) { return static_cast<int>(s.speedTrainer.shape); },
                     [](State& s, int i) { s.speedTrainer.shape = static_cast<Shape>(i); }));

    // ---- Of the sound and the output: not part of a preset ----
    f.push_back(whole("tempoPercent", Metronome::kMinTempoPercent, Metronome::kMaxTempoPercent, "100",
                      "Scales the tempo for practice; 100 plays it as set", false, INT_OF(tempoPercent)));
    {
        Field after;
        after.path = "tempoAfterPercent";
        after.kind = Kind::Bpm;
        after.lo = 1;
        after.hi = 900;
        after.defaultText = "120";
        after.help = "The tempo that really sounds: tempo times tempoPercent. Only read";
        after.readOnly = true;
        after.get = [](const State& s) {
            const std::int64_t after = std::clamp<std::int64_t>(s.tempo * s.tempoPercent / 100, Metronome::kMinTempo,
                                                                Metronome::kMaxTempo);
            return bpmJson(after);
        };
        f.push_back(std::move(after));
    }
    f.push_back(whole("masterVolume", Metronome::kMinVolume, Metronome::kMaxVolume, "100",
                      "The volume of everything, in percent; 0 is silence", false, INT_OF(masterVolume)));
    for (const auto& [kind, index] : {std::pair<const char*, int>{"accent", 0}, {"beat", 1}, {"subdivision", 2}}) {
        const int i = index;
        f.push_back(whole(std::string("mixerFader.") + kind, Metronome::kMinVolume, Metronome::kMaxVolume, "100",
                          std::string("The volume of the ") + kind + " clicks, in percent", false,
                          [i](const State& s) { return Json(s.mixerFader[i]); },
                          [i](State& s, const Json& v) { s.mixerFader[i] = v.get<int>(); }));
    }
    {
        auto pan = whole("pan", -100, 100, "0", "Left or right: -100 is all left, 0 the centre, 100 all right", false,
                         INT_OF(pan));
        pan.aliases = {{"left", -100}, {"centre", 0}, {"center", 0}, {"right", 100}};
        f.push_back(std::move(pan));
    }
    f.push_back(boolean("startOnTapTempo", "true", "While stopped, the second tap starts the metronome (TP-7)", false,
                        BOOL_OF(startOnTapTempo)));
    return f;
}

std::string numberText(std::int64_t n) { return std::to_string(n); }

[[noreturn]] void fail(const std::string& message) { throw Error(message); }

// What the user may write inside a group.
std::string accepted(const std::string& group) {
    std::string text;
    for (const auto& name : childrenOf(group)) text += (text.empty() ? "" : ", ") + name;
    return text;
}

bool inFileSubtree(const std::string& path) {
    for (const Field& f : fields()) {
        if ((f.path == path || f.path.starts_with(path + ".")) && f.inFile) return true;
    }
    return false;
}

// The value, in the form the field keeps it in, or throws.
Json check(const Field& field, const Json& value, Mode mode) {
    const std::string& path = field.path;
    switch (field.kind) {
        case Kind::Whole: {
            if (!value.is_number_integer()) fail(path + " must be a whole number");
            const std::int64_t n = value.get<std::int64_t>();
            if (!field.allowed.empty()) {
                if (std::find(field.allowed.begin(), field.allowed.end(), n) == field.allowed.end()) {
                    fail(path + " is one of " + rangeText(field));
                }
            } else if (n < field.lo || n > field.hi || (n - field.lo) % field.step != 0) {
                fail(path + " goes from " + numberText(field.lo) + " to " + numberText(field.hi) +
                     (field.step > 1 ? ", in steps of " + numberText(field.step) : ""));
            }
            return value;
        }
        case Kind::Bool:
            if (!value.is_boolean()) fail(path + " is true or false");
            return value;
        case Kind::Word: {
            if (!value.is_string()) fail(path + " is one of " + rangeText(field));
            const std::string given = value.get<std::string>();
            for (const std::string& w : field.words) {
                if (mode == Mode::File ? w == given : lower(w) == lower(given)) return Json(w);
            }
            fail(path + " is one of " + rangeText(field));
        }
        case Kind::Bpm: {
            if (!value.is_number()) fail(path + " must be a number");
            const double bpm = value.get<double>();
            if (!std::isfinite(bpm) || bpm < static_cast<double>(field.lo) || bpm > static_cast<double>(field.hi)) {
                fail(path + " goes from " + numberText(field.lo) + " to " + numberText(field.hi));
            }
            return value;
        }
        case Kind::Pattern:
            if (!value.is_string()) fail(path + " must be text in the pattern notation, like \"[a, b, b, b]\"");
            try {
                tickwave::Pattern::parse(value.get<std::string>());
            } catch (const std::invalid_argument& e) {
                fail(path + ": " + e.what());
            }
            return value;
        case Kind::Seed:
            if (value.is_string() && lower(value.get<std::string>()) == "none") return Json("none");
            if (!value.is_number_unsigned()) fail(path + " is a whole number from 0, or none");
            return value;
    }
    fail(path + ": unknown kind");
}

// The JSON for what the user typed after a property's path.
Json parseLeaf(const Field& field, const std::string& text) {
    const std::string& path = field.path;
    switch (field.kind) {
        case Kind::Whole: {
            for (const auto& [name, value] : field.aliases) {
                if (lower(text) == name) return Json(value);
            }
            errno = 0;
            char* end = nullptr;
            const long long n = std::strtoll(text.c_str(), &end, 10);
            if (end == text.c_str() || *end != '\0' || errno == ERANGE) {
                char* endD = nullptr;
                std::strtod(text.c_str(), &endD);
                fail(path + (endD != text.c_str() && *endD == '\0' ? " must be a whole number" : " must be a number"));
            }
            return Json(static_cast<std::int64_t>(n));
        }
        case Kind::Bool:
            if (lower(text) == "true") return Json(true);
            if (lower(text) == "false") return Json(false);
            fail(path + " is true or false");
        case Kind::Word:
            return Json(text);
        case Kind::Bpm: {
            char* end = nullptr;
            const double bpm = std::strtod(text.c_str(), &end);
            if (end == text.c_str() || *end != '\0') fail(path + " must be a number");
            return Json(bpm);
        }
        case Kind::Pattern: {
            std::string pattern = text;
            if (pattern.size() >= 2 && (pattern.front() == '"' || pattern.front() == '\'') &&
                pattern.back() == pattern.front()) {
                pattern = pattern.substr(1, pattern.size() - 2);
            }
            return Json(pattern);
        }
        case Kind::Seed: {
            if (lower(text) == "none") return Json("none");
            errno = 0;
            char* end = nullptr;
            if (text.empty() || text[0] == '-') fail(path + " is a whole number from 0, or none");
            const unsigned long long n = std::strtoull(text.c_str(), &end, 10);
            if (end == text.c_str() || *end != '\0' || errno == ERANGE) {
                fail(path + " is a whole number from 0, or none");
            }
            return Json(static_cast<std::uint64_t>(n));
        }
    }
    fail(path + ": unknown kind");
}

void apply(State& state, const std::string& path, const Json& value, Mode mode) {
    if (const Field* field = findField(path)) {
        if (field->readOnly) fail(path + " is only read: it cannot be set");
        field->set(state, check(*field, value, mode));
        return;
    }
    if (!isGroup(path)) fail("'" + path + "' does not exist");
    if (!value.is_object()) {
        fail(path + " is a group: give it JSON, like " + path + " {\"" + childrenOf(path).front() +
             "\": …}, or set one of " + accepted(path) + " on its own");
    }
    for (auto it = value.begin(); it != value.end(); ++it) {
        const std::string child = path + "." + it.key();
        const Field* field = findField(child);
        const bool known = field ? (field->inGroup && !field->readOnly) : isGroup(child);
        if (!known || (mode == Mode::File && !inFileSubtree(child))) {
            fail(child + " does not exist. " + path + " has " + accepted(path));
        }
        apply(state, child, it.value(), mode);
    }
}

}  // namespace

const std::vector<Field>& fields() {
    static const std::vector<Field> all = makeFields();
    return all;
}

const Field* findField(std::string_view path) {
    for (const Field& f : fields()) {
        if (f.path == path) return &f;
    }
    return nullptr;
}

bool isGroup(std::string_view path) {
    const std::string prefix = std::string(path) + ".";
    for (const Field& f : fields()) {
        if (f.path.starts_with(prefix)) return true;
    }
    return false;
}

std::vector<std::string> childrenOf(std::string_view path) {
    const std::string prefix = std::string(path) + ".";
    std::vector<std::string> names;
    for (const Field& f : fields()) {
        if (!f.path.starts_with(prefix) || !f.inGroup || f.readOnly) continue;
        const std::string rest = f.path.substr(prefix.size());
        const std::string name = rest.substr(0, rest.find('.'));
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    }
    return names;
}

State defaultState() { return State{}; }

tickwave::Preset presetOf(const State& state) {
    return tickwave::Preset{
        .pattern = state.pattern,
        .tempo = state.tempo,
        .countIn = state.countIn,
        .timer = state.timer,
        .mute = state.mute,
    };
}

void takePreset(State& state, const tickwave::Preset& preset, const SpeedTrainerSpec& speedTrainer) {
    state.tempo = preset.tempo;
    state.pattern = preset.pattern;
    state.countIn = preset.countIn;
    state.timer = preset.timer;
    state.mute = preset.mute;
    state.speedTrainer = speedTrainer;
}

void setFromJson(State& state, std::string_view path, const Json& value, Mode mode) {
    State next = state;
    apply(next, std::string(path), value, mode);
    state = std::move(next);
}

void setFromText(State& state, std::string_view path, const std::string& text) {
    if (const Field* field = findField(path)) {
        setFromJson(state, path, parseLeaf(*field, text));
        return;
    }
    if (!isGroup(path)) fail("'" + std::string(path) + "' is not a property. help lists them");
    Json json;
    try {
        json = Json::parse(text);
    } catch (const Json::parse_error&) {
        fail(std::string(path) + " is a group: give it JSON, like " + std::string(path) + " {\"" +
             childrenOf(path).front() + "\": …}, with the names in double quotes");
    }
    setFromJson(state, path, json);
}

Json valueOf(const State& state, std::string_view path) {
    if (const Field* field = findField(path)) return field->get(state);
    Json object = Json::object();
    const std::string prefix = std::string(path) + ".";
    for (const Field& f : fields()) {
        if (!f.path.starts_with(prefix) || !f.inGroup || f.readOnly) continue;
        Json* node = &object;
        std::string rest = f.path.substr(prefix.size());
        for (std::size_t dot; (dot = rest.find('.')) != std::string::npos; rest = rest.substr(dot + 1)) {
            node = &(*node)[rest.substr(0, dot)];
        }
        (*node)[rest] = f.get(state);
    }
    return object;
}

std::string valueText(const State& state, std::string_view path) {
    const Json value = valueOf(state, path);
    return value.is_string() ? value.get<std::string>() : value.dump();
}

std::string rangeText(const Field& field) {
    switch (field.kind) {
        case Kind::Whole: {
            if (!field.allowed.empty()) {
                std::string text;
                for (std::size_t i = 0; i < field.allowed.size(); ++i) {
                    text += (i == 0 ? "" : i + 1 == field.allowed.size() ? " or " : ", ") +
                            std::to_string(field.allowed[i]);
                }
                return text;
            }
            std::string text = numberText(field.lo) + " to " + numberText(field.hi);
            if (field.step > 1) text += ", in steps of " + numberText(field.step);
            if (!field.aliases.empty()) text += ", or left, centre, right";
            return text;
        }
        case Kind::Bool:
            return "true, false";
        case Kind::Word: {
            std::string text;
            for (const auto& w : field.words) text += (text.empty() ? "" : ", ") + w;
            return text;
        }
        case Kind::Bpm:
            return numberText(field.lo) + " to " + numberText(field.hi) + ", decimals allowed";
        case Kind::Pattern:
            return "1 to 16 beats of 1 to 16 clicks";
        case Kind::Seed:
            return "a whole number from 0, or none";
    }
    return "";
}

std::vector<std::string> describe(std::string_view path) {
    std::vector<std::string> lines;
    auto line = [&](const Field& f) {
        lines.push_back("  " + f.path + "  " + rangeText(f) + "; default " + f.defaultText + ". " + f.help);
    };
    if (const Field* field = findField(path)) {
        line(*field);
        return lines;
    }
    const std::string prefix = std::string(path) + ".";
    for (const Field& f : fields()) {
        if (f.path.starts_with(prefix)) line(f);
    }
    return lines;
}

}  // namespace cli
