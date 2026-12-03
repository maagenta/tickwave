# tickwave-cli

A terminal metronome made with tickwave. tickwave makes the sound and
[miniaudio](../third_party/miniaudio/README.md) sends it to the speaker. It works on macOS and Linux;
Windows is not supported. It uses every tickwave property that makes sense without a screen, and what
the apps do (the speed trainer, the taps, the polyrhythms): see [PROPERTIES-CLI.md](docs/PROPERTIES-CLI.md).
Every command, option and key is in the manual, [MANUAL.md](docs/MANUAL.md).

```sh
tickwave-cli --tempo 96 --pattern "[a, [b,c], b, b]" --sound claves.json
tickwave-cli --loadPreset gigue.tickwave --tempo 80
```

It plays as soon as it starts. `--help` shows the options.

## Using it

Every property is an option, with its name and two dashes, and the same line works at the prompt
without them. A line is a path and a value; a path on its own prints its value
([MANUAL.md](docs/MANUAL.md)).

```
>tempo 120
ok · changes on the next click
>mute.randomBars.percent 30
>mute {"enabled": true, "randomBars": {"enabled": true}}
>show
tempo: 120
pattern: [a, b, b, b]
mute: {"enabled":true,"randomBars":{"enabled":true,"percent":30,"increaseOverSeconds":0}}
off: countIn, timer, speedTrainer
Playing · Bar 3 · Beat 2 · 120 BPM · 0:06
```

- **Words:** `play`, `pause`, `resume`, `stop`, `quit`, `tapTempo`, `silence`, `show`, `showAll`,
  `listSounds`, `loadPreset FILE`, `preview` and `help`; `help mute` lists the properties of a group
  with their range and default.
- **Keys** type their command at the prompt. With Alt (Option on a Mac): ← → tempo ∓1, ↑ ↓ tempo ±5.
  With Ctrl: O play and stop, P pause, T tap tempo, S silence, F G volume ∓5, V B tempo % ∓10.
- **The speed trainer** (`speedTrainer.*`) runs in the CLI, as it does in the apps. So do `countIn`,
  `timer`, `mute`, `polyrhythm 3:2`, `tempoPercent`, `masterVolume`, `mixerFader.*` and `pan`.
- **A script** works too: with the input not a terminal there is no prompt, one command per line is
  read, and it plays on until Ctrl+C or its timer: `printf 'tempo 100\nshow\nquit\n' | tickwave-cli`.

## The sound

Without `--sound`, Knock sounds, like Metronomy's built-in `knock` set: the accent on G4, the beat
as recorded (C4) and the subdivision on G3 (ADR-0047).

`--sound` takes a JSON with the sound of each kind of click, in a file or written in the command. At
the prompt it is `sound`, with the same value, and it takes the place of the sound in use:

```json
{
  // comments are allowed
  "accent":      { "sound": "claves.ogg", "hz": 500, "lengthMs": 200, "gain": 1.2 },
  "beat":        { "sound": "metronome.woodblock" },
  "subdivision": { "sound": "drums.hi_hat_closed", "hz": 196, "lengthMs": 150 }
}
```

```sh
tickwave-cli --sound claves.json
tickwave-cli --sound '{"accent": {"sound": "drums.808_clap", "hz": 392}}'
```

If it starts with `{`, it is JSON; if not, it is the path of a file. In the command it goes in
single quotes, so that the terminal does not touch the double quotes or the braces.

| Field | What it is | Default | Range |
|---|---|---|---|
| `sound` | A built-in sound, by its id (`tickwave-cli --listSounds`), or the path of an Ogg Vorbis | `metronome.knock` | An id that starts with `metronome.` or `drums.`, or an `.ogg` |
| `hz` | The pitch. At 261.626 Hz (C4) it sounds as recorded; at another, it goes up or down without changing the length | 261.626 (C4) | 32.7032 (C1) – 2,093 (C7) |
| `lengthMs` | Where it is cut, with a 2 ms fade. `0` leaves it whole | `0` | `0`, or 5 – 2,000 |
| `gain` | How loud the sound is made, as a multiple of itself. The mixer faders (`mixerFader.*`) move it while playing; this one is part of the sound | `1` | 0 – 2 |

- The kinds of click are `accent`, `beat` and `subdivision`. **A kind that is missing** sounds as
  without `--sound`: Knock, at its usual pitch. **A field that is missing**, inside a kind that is
  there, takes the default value of the table.
