# The `.tickwave` file

The file `tickwave-cli` reads to play **one preset**: what tickwave plays, and the speed trainer that
the CLI runs ([PROPERTIES-CLI.md](../cli/docs/PROPERTIES-CLI.md), `loadPreset`). It is a format of the tool,
not of the library: tickwave has no text form of a preset
([ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md)), and the reader is the
CLI's, which already links nlohmann/json for `--sound`.

**Names follow tickwave.** A field is written with the name, unit and values that
[PROPERTIES.md](PROPERTIES.md) and `tickwave::Preset` give it: `tempo` in micro-BPM,
`pattern` in its notation, `countIn`, `timer` and `mute` with the fields of their structs.
`speedTrainer` is the one field tickwave does not run: it is not in `tickwave::Preset`. The program
that plays the file keeps it and schedules each step with `setTempoAt` (PROPERTIES §9). Any other
program that writes presets with these names can be loaded by the CLI after taking out its own
fields.

One preset, no list: tickwave plays one preset at a time, and a list of presets is the app's.

---

## 1. Envelope

UTF-8 JSON, extension `.tickwave`. Not compressed: the file is a few lines.

```json
{
  "format": "tickwave.preset",
  "formatVersion": 1
}
```

followed, in the same object, by the preset's fields (§3). `format` and `formatVersion` are
required.

---

## 2. Examples

A complete one:

```json
{
  "format": "tickwave.preset",
  "formatVersion": 1,
  "tempo": 72000000,
  "pattern": "[[a,c,c], [b,c,c]]",
  "countIn": { "enabled": true, "unit": "Bars", "n": 1 },
  "timer": { "enabled": true, "unit": "Bars", "bars": 16, "seconds": 0 },
  "mute": {
    "enabled": true,
    "regularBars": { "enabled": true, "playBars": 3, "muteBars": 1 },
    "randomBars": { "enabled": false, "percent": 20, "increaseOverSeconds": 0 },
    "randomBeats": { "enabled": false, "percent": 20, "increaseOverSeconds": 0 }
  },
  "speedTrainer": {
    "enabled": true, "maximumTempoOn": true, "maximumBpm": 90, "stepBpm": 5,
    "trigger": { "unit": "Bars", "bars": 4, "seconds": 30 }, "shape": "Up"
  }
}
```

The least one: `tempo` and `pattern`. Everything else is off, with its default values.

```json
{
  "format": "tickwave.preset",
  "formatVersion": 1,
  "tempo": 96000000,
  "pattern": "[[a,s,c], [b,s,c], [b,s,c], [b,s,c]]"
}
```

---

## 3. Fields

| Field | Type | Required | Where it comes from |
|---|---|---|---|
| `tempo` | integer, micro-BPM | yes | `Preset.tempo`, PROPERTIES §3 `tempo` |
| `pattern` | string, the notation | yes | `Preset.pattern`, PROPERTIES §4.1: what `Pattern::parse` reads |
| `countIn` | `{ enabled, unit: Bars · Beats, n }` | no | `Preset.countIn` (`CountIn`), PROPERTIES §7 `countIn` |
| `timer` | `{ enabled, unit: Bars · Time, bars, seconds }` | no | `Preset.timer` (`Timer`), PROPERTIES §8 `timer` |
| `mute` | `{ enabled, regularBars, randomBars, randomBeats }` | no | `Preset.mute` (`MuteSpec`), PROPERTIES §9.3 |
| `mute.regularBars` | `{ enabled, playBars, muteBars }` | no | `RegularMute`, PROPERTIES §9.3 `regularBars` |
| `mute.randomBars`, `mute.randomBeats` | `{ enabled, percent, increaseOverSeconds }` | no | `RandomMute`, PROPERTIES §9.3 `randomBars`, `randomBeats` |
| `speedTrainer` | `{ enabled, maximumTempoOn, maximumBpm, stepBpm, trigger, shape }` | no | PROPERTIES §9.2: the program that plays the file runs it |
| `speedTrainer.trigger` | `{ unit: Bars · Seconds, bars, seconds }` | no | PROPERTIES §9.2 `trigger` |
| `speedTrainer.shape` | `Up` · `Down` · `UpThenDown` | no | PROPERTIES §9.2 `shape` |

