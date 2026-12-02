# tickwave-cli

A terminal metronome made with tickwave. tickwave makes the sound and
[miniaudio](../third_party/miniaudio/README.md) sends it to the speaker. It works on macOS and Linux;
the keys do not work on Windows yet. What it may come to do is in
[PROPERTIES-CLI.md](PROPERTIES-CLI.md).

```sh
tickwave-cli --bpm 96 --pattern "[a, [b,c], b, b]" --sound claves.json
```

While playing: space pauses and resumes, `q` or Ctrl+C stops. `--help` shows the options.

## The sound

Without `--sound`, Knock sounds, like Metronomy's built-in `knock` set: the accent on G4, the beat
as recorded (C4) and the subdivision on G3 (ADR-0047).

`--sound` takes a JSON with the sound of each kind of click, in a file or written in the command:

```json
{
  // comments are allowed
  "accent":      { "sound": "claves.ogg", "hz": 500, "ms": 200 },
  "beat":        { "sound": "metronome.woodblock" },
  "subdivision": { "sound": "drums.hi_hat_closed", "hz": 196, "ms": 150 }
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
| `sound` | A built-in sound, by its id (`tickwave-cli --list-sounds`), or the path of an Ogg Vorbis | `metronome.knock` | An id that starts with `metronome.` or `drums.`, or an `.ogg` |
| `hz` | The pitch. At 261.626 Hz (C4) it sounds as recorded; at another, it goes up or down without changing the length | 261.626 (C4) | 32.7032 (C1) – 2,093 (C7) |
| `ms` | Where it is cut, with a 2 ms fade. `0` leaves it whole | `0` | `0`, or 5 – 2,000 |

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
  --sound: accent.duration: does not exist. Each kind of click accepts sound, hz and ms
  ```

In Metronomy the sound is not part of a preset (DATA-FORMAT §1), and it is not here either: the
`--sound` file is only the sound.

## Building

The CLI is behind an option that is off by default. Without it, only the library is built, as the
apps use it:

```sh
# Only the library and its tests
cmake -S . -B build
cmake --build build

# The library and the CLI, optimized, in another folder
cmake -S . -B build-cli -DTICKWAVE_BUILD_CLI=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-cli --target tickwave-cli
./build-cli/tickwave-cli
```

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
| `main.cpp` | The CLI: options, output with miniaudio and keys |
| `SoundFile.hpp`, `SoundFile.cpp` | Reads `--sound` and turns it into a `SoundSet`, checking each value |
| `KnockSet.hpp` | The default sound: Knock on G4, C4 and G3 (ADR-0047) |
| `Embedded.hpp` | What goes inside the binary |
| `prepare.cpp` | Build tool: prepares Knock at one sample rate |
| `embed.cmake` | Turns the sounds and the prepared bytes into `embedded.cpp` |
| `PROPERTIES-CLI.md` | Which tickwave properties the CLI can use, and why |
| `COMMANDS.md` | How the CLI is driven: one rule, `path value`, at a prompt and at launch (a proposal) |
