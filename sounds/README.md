# Built-in sounds

The sounds the app brings: 5 of the Metronome group and 45 of the Drum kit group. The two groups are
chosen in the custom sound (Custom sound,
[ADR-0027](../../docs/adr/0027-custom-sound-recorded-sounds-and-my-sounds.md)), and each Metronome
sound is also one of the built-in sets
([ADR-0047](../../docs/adr/0047-built-in-sets-are-the-metronome-sounds-at-three-pitches.md)).
The tickwave library neither uses nor reads them: the app reads them with `load()` and passes them to
`setSound()` ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md),
[ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).

They live here, a single copy for the three apps and for `tickwave-cli`, which carries them inside
([ADR-0046](../../docs/adr/0046-apps-folder-one-per-platform-shared-c-bridge-esbuild.md) point 5).
Each one takes the `.ogg` files of `metronome/` and `drums/` at build time, and nothing else from this folder:

| App | How they reach it |
|---|---|
| Android | Gradle adds this folder to the app's assets |
| iOS | The Xcode project adds it as a resource folder |
| Web | The build script copies `metronome/` and `drums/` to `dist/sounds/` |

| Folder | Group on screen | The id starts with |
|---|---|---|
| `metronome/` | Metronome | `metronome.` |
| `drums/` | Drum kit | `drums.` |

Each file is called `NNN_Name.ogg`, with `_` instead of spaces: `NNN` is its order in the
list of view 5.2.2, and `Name` is what the screen shows, with spaces where the file
has `_`. The id the app stores is the group and the name, in lower case, with hyphens also
as `_` ([DATA-FORMAT §3.2](../../docs/DATA-FORMAT.md#32-my-sounds)):

```
metronome/000_Knock.ogg          →  Knock           →  metronome.knock
drums/013_Hi-Hat_Closed.ogg      →  Hi-Hat Closed   →  drums.hi_hat_closed
drums/029_808_Kick_2.ogg         →  808 Kick 2      →  drums.808_kick_2
```

- An id does not change once published, even if the name shown changes: if a file is renamed
  later, the app has to keep storing its earlier id.
- The five of Metronome (Knock, Woodblock, Marimba, Beep and Ping) are not recordings: they are
  synthesized by [`generate.py`](generate.py), in this folder, with only Python and ffmpeg. Running it
  again writes them to `metronome/` again. They come from this repository, so they have no
  one else's license.
- All are mono Ogg Vorbis and tuned to C4 (261.63 Hz), so at that frequency they sound
  just as they are ([ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)).
- Knock is the default: the built-in `knock` set and the custom sound, which uses it in all
  three roles, accent, beat and subdivision (DATA-FORMAT §3).
- The Drum kit ones were rendered from TimGM6mb.sf2 (GPL-2); the origin, the license and the process
  are in `drums/CREDITS.txt` and `drums/LICENSE-GPL-2.txt` (`DI-5`,
  [ADR-0013](../../docs/adr/0013-open-source-and-licensing.md)). The sounds without a pitch (claps,
  closed hi-hats, ride 808, Brush Snr 2) were moved by the reason of their lowest peak, so they are
  not tuned to C4.
