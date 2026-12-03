# tickwave-cli(1)

## NAME

**tickwave-cli**: a metronome for the terminal

## SYNOPSIS

```
tickwave-cli [--PROPERTY VALUE]... [--loadPreset FILE]
tickwave-cli --listSounds
tickwave-cli --help
```

## DESCRIPTION

`tickwave-cli` is a metronome that plays as soon as it starts, and then reads commands at a
prompt, or from the keyboard keys, while it plays. tickwave makes the sound and
[miniaudio](../../third_party/miniaudio/README.md) sends it to the speaker. It works on macOS and Linux;
Windows is not supported.

It has the practice tools of the Metronomy apps: tempo and tempo percentage, any rhythm, polyrhythms,
a count-in, a timer, muting bars and beats, a speed trainer, tap tempo and the sound of each kind of
click. What a screen would show (flash, vibration) and what a terminal does not have (MIDI,
notifications) is left out: see [PROPERTIES-CLI.md](PROPERTIES-CLI.md).

## LAUNCH AND PROMPT

Everything that can be set at launch can be typed at the prompt, and the other way round. **It is the
same line**: the name of a property and, after a space, its value. At launch the name has two
dashes; at the prompt it has none.

```
$ tickwave-cli --tempo 120 --mute.randomBars.percent 30      at launch

>tempo 120                                                   at the prompt
>mute.randomBars.percent 30
```

A name with a dot goes inside a group: `mute.randomBars.percent` is the `percent` of `randomBars`,
inside `mute`. This manual writes the dashes between brackets, `[--]`, to say they belong to the
launch form only:

| Written as | Where it works |
|---|---|
| `[--]tempo` *BPM* | At launch with the dashes, at the prompt without them |
| `--buffer` *MS* | Only at launch |
| `play` | Only at the prompt |

