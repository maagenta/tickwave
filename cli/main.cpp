// tickwave-cli: a metronome in the terminal. tickwave makes the sound and miniaudio takes it to
// the speaker. Every built-in sound is inside the binary, and the default one, Knock, already
// prepared at the usual output rates (Embedded.hpp), so it needs no file to run.
//
//     tickwave-cli [--bpm 120] [--pattern "[a, b, b, b]"] [--sound clave.json]
//
// Keys while it plays: space pauses and resumes, q or Ctrl+C stops.
// macOS and Linux for now: the keys use termios.

#include "Embedded.hpp"
#include "KnockSet.hpp"
#include "SoundFile.hpp"
#include "miniaudio.h"
#include "tickwave/Metronome.hpp"
#include "tickwave/OggDecoder.hpp"
#include "tickwave/Pattern.hpp"

#include <poll.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <optional>
#include <string>

namespace {

constexpr const char* kUsage =
    "usage: tickwave-cli [--bpm N] [--pattern \"[a, b, b, b]\"] [--sound JSON]\n"
    "\n"
    "  --bpm N          tempo, 1 to 900 (decimals allowed: 123.3). Default 120\n"
    "  --pattern TEXT   the rhythm of one bar. Default [a, b, b, b]\n"
    "                   a = accent, b = beat, c = subdivision, s = silence;\n"
    "                   a sublist divides the beat: [a, [b,c], b, [b,c,c]]\n"
    "  --sound JSON     the sound of each kind of click: a .json file, or the JSON\n"
    "                   in single quotes. Default Knock\n"
    "                   --sound '{\"accent\": {\"sound\": \"claves.ogg\", \"hz\": 500, \"ms\": 200}}'\n"
    "                   Kinds: accent, beat, subdivision. Fields: sound (an id or an .ogg),\n"
    "                   hz (32.7032 to 2093, default 261.626: as recorded),\n"
    "                   ms (0 = whole, or 5 to 2000)\n"
    "  --list-sounds    the ids of the built-in sounds\n"
    "\n"
    "While playing: space pauses and resumes, q or Ctrl+C stops.\n";

volatile std::sig_atomic_t gQuit = 0;
void onSignal(int) { gQuit = 1; }

// The output asks for any number of frames; render() writes mono, so it goes through this buffer
// in chunks and out as stereo. Fixed size: the audio thread never allocates (R2).
constexpr ma_uint32 kChunk = 1024;

struct Output {
    tickwave::Metronome* met;
    float mono[kChunk];
};

void onAudio(ma_device* device, void* output, const void*, ma_uint32 frames) {
    auto* out = static_cast<Output*>(device->pUserData);
    auto* dst = static_cast<float*>(output);
    while (frames > 0) {
        const ma_uint32 n = std::min(frames, kChunk);
        out->met->render(out->mono, n);
        for (ma_uint32 i = 0; i < n; ++i) dst[2 * i] = dst[2 * i + 1] = out->mono[i];
        dst += 2 * n;
        frames -= n;
    }
}

// The terminal without line buffering or echo, so a key arrives as it is pressed. Ctrl+C still
// sends SIGINT. Put back as it was on exit.
class RawTerminal {
public:
    RawTerminal() {
        if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &saved_) != 0) return;
        termios raw = saved_;
        raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        active_ = tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
    }
    ~RawTerminal() {
        if (active_) tcsetattr(STDIN_FILENO, TCSANOW, &saved_);
    }
    RawTerminal(const RawTerminal&) = delete;
    RawTerminal& operator=(const RawTerminal&) = delete;
    bool active() const { return active_; }

private:
    termios saved_{};
    bool active_ = false;
};

// A key, or 0 if none came within timeoutMs.
char readKey(int timeoutMs) {
    pollfd fd{STDIN_FILENO, POLLIN, 0};
    if (poll(&fd, 1, timeoutMs) <= 0) return 0;
    char c = 0;
    return read(STDIN_FILENO, &c, 1) == 1 ? c : 0;
}

