# Pending: `tickwave-cli`

What is still to do or to decide in the CLI and its documents, with the detail. The places where each
thing comes up link here instead of repeating it.

- **One entry per thing**, with three lines: what is missing, where it comes from, and when it is
  closed.
- **When one is closed, delete it here, and delete the link** that pointed to it. What was decided is
  written where it belongs (MANUAL.md, COMMANDS.md…), not here.
- **Ideas are not commitments**: nobody has decided to do them.
- The manual ([MANUAL.md](MANUAL.md)) does not link here: it is for the user.

---

## To do

### The keys in real terminals

**What is missing.** The keys were tried against the CLI in a pseudo-terminal, with the bytes a
terminal sends. They are still to be tried in real ones: Terminal and iTerm2 on macOS, and one Linux
terminal. To check:

- that Ctrl + O, P, T, S, F, G, V and B arrive in each, and that none is taken before the CLI sees it
  (a terminal's own shortcuts);
- that the arrows with Alt arrive. They are escape sequences, which differ a little between
  terminals (`Esc [ 1 ; 3 A…D` in xterm, `Esc [ 1 ; 9 A…D`, `Esc Esc [ A…D`, and in macOS's Terminal
  Option + ← and → as `Esc b` and `Esc f`), and no setting is needed for them, because Option + an
  arrow is not a character;
- that on a Linux desktop an Alt + arrow is not a shortcut of the desktop, which on some it may be.

**Where it comes from.** [COMMANDS.md §11](COMMANDS.md#11-keys).

**Closed when.** It has been tried in the three, and what a terminal keeps is written in the manual
([If a key does nothing](MANUAL.md#if-a-key-does-nothing)).

### `UpThenDown`: does it go up again?

**What is missing.** `UpThenDown` goes up to the ceiling and comes back down to the tempo the run
started at, and stops there. If it should go up again and keep going, PROPERTIES §9.2 has to say so
first.

**Where it comes from.** [COMMANDS.md](COMMANDS.md#still-open),
[PROPERTIES-CLI.md](PROPERTIES-CLI.md) (9.2) and `SpeedTrainer.cpp`.

**Closed when.** PROPERTIES §9.2 says which it is, and the CLI, the manual (*Speed trainer*) and
PROPERTIES-CLI.md say the same.

### The man page

**What is missing.** A `tickwave-cli.1` made from MANUAL.md with pandoc (`-t man`). It needs a title
and a section, which a `.md` that is read on GitHub does not carry. Then check, with
`man ./tickwave-cli.1`, how the `[--]` and the tables look in a terminal. And decide where it is
installed: there is no `install` step (the binary is one file, copied anywhere), so for
`man tickwave-cli` to work the `.1` has to go in a `man1` folder, and someone has to put it there.
Also whether CMake builds it or it is kept in the repository.

**Where it comes from.** The question of which format a manual takes, once MANUAL.md was written.

**Closed when.** `man ./tickwave-cli.1` shows the manual, and it is decided how it is made and
installed.

### A test that the manual lists every property

**What is missing.** A test that reads MANUAL.md and checks that every property of `fields()`
(`Properties.cpp`) appears in it, and that every `[--]name` in the manual is a property or a command
that exists. Today a range changed in `Properties.cpp` is not noticed by the manual.

**Where it comes from.** The same ranges and defaults are in `Properties.cpp`, in the manual and in
the output of `help`.

**Closed when.** The test is in `tests/`, runs with `ctest`, and fails if either side is missing.

### *Using it* in the README repeats the manual

**What is missing.** The section *Using it* of README.md lists the words and the keys, as the manual
does (COMMANDS, KEYS). Decide whether it stays as the front door, short and with the risk of falling
behind, or its lists become a link to the manual.

**Where it comes from.** [README.md](../README.md#using-it).

**Closed when.** It is decided, and the README says the same as the manual or points to it.

---

## Ideas, not committed

### MIDI

**The idea.** MIDI input: list the inputs, choose one, and let the user capture ("learn") a message
and assign it to a function. The functions would be the 12 actions of the keys, which already go
through `Session::keyCommand`, so learning is assigning a message to one of them.

**Why it is not small.**

- **A library.** miniaudio does no MIDI, and `third_party/` has four libraries, all linked into the
  binary. A library that links ALSA directly would break the Linux build's "None to build"
  ([README.md](../README.md), *Building*): miniaudio opens ALSA with `dlopen` so as not to depend on it.
  This is not checked for any library in particular.
- **What counts as the same key.** A message is a type, a channel and a number; the velocity is
  ignored, and a *note on* with velocity 0 is a *note off*. A pedal sends one message when it is
  pressed and another when it is let go, and only one of them should fire.
- **Threads.** The messages arrive on the library's own thread, and the CLI calls tickwave from the
  thread that reads the keyboard, so they have to be queued.
- **Where the assignments are kept.** The CLI writes no file today (it reads `.tickwave` files and the
  sound JSON). Learning a key only helps if it is remembered, so it needs a new format and a place.
- **Testing.** A fake source of messages for the logic; a real port can only be tried by hand, for
  example with macOS's IAC Driver.
- **Fitting "one rule"** ([COMMANDS.md §1](COMMANDS.md#1-one-rule)). How `midi.input` is written, how
  a learning left half way is cancelled, and what happens if a message was already assigned.

**To decide first.**

- **The size.** (1) A file written by hand, no learning: list the inputs and read the assignments.
  The cheapest. (2) Learning and saving. (3) The above plus knobs: a continuous CC for the tempo or the
  volume, which needs a range mapped.
- **What it is for.** A foot pedal is served by (2). Bluetooth pedals that send keys already work with
  the CLI's keys ([PROPERTIES-CLI.md](PROPERTIES-CLI.md), 11, *Pedals*).

**Where it comes from.** [PROPERTIES-CLI.md](PROPERTIES-CLI.md), 11, *MIDI*.

**Becomes a to do when.** The size is decided.
