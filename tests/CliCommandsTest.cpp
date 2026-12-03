// The CLI's commands: the properties and their ranges, the groups, show and help, the `.tickwave`
// file, the transport, the keys, tap tempo and the status line (cli/docs/MANUAL.md). Every command
// goes through Session, which gives tickwave what it asks; there is no speaker and no terminal.

#include "PresetFile.hpp"
#include "Session.hpp"
#include "TestSupport.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

using cli::Key;
using cli::Session;
using tickwave::Metronome;

// A session over a metronome that nobody listens to: the test renders it by hand, and adds what it
// renders to the frame count, as the output does.
struct Rig {
    Metronome met;
    cli::AudioShared shared;
    std::int64_t now = 0;  // the clock of the taps, in ms
    Session session;

    Rig() : session(met, shared, 48000, [this] { return now; }) { session.prepareDefaultSound(); }

    std::string say(const std::string& line, Session::From from = Session::From::Typed) {
        const Session::Reply reply = session.run(line, from);
        std::string text;
        for (const std::string& l : reply.lines) text += (text.empty() ? "" : "\n") + l;
        return text;
    }

    void render(std::size_t frames) {
        std::vector<float> buf(480);
        for (std::size_t done = 0; done < frames; done += buf.size()) {
            met.render(buf.data(), buf.size());
            shared.frames.fetch_add(static_cast<std::int64_t>(buf.size()));
        }
    }
};

bool startsWith(const std::string& text, const std::string& prefix) { return text.starts_with(prefix); }
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string tempFile(const std::string& name, const std::string& content) {
    const auto path = std::filesystem::temp_directory_path() / ("tickwave_cli_test_" + name);
    std::ofstream(path, std::ios::binary) << content;
    return path.string();
}

const char* const kFullPreset = R"({
  "format": "tickwave.preset", "formatVersion": 1,
  "tempo": 72000000, "pattern": "[[a,c,c], [b,c,c]]",
  "countIn": { "enabled": true, "unit": "Bars", "n": 1 },
  "timer": { "enabled": true, "unit": "Bars", "bars": 16, "seconds": 0 },
  "mute": { "enabled": true, "regularBars": { "enabled": true, "playBars": 3, "muteBars": 1 } },
  "speedTrainer": { "enabled": true, "maximumTempoOn": true, "maximumBpm": 90, "stepBpm": 5,
                    "trigger": { "unit": "Bars", "bars": 4, "seconds": 30 }, "shape": "Up" }
})";

// ---- Properties ----

void testAPropertyIsSetAndReadBack() {
    Rig r;
    CHECK(r.say("tempo") == "tempo: 120");
    CHECK(r.say("tempo 123.3") == "ok");
    CHECK(r.say("tempo") == "tempo: 123.3");
    CHECK(r.met.getTempo() == 123'300'000);
    CHECK(r.say("tempo 90") == "ok");
    CHECK(r.met.getTempo() == tickwave::bpm(90));

    CHECK(r.say("tempoPercent 80") == "ok");
    CHECK(r.met.getTempoPercent() == 80);
    CHECK(r.say("tempoAfterPercent") == "tempoAfterPercent: 72");
    CHECK(r.say("masterVolume 80") == "ok");
    CHECK(r.met.getMasterVolume() == 80);
    CHECK(r.say("mixerFader.beat 70") == "ok");
    CHECK(r.met.getMixerFader(tickwave::ClickType::Beat) == 70);
    CHECK(r.met.getMixerFader(tickwave::ClickType::Accent) == 100);
    CHECK(r.say("mixerFader") == R"(mixerFader: {"accent":100,"beat":70,"subdivision":100})");
}

void testAValueOutOfRangeSaysTheRangeAndChangesNothing() {
    Rig r;
    CHECK(r.say("tempo 901") == "error: tempo goes from 1 to 900");
    CHECK(r.say("tempo 0.5") == "error: tempo goes from 1 to 900");
    CHECK(r.say("tempo abc") == "error: tempo must be a number");
    CHECK(r.say("tempo") == "tempo: 120");
    CHECK(r.say("timer.bars 0") == "error: timer.bars goes from 1 to 9999");
    CHECK(r.say("timer.seconds 6000") == "error: timer.seconds goes from 0 to 5999");
    CHECK(r.say("timer.bars 1.5") == "error: timer.bars must be a whole number");
    CHECK(r.say("mute.randomBars.percent 22") == "error: mute.randomBars.percent goes from 5 to 95, in steps of 5");
    CHECK(r.say("mute.randomBars.increaseOverSeconds 45") ==
          "error: mute.randomBars.increaseOverSeconds is one of 0, 30, 60, 120 or 300");
    CHECK(r.say("countIn.unit Lots") == "error: countIn.unit is one of Bars, Beats");
    CHECK(r.say("countIn.enabled yes") == "error: countIn.enabled is true or false");
    CHECK(r.say("countIn.n 100") == "error: countIn.n goes from 1 to 99");
    CHECK(r.say("tempoPercent 9") == "error: tempoPercent goes from 10 to 200");
    CHECK(r.say("masterVolume 151") == "error: masterVolume goes from 0 to 150");
    CHECK(r.say("speedTrainer.trigger.seconds 601") == "error: speedTrainer.trigger.seconds goes from 1 to 600");
    CHECK(r.say("tempoAfterPercent 100") == "error: tempoAfterPercent is only read: it cannot be set");
    CHECK(has(r.say("nothing 5"), "'nothing' is not a property"));
    CHECK(has(r.say("nothing"), "'nothing' is not a property"));
    CHECK(r.met.getTempo() == tickwave::bpm(120));
    CHECK(r.met.getTempoPercent() == 100);
}

