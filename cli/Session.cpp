#include "Session.hpp"

#include "Embedded.hpp"
#include "KnockSet.hpp"
#include "PatternTools.hpp"
#include "PresetFile.hpp"
#include "SoundFile.hpp"
#include "tickwave/Sync.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>

namespace cli {

namespace {

using tickwave::ClickType;
using tickwave::Metronome;

// The commands that are not properties (COMMANDS.md §10).
struct Word {
    const char* name;
    const char* usage;
    const char* help;
};
const Word kWords[] = {
    {"play", "play", "Starts from the beginning, with the count-in if it is on. Alt + Space"},
    {"pause", "pause", "Holds the position; the clicks that were sounding finish. Alt + P"},
    {"resume", "resume", "Goes on from where pause left it. Alt + P"},
    {"stop", "stop", "Ends the run. Alt + Space"},
    {"quit", "quit", "Ends the program. Ctrl+C does the same"},
    {"tapTempo", "tapTempo", "A tap: the tempo is that of the last taps. Alt + T"},
    {"silence", "silence", "The volume to 0 and back to what it was; the position keeps going. Alt + S"},
    {"show", "show", "What affects the sound"},
    {"showAll", "showAll", "Every property, the switched-off ones with the values they keep"},
    {"listSounds", "listSounds", "The ids of the built-in sounds"},
    {"help", "help [name]", "This list; with a name, its range and default"},
    {"loadPreset", "loadPreset FILE", "Loads a .tickwave file, with the metronome stopped"},
    {"preview", "preview [accent|beat|subdivision|SOUND]",
     "Plays the sound once, while stopped: one kind of click, or the whole set (a JSON or a file)"},
};

const Word* findWord(const std::string& name) {
    for (const Word& w : kWords) {
        if (name == w.name) return &w;
    }
    return nullptr;
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// 120, or 123.3: a tempo in BPM, without the zeros that mean nothing.
std::string bpmText(std::int64_t microBpm) {
    if (microBpm % 1'000'000 == 0) return std::to_string(microBpm / 1'000'000);
    char text[32];
    std::snprintf(text, sizeof text, "%.6f", static_cast<double>(microBpm) / 1'000'000.0);
    std::string out = text;
    out.erase(out.find_last_not_of('0') + 1);
    return out;
}

std::string clockText(std::int64_t seconds) {
    char text[32];
    std::snprintf(text, sizeof text, "%lld:%02lld", static_cast<long long>(seconds / 60),
                  static_cast<long long>(seconds % 60));
    return text;
}

bool touches(const std::vector<std::string>& changed, const std::string& prefix) {
    for (const std::string& path : changed) {
        if (path == prefix || path.starts_with(prefix + ".")) return true;
    }
    return false;
}

// A whole number inside a range, for the shortcuts that are not properties.
int wholeIn(const std::string& name, const std::string& text, int lo, int hi) {
    char* end = nullptr;
    const long n = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || end == text.c_str() || *end != '\0' || n < lo || n > hi) {
        throw Error(name + " goes from " + std::to_string(lo) + " to " + std::to_string(hi));
    }
    return static_cast<int>(n);
}

}  // namespace

Session::Clock Session::steadyClock() {
    return [] {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    };
}

Session::Session(Metronome& met, AudioShared& audio, int sampleRate, Clock clock)
    : met_(met), audio_(audio), sampleRate_(sampleRate), clock_(std::move(clock)) {}

int Session::parseBuffer(const std::string& text) {
    return wholeIn("buffer", text, 1, 500);
}

// ------------------------------------------------------------------------------------------------
// The sound

// The sound, at its sampleRate: the bytes prepared at build time if they are this sound at this
// rate, which setSound(set, bytes) checks; prepared now if not. Says which.
std::string Session::prepare(const tickwave::SoundSet& set, const std::string& name) {
    const auto saidAs = [&](const char* how) {
        return "Sound: " + name + ", prepared " + how + " (" + std::to_string(set.sampleRate) + " Hz)";
    };
    for (const auto& prepared : embedded::knockPrepared) {
        if (prepared.sampleRate != set.sampleRate) continue;
        if (met_.setSound(set, prepared.bytes)) return saidAs("at build time");
        return saidAs("now");  // a false setSound(set, bytes) has already prepared the sound
    }
    met_.setSound(set);
    return saidAs("now");
}

std::string Session::prepareDefaultSound() {
    soundArg_.clear();
    return prepare(knockSet(decodeKnock(), sampleRate_), "Knock");
}

void Session::setSound(const std::string& text, std::string& line) {
    tickwave::SoundSet set;
    try {
        set = readSound(text, sampleRate_, "sound");
    } catch (const std::runtime_error& e) {
        throw Error(e.what());
    }
    const std::string given = trim(text);
    const bool json = !given.empty() && given[0] == '{';
    const bool knock = json && given.find_first_not_of("{} \t") == std::string::npos;
    try {
        line = prepare(set, knock ? "Knock" : json ? "the sound JSON" : given);
    } catch (const std::invalid_argument& e) {
        throw Error(std::string("sound: ") + e.what());
    }
    soundArg_ = knock ? "" : given;
}

// ------------------------------------------------------------------------------------------------
// Reading what the run is doing

RunView Session::view() {
    markCount_ = met_.marks(marks_.data(), marks_.size());
    return RunView{marks_.data(), markCount_, audio_.frames.load(std::memory_order_relaxed), sampleRate_};
}

std::int64_t Session::currentTempo() const { return trainer_.active() ? trainer_.tempo() : state_.tempo; }

// The state as it is read: the tempo is the one that sounds, which the speed trainer moves.
State Session::viewState() const {
    State s = state_;
    s.tempo = currentTempo();
    return s;
}

std::string Session::playedText() const {
    return clockText(markCount_ > 0 ? marks_[markCount_ - 1].runPlayedFrames / sampleRate_ : 0);
}

std::string Session::statusLine() {
    if (!running_) {
        std::string text = "Stopped · " + bpmText(currentTempo()) + " BPM";
        if (state_.tempoPercent != 100) text += " (" + std::to_string(state_.tempoPercent) + "%)";
        return text;
    }
    std::string text = met_.isPaused() ? "Paused" : "Playing";
    const std::int64_t heard = std::max<std::int64_t>(0, audio_.frames.load(std::memory_order_relaxed) - audio_.latencyFrames);
    const tickwave::Mark* mark = tickwave::markAt(marks_.data(), markCount_, heard);
    if (!mark) return text + " · starting";

    const tickwave::Position pos = tickwave::positionAt(*mark, heard, sampleRate_);
    if (pos.tick < 0) {
        // A count-in counts down: bars as 2.3 (two bars to go, third beat), beats as 3.
        const std::int64_t left = -pos.bar;
        text += " · Count-in " + std::to_string(left);
        if (state_.countIn.unit == tickwave::CountInUnit::Bars) text += "." + std::to_string(pos.beat + 1);
    } else {
        text += " · Bar " + std::to_string(pos.bar + 1);
        if (state_.timer.enabled && state_.timer.unit == tickwave::TimerUnit::Bars) {
            text += "/" + std::to_string(state_.timer.bars);
        }
        text += " · Beat " + std::to_string(pos.beat + 1);
    }
    text += " · " + bpmText(pos.microBpm) + " BPM";
    if (state_.tempoPercent != 100) text += " (" + std::to_string(state_.tempoPercent) + "%)";
    const std::int64_t played = pos.runPlayedFrames / sampleRate_;
    text += " · " + clockText(played);
    if (state_.timer.enabled && state_.timer.unit == tickwave::TimerUnit::Time && state_.timer.seconds > 0) {
        text += " of " + clockText(state_.timer.seconds);
    }
    if (pos.muted) text += " · muted";
    if (state_.masterVolume == 0) text += " · silent";
    return text;
}

Session::Tick Session::tick() {
    Tick t;
    const RunView v = view();
    if (running_ && !met_.isRunning()) {
        // The engine ended the run by itself: the timer.
        running_ = false;
        trainer_.end(met_);
        t.ended = true;
        t.message = "Timer ended · played " + playedText();
    } else if (running_) {
        trainer_.update(met_, v);
    }
    t.status = statusLine();
    return t;
}

std::string Session::finish() {
    if (!running_) return "";
    trainer_.end(met_);
    audio_.exclusive([&] { met_.stop(); });
    running_ = false;
    view();
    return "Played " + playedText();
}

// ------------------------------------------------------------------------------------------------
// Transport

void Session::play() {
    // play() and stop() may not run while render() does.
    audio_.exclusive([&] {
        met_.play();
        audio_.frames.store(0, std::memory_order_relaxed);
    });
    running_ = true;
    view();
    trainer_.begin(met_, state_.speedTrainer, state_.tempo, state_.pattern, state_.tempoPercent, sampleRate_);
}

void Session::stop(Reply& reply, From from) {
    if (!running_) {
        ok(reply, from);
        return;
    }
    view();
    trainer_.end(met_);
    audio_.exclusive([&] { met_.stop(); });
    running_ = false;
    view();  // the Ended mark says how long it played
    Outcome outcome;
    outcome.note = "played " + playedText();
    ok(reply, from, outcome);
}

void Session::setVolume(int percent) {
    if (!met_.setMasterVolume(percent)) throw Error("masterVolume goes from 0 to 150");
    state_.masterVolume = percent;
}

// ------------------------------------------------------------------------------------------------
// Settings

void Session::ok(Reply& reply, From from, const Outcome& outcome) const {
    if (from == From::Key) {
        // A key leaves out its `ok`, so that holding it does not fill the screen; a warning stays.
        if (!outcome.warning.empty()) reply.lines.push_back("warning: " + outcome.warning);
        return;
    }
    std::string text = "ok";
    if (!outcome.warning.empty()) {
        text += " · " + outcome.warning;
    } else if (!outcome.note.empty()) {
        text += " · " + outcome.note;
    }
    reply.lines.push_back(text);
}

// Gives tickwave what changed, and keeps `next` as the state. Between groups it is not atomic
// (COMMANDS.md §7), inside one it is: each group goes in one call.
Session::Outcome Session::commit(State next, bool tempoGiven) {
    std::vector<std::string> changed;
    for (const Field& f : fields()) {
        if (!f.readOnly && f.get(state_) != f.get(next)) changed.push_back(f.path);
    }
    if (tempoGiven && !touches(changed, "tempo")) changed.push_back("tempo");
    Outcome outcome;
    if (changed.empty()) return outcome;

    if (touches(changed, "tempo")) {
        if (!met_.setTempo(next.tempo)) throw Error("tempo goes from 1 to 900");
        if (trainer_.active()) trainer_.tempoChanged(met_, view(), next.tempo);
    }
    if (touches(changed, "pattern")) {
        met_.setPattern(next.pattern);
        trainer_.patternChanged(next.pattern);
    }
    if (touches(changed, "countIn")) {
        if (!met_.setCountIn(next.countIn.unit, next.countIn.n)) throw Error("countIn.n goes from 1 to 99");
        met_.setCountIn(next.countIn.enabled);  // setCountIn(unit, n) switches it on
    }
    if (touches(changed, "timer") && !met_.setTimer(next.timer)) throw Error("tickwave refused the timer");
    if (touches(changed, "mute") && !met_.setMute(next.mute)) throw Error("tickwave refused mute");
    if (touches(changed, "tempoPercent")) {
        if (!met_.setTempoPercent(next.tempoPercent)) throw Error("tempoPercent goes from 10 to 200");
        trainer_.percentChanged(next.tempoPercent, view());
    }
    if (touches(changed, "masterVolume")) {
        if (!met_.setMasterVolume(next.masterVolume)) throw Error("masterVolume goes from 0 to 150");
        volumeBeforeSilence_ = -1;  // a volume that was asked for is not a silence to undo
    }
    constexpr const char* kKinds[] = {"accent", "beat", "subdivision"};
    constexpr ClickType kTypes[] = {ClickType::Accent, ClickType::Beat, ClickType::Subdivision};
    for (int i = 0; i < 3; ++i) {
        if (touches(changed, std::string("mixerFader.") + kKinds[i]) &&
            !met_.setMixerFader(kTypes[i], next.mixerFader[i])) {
            throw Error(std::string("mixerFader.") + kKinds[i] + " goes from 0 to 150");
        }
    }
    if (touches(changed, "pan")) audio_.pan.store(next.pan, std::memory_order_relaxed);
    if (touches(changed, "speedTrainer") && running_) {
        const bool wasOn = trainer_.active();
        const std::int64_t reached = trainer_.tempo();
        trainer_.specChanged(met_, view(), next.speedTrainer, next.tempo);
        if (wasOn && !next.speedTrainer.enabled) {
            // Switched off: the tempo stays where it got to (PROPERTIES §9.2).
            next.tempo = reached;
            met_.setTempo(reached);
        }
    }
    state_ = std::move(next);

    if (running_) {
        if (touches(changed, "tempo") || touches(changed, "tempoPercent") || touches(changed, "pattern")) {
            outcome.note = "changes on the next click";
        } else if (touches(changed, "mute")) {
            if (!state_.mute.enabled) {
                outcome.note = "changes on the next click";
            } else if (touches(changed, "mute.randomBeats") && !touches(changed, "mute.enabled") &&
                       !touches(changed, "mute.regularBars") && !touches(changed, "mute.randomBars")) {
                outcome.note = "changes on the next beat";
            } else {
                outcome.note = "changes on the next bar";
            }
        } else if (touches(changed, "countIn") || touches(changed, "timer")) {
            outcome.note = "changes on the next play";
        }
    }

    // A switch that is on and cannot act: say so, and leave it to the user (COMMANDS.md §5).
    const auto& mute = state_.mute;
    if (touches(changed, "mute") && !mute.enabled &&
        (mute.regularBars.enabled || mute.randomBars.enabled || mute.randomBeats.enabled)) {
        outcome.warning = "but mute.enabled is off: nothing is muted until you switch it on";
    }
    if (touches(changed, "timer") && state_.timer.enabled && state_.timer.unit == tickwave::TimerUnit::Time &&
        state_.timer.seconds == 0) {
        outcome.warning =
            "but the timer is not armed: timer.unit is Time and timer.seconds is 0 (a timer of 0 does not end at once)";
    }
    return outcome;
}

Session::Outcome Session::write(const std::string& path, const std::string& text) {
    if (path == "sound") {
        std::string line;
        setSound(text, line);
        Outcome outcome;
        outcome.note = line;
        if (running_) outcome.note += " · changes on the next play";
        return outcome;
    }
    if (path == "buffer") throw Error("buffer can only be set at launch: --buffer 20");

    State next = state_;
    if (path == "beatsPerBar") {
        const int clicks = std::max(clicksPerBeatOf(next.pattern), 1);
        next.pattern = barPattern(wholeIn(path, text, 1, tickwave::Pattern::kMaxBeats), clicks);
    } else if (path == "clicksPerBeat") {
        next.pattern = barPattern(next.pattern.getBeats(),
                                  wholeIn(path, text, 1, tickwave::Pattern::kMaxSubdivisions));
    } else if (path == "polyrhythm") {
        try {
            next.pattern = polyrhythm(parsePolyrhythm(text));
        } catch (const std::invalid_argument& e) {
            throw Error(std::string("polyrhythm: ") + e.what());
        }
    } else {
        setFromText(next, path, text);
    }
    return commit(std::move(next), path == "tempo");
}

// What a path says when it is read. `mute.seed` is the one in use, if tickwave has drawn one.
std::string Session::readText(const std::string& path) const {
    if (path == "sound") return soundArg_.empty() ? "{}" : soundArg_;
    if (path == "buffer") return bufferMs_ ? std::to_string(*bufferMs_) : "default";
    if (path == "beatsPerBar") return std::to_string(state_.pattern.getBeats());
    if (path == "clicksPerBeat") {
        const int clicks = clicksPerBeatOf(state_.pattern);
        return clicks > 0 ? std::to_string(clicks) : "mixed";
    }
    if (path == "polyrhythm") {
        throw Error("polyrhythm has no value to read: it writes the pattern. pattern shows it");
    }
    if (path == "mute.seed" && !state_.mute.seed) {
        const auto drawn = met_.getMuteSeed();
        return drawn ? std::to_string(*drawn) : "none";
    }
    if (!findField(path) && !isGroup(path)) {
        throw Error("'" + path + "' is not a property or a command. help lists them");
    }
    return valueText(viewState(), path);
}

// ------------------------------------------------------------------------------------------------
// show, help

std::vector<std::string> Session::showLines(bool all) const {
    const State v = viewState();
    std::vector<std::string> lines;
    auto line = [&](const std::string& path) { lines.push_back(path + ": " + readText(path)); };

    line("tempo");
    line("pattern");
    if (all) {
        for (const char* path : {"countIn", "timer", "mute", "mute.seed", "speedTrainer", "tempoPercent",
                                 "tempoAfterPercent", "masterVolume", "mixerFader", "pan", "sound",
                                 "startOnTapTempo", "buffer"}) {
            line(path);
        }
        return lines;
    }

    // Only what is switched on, and inside mute only the modes that are on: what does not sound is
    // left out, and the last line says so.
    std::vector<std::string> off;
    for (const char* group : {"countIn", "timer", "mute", "speedTrainer"}) {
        if (valueOf(v, std::string(group) + ".enabled") != Json(true)) {
            off.push_back(group);
        } else if (std::string(group) == "mute") {
            Json mute = Json::object();
            mute["enabled"] = true;
            for (const char* mode : {"regularBars", "randomBars", "randomBeats"}) {
                if (valueOf(v, std::string("mute.") + mode + ".enabled") == Json(true)) {
                    mute[mode] = valueOf(v, std::string("mute.") + mode);
                }
            }
            lines.push_back("mute: " + mute.dump());
            if (state_.mute.seed) line("mute.seed");
        } else {
            line(group);
        }
    }
    if (v.tempoPercent != 100) {
        line("tempoPercent");
        line("tempoAfterPercent");
    }
    if (v.masterVolume != 100) line("masterVolume");
    if (v.mixerFader[0] != 100 || v.mixerFader[1] != 100 || v.mixerFader[2] != 100) line("mixerFader");
    if (v.pan != 0) line("pan");
    if (!soundArg_.empty()) line("sound");
    if (!off.empty()) {
        std::string text = "off: ";
        for (std::size_t i = 0; i < off.size(); ++i) text += (i == 0 ? "" : ", ") + off[i];
        lines.push_back(text);
    }
    return lines;
}

std::vector<std::string> Session::helpLines(const std::string& topic) const {
    std::vector<std::string> lines;
    if (topic.empty()) {
        lines = {
            "A line is a path and, after a space, a value. The path alone prints its value.",
            "",
            "  tempo 120                     sets the tempo",
            "  mute.randomBars.percent 30    a dot goes inside a group",
            "  mute {\"enabled\": true}        a group takes JSON: only the fields written change",
            "",
            "Properties: tempo, pattern, beatsPerBar, clicksPerBeat, polyrhythm, countIn, timer, mute,",
            "  speedTrainer, tempoPercent, tempoAfterPercent, masterVolume, mixerFader, pan, sound, buffer,",
            "  startOnTapTempo. help NAME shows the range and the default of one, or of a whole group.",
            "",
            "Words:",
        };
        for (const Word& w : kWords) lines.push_back(std::string("  ") + w.usage + "  " + w.help);
        lines.insert(lines.end(), {
            "",
            "Keys (Alt, or Option on a Mac):  Alt + → ← ↑ ↓  tempo ±1 ±5 · Alt + Space  play/stop",
            "  Alt + P  pause · Alt + T  tap tempo · Alt + S  silence · Alt + 9 0  volume ∓5 · Alt + N M  tempo % ∓10",
        });
        return lines;
    }
    if (const Word* w = findWord(topic)) return {std::string("  ") + w->usage + "  " + w->help};
    if (topic == "sound") {
        return {"  sound JSON-or-FILE  The sound of each kind of click (accent, beat, subdivision), each with",
                "    sound (an id or an .ogg), hz (32.7032 to 2093), ms (0 or 5 to 2000) and gain (0 to 2).",
                "    It takes the whole JSON: a kind left out is Knock's. {} is Knock. listSounds shows the ids."};
    }
    if (topic == "buffer") {
        return {"  buffer  1 to 500 (ms); default the output's own. Only at launch: --buffer 20"};
    }
    if (topic == "beatsPerBar" || topic == "clicksPerBeat") {
        return {"  " + topic + "  1 to 16. A shortcut: it writes the pattern ([[a,c], [b,c], [b,c]] for 3 and 2)"};
    }
    if (topic == "polyrhythm") {
        return {"  polyrhythm A:B or A:B:C  Two or three voices: A beats per bar, B and C clicks per bar.",
                "    It writes the pattern: A on the accent, B on the beat, C on the subdivision. 3:2, 4:3:5"};
    }
    lines = describe(topic);
    if (lines.empty()) throw Error("'" + topic + "' is not a property or a command. help lists them");
    return lines;
}

// ------------------------------------------------------------------------------------------------
// Commands

void Session::word(const std::string& name, const std::string& arg, From from, Reply& reply) {
    if (name == "play") {
        play();
        ok(reply, from);
    } else if (name == "pause") {
        if (!running_) throw Error("it is stopped");
        if (met_.isPaused()) throw Error("it is already paused");
        met_.pause();
        ok(reply, from);
    } else if (name == "resume") {
        if (!met_.isPaused()) throw Error("it is not paused");
        met_.resume();
        ok(reply, from);
    } else if (name == "stop") {
        stop(reply, from);
    } else if (name == "quit") {
        reply.quit = true;
    } else if (name == "tapTempo") {
        const auto bpm = tap_.tap(clock_());
        if (!bpm) {
            reply.lines.push_back("tap: tap again to set the tempo");
            return;
        }
        State next = state_;
        next.tempo = tickwave::bpm(*bpm);
        Outcome outcome = commit(std::move(next), true);
        if (!running_ && state_.startOnTapTempo) {
            play();  // TP-7: the second tap starts the metronome
            outcome.note = "playing";
        }
        reply.lines.push_back("tempo: " + bpmText(currentTempo()));
        ok(reply, from, outcome);
    } else if (name == "silence") {
        if (state_.masterVolume > 0) {
            volumeBeforeSilence_ = state_.masterVolume;
            setVolume(0);
            ok(reply, from, Outcome{"silent", ""});
        } else if (volumeBeforeSilence_ > 0) {
            const int back = volumeBeforeSilence_;
            setVolume(back);
            volumeBeforeSilence_ = -1;
            ok(reply, from, Outcome{"the volume is back at " + std::to_string(back) + "%", ""});
        } else {
            throw Error("masterVolume is 0, and there is no volume to go back to");
        }
    } else if (name == "show" || name == "showAll") {
        for (auto& line : showLines(name == "showAll")) reply.lines.push_back(std::move(line));
    } else if (name == "listSounds") {
        for (const auto& sound : embedded::builtInSounds) {
            reply.lines.push_back(std::string(sound.id));
        }
    } else if (name == "help") {
        for (auto& line : helpLines(arg)) reply.lines.push_back(std::move(line));
    } else if (name == "loadPreset") {
        if (arg.empty()) throw Error("loadPreset needs a file: loadPreset gigue.tickwave");
        loadPreset(arg);
        ok(reply, from);
    } else if (name == "preview") {
        if (running_) throw Error("preview only works while stopped");
        bool played = false;
        if (arg == "accent" || arg == "beat" || arg == "subdivision") {
            const ClickType type =
                arg == "accent" ? ClickType::Accent : arg == "beat" ? ClickType::Beat : ClickType::Subdivision;
            played = met_.preview(met_.getSound(), type);
        } else if (arg.empty()) {
            played = met_.previewSet(met_.getSound());
        } else {
            try {
                played = met_.previewSet(readSound(arg, sampleRate_, "preview"));
            } catch (const std::runtime_error& e) {
                throw Error(e.what());
            }
        }
        if (!played) throw Error("preview: tickwave could not play it");
        ok(reply, from);
    }
}

void Session::loadPreset(const std::string& path) {
    if (running_) throw Error("stop first: a preset is loaded with the metronome stopped");
    const LoadedPreset loaded = readPresetFile(path);
    State next = state_;
    takePreset(next, loaded.preset, loaded.speedTrainer);
    if (!met_.startPreset(loaded.preset, tickwave::At::Now)) throw Error(path + ": tickwave refused the preset");
    state_ = std::move(next);
}

Session::Reply Session::run(const std::string& text, From from) {
    Reply reply;
    try {
        const std::string line = trim(text);
        if (line.empty()) return reply;
        const auto space = line.find_first_of(" \t");
        const std::string name = line.substr(0, space);
        const std::string arg = space == std::string::npos ? "" : trim(line.substr(space));
        if (findWord(name)) {
            word(name, arg, from, reply);
        } else if (arg.empty()) {
            reply.lines.push_back(name + ": " + readText(name));
        } else {
            ok(reply, from, write(name, arg));
        }
    } catch (const Error& e) {
        reply.lines.push_back(std::string("error: ") + e.what());
    } catch (const std::exception& e) {
        reply.lines.push_back(std::string("error: ") + e.what());
    }
    return reply;
}

void Session::launch(const std::string& path, const std::string& value, std::vector<std::string>& lines) {
    if (path == "loadPreset") {
        loadPreset(value);
    } else if (path == "sound") {
        std::string line;
        setSound(value, line);
        lines.push_back(line);
    } else {
        if (findWord(path)) throw Error("'" + path + "' is a command, not a setting: it takes no value at launch");
        write(path, value);
    }
}

std::string Session::keyCommand(Key key) const {
    const std::int64_t tempo = currentTempo();
    auto tempoBy = [&](std::int64_t delta) -> std::string {
        const std::int64_t to = std::clamp(tempo + delta, Metronome::kMinTempo, Metronome::kMaxTempo);
        return to == tempo ? "" : "tempo " + bpmText(to);
    };
    auto volumeBy = [&](int delta) -> std::string {
        const int to = std::clamp(state_.masterVolume + delta, Metronome::kMinVolume, Metronome::kMaxVolume);
        return to == state_.masterVolume ? "" : "masterVolume " + std::to_string(to);
    };
    auto percentBy = [&](int delta) -> std::string {
        const int to = std::clamp(state_.tempoPercent + delta, Metronome::kMinTempoPercent, Metronome::kMaxTempoPercent);
        return to == state_.tempoPercent ? "" : "tempoPercent " + std::to_string(to);
    };
    switch (key) {
        case Key::TempoUp1: return tempoBy(tickwave::bpm(1));
        case Key::TempoDown1: return tempoBy(-tickwave::bpm(1));
        case Key::TempoUp5: return tempoBy(tickwave::bpm(5));
        case Key::TempoDown5: return tempoBy(-tickwave::bpm(5));
        case Key::PlayStop: return running_ ? "stop" : "play";
        case Key::PauseResume: return !running_ ? "" : met_.isPaused() ? "resume" : "pause";
        case Key::TapTempo: return "tapTempo";
        case Key::Silence: return "silence";
        case Key::VolumeDown: return volumeBy(-5);
        case Key::VolumeUp: return volumeBy(5);
        case Key::PercentDown: return percentBy(-10);
        case Key::PercentUp: return percentBy(10);
    }
    return "";
}

}  // namespace cli
