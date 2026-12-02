// tickwave-cli: a metronome in the terminal. tickwave makes the sound and miniaudio takes it to
// the speaker. Every built-in sound is inside the binary, and the default one, Knock, already
// prepared at the usual output rates (Embedded.hpp), so it needs no file to run.
//
//     tickwave-cli [--tempo 120] [--pattern "[a, b, b, b]"] [--sound claves.json] [--loadPreset file.tickwave]
//
// It plays as soon as it starts, and is driven by lines typed at a prompt or by Alt keys while it
// plays (cli/COMMANDS.md). Every property is also an option, with two dashes.
// macOS and Linux for now: the keys use termios.

#include "AudioShared.hpp"
#include "Console.hpp"
#include "Embedded.hpp"
#include "Session.hpp"
#include "miniaudio.h"
#include "tickwave/Metronome.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <exception>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

constexpr const char* kUsage =
    "usage: tickwave-cli [--PROPERTY VALUE]... [--loadPreset FILE]\n"
    "\n"
    "It plays as soon as it starts. Every property is an option: its name with two dashes, and its\n"
    "value. At the prompt it is the same without the dashes: `tempo 120`. A group takes JSON, in\n"
    "single quotes: --mute '{\"randomBars\": {\"enabled\": true, \"percent\": 20}}'.\n"
    "\n"
    "  --tempo 120                    BPM, 1 to 900, decimals allowed (123.3)\n"
    "  --pattern \"[a, [b,c], b, b]\"   the rhythm of one bar: a accent, b beat, c subdivision, s silence;\n"
    "                                 a sublist divides the beat\n"
    "  --beatsPerBar 3 --clicksPerBeat 2    the usual bar, written as a pattern\n"
    "  --polyrhythm 3:2               two or three voices, 4:3:5\n"
    "  --countIn.enabled true --countIn.unit Bars --countIn.n 2\n"
    "  --timer.enabled true --timer.unit Time --timer.seconds 300     (or --timer.unit Bars --timer.bars 16)\n"
    "  --mute.enabled true --mute.randomBars.enabled true --mute.randomBars.percent 20 --mute.seed 42\n"
    "  --speedTrainer.enabled true --speedTrainer.stepBpm 5 --speedTrainer.trigger.bars 4\n"
    "      --speedTrainer.maximumTempoOn true --speedTrainer.maximumBpm 140 --speedTrainer.shape Up\n"
    "  --tempoPercent 80              scales the tempo, 10 to 200\n"
    "  --masterVolume 80              0 to 150\n"
    "  --mixerFader.accent 100        also beat and subdivision, 0 to 150\n"
    "  --pan left                     left, centre, right, or -100 to 100\n"
    "  --sound claves.json            the sound of each kind of click: a .json file, or the JSON in\n"
    "                                 single quotes. Default Knock. See README.md\n"
    "  --loadPreset gigue.tickwave    one whole preset (docs/TICKWAVE-FILE.md); the other options adjust it\n"
    "  --buffer 20                    the output's buffer, in ms; only at launch\n"
    "  --listSounds                   the ids of the built-in sounds\n"
    "  --help\n"
    "\n"
    "At the prompt, help lists every command and `help mute` the properties of a group. While it plays,\n"
    "Alt (Option on a Mac) with: ← → tempo ∓1, ↑ ↓ tempo ±5, Space play/stop, P pause, T tap tempo,\n"
    "S silence, 9 0 volume ∓5, N M tempo % ∓10. Ctrl+C or `quit` ends it.\n";

volatile std::sig_atomic_t gQuit = 0;
void onSignal(int) { gQuit = 1; }

// The output asks for any number of frames; render() writes mono, so it goes through this buffer
// in chunks and out as stereo. Fixed size: the audio thread never allocates (R2).
constexpr ma_uint32 kChunk = 1024;

struct Output {
    tickwave::Metronome* met;
    cli::AudioShared* shared;
    float mono[kChunk];
    float left = 1.0f;   // the pan gains of the end of the last chunk
    float right = 1.0f;
};

void onAudio(ma_device* device, void* output, const void*, ma_uint32 frames) {
    auto* out = static_cast<Output*>(device->pUserData);
    auto* dst = static_cast<float*>(output);
    // play() or stop() is running on the control thread: this block is silent, and never waits.
    if (!out->shared->tryEnter()) {
        std::memset(dst, 0, static_cast<std::size_t>(frames) * 2 * sizeof(float));
        return;
    }
    // The pan (SN-6) is applied here, going from mono to stereo: the side that is not wanted is
    // turned down, and the gains move in a straight line over each chunk so a change is not a pop.
    const int pan = out->shared->pan.load(std::memory_order_relaxed);
    const float wantLeft = pan > 0 ? static_cast<float>(100 - pan) / 100.0f : 1.0f;
    const float wantRight = pan < 0 ? static_cast<float>(100 + pan) / 100.0f : 1.0f;
    while (frames > 0) {
        const ma_uint32 n = std::min(frames, kChunk);
        out->met->render(out->mono, n);
        for (ma_uint32 i = 0; i < n; ++i) {
            const float t = static_cast<float>(i + 1) / static_cast<float>(n);
            dst[2 * i] = out->mono[i] * (out->left + (wantLeft - out->left) * t);
            dst[2 * i + 1] = out->mono[i] * (out->right + (wantRight - out->right) * t);
        }
        out->left = wantLeft;
        out->right = wantRight;
        out->shared->frames.fetch_add(n, std::memory_order_relaxed);
        dst += 2 * n;
        frames -= n;
    }
    out->shared->leave();
}

}  // namespace