void testWordsAreReadWithAnyCase() {
    Rig r;
    CHECK(r.say("countIn.unit beats") == "ok");
    CHECK(r.say("countIn.unit") == "countIn.unit: Beats");
    CHECK(r.say("speedTrainer.shape upthendown") == "ok");
    CHECK(r.say("speedTrainer.shape") == "speedTrainer.shape: UpThenDown");
}

void testAPatternIsWrittenAndReadBack() {
    Rig r;
    CHECK(r.say("pattern \"[a, [b,c,c], b, b]\"") == "ok");
    CHECK(r.say("pattern") == "pattern: [a, [b,c,c], b, b]");
    CHECK(test::samePattern(r.met.getPattern(), tickwave::Pattern::parse("[a, [b,c,c], b, b]")));
    CHECK(r.say("pattern [abc, b]") == "ok");  // the quotes are optional
    CHECK(r.say("pattern") == "pattern: [abc, b]");
    CHECK(startsWith(r.say("pattern \"[a, x]\""), "error: pattern: Pattern: unknown sound 'x'"));
    CHECK(r.say("pattern") == "pattern: [abc, b]");
}

void testTheShortcutsWriteThePattern() {
    Rig r;
    CHECK(r.say("beatsPerBar 3") == "ok");
    CHECK(r.say("pattern") == "pattern: [a, b, b]");
    CHECK(r.say("clicksPerBeat 2") == "ok");
    CHECK(r.say("pattern") == "pattern: [[a,c], [b,c], [b,c]]");
    CHECK(r.say("beatsPerBar") == "beatsPerBar: 3");
    CHECK(r.say("clicksPerBeat") == "clicksPerBeat: 2");
    CHECK(r.say("beatsPerBar 5") == "ok");  // it keeps the clicks per beat
    CHECK(r.say("pattern") == "pattern: [[a,c], [b,c], [b,c], [b,c], [b,c]]");
    CHECK(r.say("beatsPerBar 17") == "error: beatsPerBar goes from 1 to 16");
    CHECK(r.say("clicksPerBeat 0") == "error: clicksPerBeat goes from 1 to 16");
    // A pattern written after them replaces what they wrote.
    CHECK(r.say("pattern \"[a, [b,c]]\"") == "ok");
    CHECK(r.say("clicksPerBeat") == "clicksPerBeat: mixed");

    CHECK(r.say("polyrhythm 3:2") == "ok");
    CHECK(r.say("pattern") == "pattern: [[ab,s], [a,b], [a,s]]");
    CHECK(startsWith(r.say("polyrhythm 9:7:8"), "error: polyrhythm: this polyrhythm needs 56 clicks per beat"));
    CHECK(startsWith(r.say("polyrhythm 3"), "error: polyrhythm: a polyrhythm has two or three voices"));
    CHECK(startsWith(r.say("polyrhythm"), "error: polyrhythm has no value to read"));
}

void testPanTakesANumberOrAWord() {
    Rig r;
    CHECK(r.say("pan -30") == "ok");
    CHECK(r.shared.pan.load() == -30);
    CHECK(r.say("pan right") == "ok");
    CHECK(r.shared.pan.load() == 100);
    CHECK(r.say("pan centre") == "ok");
    CHECK(r.shared.pan.load() == 0);
    CHECK(r.say("pan left") == "ok");
    CHECK(r.say("pan") == "pan: -100");
    CHECK(r.say("pan 101") == "error: pan goes from -100 to 100");
}

// ---- Groups ----

void testAGroupTakesJsonAndOnlyTheFieldsWrittenChange() {
    Rig r;
    CHECK(r.say("mute") ==
          R"(mute: {"enabled":false,"regularBars":{"enabled":false,"playBars":3,"muteBars":1},)"
          R"("randomBars":{"enabled":false,"percent":20,"increaseOverSeconds":0},)"
          R"("randomBeats":{"enabled":false,"percent":20,"increaseOverSeconds":0}})");
    CHECK(r.say(R"(mute {"enabled": true, "randomBars": {"enabled": true, "percent": 30}})") == "ok");
    CHECK(r.say("mute.randomBars.percent") == "mute.randomBars.percent: 30");
    CHECK(r.say("mute.randomBars.increaseOverSeconds") == "mute.randomBars.increaseOverSeconds: 0");
    CHECK(r.say("mute.regularBars.playBars") == "mute.regularBars.playBars: 3");
    CHECK(r.say("mute.enabled") == "mute.enabled: true");
    CHECK(r.say(R"(timer {"enabled": true, "bars": 8})") == "ok");
    CHECK(r.say("timer") == R"(timer: {"enabled":true,"unit":"Bars","bars":8,"seconds":0})");
}

