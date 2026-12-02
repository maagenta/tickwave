# Which tickwave properties `tickwave-cli` can use

A review of [PROPERTIES.md](../docs/PROPERTIES.md), section by section, to decide what a terminal
metronome can do. The first version (`main.cpp`) already uses the tempo, the rhythm, the sound
(`--sound`) and pause; the rest is the list of what may come.

In the CLI, the program itself acts as the app. It asks tickwave for the sound, sends it to the speaker with
miniaudio ([`third_party/miniaudio/`](../third_party/miniaudio/README.md)) and reads the keyboard. What
the app does on Android (working out the tap tempo, scheduling the speed trainer, choosing the sounds)
the CLI has to do here.

The commands in the *How* column are a **proposal**, to see how it would look. They are not decided.
They follow one rule, written in [COMMANDS.md](COMMANDS.md): the name of the property, with a dot to
go inside an object, and the value; at launch the same with two dashes.

## What each answer means

| Answer | Meaning |
|---|---|
| **Yes** | It can be used from the start, with an option at launch or a key while playing |
| **Yes, done** | It is already in the CLI |
| **Yes, automatic** | tickwave or miniaudio does it inside; the user has nothing to adjust |
| **Later** | It can be done, but the CLI has to write a part that in Metronomy belongs to the app |
| **Optional** | It can be done, but adds little to a terminal metronome |
| **No** | It makes no sense without a screen, or it needs something the CLI does not have |

## The table

