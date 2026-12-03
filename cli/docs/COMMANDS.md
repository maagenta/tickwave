# `tickwave-cli` commands

How the CLI is driven, at a prompt and at launch, and **why it is that way**. What each command does,
with its ranges and defaults, is in [MANUAL.md](MANUAL.md); this file keeps the decisions behind it. It
is what the CLI does: `Properties.cpp` holds the properties with their ranges and defaults,
`Session.cpp` what each command does and `Console.cpp` the prompt and the keys. The first version's
`--bpm` and `--list-sounds` became `--tempo` and `--listSounds`, and there are no longer two names for
anything. Which properties the CLI uses, and why, is in [PROPERTIES-CLI.md](PROPERTIES-CLI.md).

The names are tickwave's: the same ones as in [PROPERTIES.md](../../docs/PROPERTIES.md) and in the
`.tickwave` file ([TICKWAVE-FILE.md](../../docs/TICKWAVE-FILE.md)). There is nothing to learn twice.

---

## 1. One rule

A line is a **path** and, after a space, a **value**. A path is the name of a property, with a dot
to go inside an object.

```
tempo 120
mute.randomBars.percent 30
```

At launch the same, with two dashes: `tickwave-cli --tempo 120 --mute.randomBars.percent 30`. A
setting that is wrong stops the launch and says what is wrong; at the prompt, it only refuses that
line.

## 2. Values