void testAGroupIsAllOrNothing() {
    Rig r;
    r.say("mute.randomBars.percent 30");
    CHECK(r.say(R"(mute {"randomBars": {"percent": 40}, "regularBars": {"playBars": 0}})") ==
          "error: mute.regularBars.playBars goes from 1 to 99");
    CHECK(r.say("mute.randomBars.percent") == "mute.randomBars.percent: 30");  // the 40 did not go in
    CHECK(startsWith(r.say(R"(mute {"randomBar": {}})"), "error: mute.randomBar does not exist. mute has"));
    CHECK(has(r.say(R"(mute {"enabled": 1})"), "mute.enabled is true or false"));
    CHECK(has(r.say("mute {not json}"), "mute is a group: give it JSON"));
    CHECK(has(r.say("mute true"), "mute is a group: give it JSON") || has(r.say("mute true"), "give it JSON"));
    // `seed` is not part of the object, as it is not in the file.
    CHECK(startsWith(r.say(R"(mute {"seed": 5})"), "error: mute.seed does not exist"));
}

void testTheSeedIsReadWhenTickwaveDrawsIt() {
    Rig r;
    CHECK(r.say("mute.seed") == "mute.seed: none");
    CHECK(r.say("mute.seed 42") == "ok");
    CHECK(r.say("mute.seed") == "mute.seed: 42");
    r.say("play");
    CHECK(r.met.getMuteSeed() && *r.met.getMuteSeed() == 42);
    r.say("stop");
    CHECK(r.say("mute.seed none") == "ok");
    CHECK(r.say("mute.seed -1") == "error: mute.seed is a whole number from 0, or none");
    r.say("play");  // none: tickwave draws one, and it is read
    CHECK(r.met.getMuteSeed().has_value());
    CHECK(r.say("mute.seed") == "mute.seed: " + std::to_string(*r.met.getMuteSeed()));
    r.say("stop");
}

void testASwitchThatCannotActIsWarnedAbout() {
    Rig r;
    CHECK(r.say("mute.randomBars.enabled true") ==
          "ok · but mute.enabled is off: nothing is muted until you switch it on");
    CHECK(r.say("mute.enabled true") == "ok");
    CHECK(r.say("timer.enabled true") == "ok");
    CHECK(startsWith(r.say("timer.unit Time"), "ok · but the timer is not armed"));
    CHECK(r.say("timer.seconds 300") == "ok");
    // Setting the values of something that is off says nothing: it keeps them.
    CHECK(r.say("countIn.n 3") == "ok");
}

void testTheNoteSaysWhenAChangeTakesEffect() {
    Rig r;
    r.say("mute.enabled true");
    r.say("play");
    CHECK(r.say("tempo 100") == "ok · changes on the next click");
    CHECK(r.say("pattern \"[a, b]\"") == "ok · changes on the next click");
    CHECK(r.say("mute.randomBars.enabled true") == "ok · changes on the next bar");
    CHECK(r.say("mute.randomBeats.enabled true") == "ok · changes on the next beat");
    CHECK(r.say("mute.enabled false") == "ok · but mute.enabled is off: nothing is muted until you switch it on");
    CHECK(r.say("countIn.n 2") == "ok · changes on the next play");
    CHECK(r.say("timer.enabled true") == "ok · changes on the next play");
    CHECK(r.say("masterVolume 90") == "ok");
    r.say("stop");
}

// ---- show, help ----

void testShowLeavesOutWhatIsSwitchedOff() {
    Rig r;
    CHECK(r.say("show") == "tempo: 120\npattern: [a, b, b, b]\noff: countIn, timer, mute, speedTrainer");
    r.say("countIn.enabled true");
    r.say("mute.randomBars.enabled true");
    CHECK(r.say("show") == "tempo: 120\npattern: [a, b, b, b]\n"
                           R"(countIn: {"enabled":true,"unit":"Bars","n":1})"
                           "\noff: timer, mute, speedTrainer");
    r.say("mute.enabled true");
    r.say("mute.seed 7");
    CHECK(has(r.say("show"), R"(mute: {"enabled":true,"randomBars":{"enabled":true,"percent":20,"increaseOverSeconds":0}})"));
    CHECK(has(r.say("show"), "mute.seed: 7"));
    r.say("tempoPercent 80");
    CHECK(has(r.say("show"), "tempoPercent: 80\ntempoAfterPercent: 96"));
}

void testShowAllPrintsEverything() {
    Rig r;
    const std::string all = r.say("showAll");
    CHECK(has(all, "speedTrainer: "
                   R"({"enabled":false,"maximumTempoOn":false,"maximumBpm":135,"stepBpm":5,)"
                   R"("trigger":{"unit":"Bars","bars":4,"seconds":30},"shape":"Up"})"));
    CHECK(has(all, "timer: "));
    CHECK(has(all, "mixerFader: "));
    CHECK(has(all, "pan: 0"));
    CHECK(has(all, "sound: {}"));
    CHECK(has(all, "buffer: default"));
    CHECK(!has(all, "off:"));
}

void testHelpListsAndDescribes() {
    Rig r;
    const std::string general = r.say("help");
    CHECK(has(general, "Words:") && has(general, "loadPreset FILE") && has(general, "Ctrl + O"));
    CHECK(has(r.say("help mute"), "mute.randomBars.percent  5 to 95, in steps of 5; default 20."));
    CHECK(has(r.say("help timer.bars"), "timer.bars  1 to 9999; default 16."));
    CHECK(has(r.say("help play"), "Starts from the beginning"));
    CHECK(has(r.say("help polyrhythm"), "polyrhythm A:B"));
    CHECK(startsWith(r.say("help nothing"), "error: 'nothing' is not a property"));
}

void testListSoundsListsTheBuiltInOnes() {
    Rig r;
    const std::string sounds = r.say("listSounds");
    CHECK(has(sounds, "metronome.knock"));
    CHECK(has(sounds, "drums."));
}