A **key** types one of these lines for you and presses Enter (see [KEYS](#keys)).

### Values

| Kind | Written as | Example |
|---|---|---|
| Number | digits; `tempo` also takes decimals | `countIn.n 2`, `tempo 123.3` |
| Word | one of the words of the property: `Bars`, `Beats`, `Time`, `Seconds`, `Up`, `Down`, `UpThenDown` | `timer.unit Time` |
| Switch | `true` or `false` | `mute.enabled true` |
| Pattern | the notation of [`pattern`](#--pattern-pattern), in quotes | `pattern "[a, [b,c], b, b]"` |
| Group | JSON; **only the fields written change** | `mute {"randomBars": {"enabled": true}}` |
| File | the path of a file, or JSON | `loadPreset gigue.tickwave`, `sound claves.json` |

A word or a switch is accepted in any case (`bars`, `UPTHENDOWN`, `TRUE`) and read back as it is
written above. The **names** of the properties are not: `tempo`, not `Tempo`. In a `.tickwave` file a
word has to be exact.

### What changes between the two

- **JSON.** At launch it goes in single quotes, so the shell keeps its double quotes:
  `--mute '{"enabled": true}'`. At the prompt it is written as it is: `mute {"enabled": true}`.
- **Errors.** At launch a wrong setting stops the launch: it prints `error: …` and exits with status
  2. At the prompt it only refuses that line, and nothing changes.
- **Order.** At launch the options are applied in the order written, and `--loadPreset`, which can
  appear only once, is applied first, so the other options adjust the preset whether they come before
  or after it.
- **Words.** `play`, `stop` and the other [COMMANDS](#commands) take no value, and do not exist at
  launch: it plays by itself. `--help`, `--listSounds` and `--loadPreset` are the only ones.
- **Reading.** A name on its own prints its value. That is only at the prompt.

### Reading a value

```
>tempo
tempo: 120
>mute.randomBars.percent
mute.randomBars.percent: 20
>mute
mute: {"enabled":false,"regularBars":{"enabled":false,"playBars":3,"muteBars":1},"randomBars":{…}}
```

A group prints on one line, with nothing left out, and what it prints can be pasted back as a value.
What is printed is what was asked for, which may not be what sounds this instant: see *Applies at*
in each option.

### Nothing is switched on by itself

A command sets exactly what it says. Some things have two switches that must both be on, and the
CLI **warns** when one is on and cannot act, without deciding for you:

```
>mute.randomBars.enabled true
ok · but mute.enabled is off: nothing is muted until you switch it on
>mute.enabled true
ok · changes on the next bar
```

Setting the values of something that is off gives no warning: off keeps its values, so that
switching it on brings them back.

### Errors

The CLI refuses what tickwave refuses, says the range, and changes nothing:

```
>timer.bars 0
error: timer.bars goes from 1 to 9999
>mute.randomBars.percent 22
error: mute.randomBars.percent goes from 5 to 95, in steps of 5
```

### Changing several things

Inside one group a change is atomic: `mute {…}` goes to tickwave in one call. Between groups it is
not: `tempo 90` and then `pattern "[a,b,b]"` while playing can give one click with the new tempo and
the old rhythm, as each enters on its own click. To change everything together, use `loadPreset`.

## OPTIONS

### Tempo

#### `[--]tempo` *BPM*

The tempo, from 1 to 900, with decimals (`123.3`). Default 120.

*Applies at:* the next click, while playing.

Keys: **Alt + →** and **Alt + ←** add and take away 1; **Alt + ↑** and **Alt + ↓**, 5. A step that
would pass the end goes to the end. During a speed-trainer run, `tempo` reads the tempo it has
reached.

#### `[--]tempoPercent` *PERCENT*

Scales the tempo, from 10 to 200. Default 100, which plays the tempo as set. It lets you practise
slower without losing the original tempo, and it is not part of a preset.

*Applies at:* the next click.

Keys: **Ctrl + V** takes away 10; **Ctrl + B** adds 10.

#### `tempoAfterPercent`

The tempo that really sounds: `tempo` times `tempoPercent`. **Only at the prompt, and only read**:
it cannot be set.

### Rhythm

#### `[--]pattern` *"PATTERN"*

The rhythm of one bar. A list in square brackets of **1 to 16 beats**; each beat is a group of
letters that sound together, or a sublist that divides the beat into equal parts. Default
`[a, b, b, b]`. Quote it.

| Letter | Sound |
|---|---|
| `a` | Accent. There is no automatic accent |
| `b` | Beat |
| `c` | Subdivision |
| `s` | Silence: it takes up its time and nothing sounds. Written alone |

```
[a, b, b, b]                  4 beats
[abc, abc, ab, ab, ac]        5 beats with several sounds at once
[a, [b,c,c], b, [b,s,c]]      4 beats; the 2nd and the 4th are split in 3
```

A group has 1 to 3 of `a`, `b` and `c`, with no repeats; a sublist has 1 to 16 clicks and cannot
contain another sublist. Capitals are allowed (`A` is `a`), spaces between elements are ignored, and
so is a trailing comma. Read back, a pattern is written in one form.

```
--pattern "[a, [b,c], b, b]"        at launch
>pattern "[a, [b,c], b, b]"         at the prompt
```

*Applies at:* the next click.

#### `[--]beatsPerBar` *N*, `[--]clicksPerBeat` *N*

Shortcuts for the usual bar, 1 to 16 each. Each one writes the `pattern` and keeps the other
number: `beatsPerBar 3` with 2 clicks per beat writes `[[a,c], [b,c], [b,c]]`. A `pattern` given
afterwards replaces what they wrote. Read, they print the number in the current pattern;
`clicksPerBeat` prints `mixed` if the beats differ.

#### `[--]polyrhythm` *A:B* or *A:B:C*

Two or three voices: A beats per bar, and B and C clicks per bar. It writes the `pattern`, with A on
the accent, B on the beat and C on the subdivision. `polyrhythm 3:2`, `polyrhythm 4:3:5`. One that
would need more than 16 clicks per beat is refused. It has no value to read: `pattern` shows what it
wrote.

### Count-in

Clicks before bar 1, to start playing on time. Not silenced by `mute`, and not counted in the time
played or by the timer.

| Option | Range | Default |
|---|---|---|
| `[--]countIn.enabled` | `true`, `false` | `false` |
| `[--]countIn.unit` | `Bars`, `Beats` | `Bars` |
| `[--]countIn.n` | 1 to 99 | 1 |

*Applies at:* the next `play`. While it plays, the status line counts down: `Count-in 2.3` in bars
(two bars to go, third beat), `Count-in 3` in beats.

### Timer

Ends the run by itself.

| Option | Range | Default |
|---|---|---|
| `[--]timer.enabled` | `true`, `false` | `false` |
| `[--]timer.unit` | `Bars`, `Time` | `Bars` |
| `[--]timer.bars` | 1 to 9999 | 16 |
| `[--]timer.seconds` | 0 to 5999 (99:59) | 0 |

`timer.bars` is used with the unit `Bars`, and `timer.seconds` with `Time`. The timer is armed only
if `timer.enabled` is on and, with `Time`, `timer.seconds` is above 0: a timer of 0 seconds does not
end at once, it is not armed, and the CLI warns.

When the timer ends the run, the CLI says `Timer ended · played 1:23` and exits.

*Applies at:* the next `play`.

### Mute

Silences bars or beats, to practise keeping the time on your own. `mute` is a group, so it takes
JSON as well as each field on its own.

| Option | Range | Default |
|---|---|---|
| `[--]mute.enabled` | `true`, `false` | `false` |
| `[--]mute.regularBars.enabled` | `true`, `false` | `false` |
| `[--]mute.regularBars.playBars` | 1 to 99 | 3 |
| `[--]mute.regularBars.muteBars` | 1 to 99 | 1 |
| `[--]mute.randomBars.enabled` | `true`, `false` | `false` |
| `[--]mute.randomBars.percent` | 5 to 95, in steps of 5 | 20 |
| `[--]mute.randomBars.increaseOverSeconds` | 0, 30, 60, 120 or 300 | 0 |
| `[--]mute.randomBeats.enabled` | `true`, `false` | `false` |
| `[--]mute.randomBeats.percent` | 5 to 95, in steps of 5 | 20 |
| `[--]mute.randomBeats.increaseOverSeconds` | 0, 30, 60, 120 or 300 | 0 |
| `[--]mute.seed` | a whole number from 0, or `none` | `none` |

- **`regularBars`** plays `playBars` bars and silences `muteBars`, over and over.
- **`randomBars`** and **`randomBeats`** silence each bar, or each beat, with a chance of `percent`.
  With `increaseOverSeconds` above 0 the chance rises from 0 to `percent` over that many seconds of
  playing.
- **The three modes combine**: a click is silent if any of them silences it. A silenced beat also
  silences its subdivisions.
- **Two switches.** A mode silences only if `mute.enabled` **and** its own `enabled` are on. If only
  the mode is on, the CLI warns.
- **`mute.seed`.** With the same seed the same bars and beats are always muted, so an exercise can be
  repeated. `none` draws a new seed at each `play`. Read, it prints the seed in use, or `none` before
  the first `play`; it is not part of the `mute` group when printed, and a `.tickwave` file does not
  write it.
- Only the sound is silenced: the position, the timer and the speed trainer go on.

```
$ tickwave-cli --mute '{"enabled": true, "randomBars": {"enabled": true, "percent": 20}}'

>mute {"enabled": true, "randomBars": {"enabled": true, "percent": 20}}
>mute.randomBars.percent 30
```

*Applies at:* the next bar (`regularBars`, `randomBars`) or the next beat (`randomBeats`); switching
`mute.enabled` off, at the next click.

### Speed trainer

Makes the tempo step up or down by itself during a run. It is run by the CLI, as the apps do.

| Option | Range | Default |
|---|---|---|
| `[--]speedTrainer.enabled` | `true`, `false` | `false` |
| `[--]speedTrainer.stepBpm` | 1 to 900 | 5 |
| `[--]speedTrainer.trigger.unit` | `Bars`, `Seconds` | `Bars` |
| `[--]speedTrainer.trigger.bars` | 1 to 99 | 4 |
| `[--]speedTrainer.trigger.seconds` | 1 to 600 | 30 |
| `[--]speedTrainer.maximumTempoOn` | `true`, `false` | `false` |
| `[--]speedTrainer.maximumBpm` | 1 to 900 | 135 |
| `[--]speedTrainer.shape` | `Up`, `Down`, `UpThenDown` | `Up` |

- It starts at the current tempo and takes a step of `stepBpm` every `trigger.bars` bars or every
  `trigger.seconds` seconds, according to `trigger.unit`. Each unit keeps its own number. A step
  always falls on a beat, so if the seconds are shorter than a beat it steps on every beat.
- **The ceiling** is `maximumBpm` if `maximumTempoOn` is on, and 900 BPM if not.
- **`Up`** stops at the ceiling. **`Down`** goes down and stops at 1 BPM. **`UpThenDown`** goes up to
  the ceiling and comes back down to the tempo the run started at, and stops there.
- **During a run**, `tempo` reads the tempo it has reached. A tempo or a rhythm changed by hand is
  taken as the new base. Switched off in the middle of a run, the tempo stays where it got to. `stop`
  and the next `play` go back to the tempo that was set.

```
tickwave-cli --tempo 80 --speedTrainer '{"enabled": true, "stepBpm": 5, "trigger": {"bars": 4}, "maximumTempoOn": true, "maximumBpm": 120}'
```

### Sound

#### `[--]sound` *JSON-or-FILE*

The sound of each kind of click, in a file or written in the command. If the value starts with `{`
it is JSON; if not, it is the path of a file. It takes the whole JSON, not only the fields written:
a kind of click left out sounds as Knock does, and `sound {}` is Knock. Without `--sound`, Knock
sounds: the accent on G4, the beat as recorded (C4) and the subdivision on G3.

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

| Field | What it is | Default | Range |
|---|---|---|---|
| `sound` | A built-in sound, by its id (`--listSounds`), or the path of an Ogg Vorbis | `metronome.knock` | An id that starts with `metronome.` or `drums.`, or an `.ogg` |
| `hz` | The pitch. At 261.626 Hz (C4) it sounds as recorded; at another, it goes up or down without changing the length | 261.626 | 32.7032 (C1) – 2093 (C7) |
| `lengthMs` | Where it is cut, with a 2 ms fade. `0` leaves it whole | `0` | `0`, or 5 – 2000 |
| `gain` | How loud the sound is made, as a multiple of itself. The mixer (`mixerFader.*`) moves it while playing; this one is part of the sound | `1` | 0 – 2 |

The kinds of click are `accent`, `beat` and `subdivision`. A path to an `.ogg` is relative to the
JSON's file, so `claves.json` and `claves.ogg` can be moved together; with the JSON written in the
command, it is relative to the current folder. The ids are Metronomy's: the group and the name, in
lower case, with `_`; `drums/013_Hi-Hat_Closed.ogg` is `drums.hi_hat_closed`
([sounds/README.md](../../sounds/README.md)). The sound is not part of a preset, and a `.tickwave` file
does not change it.

Everything is checked before the output is opened, and an error says where it is:

```
--sound: accent.hz: 3000 is out of range: from 32.7032 (C1) to 2093 (C7)
--sound: accent.duration: does not exist. Each kind of click accepts sound, hz, lengthMs and gain
```

Read, `sound` prints what it was given, or `{}`. *Applies at:* the next `play`.

#### `[--]listSounds`

Prints the ids of the 50 built-in sounds and, at launch, exits.

### Volume and output

| Option | Range | Default |
|---|---|---|
| `[--]masterVolume` | 0 to 150 | 100 |
| `[--]mixerFader.accent` | 0 to 150 | 100 |
| `[--]mixerFader.beat` | 0 to 150 | 100 |
| `[--]mixerFader.subdivision` | 0 to 150 | 100 |
| `[--]pan` | -100 to 100, or `left`, `centre`, `right` | 0 |
| `[--]startOnTapTempo` | `true`, `false` | `true` |
| `--buffer` | 1 to 500 | the output's own |

- **`masterVolume`** is the volume of everything, in percent; 0 is silence. It enters with a 5 ms
  ramp, with no click. Keys: **Ctrl + F** takes away 5, **Ctrl + G** adds 5.
- **`mixerFader.*`** is the volume of each kind of click, in percent. `mixerFader` takes JSON too.
- **`pan`**: -100 is all left, 0 the centre, 100 all right. `center` is accepted as well.
- **`startOnTapTempo`**: while stopped, the second tap of `tapTempo` starts the metronome.
- **`--buffer`** is the size of the output's buffer, in milliseconds. **Only at launch**: the output
  is opened once. Ask for a bigger one if you hear dropouts: `--buffer 20`. At the prompt `buffer`
  prints it (`default` if none was asked for), and setting it says `buffer can only be set at
  launch`.

None of these is part of a preset.

### Presets

#### `[--]loadPreset` *FILE*

Loads **one whole preset** from a `.tickwave` file (see [FILES](#files)).

- It **replaces** everything a preset holds (`tempo`, `pattern`, `countIn`, `timer`, `mute` and
  `speedTrainer`): what the file leaves out goes back to its default. It does not touch the sound, the
  volume, the mixer, the pan or the tempo percentage.
- **At launch** it can appear once, and the other options adjust the preset on top of it, whether they
  come before or after.
- **At the prompt** it works only with the metronome stopped: while playing it says `error: stop
  first`.
- The file is read strictly: the first mistake stops it, names the file and the field, and nothing
  changes.
- A `speedTrainer` that is switched on in the file is run.

There is no list of presets and no changing preset while playing: that is the apps' live mode.

### Information

#### `--help`, `-h`

Prints the usage and exits. At the prompt, [`help`](#commands) does the same for the prompt.

## COMMANDS

Words with no value. They work **only at the prompt**, except `listSounds` and `loadPreset`, which
work in both forms (see their entries above).

| Command | What it does |
|---|---|
| `play` | Starts from the beginning, with the count-in if it is on. While playing, starts again from the beginning |
| `pause` | Holds the position; the clicks that were sounding finish. `error: it is stopped` if stopped |
| `resume` | Goes on from where `pause` left it |
| `stop` | Ends the run and says how long it played: `ok · played 0:42`. Does nothing if it is stopped |
| `quit` | Ends the program, like Ctrl + C |
| `tapTempo` | A tap: the tempo is that of the last taps. The first one says `tap: tap again to set the tempo`. While stopped, the second starts the metronome (`startOnTapTempo`) |
| `silence` | Volume to 0 and back to what it was; the position keeps going. A volume asked for with `masterVolume` is not a silence to undo |
| `show` | What affects the sound: `tempo` and `pattern`, and `countIn`, `timer`, `mute` and `speedTrainer` only if they are on (inside `mute`, only the modes that are on). What is not part of a preset (`tempoPercent`, `masterVolume`, `mixerFader`, `pan`, `sound`) is shown if it is not at its default. The last line, `off:`, says what was left out |
| `showAll` | Every property, the switched-off ones with the values they keep |
| `listSounds` | The ids of the built-in sounds |
| `help` | Lists every command and property. `help mute` lists the properties of a group with their range and default; `help tempoPercent` does the same for one |
| `loadPreset` *FILE* | See [Presets](#presets) |
| `preview` | Plays the sound in use once. Only while stopped |
| `preview` *accent*, *beat* or *subdivision* | Plays one kind of click |
| `preview` *JSON-or-FILE* | Plays a set that is not kept, written as for [`sound`](#--sound-json-or-file). A built-in id on its own is not a set: `preview drums.808_clap` is an error |

`tapTempo` takes the last 5 taps, starts over after 2 seconds without one, and sets aside a tap that
is 25 % out of time.

When the timer ends the run, the CLI says `Timer ended · played 1:23` and ends too; `stop` only
stops.

### The status line

Under the prompt, rewritten as the metronome plays:

```
Playing · Bar 3/16 · Beat 2 · 120 BPM (80%) · 0:42 of 5:00 · muted
```

`Bar 3/16` shows when the timer counts bars, and `of 5:00` when it counts time; `(80%)` is the tempo
percentage; `muted` says the click that is playing is silenced, and `silent` that the volume is 0. It
says `Stopped` and `Paused` too.

## KEYS

A key does what a command does, and **shows it**: it types the command at the prompt and presses
Enter, as if you had written it. The command carries the new value (`tempo 121`, not "plus 1"), so
there is one way to do each thing. The arrows use **Alt** (Option on a Mac) and the letters use
**Ctrl**.

```
Alt + →
>tempo 121
>
```

| Keys | Types | When |
|---|---|---|
| Alt + → | `tempo` and the current plus 1 | not when it is at 900 BPM |
| Alt + ← | `tempo` and the current minus 1 | not when it is at 1 BPM |
| Alt + ↑ | `tempo` and the current plus 5 | not when it is at 900 BPM |
| Alt + ↓ | `tempo` and the current minus 5 | not when it is at 1 BPM |
| Ctrl + O | `play`, or `stop` if it is playing | always |
| Ctrl + P | `pause`, or `resume` if it is paused | not when it is stopped |
| Ctrl + T | `tapTempo` | always |
| Ctrl + S | `silence` | always |
| Ctrl + F | `masterVolume` and the current minus 5 | not when it is at 0 % |
| Ctrl + G | `masterVolume` and the current plus 5 | not when it is at 150 % |
| Ctrl + V | `tempoPercent` and the current minus 10 | not when it is at 10 % |
| Ctrl + B | `tempoPercent` and the current plus 10 | not when it is at 200 % |

- A step that would pass the end goes to the end (898 plus 5 types `tempo 900`). When it is already
  at the end, nothing is typed.
- **A line half typed is kept**: the CLI shows the key's command and its result, and writes the half
  line again after the new prompt, with the cursor where it was.
- A command from a key leaves out its `ok`, so that holding a key does not fill the screen. An
  error or a warning still shows. It is not added to the history.

### Editing a line

The plain arrows walk through the line (← →) and through the history (↑ ↓). Ctrl + A goes to the
start of the line, Ctrl + E to the end, Ctrl + K deletes to the end, Ctrl + U to the start, and Ctrl
+ W the word before the cursor. Ctrl + D on an empty line ends the program, like `quit`; Ctrl + C
does too.

### If a key does nothing

The prompt and every command work without the keys. A terminal may keep some keys for itself, and
on some Linux desktops an Alt + arrow is a shortcut of the desktop. The CLI puts the terminal in a
mode where Ctrl + O, S, V and Q arrive (a terminal's usual mode keeps them to stop the output) and
puts it back as it was when it ends.

## SCRIPTING

When the input is not a terminal (a pipe, a file, nothing), there is no prompt and no status line:
the CLI reads one command per line and prints plain lines. When the input ends it **carries on
playing**, until Ctrl + C or the timer; `quit` ends it.

```sh
printf 'tempo 100\nshow\nquit\n' | tickwave-cli
```

## EXIT STATUS

| Status | When |
|---|---|
| 0 | It ended normally: `quit`, Ctrl + C, Ctrl + D, the timer, `--help` or `--listSounds` |
| 1 | The audio output could not be opened or started |
| 2 | A wrong option or value at launch |

When it ends after playing, it prints `Played 1:23`.

## FILES

**A `.tickwave` file** is one preset, in JSON, read by `loadPreset`. The least one is `tempo` and
`pattern`; everything else is off, with its default values. Note that the file writes the tempo in
**micro-BPM** (96000000 is 96 BPM), while the CLI takes BPM.

```json
{
  "format": "tickwave.preset",
  "formatVersion": 1,
  "tempo": 96000000,
  "pattern": "[[a,s,c], [b,s,c], [b,s,c], [b,s,c]]"
}
```

The fields, the ranges and the complete example are in [TICKWAVE-FILE.md](../../docs/TICKWAVE-FILE.md).

**A sound file** is the JSON of [`sound`](#--sound-json-or-file), with an `.ogg` next to it if it
uses one of its own.

## EXAMPLES

Practise a bar of 7 with a random bar muted now and then, ending after 5 minutes:

```sh
tickwave-cli --tempo 90 --pattern "[a, b, b, [b,c], b, b, b]" \
  --mute '{"enabled": true, "randomBars": {"enabled": true, "percent": 20}}' \
  --timer.enabled true --timer.unit Time --timer.seconds 300
```

The same, written at the prompt, one line at a time:

```
>tempo 90
>pattern "[a, b, b, [b,c], b, b, b]"
>mute {"enabled": true, "randomBars": {"enabled": true, "percent": 20}}
>timer.unit Time
>timer.seconds 300
>timer.enabled true
```

(The timer is switched on last: with `timer.enabled` on and `timer.seconds` still 0, the CLI would
warn that it is not armed.)

Start slow and speed up 5 BPM every 4 bars, up to 120, after a count-in of 2 bars:

```sh
tickwave-cli --tempo 80 --countIn.enabled true --countIn.n 2 \
  --speedTrainer '{"enabled": true, "maximumTempoOn": true, "maximumBpm": 120}'
```

Load a preset and make it a little slower and quieter than it is written:

```sh
tickwave-cli --loadPreset gigue.tickwave --tempoPercent 80 --masterVolume 70
```

Hear a sound before choosing it. It plays as soon as it starts, so stop it first: `preview` works only
while stopped.

```
>stop
>preview accent
>preview {"accent": {"sound": "drums.808_clap", "hz": 392}}
>sound {"accent": {"sound": "drums.808_clap", "hz": 392}}
```

## SEE ALSO

[README.md](../README.md) (building, and the sound), [COMMANDS.md](COMMANDS.md) (why the commands are
as they are), [PROPERTIES-CLI.md](PROPERTIES-CLI.md) (which tickwave properties the CLI uses),
[TICKWAVE-FILE.md](../../docs/TICKWAVE-FILE.md), [PROPERTIES.md](../../docs/PROPERTIES.md).