The kinds of value, and how each is written, are in [MANUAL.md](MANUAL.md#values). A value is written
as the `.tickwave` file writes it (the same words, the same JSON), with two exceptions:

- **`tempo`.** The file writes micro-BPM (`72000000`); the CLI takes BPM, with decimals, as the
  app's screen does.
- **`sound`.** It takes the whole JSON, not only the fields written: a kind of click left out is
  Knock's, as without `--sound` (README.md, *The sound*), and `sound {}` is Knock. A path in the
  JSON is relative to the JSON's file, or to the current folder if it is written in the command.

A word is written in any case at the prompt (`bars`, `UPTHENDOWN`) and is read back as the file
writes it; in a `.tickwave` it has to be exact.

## 3. Reading

A path on its own prints its current value: the whole node, nothing left out, an object on one line.

What is printed is what was asked for, which may not be what sounds this instant: a new tempo or
rhythm enters on the next click, `mute` on the next bar or beat, and the count-in and the timer on
the next `play`. It is the same as the engine's own "values as last requested".

An object printed this way can be pasted back as a value. `mute.seed` prints the seed in use, or
`none` before the first `play` (`getMuteSeed()`); it is not part of the object, as it is not in the
file.

The engine has getters for the tempo, the tempo percentage, the rhythm, the sound, the volume, the
mixer and the seed, and none for `countIn`, `timer` and `mute`. The CLI keeps its own copy of
those, which it needs anyway to merge a partial object.

## 4. `show` and `showAll`

`show` prints what affects the sound, and `showAll` prints everything. What each one leaves out is
in [MANUAL.md](MANUAL.md#commands).

What `show` prints is a minimal `.tickwave` in content, and what `showAll` prints is a complete one:
a field left out is off, with its default values (TICKWAVE-FILE §3). They print `path: value` lines,
with the tempo in BPM, not the file itself.

## 5. Nothing is switched on by itself

A command sets exactly what it says, and nothing more. Some things have two switches that must both
be on: in the engine a mute mode silences only if `mute.enabled` **and** its own `enabled` are on
(`Metronome.cpp`). So:

```
>mute.randomBars.enabled true
ok · but mute.enabled is off: nothing is muted until you switch it on
>mute.enabled true
ok · changes on the next bar
```

The CLI **warns**, and does not decide for the user, when a switch is on but cannot act:

| Set | Why it does nothing |
|---|---|
| `mute.regularBars.enabled`, `mute.randomBars.enabled` or `mute.randomBeats.enabled` on, with `mute.enabled` off | the general switch is off |
| `timer.enabled` on, with `timer.unit Time` and `timer.seconds` 0 | the timer is armed only with `Time` above 0 seconds (PROPERTIES §8); a timer of 0 does not end at once, it is not armed |

Setting the values of something that is off gives no warning: off keeps its values, so that
switching it on brings them back.

## 6. Errors

The CLI refuses what tickwave refuses, says the range, and changes nothing. The ranges are those of
PROPERTIES §1 and TICKWAVE-FILE §4. A path that does not exist is an error that says so.

## 7. Changing several things

- **Inside one group, a command is atomic.** `setTimer` and `setMute` take the whole object in one
  call, so changing one field of `mute` reads the CLI's copy, changes it, and gives the engine the
  whole `MuteSpec`. `countIn` is two calls (`setCountIn(unit, n)` and `setCountIn(enabled)`).
- **Between groups it is not.** `tempo 90` and then `pattern "[a,b,b]"` while playing can give one
  click with the new tempo and the old rhythm, as each enters on its own click.
- **To change everything together**, `loadPreset`.

## 8. `loadPreset`

`loadPreset gigue.tickwave`, or `--loadPreset gigue.tickwave` at launch, loads **one whole preset**,
and it **replaces** everything: what the file leaves out goes back to its default. It is
`startPreset(preset, At::Now)`, so it works only with the metronome stopped; while playing it is
refused: `error: stop first`. A `speedTrainer` that is on is run, as if it had been switched on at
the prompt. The format is TICKWAVE-FILE.md, and it is read strictly: the first mistake stops it,
names the file and the field, and nothing changes. How it combines with the other options at launch
is in [MANUAL.md](MANUAL.md#presets).

There is no list of presets and no changing preset while playing: that is the apps' live mode
(ADR-0020).

## 9. Defaults

What each property is when nothing is said, and what a file that leaves it out gets, is in
`Properties.cpp`: one table, which the commands, `show`, `help` and the file's reader all use. For
the user it is in [MANUAL.md](MANUAL.md#options). Off keeps its values.

## 10. The paths

The paths and the words are listed, with their ranges and defaults, in [MANUAL.md](MANUAL.md)
(OPTIONS and COMMANDS), and `help` lists them in the CLI. What was decided:

- **The paths of a preset are the file's**: `tempo`, `pattern`, `countIn`, `timer`, `mute` and
  `speedTrainer`, with the same fields. `mute.seed` is the exception: it is the CLI's and the
  engine's, and the file does not write it.
- **The sound and the output are not part of a preset**, and keep the names tickwave gives them:
  `tempoPercent`, `tempoAfterPercent` (only read), `masterVolume`, `mixerFader.*`, `pan` and `sound`.
  `buffer` can only be set at launch, as the output is opened once. `startOnTapTempo` is the app's
  TP-7, on by default.
- **The speed trainer is the CLI's** (PROPERTIES-CLI, 9.2): during a run `tempo` reads the tempo it
  has reached, and `stop` goes back to the one that was set.
- **Shortcuts for the usual write the `pattern`**: `beatsPerBar` and `clicksPerBeat`, each keeping
  the other number, and `polyrhythm 3:2` or `polyrhythm 4:3:5` (A beats per bar, B and C clicks per
  bar; PROPERTIES-CLI, 4). A `pattern` written after them replaces what they wrote.
- **Words take no value, and no property is named like a word**, so a line is never ambiguous.

## 11. Keys

A key does what a word does, and **shows it**: it types the command at the prompt and presses Enter,
as if the user had written it. The arrows use **Alt** (Option on a Mac) and the letters use **Ctrl**:
a plain key would clash with what is being typed. Ctrl for the letters, because every terminal sends
it as it is, with nothing to set; on a Mac, Option + 0 types `º` and Option + P types `π` unless the
terminal is set to send Escape, and Ctrl + a digit has no byte of its own, so the keys are letters.
Which key does what is in the table of [MANUAL.md](MANUAL.md#keys).

- **The command carries the new value**, worked out from the current one: `tempo 121`, not "plus 1".
  A key is the same line the user could type, so there is one way to do each thing.
- **A step that would pass the end goes to the end**: 898 plus 5 types `tempo 900`. When it is
  already at the end nothing is typed; it is not an error and shows nothing.
- **A line half typed is kept.** The CLI sets it aside, shows the key's command and its result, and
  writes the half line again after the new prompt, with the cursor where it was.
- **A command from a key leaves out its `ok`**, so that holding a key does not fill the screen. An
  error or a warning still shows.
- **It is not added to the history**, which the arrows of the prompt walk through, for the same reason.

The first keys are the app's key actions (DATA-FORMAT §3.1) without `PREVIOUS_ITEM` and
`NEXT_ITEM`, which need a list of presets, and with a key for `pause`. The volume and the tempo
percentage are the CLI's own: the app has no keys for them. The program ends with Ctrl+C or `quit`.

The tempo percentage moves by 10 points (100 becomes 90, then 80), and the volume by 5.

The CLI reads these: a Ctrl + letter as the byte the terminal sends for it (Ctrl + O is 0x0F); an
Alt + an arrow as `Esc [ 1 ; 3 A…D` (xterm), as `Esc [ 1 ; 9 A…D`, or as `Esc Esc [ A…D`; and, for
macOS's Terminal, Option + ← and → as `Esc b` and `Esc f`. The plain arrows walk through the line and
the history, and Ctrl + A, E, K, U and W edit it.

**The letters that are left out** are taken: Ctrl + C ends the program and Ctrl + Z suspends it (the
terminal), Ctrl + H, I, J and M are Backspace, Tab and Enter, Ctrl + A, E, K, U and W edit the line, and
Ctrl + D ends the input. Ctrl + O, S, V and Q never reach a program in a terminal's usual mode (the
terminal keeps them to stop the output and the like), so the CLI puts the terminal in a mode where
they arrive (`IXON` and `IEXTEN` off, in `Console`) and puts it back as it was when it ends.

The keys were tried against the CLI in a pseudo-terminal, with the bytes a terminal sends; none of the
old Alt + letter does anything now. In which real terminals they are still to be tried is in
[PENDING.md](PENDING.md#the-keys-in-real-terminals).

---

## Still open

- **The keys in real terminals**: [PENDING.md](PENDING.md#the-keys-in-real-terminals).
- **`UpThenDown`**: [PENDING.md](PENDING.md#upthendown-does-it-go-up-again).