// ---- The sound ----

void testTheSoundIsSetFromJson() {
    Rig r;
    CHECK(r.say("sound") == "sound: {}");
    CHECK(has(r.say(R"(sound {"accent": {"hz": 3000}})"), "sound: accent.hz: 3000 is out of range"));
    CHECK(has(r.say(R"(sound {"accent": {"duration": 3}})"), "Each kind of click accepts sound, hz, lengthMs and gain"));
    CHECK(has(r.say(R"(sound {"accent": {"ms": 200}})"), "accent.ms: does not exist"));
    CHECK(has(r.say(R"(sound {"accent": {"lengthMs": 3}})"), "accent.lengthMs: 3 is out of range"));
    CHECK(has(r.say(R"(sound {"accent": {"gain": 3}})"), "accent.gain: 3 is out of range"));
    CHECK(has(r.say(R"(sound {"loud": {}})"), "The kinds of click are accent, beat and subdivision"));
    CHECK(has(r.say("sound nothing.json"), "could not open 'nothing.json'"));
    CHECK(r.say("sound") == "sound: {}");  // nothing changed
    CHECK(has(r.say(R"(sound {"accent": {"lengthMs": 200}})"), "ok"));
    CHECK(r.say("sound") == R"(sound: {"accent": {"lengthMs": 200}})");

    const std::string said = r.say(R"(sound {"accent": {"sound": "metronome.knock", "hz": 392, "gain": 1.5}})");
    CHECK(startsWith(said, "ok · Sound: the sound JSON, prepared "));
    CHECK(r.met.getSound().accent.hz == 392.0f && r.met.getSound().accent.gain == 1.5f);
    CHECK(r.say("sound") == R"(sound: {"accent": {"sound": "metronome.knock", "hz": 392, "gain": 1.5}})");
    CHECK(has(r.say("show"), "sound: {"));
    CHECK(has(r.say("sound {}"), "Sound: Knock"));
    CHECK(r.say("sound") == "sound: {}");
}

void testPreviewPlaysTheSoundWhileStopped() {
    Rig r;
    CHECK(r.say("preview") == "ok");
    CHECK(r.met.isPreviewing());
    CHECK(r.say("preview accent") == "ok");
    CHECK(r.say("preview subdivision") == "ok");
    CHECK(has(r.say("preview nothing.json"), "preview: could not open"));
    CHECK(r.say(R"(preview {"beat": {"sound": "metronome.knock", "hz": 500}})") == "ok");
    r.say("play");
    CHECK(r.say("preview") == "error: preview only works while stopped");
    r.say("stop");
}

void testTheBufferIsChosenAtLaunchOnly() {
    Rig r;
    CHECK(r.say("buffer") == "buffer: default");
    CHECK(r.say("buffer 20") == "error: buffer can only be set at launch: --buffer 20");
    CHECK(Session::parseBuffer("20") == 20);
    for (const char* bad : {"0", "501", "x", ""}) {
        bool threw = false;
        try {
            Session::parseBuffer(bad);
        } catch (const cli::Error&) {
            threw = true;
        }
        CHECK(threw);
    }
    r.session.setBufferMs(20);
    CHECK(r.say("buffer") == "buffer: 20");
}

// ---- Transport ----

void testPlayPauseResumeAndStop() {
    Rig r;
    CHECK(!r.session.running());
    CHECK(r.say("pause") == "error: it is stopped");
    CHECK(r.say("resume") == "error: it is not paused");
    CHECK(r.say("play") == "ok");
    CHECK(r.session.running() && r.met.isRunning());
    CHECK(r.say("pause") == "ok");
    CHECK(r.met.isPaused() && r.session.paused());
    CHECK(r.say("pause") == "error: it is already paused");
    CHECK(r.say("resume") == "ok");
    CHECK(!r.met.isPaused());
    r.render(48000);
    CHECK(r.say("stop") == "ok · played 0:01");
    CHECK(!r.session.running() && !r.met.isRunning());
    CHECK(r.say("stop") == "ok");
    CHECK(r.say("quit") == "");
    CHECK(r.session.run("quit").quit);
}

void testTheCountInPlaysBeforeBarOne() {
    Rig r;
    r.say("countIn.enabled true");
    r.say("countIn.n 2");
    r.say("countIn.unit Beats");
    r.say("play");
    r.render(4800);
    const auto marks = test::marksOf(r.met);
    CHECK(!marks.empty() && marks.front().tick < 0);
    const auto tick = r.session.tick();
    CHECK(startsWith(tick.status, "Playing · Count-in 2"));
    r.say("stop");
}

void testTheTimerEndsTheRun() {
    Rig r;
    CHECK(r.say("timer {\"enabled\": true, \"unit\": \"Bars\", \"bars\": 1}") == "ok");
    r.say("play");
    r.render(48000);  // a bar of [a, b, b, b] at 120 BPM is 2 s
    CHECK(!r.session.tick().ended);
    r.render(3 * 48000);
    const auto tick = r.session.tick();
    CHECK(tick.ended);
    CHECK(startsWith(tick.message, "Timer ended · played 0:0"));
    CHECK(!r.session.running());
    // The next play is a run of its own: the timer that ended the last one has not ended this.
    CHECK(r.say("play") == "ok");
    CHECK(r.session.running() && !r.session.tick().ended);
    r.say("stop");
}

