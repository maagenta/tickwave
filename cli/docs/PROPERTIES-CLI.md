# Which tickwave properties `tickwave-cli` can use

A review of [PROPERTIES.md](../../docs/PROPERTIES.md), section by section, of what a terminal
metronome can do, and where each answer stands in the code. The CLI uses every property that
makes sense without a screen; the rest is listed with the reason.

In the CLI, the program itself acts as the app. It asks tickwave for the sound, sends it to the speaker with
miniaudio ([`third_party/miniaudio/`](../../third_party/miniaudio/README.md)) and reads the keyboard. What
the app does on Android (working out the tap tempo, scheduling the speed trainer, choosing the sounds)
the CLI does here: `Session.cpp` holds that part, with no speaker and no terminal, so the tests run it.

The commands in the *How* column follow one rule, written in [COMMANDS.md](COMMANDS.md): the name of
the property, with a dot to go inside an object, and the value; at launch the same with two dashes.

## What each answer means

| Answer | Meaning |
|---|---|
| **Yes, done** | It is in the CLI |
| **Yes, automatic** | tickwave or miniaudio does it inside; the user has nothing to adjust |
| **No** | It makes no sense without a screen, or it needs something the CLI does not have |

## The table

| § | Property | In the CLI? | How | Why |
|---|---|---|---|---|
| 1 | Constants and limits (1-900 BPM, 1-16 beats, etc.) | Yes, done | `help` shows them; every value is checked against them | tickwave already checks the ranges; the CLI checks them first, with the same numbers, and says the path and the range: `error: timer.bars goes from 1 to 9999` |
| 2 | `sampleRate` | Yes, automatic | - | miniaudio opens the speaker at its native sample rate and the CLI passes it to tickwave in the `SoundSet` |
| 2 | `framesPerBlock` | Yes, automatic | - | miniaudio decides how many frames it asks for each time, and `render()` accepts blocks of any size |
| 2 | Buffer size | Yes, done | `--buffer 20` (ms, 1 to 500), only at launch | miniaudio lets you choose it, and it is chosen when the output opens. It is only needed if dropouts are heard |
| 2 | Underruns (counting them and suggesting a bigger buffer) | No | - | miniaudio offers no underrun counter common to all systems, like Oboe's `getXRunCount()` |
| 2 | Pan (SN-6) | Yes, done | `pan -30`, or `pan left`, `pan centre`, `pan right` | The output applies it when going from mono to stereo, and in the CLI the output is the function miniaudio calls: the side that is not wanted is turned down, moving over each chunk so a change is not a pop. -100 is all left, 100 all right |
| 3 | `tempo` | Yes, done | `tempo 120` (BPM, with decimals); keys Alt + → ← (±1) and Alt + ↑ ↓ (±5) | It is the basics of a metronome. While playing, the change enters on the next click, as in the app |
| 3 | `tempoPercent` | Yes, done | `tempoPercent 80`; keys Ctrl + V (-10) and Ctrl + B (+10) | Useful to practice slower without losing the original tempo |
| 3 | `tempoAfterPercent` | Yes, done | `tempoAfterPercent`, and the status line | It is a reading: it says the tempo that really sounds |
| 4 | `pattern` | Yes, done | `--pattern "[a, [b,c], b, b]"` | The CLI passes the text to `Pattern::parse` as it is. That way any rhythm can be written without a screen. Read back, it is written in the one form DATA-FORMAT §2.1 gives |
| 4 | `beatsPerBar`, `clicksPerBeat` | Yes, done | `beatsPerBar 3`, `clicksPerBeat 2` | A shortcut for the usual: the CLI writes the `pattern` for the user (`[[a,c], [b,c], [b,c]]`), keeping the other number |
| 4 | `soundsOfClick` | Yes, automatic | - | It goes inside the `pattern`, with the letters `a`, `b`, `c` and `s` |
| 4 | `polyrhythmSpec` (A/B/C) | Yes, done | `polyrhythm 3:2`, `polyrhythm 4:3:5` | In Metronomy, the app turns the polyrhythm into a `pattern`. The CLI does that calculation (DOMAIN §5.3) in `PatternTools.cpp`: A writes the accent, B the beat and C the subdivision; one that would need more than 16 clicks per beat is refused |
| 5 | The sound: set, custom sound, pitch and cut of each kind of click | Yes, done | `--sound claves.json`, or the JSON in the command; `sound` at the prompt | One JSON describes the whole `SoundSet`: `sound` (a built-in id or an `.ogg`), `hz`, `lengthMs` and `gain` per kind of click ([README.md](../README.md), *The sound*). It is kept in a file and reused, and there are not two ways of saying the same thing: that is why there is no `--accent-hz` or `--sound woodblock` |
| 5 | `clickGain` | Yes, done | `gain` inside a kind of click of the sound JSON, 0 to 2 | It is a property of the sound, not of the mixer: it is saved with the sound, and `mixerFader` is the one to move while playing. tickwave does not check it, so the CLI limits it to twice the sound |
| 5 | `attackMs` | No | - | It only exists in the default synthesized set, and is not adjusted |
| 5 | `masterVolume` | Yes, done | `masterVolume 80`; keys Ctrl + F (-5) and Ctrl + G (+5) | A tickwave setting. It enters with a 5 ms ramp, with no click |
| 5 | Mute (SN-5) | Yes, done | Ctrl + S, or `silence` | Like the app: volume to 0 and back to what it was. The position keeps advancing. A volume that is asked for (`masterVolume`) is not a silence to undo |
| 5 | `mixerFader` (accent, beat, subdivision) | Yes, done | `mixerFader.accent 100`, `mixerFader.beat 70`, `mixerFader.subdivision 45` | A tickwave setting per kind of click |
| 5 | `limiter`, `pitchShift`, `sampleConversion` | Yes, automatic | - | They happen inside tickwave when preparing or mixing |
| 5.1 | `preview`, `previewSet` | Yes, done | `preview` (the set), `preview accent`, `preview claves.json` | It plays a set or a sound once and ends, only while stopped. The output stays open, so the CLI has nothing to do but call `preview()`; on quitting it waits for the preview to finish |
| 5.2 | `savePrepared` and `setSound(set, bytes)` | Yes, done, for Knock | - | Knock comes prepared inside the binary at 44,100 and 48,000 Hz ([README.md](../README.md)). For another sound, preparing it takes 17 to 60 ms at launch: a cache on disk is not worth it |
| 6 | Voices, versions and mixing | Yes, automatic | - | All of it is internal to tickwave |
| 7 | `play`, `pause`, `resume`, `stop` | Yes, done | It starts when run; Ctrl + O starts and stops; Ctrl + P pauses and resumes; `quit` or Ctrl+C ends the program | It is the transport. See *What to keep in mind*, point 1 |
| 7 | `countIn` | Yes, done | `countIn.enabled true`, `countIn.n 1`, `countIn.unit Bars` (or `Beats`) | A tickwave setting. Useful to start playing on time. The status line counts it down |
| 7.1 | `startPreset` | Yes, done | `loadPreset file.tickwave`, or `--loadPreset` at launch | A single preset, with the metronome stopped: it is `startPreset(preset, At::Now)`. No list of presets, no changing preset while playing and no `n` key: that belongs to the apps' live mode (ADR-0020). The file is the one in [`TICKWAVE-FILE.md`](../../docs/TICKWAVE-FILE.md), read strictly (`PresetFile.cpp`); `--loadPreset` can only appear once, and the other options adjust it on top, whether they come before or after. A `speedTrainer` that is on is run |
| 7.1 | `cancelPending` | No | - | There is only something to cancel when a preset waits for the end of the bar, and the CLI loads the preset with the metronome stopped |
| 8 | `timer` | Yes, done | `timer.enabled true`, `timer.unit Bars`, `timer.bars 16`; or `timer.unit Time`, `timer.seconds 300` | A tickwave setting. When the run ends by itself, the CLI says how long it played and ends too |
| 8 | `playedFrames`, `runPlayedFrames` | Yes, done | Time played in the status line and at the end | They come in every mark. The CLI turns them into minutes and seconds with `sampleRate` |
| 9.1 | `setTempoAt`, `cancelTempoAt` | Yes, done | - | They are what the speed trainer uses, in `SpeedTrainer.cpp`: one step ahead, and cleared when the run ends or the trainer is switched off |
| 9.2 | Speed trainer (step, limit, how often, direction) | Yes, done | `speedTrainer.stepBpm 5`, `speedTrainer.trigger.bars 4`, `speedTrainer.maximumBpm 140`, `speedTrainer.shape Up`, `speedTrainer.enabled true`; also in the `speedTrainer` block of a `.tickwave` | In Metronomy this logic belongs to the app (C18): scheduling a step ahead, reading the mark and scheduling the next. The CLI does all of PROPERTIES §9.2: every N bars or N seconds, the maximum, the three shapes, a tempo or a rhythm changed by hand, and being switched on or off in the middle of a run. `UpThenDown` comes back down to the tempo the run started at and stops there. During a run `tempo` reads the tempo it has reached; `stop` and the next `play` go back to the one that was set |
| 9.3 | Mute bars/beats | Yes, done | `mute.regularBars.playBars 3`, `mute.randomBars.percent 20`, `mute.randomBeats.percent 20`, and so on; `mute {…}` sets a group (COMMANDS.md) | It is all tickwave's: the CLI only fills in the `MuteSpec` |
| 9.3 | `seed` | Yes, done | `mute.seed 42` | With the same seed the same bars are always muted. It lets an exercise be repeated. Read, it gives the seed tickwave drew at the last `play` |
| 10 | Marks | Yes, done | - | They are the only way to know what has sounded: the CLI reads them for the status line, for the speed trainer and to know when it has ended |
| 10.1 | `tickwave_sync` (`markAt`, `positionAt`) | Yes, done | A line `Playing · Bar 3 · Beat 2 · 120 BPM · 0:42` that is rewritten | It gives the bar and the beat without repeating the calculation. The frame that is heard is approximate (point 3 below), and for a text in the terminal that is enough |
| 10 | Flash, vibration, animation limit | No | - | No screen and no vibration motor. A line of text is not a flash |
| 10 | Latency offset (EN-5) | No | - | It only moves what is seen. For a line of text that precision is not needed |
| 11 | Keys (`PLAY_STOP`, `TEMPO_UP_1`…) | Yes, done | The ones above | The CLI's interactive mode is these same actions, with the keyboard |
| 11 | Tap tempo (TP-6, TP-7) | Yes, done | Ctrl + T, or `tapTempo`; `startOnTapTempo false` to turn off TP-7 | It belongs to the app: it measures the taps with a clock (`steady_clock`) and calls `setTempo()`. The engine uses no clocks, and does not need to. The last 5 taps, starting over after 2 s, setting aside a tap 25 % out of time (`TapTempo.hpp`). While stopped the second tap starts the metronome, as TP-7 says |
| 11 | Pedals | Yes, done | - | Most Bluetooth pedals send keys, so they work with the CLI's keys |
| 11 | MIDI | No | - | It would need another library. An idea, not decided: see [PENDING.md](PENDING.md#midi) |
| 11 | Notification, orientation | No | - | They do not exist in a terminal |
| 12 | Diagnostics | No | - | It depends on the underruns, which miniaudio does not count |
| 13.4 | `render()` | Yes, done | - | It is called inside the function that miniaudio calls to ask for sound |
| 15 | C21 (sound prepared elsewhere) | No | - | It is a problem only on the web |

**In short:** everything that changes the sound, the tempo or the practice is in the CLI, including
what in Metronomy the app does: the speed trainer, the polyrhythms and the taps. What is not there is
what is seen or felt (flash, vibration, visual latency) and what depends on things a terminal does
not have (MIDI, notification, underrun counter). The lists of presets are not the CLI's: it plays a
single preset, the one in a `.tickwave` file.

## What to keep in mind when writing it

1. **`play()` and `stop()` cannot run at the same time as `render()`** (PROPERTIES §13.4). The
   output stays open from the start to the end, silent while nothing plays, so that a preview can
   sound while stopped; that rules out starting and stopping it around `play()`. Instead a flag
   (`AudioShared.hpp`) is held by the control thread for the length of the call, and the audio
   thread, which may never wait, writes silence for that block if it finds it held. The settings,
   `pause()`, `resume()` and the previews are called while playing, from the thread that reads the
   keyboard.
2. **Where the sounds are.** Settled: the 50 built-in sounds go inside the binary, and
   `--sound` names them by their id. An `.ogg` of one's own is looked up next to the JSON file.
3. **The frame that is heard.** miniaudio does not give it exactly as Oboe does. The CLI counts the
   frames it has rendered since `play()` and takes away what the output holds (its period size times
   its periods): that is where the marks are read. For the status line that is enough.
4. **Building.** The `tickwave-cli` target is in `CMakeLists.txt`, behind the option
   `TICKWAVE_BUILD_CLI`, off by default. miniaudio is only linked to that target, so that the
   apps never receive it. Everything but the speaker and the terminal is in `tickwave-cli-core`, which
   the CLI's tests link. How it is built, in [README.md](../README.md).
5. **A tickwave tool or a Metronomy app?** As long as the CLI only uses options and `.ogg`
   files, it is a tool of the engine and its place is this folder. If one day it reads Metronomy's
   `.metronomy` files, preferences or lists, it would move to `apps/cli/`.