| § | Property | In the CLI? | How (proposal) | Why |
|---|---|---|---|---|
| 1 | Constants and limits (1-900 BPM, 1-16 beats, etc.) | Yes, automatic | `--help` shows them | tickwave already checks the ranges: if a setting returns `false`, the CLI shows the error and does not start |
| 2 | `sampleRate` | Yes, automatic | - | miniaudio opens the speaker at its native sample rate and the CLI passes it to tickwave in the `SoundSet` |
| 2 | `framesPerBlock` | Yes, automatic | - | miniaudio decides how many frames it asks for each time, and `render()` accepts blocks of any size |
| 2 | Buffer size | Optional | `--buffer 20` (ms) | miniaudio lets you choose it. It is only needed if dropouts are heard |
| 2 | Underruns (counting them and suggesting a bigger buffer) | No | - | miniaudio offers no underrun counter common to all systems, like Oboe's `getXRunCount()` |
| 2 | Pan (SN-6) | Yes | `pan -30` | The output applies it when going from mono to stereo, and in the CLI the output is the function miniaudio calls. It is multiplying each sample by two gains |
| 3 | `tempo` | Yes | `tempo 120` (BPM, with decimals); keys Alt + → ← (±1) and Alt + ↑ ↓ (±5) | It is the basics of a metronome. While playing, the change enters on the next click, as in the app |
| 3 | `tempoPercent` | Yes | `tempoPercent 80`; keys Alt + N (-10) and Alt + M (+10) | Useful to practice slower without losing the original tempo |
| 3 | `tempoAfterPercent` | Yes | Shown in the status line | It is a reading: it says the tempo that really sounds |
| 4 | `pattern` | Yes | `--pattern "[a, [b,c], b, b]"` | The CLI passes the text to `Pattern::parse` as it is. That way any rhythm can be written without a screen |
| 4 | `beatsPerBar`, `clicksPerBeat` | Yes | `beatsPerBar 3`, `clicksPerBeat 2` | A shortcut for the usual: the CLI writes the `pattern` for the user (`[[a,c], [b,c], [b,c]]`) |
| 4 | `soundsOfClick` | Yes, automatic | - | It goes inside the `pattern`, with the letters `a`, `b`, `c` and `s` |
| 4 | `polyrhythmSpec` (A/B/C) | Later | `polyrhythm 3:2` | In Metronomy, the app turns the polyrhythm into a `pattern`. The CLI would have to do that calculation (DOMAIN §5.3) |
| 5 | The sound: set, custom sound, pitch and cut of each kind of click | Yes, done | `--sound claves.json`, or the JSON in the command | One JSON describes the whole `SoundSet`: `sound` (a built-in id or an `.ogg`), `hz` and `ms` per kind of click ([README.md](README.md), *The sound*). It is kept in a file and reused, and there are not two ways of saying the same thing: that is why there is no `--accent-hz` or `--sound woodblock` |
| 5 | `clickGain` | Optional | - | The mixer faders do the same and are easier to understand |
| 5 | `attackMs` | No | - | It only exists in the default synthesized set, and is not adjusted |
| 5 | `masterVolume` | Yes | `masterVolume 80`; keys Alt + 9 (-5) and Alt + 0 (+5) | A tickwave setting. It enters with a 5 ms ramp, with no click |
| 5 | Mute (SN-5) | Yes | Alt + S, or `silence` | Like the app: volume to 0 and back to what it was. The position keeps advancing |
| 5 | `mixerFader` (accent, beat, subdivision) | Yes | `mixerFader.accent 100`, `mixerFader.beat 70`, `mixerFader.subdivision 45` | A tickwave setting per kind of click |
| 5 | `limiter`, `pitchShift`, `sampleConversion` | Yes, automatic | - | They happen inside tickwave when preparing or mixing |
| 5.1 | `preview`, `previewSet` | Yes | `preview claves.json` | It plays a set or a sound and ends. The CLI calls `render()` while `isPreviewing()` is `true` |
| 5.2 | `savePrepared` and `setSound(set, bytes)` | Yes, done, for Knock | - | Knock comes prepared inside the binary at 44,100 and 48,000 Hz ([README.md](README.md)). For another sound, preparing it takes 17 to 60 ms at launch: a cache on disk is not worth it |
| 6 | Voices, versions and mixing | Yes, automatic | - | All of it is internal to tickwave |
| 7 | `play`, `pause`, `resume`, `stop` | Yes | It starts when run; Alt + Space starts and stops; Alt + P pauses and resumes; `quit` or Ctrl+C ends the program | It is the transport. See *What to keep in mind*, point 1 |
| 7 | `countIn` | Yes | `countIn.enabled true`, `countIn.n 1`, `countIn.unit Bars` (or `Beats`) | A tickwave setting. Useful to start playing on time |
| 7.1 | `startPreset` | Later | `loadPreset file.tickwave`, or `--loadPreset` at launch | A single preset, with the metronome stopped: it is `startPreset(preset, At::Now)`. No list of presets, no changing preset while playing and no `n` key: that belongs to the apps' live mode (ADR-0020). The file is the one in [`TICKWAVE-FILE.md`](../docs/TICKWAVE-FILE.md); `--loadPreset` can only appear once, and the other options adjust it on top, whether they come before or after. A field the CLI cannot yet touch, like `speedTrainer` turned on, gives an error and does not start |
| 7.1 | `cancelPending` | No | - | There is only something to cancel when a preset waits for the end of the bar, and the CLI loads the preset with the metronome stopped |
| 8 | `timer` | Yes | `timer.enabled true`, `timer.unit Bars`, `timer.bars 16`; or `timer.unit Time`, `timer.seconds 300` | A tickwave setting. When the `Ended` mark arrives, the CLI ends on its own |
| 8 | `playedFrames`, `runPlayedFrames` | Yes | Time played in the status line and at the end | They come in every mark. The CLI turns them into minutes and seconds with `sampleRate` |
| 9.1 | `setTempoAt`, `cancelTempoAt` | Later | - | They are only useful with the speed trainer (next row) |
| 9.2 | Speed trainer (step, limit, how often, direction) | Later | `speedTrainer.stepBpm 5`, `speedTrainer.trigger.bars 4`, `speedTrainer.maximumBpm 140`, `speedTrainer.shape Up`, `speedTrainer.enabled true`; also in the `speedTrainer` block of a `.tickwave` | In Metronomy this logic belongs to the app (C18): scheduling a step ahead, reading the mark and scheduling the next. The CLI would have to write all of it. It is the biggest part. Until then, a `.tickwave` with the speed trainer turned on gives an error |
| 9.3 | Mute bars/beats | Yes | `mute.regularBars.playBars 3`, `mute.randomBars.percent 20`, `mute.randomBeats.percent 20`, and so on; `mute {…}` sets a group (COMMANDS.md) | It is all tickwave's: the CLI only fills in the `MuteSpec` |
| 9.3 | `seed` | Yes | `mute.seed 42` | With the same seed the same bars are always muted. It lets an exercise be repeated |
| 10 | Marks | Yes | - | They are the only way to know what has sounded: the CLI reads them for the status line and to know when it has ended |
| 10.1 | `tickwave_sync` (`markAt`, `positionAt`) | Yes | A line `Bar 3 · Beat 2 · 120 BPM` that is rewritten | It gives the bar and the beat without repeating the calculation. The frame that is heard is approximate (point 3 below), and for a text in the terminal that is enough |
| 10 | Flash, vibration, animation limit | No | - | No screen and no vibration motor. A line of text is not a flash |
| 10 | Latency offset (EN-5) | No | - | It only moves what is seen. For a line of text that precision is not needed |
| 11 | Keys (`PLAY_STOP`, `TEMPO_UP_1`…) | Yes | The ones above | The CLI's interactive mode is these same actions, with the keyboard |
| 11 | Tap tempo (TP-6, TP-7) | Yes | Alt + T, or `tapTempo` | It belongs to the app: it measures the taps with a clock (`steady_clock`) and calls `setTempo()`. The engine uses no clocks, and does not need to |
| 11 | Pedals | Yes | - | Most Bluetooth pedals send keys, so they work with the CLI's keys |
| 11 | MIDI | No | - | It would need another library. It can be added later if needed |
| 11 | Notification, orientation | No | - | They do not exist in a terminal |
| 12 | Diagnostics | No | - | It depends on the underruns, which miniaudio does not count |
| 13.4 | `render()` | Yes | - | It is called inside the function that miniaudio calls to ask for sound |
| 15 | C21 (sound prepared elsewhere) | No | - | It is a problem only on the web |