void testTheStatusLineSaysWhereTheRunIs() {
    Rig r;
    CHECK(r.session.tick().status == "Stopped · 120 BPM");
    r.say("tempoPercent 80");
    CHECK(r.session.tick().status == "Stopped · 120 BPM (80%)");
    r.say("tempoPercent 100");
    r.say("play");
    CHECK(startsWith(r.session.tick().status, "Playing"));
    r.render(48000 + 2400);  // 1.05 s: beat 3 of bar 1
    CHECK(r.session.tick().status == "Playing · Bar 1 · Beat 3 · 120 BPM · 0:01");
    r.render(2 * 48000);
    CHECK(startsWith(r.session.tick().status, "Playing · Bar 2 · Beat 3 · 120 BPM"));
    r.say("pause");
    r.render(4800);
    CHECK(startsWith(r.session.tick().status, "Paused · Bar "));
    r.say("resume");
    r.say("timer {\"enabled\": true, \"bars\": 9}");
    CHECK(has(r.session.tick().status, "Bar 2/9"));
    r.say("masterVolume 0");
    CHECK(has(r.session.tick().status, "silent"));
    r.say("stop");
}

// ---- The speed trainer, as the session runs it ----

// The tempo `tempo` reads, in BPM.
double tempoNow(Rig& r) { return std::stod(r.say("tempo").substr(7)); }

// Renders `seconds` in blocks of 10 ms, calling tick() after each, as the CLI's loop does.
void runFor(Rig& r, int seconds) {
    for (int i = 0; i < seconds * 100; ++i) {
        r.render(480);
        r.session.tick();
    }
}

void testTheSpeedTrainerMovesTheTempoDuringARun() {
    Rig r;
    r.say("tempo 240");
    r.say("pattern \"[a, b]\"");  // a bar of 0.5 s at 240 BPM
    CHECK(r.say(R"(speedTrainer {"enabled": true, "stepBpm": 20, "trigger": {"bars": 1}})") == "ok");
    r.say("play");
    runFor(r, 2);
    const double reached = tempoNow(r);
    // Bars of 0.5 s, 0.46 s, 0.43 s…: a step falls about every half second, and each is 20 BPM.
    CHECK(reached >= 300 && reached <= 360 && std::fmod(reached, 20) == 0);
    CHECK(has(r.session.tick().status, " BPM"));
    CHECK(r.met.getTempo() == tickwave::bpm(240));          // what was asked for stays
    r.say("stop");
    CHECK(r.say("tempo") == "tempo: 240");                   // the next run starts where this one did
    r.say("play");
    CHECK(r.say("tempo") == "tempo: 240");
    r.say("stop");
}

void testSwitchingTheTrainerOffKeepsTheTempoItReached() {
    Rig r;
    r.say("tempo 240");
    r.say("pattern \"[a, b]\"");
    r.say(R"(speedTrainer {"enabled": true, "stepBpm": 10, "trigger": {"bars": 1}})");
    r.say("play");
    runFor(r, 2);
    CHECK(has(r.say("speedTrainer.enabled false"), "ok"));
    const double reached = tempoNow(r);
    CHECK(reached > 240);
    runFor(r, 3);
    CHECK(tempoNow(r) == reached);                                       // no more steps
    CHECK(r.met.getTempo() == static_cast<std::int64_t>(reached * 1e6));  // and tickwave has it as its own
    r.say("stop");
    CHECK(tempoNow(r) == reached);
}

void testATempoTypedDuringTheTrainerBecomesItsBase() {
    Rig r;
    r.say("tempo 240");
    r.say("pattern \"[a, b]\"");
    r.say(R"(speedTrainer {"enabled": true, "stepBpm": 10, "trigger": {"bars": 4}})");  // 2 s between steps
    r.say("play");
    runFor(r, 1);
    CHECK(r.say("tempo 120") == "ok · changes on the next click");
    CHECK(tempoNow(r) == 120);
    runFor(r, 3);  // a step has fallen: 130, from the 120
    CHECK(tempoNow(r) == 130);
    r.say("stop");
    CHECK(tempoNow(r) == 120);  // the tempo that was typed is the one the run starts at now
}

void testTheTrainerCanBeSwitchedOnDuringARun() {
    Rig r;
    r.say("tempo 240");
    r.say("pattern \"[a, b]\"");
    r.say("play");
    runFor(r, 1);
    r.say(R"(speedTrainer {"enabled": true, "stepBpm": 10, "trigger": {"bars": 1}})");
    runFor(r, 2);
    CHECK(tempoNow(r) > 240);
    r.say("stop");
}

// ---- Keys ----