int main(int argc, char** argv) {
    // What was asked for at launch, in the order written. A mistake here stops the launch.
    std::vector<std::pair<std::string, std::string>> settings;
    std::string presetFile;
    bool hasPreset = false;
    std::optional<int> bufferMs;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            std::fputs(kUsage, stdout);
            return 0;
        }
        if (arg == "--listSounds") {
            for (const auto& sound : cli::embedded::builtInSounds) {
                std::printf("%.*s\n", static_cast<int>(sound.id.size()), sound.id.data());
            }
            return 0;
        }
        if (!arg.starts_with("--") || arg.size() == 2) {
            std::fprintf(stderr, "unknown option: %s\n\n%s", arg.c_str(), kUsage);
            return 2;
        }
        const std::string path = arg.substr(2);
        if (i + 1 >= argc) {
            std::fprintf(stderr, "error: %s needs a value\n", arg.c_str());
            return 2;
        }
        const std::string value = argv[++i];
        try {
            if (path == "loadPreset") {
                if (hasPreset) throw cli::Error("--loadPreset can only be given once");
                hasPreset = true;
                presetFile = value;
            } else if (path == "buffer") {
                bufferMs = cli::Session::parseBuffer(value);
            } else {
                settings.emplace_back(path, value);
            }
        } catch (const cli::Error& e) {
            std::fprintf(stderr, "error: %s\n", e.what());
            return 2;
        }
    }

    tickwave::Metronome met;
    cli::AudioShared shared;
    Output out{&met, &shared, {}};

    // The device at its own rate (sampleRate 0), so nothing resamples after tickwave. It is opened
    // here and started never: it runs from now to the end, silent while nothing plays, so that a
    // preview can sound while stopped.
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate = 0;
    config.dataCallback = onAudio;
    config.pUserData = &out;
    if (bufferMs) config.periodSizeInMilliseconds = static_cast<ma_uint32>(*bufferMs);
    ma_device device;
    if (ma_device_init(nullptr, &config, &device) != MA_SUCCESS) {
        std::fprintf(stderr, "could not open the audio output\n");
        return 1;
    }
    const int sampleRate = static_cast<int>(device.sampleRate);
    // What the output still holds when render() has written it: the frames heard are that many behind.
    if (device.playback.internalSampleRate > 0) {
        shared.latencyFrames = static_cast<std::int64_t>(device.playback.internalPeriodSizeInFrames) *
                               device.playback.internalPeriods * sampleRate / device.playback.internalSampleRate;
    }

    cli::Session session(met, shared, sampleRate);
    session.setBufferMs(bufferMs);

    // The preset first, and the other options on top of it, whether they came before or after it.
    std::vector<std::string> lines;
    try {
        const bool hasSound = std::any_of(settings.begin(), settings.end(), [](const auto& s) { return s.first == "sound"; });
        if (!hasSound) lines.push_back(session.prepareDefaultSound());
        if (hasPreset) session.launch("loadPreset", presetFile, lines);
        for (const auto& [path, value] : settings) session.launch(path, value, lines);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        ma_device_uninit(&device);
        return 2;
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    cli::Console console;
    for (const std::string& line : lines) console.print(line);

    if (ma_device_start(&device) != MA_SUCCESS) {
        console.finish();
        std::fprintf(stderr, "could not start the audio output\n");
        ma_device_uninit(&device);
        return 1;
    }
    for (const std::string& line : session.run("show").lines) console.print(line);
    session.run("play", cli::Session::From::Key);
    if (console.interactive()) console.print("Type help for the commands. Alt + Space plays and stops, Ctrl+C ends.");

    bool quit = false;
    while (!gQuit && !quit) {
        for (const cli::Console::Input& input : console.poll(20)) {
            if (input.kind == cli::Console::Input::Kind::Quit) {
                quit = true;
                break;
            }
            std::string command = input.line;
            auto from = cli::Session::From::Typed;
            if (input.kind == cli::Console::Input::Kind::Key) {
                // A key types its command at the prompt, as if the user had written it.
                command = session.keyCommand(input.key);
                if (command.empty()) continue;
                console.echo(command);
                from = cli::Session::From::Key;
            }
            const cli::Session::Reply reply = session.run(command, from);
            for (const std::string& line : reply.lines) console.print(line);
            if (reply.quit) quit = true;
        }
        const cli::Session::Tick tick = session.tick();
        console.setStatus(tick.status);
        if (tick.ended) {
            console.print(tick.message);
            break;
        }
        console.refresh();
    }

    console.finish();
    const std::string played = session.finish();
    if (!played.empty()) std::printf("%s\n", played.c_str());

    // A preview that is still sounding finishes.
    for (int waited = 0; met.isPreviewing() && waited < 300; ++waited) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ma_device_uninit(&device);
    return 0;
}