- **Paths are relative to the JSON file**, not to the folder the command is run from. That way
  `claves.json` and `claves.ogg` can be moved together. With the JSON in the command, they are relative to the
  current folder.
- The ids are Metronomy's ([sounds/README.md](../sounds/README.md)): the group and the name, in
  lower case, with `_`. `drums/013_Hi-Hat_Closed.ogg` is `drums.hi_hat_closed`.
- Everything is checked before the output is opened. An error says where it is and does not start:

  ```
  --sound: accent.hz: 3000 is out of range: from 32.7032 (C1) to 2093 (C7)
  --sound: accent.duration: does not exist. Each kind of click accepts sound, hz, lengthMs and gain
  ```

In Metronomy the sound is not part of a preset (DATA-FORMAT §1), and it is not here either: the
`--sound` file is only the sound, and a `.tickwave` file does not change it.

## Building

The CLI is behind an option that is off by default. Without it, only the library is built, as the
apps use it, and nobody gets miniaudio.

**What you need**

| | |
|---|---|
| CMake | 3.16 or newer |
| A C++20 compiler | macOS: Xcode's command line tools (`xcode-select --install`). Linux: `g++` or `clang++` (on Debian or Ubuntu, `sudo apt install build-essential cmake`) |
| Audio libraries | None to build. On macOS the system frameworks are linked. On Linux, miniaudio opens ALSA or PulseAudio when it runs, so one of them has to be installed, as on any desktop |

Everything else (miniaudio, stb_vorbis, Signalsmith Stretch, nlohmann/json) is in `third_party/`.
Windows is not supported.

**Steps**, from the `tickwave/` folder:

```sh
# 1. Configure, with the CLI on and optimized, in a folder of its own
cmake -S . -B build-cli -DTICKWAVE_BUILD_CLI=ON -DCMAKE_BUILD_TYPE=Release

# 2. Build it
cmake --build build-cli --target tickwave-cli --parallel

# 3. Run it
./build-cli/tickwave-cli --help
./build-cli/tickwave-cli --masterVolume 20 --tempo 96
```

The binary is `build-cli/tickwave-cli`, one file: copy it anywhere, for example
`cp build-cli/tickwave-cli ~/bin/`. There is no `install` step. The folder `build-cli` is ignored by
git, as every `build-*` is.

The first build takes longer: it builds a small tool, `tickwave-cli-prepare`, that prepares Knock
at each output rate and puts it inside the binary (see *A single file*). Building again only repeats
what changed.

**Options of the build**

| Option | What it does |
|---|---|
| `-DTICKWAVE_BUILD_CLI=ON` | Builds `tickwave-cli`, and its tests. Off by default |
| `-DCMAKE_BUILD_TYPE=Release` | Optimized, as it should be to play. Without it the build is not optimized |
| `-DTICKWAVE_CLI_PREPARED_RATES="44100;48000;96000"` | The output rates Knock comes prepared at. At any other, it is prepared when it starts. `""` leaves none |
| `-DTICKWAVE_SANITIZE=address,undefined` | Builds with a sanitizer, to run the tests under it (use `-DCMAKE_BUILD_TYPE=Debug`) |

If you change an option, configure again in the same folder (`cmake -S . -B build-cli ...`), or
delete the folder and start over: `rm -rf build-cli`.

**Tests.** The CLI's tests (the commands, the properties, the speed trainer and the taps) are built
with the rest and need no speaker and no terminal:

```sh
cmake --build build-cli --parallel
ctest --test-dir build-cli --output-on-failure
```

**If something goes wrong**

- `could not open the audio output`: no output device is available, or another program holds it
  exclusively. On Linux, check that ALSA or PulseAudio is running.
- Dropouts or clicks while playing: ask for a bigger buffer, `--buffer 20` (ms). The output is opened
  at launch and stays open until the end, silent while nothing plays.