void testAKeyTypesTheCommandWithTheNewValue() {
    Rig r;
    CHECK(r.session.keyCommand(Key::TempoUp1) == "tempo 121");
    CHECK(r.session.keyCommand(Key::TempoDown1) == "tempo 119");
    CHECK(r.session.keyCommand(Key::TempoUp5) == "tempo 125");
    CHECK(r.session.keyCommand(Key::TempoDown5) == "tempo 115");
    r.say("tempo 123.3");
    CHECK(r.session.keyCommand(Key::TempoUp1) == "tempo 124.3");
    // A step that would pass the end goes to the end, and at the end nothing is typed.
    r.say("tempo 898");
    CHECK(r.session.keyCommand(Key::TempoUp5) == "tempo 900");
    r.say("tempo 900");
    CHECK(r.session.keyCommand(Key::TempoUp1).empty() && r.session.keyCommand(Key::TempoUp5).empty());
    r.say("tempo 1");
    CHECK(r.session.keyCommand(Key::TempoDown1).empty() && r.session.keyCommand(Key::TempoDown5).empty());
    r.say("tempo 3");
    CHECK(r.session.keyCommand(Key::TempoDown5) == "tempo 1");

    CHECK(r.session.keyCommand(Key::VolumeDown) == "masterVolume 95");
    CHECK(r.session.keyCommand(Key::VolumeUp) == "masterVolume 105");
    r.say("masterVolume 148");
    CHECK(r.session.keyCommand(Key::VolumeUp) == "masterVolume 150");
    r.say("masterVolume 150");
    CHECK(r.session.keyCommand(Key::VolumeUp).empty());
    r.say("masterVolume 0");
    CHECK(r.session.keyCommand(Key::VolumeDown).empty());
    r.say("masterVolume 100");

    CHECK(r.session.keyCommand(Key::PercentDown) == "tempoPercent 90");
    CHECK(r.session.keyCommand(Key::PercentUp) == "tempoPercent 110");
    r.say("tempoPercent 10");
    CHECK(r.session.keyCommand(Key::PercentDown).empty());
    r.say("tempoPercent 195");
    CHECK(r.session.keyCommand(Key::PercentUp) == "tempoPercent 200");
    r.say("tempoPercent 200");
    CHECK(r.session.keyCommand(Key::PercentUp).empty());
}

void testTheTransportKeysFollowTheState() {
    Rig r;
    CHECK(r.session.keyCommand(Key::PlayStop) == "play");
    CHECK(r.session.keyCommand(Key::PauseResume).empty());  // stopped
    r.say("play");
    CHECK(r.session.keyCommand(Key::PlayStop) == "stop");
    CHECK(r.session.keyCommand(Key::PauseResume) == "pause");
    r.say("pause");
    CHECK(r.session.keyCommand(Key::PauseResume) == "resume");
    CHECK(r.session.keyCommand(Key::TapTempo) == "tapTempo");
    CHECK(r.session.keyCommand(Key::Silence) == "silence");
    r.say("stop");
}

void testACommandFromAKeyLeavesOutItsOk() {
    Rig r;
    CHECK(r.say("tempo 121", Session::From::Key).empty());
    CHECK(r.met.getTempo() == tickwave::bpm(121));
    CHECK(r.say("tempo 121", Session::From::Typed) == "ok");
    CHECK(r.say("tempo 901", Session::From::Key) == "error: tempo goes from 1 to 900");
}

void testSilenceGoesToZeroAndBack() {
    Rig r;
    r.say("masterVolume 80");
    CHECK(r.say("silence") == "ok · silent");
    CHECK(r.met.getMasterVolume() == 0);
    CHECK(r.say("silence") == "ok · the volume is back at 80%");
    CHECK(r.met.getMasterVolume() == 80);
    // A volume that was asked for is not a silence to undo.
    CHECK(r.say("masterVolume 0") == "ok");
    CHECK(r.say("silence") == "error: masterVolume is 0, and there is no volume to go back to");
    r.say("masterVolume 60");
    CHECK(r.say("silence") == "ok · silent");
    r.say("masterVolume 50");  // set while silent: it is the volume now, and silence goes again
    CHECK(r.say("silence") == "ok · silent");
    CHECK(r.say("silence") == "ok · the volume is back at 50%");
}

// ---- Tap tempo ----

void testTapTempoSetsTheTempoAndStartsOnTheSecondTap() {
    Rig r;
    CHECK(r.say("tapTempo") == "tap: tap again to set the tempo");
    CHECK(!r.session.running());
    r.now = 500;
    CHECK(r.say("tapTempo") == "tempo: 120\nok · playing");
    CHECK(r.session.running());
    r.now = 1000;
    r.say("tapTempo");
    r.now = 1400;  // 400 ms, within 25 % of 500: the average of 500, 500 and 400 is 467 ms
    CHECK(r.say("tapTempo") == "tempo: 129\nok · changes on the next click");
    r.say("stop");
}

void testTapTempoCanLeavePlayToTheUser() {
    Rig r;
    CHECK(r.say("startOnTapTempo false") == "ok");
    r.say("tapTempo");
    r.now = 600;
    CHECK(r.say("tapTempo") == "tempo: 100\nok");
    CHECK(!r.session.running());
    r.now = 5000;  // more than 2 s later: the count starts over, the tempo stays
    CHECK(r.say("tapTempo") == "tap: tap again to set the tempo");
    CHECK(r.say("tempo") == "tempo: 100");
}

// ---- The .tickwave file ----

template <class Fn>
std::string errorOf(Fn&& fn) {
    try {
        fn();
    } catch (const cli::Error& e) {
        return e.what();
    }
    return "";
}

std::string readError(const std::string& text) {
    return errorOf([&] { cli::readPresetText(text, "preset.tickwave"); });
}