**In short:** almost everything that changes the sound can be used from the start. What makes no
sense is what is seen or felt (flash, vibration, visual latency) and what depends on things
a terminal does not have (MIDI, notification, underrun counter). What is left for later is what in
Metronomy the app does: the speed trainer and the polyrhythms. The lists of
presets are not the CLI's: it plays a single preset, the one in a `.tickwave` file.

## What to keep in mind when writing it

1. **`play()` and `stop()` cannot run at the same time as `render()`** (PROPERTIES §13.4). The
   simplest way is to call `play()` before starting miniaudio (`ma_device_start`) and `stop()`
   after stopping it (`ma_device_stop`). The settings, `pause()` and `resume()` can be called
   while playing, from the thread that reads the keyboard.
2. **Where the sounds are.** Settled: the 50 built-in sounds go inside the binary, and
   `--sound` names them by their id. An `.ogg` of one's own is looked up next to the JSON file.
3. **The frame that is heard.** miniaudio does not give it exactly as Oboe does. It can be approximated: the frames
   that `render()` has been asked for minus what is in the buffer. For the status line that is enough.
4. **Building.** The `tickwave-cli` target is in `CMakeLists.txt`, behind the option
   `TICKWAVE_BUILD_CLI`, off by default. miniaudio is only linked to that target, so that the
   apps never receive it. How it is built, in [README.md](README.md).
5. **A tickwave tool or a Metronomy app?** As long as the CLI only uses options and `.ogg`
   files, it is a tool of the engine and its place is this folder. If one day it reads Metronomy's
   `.metronomy` files, preferences or lists, it would move to `apps/cli/`.