- The keys do not work: see [MANUAL.md](docs/MANUAL.md#if-a-key-does-nothing) for which key the terminal
  may be keeping. The prompt and every command work without them.

## A single file

The binary needs no file to sound.

- **The 50 built-in sounds are inside**: the 5 of `sounds/metronome/` and the 45 of
  `sounds/drums/`, as `.ogg` (390 KB in all). At launch, only the ones `--sound` uses are
  decoded.
- **Knock is inside as well, already prepared** at 44,100 and 48,000 Hz, with its three pitches and all its
  lengths (about 190 KB per sample rate). At launch, the CLI opens the output at its own sample rate
  and gives tickwave the sound with those bytes, `setSound(set, bytes)`. tickwave checks
  that they came from that same sound: if so, it prepares nothing; if not (another sample rate, or another
  sound with `--sound`), it prepares it at that moment, which takes between 17 and 60 ms. It always says what
  happened:

  ```
  Sound: Knock, prepared at build time (44100 Hz)
  Sound: claves.json, prepared now (44100 Hz)
  ```

  It is prepared **at build time**, never by hand: `tickwave-cli-prepare` (`prepare.cpp`) calls
  `setSound()` and `savePrepared()` for each sample rate, and `embed.cmake` writes the bytes and the
  sounds into `embedded.cpp`, in the build folder. CMake repeats it when tickwave or
  a sound changes, so the bytes never fall behind `kPrepareVersion`. Both sides build
  the set with the same function, `knockSet()` (`KnockSet.hpp`). The sample rates are changed with
  `-DTICKWAVE_CLI_PREPARED_RATES="44100;48000;96000"`, or removed with `""`.

- **Our libraries are inside**: tickwave, tickwave_ogg, tickwave_sync, stb_vorbis, Signalsmith,
  miniaudio and nlohmann/json are linked statically. Only the system ones stay outside, which every
  computer has. On macOS, `otool -L` shows CoreFoundation, CoreAudio, AudioToolbox, libc++
  and libSystem: Apple does not allow linking libc++ or libSystem statically. On Linux, libstdc++ and libgcc
  are inside too (`-static-libstdc++ -static-libgcc`); glibc is not, because miniaudio opens ALSA or
  PulseAudio with `dlopen`, and that does not work in a fully static binary.

On macOS, in Release, the binary takes about 1.5 MB: about 390 KB are the sounds and another 390 KB,
the prepared Knock.

## Files

| File | What it is |
|---|---|
| `main.cpp` | The CLI: options, output with miniaudio and the loop that reads the keyboard |
| `Console.hpp`, `Console.cpp` | The terminal: the prompt, the status line under it, the keys |
| `Session.hpp`, `Session.cpp` | What the app would do: turns each command into calls to tickwave, keeps the settings, runs the speed trainer and the taps, writes the status line |
| `Properties.hpp`, `Properties.cpp` | Every property with its range and default: one table for the commands, `show`, `help` and the file |
| `PresetFile.hpp`, `PresetFile.cpp` | Reads a `.tickwave` file, strictly ([TICKWAVE-FILE.md](../docs/TICKWAVE-FILE.md)) |
| `SpeedTrainer.hpp`, `SpeedTrainer.cpp` | The speed trainer: plans each step from the marks and gives it to `setTempoAt` |
| `TapTempo.hpp` | Tap tempo (TP-6) |
| `PatternTools.hpp`, `PatternTools.cpp` | A pattern back to text, `beatsPerBar` and `clicksPerBeat`, and the polyrhythm generator |
| `AudioShared.hpp` | What the audio thread and the control thread share: the pan, the frames rendered, and the flag that keeps `play()` and `stop()` from running with `render()` |
| `SoundFile.hpp`, `SoundFile.cpp` | Reads `--sound` and turns it into a `SoundSet`, checking each value |
| `KnockSet.hpp` | The default sound: Knock on G4, C4 and G3 (ADR-0047) |
| `Embedded.hpp` | What goes inside the binary |
| `prepare.cpp` | Build tool: prepares Knock at one sample rate |
| `embed.cmake` | Turns the sounds and the prepared bytes into `embedded.cpp` |
| `docs/PROPERTIES-CLI.md` | Which tickwave properties the CLI can use, and why |
| `docs/MANUAL.md` | The manual: every option, command and key, at launch and at the prompt |
| `docs/COMMANDS.md` | Why the commands are as they are: one rule, `path value`, at a prompt and at launch |
| `docs/PENDING.md` | What is still to do or to decide in the CLI |
| `../.clangd` | At the root of the repository. Tells clangd (the analyzer that editors and Claude Code use to underline mistakes) where the include folders are, as it does not read `CMakeLists.txt`. If an include folder changes there, change it in this file too |

The tests are in `../tests/`: `CliPatternTest.cpp`, `CliCommandsTest.cpp` and `CliSpeedTrainerTest.cpp`.
Everything but `main.cpp` and `Console.cpp` is in the library `tickwave-cli-core`, which they link, so
they need no speaker and no terminal.