void testAFileIsReadWithDefaultsForWhatItLeavesOut() {
    const auto least = cli::readPresetText(
        R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 96000000, "pattern": "[a, b]"})", "least");
    CHECK(least.preset.tempo == tickwave::bpm(96));
    CHECK(least.preset.pattern.getBeats() == 2);
    CHECK(!least.preset.countIn.enabled && least.preset.countIn.n == 1);
    CHECK(!least.preset.timer.enabled && least.preset.timer.bars == 16);
    CHECK(!least.preset.mute.enabled && least.preset.mute.randomBars.percent == 20);
    CHECK(!least.speedTrainer.enabled && least.speedTrainer.maximumBpm == 135 && least.speedTrainer.stepBpm == 5);

    const auto full = cli::readPresetText(kFullPreset, "full");
    CHECK(full.preset.tempo == tickwave::bpm(72));
    CHECK(full.preset.countIn.enabled && full.preset.timer.enabled && full.preset.mute.regularBars.enabled);
    CHECK(full.preset.mute.regularBars.playBars == 3 && full.preset.mute.regularBars.muteBars == 1);
    CHECK(!full.preset.mute.seed);
    CHECK(full.speedTrainer.enabled && full.speedTrainer.maximumTempoOn && full.speedTrainer.maximumBpm == 90);
    CHECK(full.speedTrainer.shape == cli::Shape::Up && full.speedTrainer.trigger.unit == cli::TriggerUnit::Bars);
}

void testAFileIsReadStrictly() {
    const std::string head = R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 96000000, "pattern": "[a]")";
    CHECK(has(readError(R"({"formatVersion": 1, "tempo": 1000000, "pattern": "[a]"})"), "format must be \"tickwave.preset\""));
    CHECK(has(readError(R"({"format": "other", "formatVersion": 1})"), "and it is \"other\""));
    CHECK(has(readError(R"({"format": "tickwave.preset", "formatVersion": 2, "tempo": 1000000, "pattern": "[a]"})"),
              "formatVersion 2 is not one this reader knows: it reads 1"));
    CHECK(has(readError(R"({"format": "tickwave.preset", "formatVersion": 1, "pattern": "[a]"})"), "tempo is required"));
    CHECK(has(readError(R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 96000000})"), "pattern is required"));
    CHECK(has(readError(head + R"(, "tempoo": 5})"), "tempoo is not a field of a preset"));
    CHECK(has(readError(head + R"(, "countIn": {"n": 100}})"), "countIn.n goes from 1 to 99"));
    CHECK(has(readError(head + R"(, "countIn": {"unit": "bars"}})"), "countIn.unit is one of Bars, Beats"));
    CHECK(has(readError(head + R"(, "countIn": {"nn": 1}})"), "countIn.nn does not exist. countIn has enabled, unit, n"));
    CHECK(has(readError(head + R"(, "countIn": null})"), "countIn is a group"));
    CHECK(has(readError(head + R"(, "timer": {"enabled": "yes"}})"), "timer.enabled is true or false"));
    CHECK(has(readError(head + R"(, "mute": {"seed": 4}})"), "mute.seed does not exist"));
    CHECK(has(readError(head + R"(, "mute": {"randomBars": {"percent": 22}}})"),
              "mute.randomBars.percent goes from 5 to 95, in steps of 5"));
    CHECK(has(readError(head + R"(, "speedTrainer": {"stepBpm": 0}})"), "speedTrainer.stepBpm goes from 1 to 900"));
    CHECK(has(readError(head + R"(, "speedTrainer": {"trigger": {"seconds": 601}}})"),
              "speedTrainer.trigger.seconds goes from 1 to 600"));
    CHECK(has(readError(R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 0, "pattern": "[a]"})"),
              "tempo goes from 1000000 to 900000000"));
    CHECK(has(readError(R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 120, "pattern": "[a]"})"),
              "tempo goes from 1000000 to 900000000"));
    CHECK(has(readError(R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 96000000, "pattern": "[x]"})"),
              "pattern: Pattern: unknown sound"));
    CHECK(has(readError("{ // a comment\n}"), "it is not valid JSON"));
    CHECK(has(readError("[]"), "must be a JSON object"));
    CHECK(has(readError(head + std::string(70 * 1024, ' ') + "}"), "too big"));
    CHECK(has(errorOf([] { cli::readPresetFile("no/such/file.tickwave"); }), "could not open"));
    // Every error names the file.
    CHECK(startsWith(readError("{}"), "preset.tickwave: "));
}

void testLoadPresetReplacesEverythingWhileStopped() {
    Rig r;
    r.say("tempoPercent 80");
    r.say("pan 30");
    r.say("mute.seed 9");
    const std::string full = tempFile("full.tickwave", kFullPreset);
    CHECK(r.say("loadPreset " + full) == "ok");
    CHECK(r.say("tempo") == "tempo: 72");
    CHECK(r.say("pattern") == "pattern: [[a,c,c], [b,c,c]]");
    CHECK(r.say("countIn.enabled") == "countIn.enabled: true");
    CHECK(r.say("timer.bars") == "timer.bars: 16");
    CHECK(r.say("mute.regularBars.enabled") == "mute.regularBars.enabled: true");
    CHECK(r.say("speedTrainer.maximumBpm") == "speedTrainer.maximumBpm: 90");
    CHECK(r.say("speedTrainer.enabled") == "speedTrainer.enabled: true");
    CHECK(r.met.getTempo() == tickwave::bpm(72));
    CHECK(test::samePattern(r.met.getPattern(), tickwave::Pattern::parse("[[a,c,c], [b,c,c]]")));
    // What is not part of a preset stays; the seed is not in the file, so it goes back to none.
    CHECK(r.say("tempoPercent") == "tempoPercent: 80");
    CHECK(r.shared.pan.load() == 30);
    CHECK(r.say("mute.seed") == "mute.seed: none");

    // A second file with less in it: what it leaves out goes back to its default.
    const std::string least = tempFile("least.tickwave",
        R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 96000000, "pattern": "[a, b]"})");
    CHECK(r.say("loadPreset " + least) == "ok");
    CHECK(r.say("countIn.enabled") == "countIn.enabled: false");
    CHECK(r.say("mute.regularBars.enabled") == "mute.regularBars.enabled: false");
    CHECK(r.say("speedTrainer.enabled") == "speedTrainer.enabled: false");

    r.say("play");
    CHECK(r.say("loadPreset " + full) == "error: stop first: a preset is loaded with the metronome stopped");
    r.say("stop");
    CHECK(startsWith(r.say("loadPreset"), "error: loadPreset needs a file"));
    CHECK(startsWith(r.say("loadPreset nothing.tickwave"), "error: could not open 'nothing.tickwave'"));
    CHECK(r.say("tempo") == "tempo: 96");  // a file that fails changes nothing
    const std::string bad = tempFile("bad.tickwave",
        R"({"format": "tickwave.preset", "formatVersion": 1, "tempo": 5, "pattern": "[a]"})");
    CHECK(has(r.say("loadPreset " + bad), "tempo goes from 1000000 to 900000000"));
    CHECK(r.say("tempo") == "tempo: 96");
}