`MuteSpec.seed` is not written: tickwave draws one at each `play()`; the CLI has `--mute.seed` to
repeat an exercise. The tempo percentage, the sound, the volume and the mixer are not part of a
preset, so they are not in the file.

A field left out is off, with the default values of PROPERTIES (§7 `countIn`, §8 `timer`, §9.3
`mute`, §9.2 `speedTrainer`). A field inside an object left out takes its default the same way.
`null` is not a value: a field is there or it is not.

---

## 4. Validation

**Strict.** The reader stops at the first mistake and says where it is. It does not clamp, guess or
skip, and it plays nothing: a file that is not read whole would play a preset that is not the one
written.

| What | Rule | Message names |
|---|---|---|
| `format` | `tickwave.preset` | the value found |
| `formatVersion` | an integer; a version the reader does not know is refused | the versions it knows |
| A field the format does not have | refused, such as a misspelt `tempoo` | the field, and the path to it |
| `tempo` | 1 000 000 – 900 000 000 (1 – 900 BPM) | the range |
| `pattern` | the notation of PROPERTIES §4.1: 1 – 16 beats, 1 – 16 clicks a beat, each click 1 – 3 of `a`, `b`, `c` without repeats, or `s` alone; read whole with the rules of `Pattern::parse` | what `Pattern::parse` says |
| `countIn.n` | 1 – 99 | the range |
| `countIn.unit` | `Bars` · `Beats` | the values |
| `timer.bars` | 1 – 9999 | the range |
| `timer.seconds` | 0 – 5999 (99:59); 0 means no time set | the range |
| `timer.unit` | `Bars` · `Time` | the values |
| `mute.regularBars.playBars`, `.muteBars` | 1 – 99 | the range |
| `mute.randomBars.percent`, `randomBeats.percent` | 5 – 95, a multiple of 5 | the range |
| `mute.randomBars.increaseOverSeconds`, `randomBeats.increaseOverSeconds` | 0 (Off), 30, 60, 120 or 300 | the values |
| `speedTrainer.stepBpm`, `.maximumBpm` | 1 – 900 | the range |
| `speedTrainer.trigger.bars` | 1 – 99 | the range |
| `speedTrainer.trigger.seconds` | 1 – 600 (10 min) | the range |
| `speedTrainer.trigger.unit` | `Bars` · `Seconds` | the values |
| `speedTrainer.shape` | `Up` · `Down` · `UpThenDown` | the values |
| Size | 64 KB at most, checked before parsing | the cap |

The ranges are those of PROPERTIES §1 and of each section the table names. The reaction is the
tool's: it plays one file the person wrote, so it tells them what is wrong and does not fix it.

A reader that cannot run something the file asks for says so and does not start: playing without it
would change the exercise without a word. `tickwave-cli` runs the speed trainer (PROPERTIES §9.2), so
it plays a file with `speedTrainer.enabled` true whole; one that did not would have to refuse it.

---

## 5. Versioning

- `formatVersion` is an integer, bumped when a field changes or goes. Adding an optional field
  bumps it too: a strict reader refuses a field it does not know, so an older reader must be able
  to tell that the file is newer.
- A reader refuses a version higher than it knows, and says which versions it reads.
- Every version keeps a fixture in `tests/data/`.

---

## 6. How the CLI uses it

`loadPreset file.tickwave`, or `--loadPreset` at start, with the metronome stopped: it builds a
`Preset` and calls `startPreset(preset, At::Now)`. It can be given once; the other options adjust
the preset on top, whether they come before or after it. A command that arrives while the metronome
plays is refused. The commands are in [MANUAL.md](../cli/docs/MANUAL.md).