// The sound, at its sampleRate: the bytes prepared at build time if they are this sound at this
// rate, which setSound(set, bytes) checks; prepared now if not. Says which.
void useSound(tickwave::Metronome& met, const tickwave::SoundSet& set, const std::string& name) {
    for (const auto& prepared : cli::embedded::knockPrepared) {
        if (prepared.sampleRate == set.sampleRate && met.setSound(set, prepared.bytes)) {
            std::printf("Sonido: %s, preparado al compilar (%d Hz)\n", name.c_str(), set.sampleRate);
            return;
        }
        // A false setSound(set, bytes) has already prepared the sound.
        if (prepared.sampleRate == set.sampleRate) {
            std::printf("Sonido: %s, preparado ahora (%d Hz)\n", name.c_str(), set.sampleRate);
            return;
        }
    }
    met.setSound(set);
    std::printf("Sonido: %s, preparado ahora (%d Hz)\n", name.c_str(), set.sampleRate);
}

}  // namespace

int main(int argc, char** argv) {
    std::int64_t tempo = tickwave::bpm(120);
    std::string patternText = "[a, b, b, b]";
    std::optional<std::string> soundArg;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            std::fputs(kUsage, stdout);
            return 0;
        }
        if (arg == "--list-sounds") {
            for (const auto& sound : cli::embedded::builtInSounds) {
                std::printf("%.*s\n", static_cast<int>(sound.id.size()), sound.id.data());
            }
            return 0;
        }
        if ((arg == "--bpm" || arg == "--pattern" || arg == "--sound") && i + 1 < argc) {
            const char* value = argv[++i];
            if (arg == "--pattern") {
                patternText = value;
                continue;
            }
            if (arg == "--sound") {
                soundArg = value;
                continue;
            }
            char* end = nullptr;
            const double bpm = std::strtod(value, &end);
            if (end == value || *end != '\0' || !std::isfinite(bpm)) {
                std::fprintf(stderr, "--bpm: '%s' is not a number\n", value);
                return 2;
            }
            tempo = std::llround(bpm * 1'000'000.0);
            continue;
        }
        std::fprintf(stderr, "unknown option, or it has no value: %s\n\n%s", arg.c_str(), kUsage);
        return 2;
    }

    tickwave::Metronome met;
    if (!met.setTempo(tempo)) {
        std::fprintf(stderr, "--bpm: must be between 1 and 900\n");
        return 2;
    }
    try {
        met.setPattern(tickwave::Pattern::parse(patternText));
    } catch (const std::exception& e) {
        std::fprintf(stderr, "--pattern: %s\n", e.what());
        return 2;
    }

    // The sound is read and checked before the output opens, so a mistake in it says so at once.
    // Its rate is the output's, set below.
    tickwave::SoundSet set;
    try {
        set = soundArg ? cli::readSound(*soundArg, 48000) : cli::knockSet(cli::decodeKnock(), 48000);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 2;
    }

    // The device at its own rate (sampleRate 0), so nothing resamples after tickwave.
    Output out{&met, {}};
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate = 0;
    config.dataCallback = onAudio;
    config.pUserData = &out;
    ma_device device;
    if (ma_device_init(nullptr, &config, &device) != MA_SUCCESS) {
        std::fprintf(stderr, "could not open the audio output\n");
        return 1;
    }

    try {
        set.sampleRate = static_cast<int>(device.sampleRate);
        useSound(met, set, soundArg ? (soundArg->find('{') != std::string::npos ? "the --sound JSON" : *soundArg) : "Knock");
    } catch (const std::exception& e) {
        std::fprintf(stderr, "the sound: %s\n", e.what());
        ma_device_uninit(&device);
        return 1;
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    RawTerminal terminal;

    // play() before the device starts and stop() after it stops: neither may run while render()
    // does (PROPERTIES §13.4).
    met.play();
    if (ma_device_start(&device) != MA_SUCCESS) {
        std::fprintf(stderr, "could not start the audio output\n");
        ma_device_uninit(&device);
        return 1;
    }
    std::printf("%.6g BPM · %s\n", static_cast<double>(tempo) / 1'000'000.0, patternText.c_str());
    std::printf(terminal.active() ? "Espacio: pausa · q: salir\n" : "Ctrl+C: salir\n");
    std::fflush(stdout);

    while (!gQuit && met.isRunning()) {
        const char key = terminal.active() ? readKey(50) : (poll(nullptr, 0, 50), 0);
        if (key == 'q' || key == 'Q') break;
        if (key == ' ') {
            if (met.isPaused()) {
                met.resume();
                std::printf("Sonando\n");
            } else {
                met.pause();
                std::printf("En pausa\n");
            }
            std::fflush(stdout);
        }
    }

    ma_device_stop(&device);
    met.stop();
    ma_device_uninit(&device);
    return 0;
}