void testAPresetPlaysWithItsCountIn() {
    Rig r;
    r.say("loadPreset " + tempFile("full2.tickwave", kFullPreset));
    r.say("play");
    r.render(4800);
    CHECK(test::marksOf(r.met).front().tick < 0);  // the count-in of the file
    r.say("stop");
}

// ---- At launch ----

void testLaunchOptionsAreTheSameCommands() {
    Rig r;
    std::vector<std::string> lines;
    r.session.launch("tempo", "100", lines);
    r.session.launch("mute.randomBars.percent", "30", lines);
    r.session.launch("mute", R"({"enabled": true})", lines);
    r.session.launch("pattern", "[a, b]", lines);
    r.session.launch("sound", R"({"accent": {"hz": 500}})", lines);
    CHECK(r.say("tempo") == "tempo: 100");
    CHECK(r.say("mute.randomBars.percent") == "mute.randomBars.percent: 30");
    CHECK(r.say("mute.enabled") == "mute.enabled: true");
    CHECK(lines.size() == 1 && startsWith(lines[0], "Sound: the sound JSON, prepared now"));
    r.session.launch("loadPreset", tempFile("launch.tickwave", kFullPreset), lines);
    CHECK(r.say("tempo") == "tempo: 72");
    // The options after a preset adjust it.
    r.session.launch("tempo", "80", lines);
    CHECK(r.say("tempo") == "tempo: 80");
    CHECK(r.say("speedTrainer.enabled") == "speedTrainer.enabled: true");

    CHECK(errorOf([&] { r.session.launch("tempo", "1000", lines); }) == "tempo goes from 1 to 900");
    CHECK(has(errorOf([&] { r.session.launch("nothing", "1", lines); }), "'nothing' is not a property"));
    CHECK(has(errorOf([&] { r.session.launch("play", "1", lines); }), "is a command, not a setting"));
    CHECK(has(errorOf([&] { r.session.launch("sound", R"({"accent": {"hz": 9999}})", lines); }),
              "sound: accent.hz: 9999 is out of range"));
}

}  // namespace

int main() {
    testAPropertyIsSetAndReadBack();
    testAValueOutOfRangeSaysTheRangeAndChangesNothing();
    testWordsAreReadWithAnyCase();
    testAPatternIsWrittenAndReadBack();
    testTheShortcutsWriteThePattern();
    testPanTakesANumberOrAWord();
    testAGroupTakesJsonAndOnlyTheFieldsWrittenChange();
    testAGroupIsAllOrNothing();
    testTheSeedIsReadWhenTickwaveDrawsIt();
    testASwitchThatCannotActIsWarnedAbout();
    testTheNoteSaysWhenAChangeTakesEffect();
    testShowLeavesOutWhatIsSwitchedOff();
    testShowAllPrintsEverything();
    testHelpListsAndDescribes();
    testListSoundsListsTheBuiltInOnes();
    testTheSoundIsSetFromJson();
    testPreviewPlaysTheSoundWhileStopped();
    testTheBufferIsChosenAtLaunchOnly();
    testPlayPauseResumeAndStop();
    testTheCountInPlaysBeforeBarOne();
    testTheTimerEndsTheRun();
    testTheStatusLineSaysWhereTheRunIs();
    testTheSpeedTrainerMovesTheTempoDuringARun();
    testSwitchingTheTrainerOffKeepsTheTempoItReached();
    testATempoTypedDuringTheTrainerBecomesItsBase();
    testTheTrainerCanBeSwitchedOnDuringARun();
    testAKeyTypesTheCommandWithTheNewValue();
    testTheTransportKeysFollowTheState();
    testACommandFromAKeyLeavesOutItsOk();
    testSilenceGoesToZeroAndBack();
    testTapTempoSetsTheTempoAndStartsOnTheSecondTap();
    testTapTempoCanLeavePlayToTheUser();
    testAFileIsReadWithDefaultsForWhatItLeavesOut();
    testAFileIsReadStrictly();
    testLoadPresetReplacesEverythingWhileStopped();
    testAPresetPlaysWithItsCountIn();
    testLaunchOptionsAreTheSameCommands();
    return test::finish("cli_commands");
}
