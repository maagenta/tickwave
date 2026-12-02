# Audio engine properties (PROPERTIES-1)

A list of every property the audio engine needs to meet the requirements of the `metronomy`
project, and of the methods through which `tickwave` offers them today. It is the reference for
designing `tickwave` until it covers the whole engine.

The library has three objects, two data types and two helper functions, and two optional pieces:
`tickwave_ogg`, two functions, and `tickwave_sync`, two functions:

| Object | Header | Responsibility |
|---|---|---|
| `tickwave::Metronome` | `include/tickwave/Metronome.hpp` | **When it sounds**: tempo, rhythm, start, pause, stop and presets within a run. It is the only core object the app uses. |
| `tickwave::Preset` | `include/tickwave/Preset.hpp` | **What is saved with a preset**: rhythm, tempo, count-in (`CountIn`), timer (`Timer`) and Mute bars/beats (`MuteSpec`), in structs written with names. `startPreset` takes it (§7.1); `CountIn`, `Timer` and `MuteSpec` are also taken by their own setters. |
| `tickwave::Mark` | `include/tickwave/Mark.hpp` | **What has sounded**: from which frame each tempo, rhythm and position holds (§10). `marks()` copies them. |
| `tickwave::Pattern` | `include/tickwave/Pattern.hpp` | **What sounds on each beat**: the rhythm of one bar, written as a list (§4.1). |
| `tickwave::ClickLibrary` | `include/tickwave/ClickLibrary.hpp` | **How it sounds**: holds the three sounds already prepared (at the output rate, with their pitch and their cut) and mixes them into a buffer. The `Metronome` creates it internally. Each sound comes in several lengths, and each click plays the one that fits before the next ([ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)). It prepares them from a `SoundSet` ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md), §13.3), which `include/tickwave/SoundSet.hpp` defines; until `setSound()` is called, from three clicks synthesized in code. |
| `tickwave::fitLength` | `include/tickwave/FitLength.hpp` | **How long it lasts**: shortens a sound without changing its pitch, with the attack untouched and the rest squeezed with Signalsmith Stretch. `ClickLibrary` uses it to make the lengths of each sound ([ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md), §13.3). **Exists**, with its tests. |
| `tickwave::shiftPitch` | `include/tickwave/PitchShift.hpp` | **What pitch it sounds at**: changes the pitch of a sound without changing its length, with Signalsmith Stretch, copied into `third_party/signalsmith/`. `setSound()` uses it when preparing the sound ([ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md), §13.3). **Exists**, with its tests. |
| `tickwave::decodeOgg`, `tickwave::load` | `include/tickwave/OggDecoder.hpp` (library `tickwave_ogg`) | **Where the sound comes from**: turns an Ogg Vorbis file into mono samples, at load time. `load()` reads it from a path or from bytes and returns it ready for a `SoundSet`; the `Metronome` does not use them ([ADR-0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md), [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md), §13.3). |
| `tickwave::markAt`, `tickwave::positionAt` | `include/tickwave/Sync.hpp` (library `tickwave_sync`) | **Where the music is**: from the marks and a frame, the bar, beat and cell sounding there, for whoever follows the sound (§10.1, [ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md)). It makes no sound; the `Metronome` does not use them. **Exists**, with its tests. |

The properties are in §1 to §9, what the engine publishes (the marks) in §10, where the music is at a frame (`tickwave_sync`) in
§10.1, and the methods in §13.

The engine only makes sound ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)). It says where
the sound is, with the marks and `tickwave_sync` ([ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md)),
and never what is seen: lights, counters, times and what is left of the count-in are worked out by
the app's render, separately, and are not in this list. Three questions place anything: **does it
change what sounds?** Then it is an engine property. **Does it say where the music is, or what
sounds, at a frame?** Then it is `tickwave_sync`'s. If it is only how that is shown or felt, it is
the app's.

Sources read, all in `../../docs/`:

- [ENGINE.md](../../docs/ENGINE.md): the engine contract (§3 marks, §4 arithmetic, §5 render, §6 output, §7 visual render, §8 changes, §9 count-in, timer and tempo trainer, §10 lifecycle).
- [REQUIREMENTS.md](../../docs/REQUIREMENTS.md), [DOMAIN.md](../../docs/DOMAIN.md), [DATA-FORMAT.md](../../docs/DATA-FORMAT.md), [METRONOMY-FILE.md](../../docs/METRONOMY-FILE.md), [PREFERENCES.md](../../docs/PREFERENCES.md), [TESTING.md](../../docs/TESTING.md).
- [UI-SPEC.md](../../docs/UI/UI-SPEC.md) §3 (transport state machine) and §4.2 (timer, tempo trainer and mixer sheets).
- The engine ADRs: [0002](../../docs/adr/0002-sample-domain-scheduling.md), [0003](../../docs/adr/0003-integer-tick-grid.md), [0004](../../docs/adr/0004-unified-bar-schedule.md), [0006](../../docs/adr/0006-immutable-config-snapshots.md), [0008](../../docs/adr/0008-foreground-service-playback.md), [0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md), [0021](../../docs/adr/0021-sound-only-engine.md), [0022](../../docs/adr/0022-speed-trainer-split-app-engine.md), [0023](../../docs/adr/0023-previews-only-while-stopped.md), [0025](../../docs/adr/0025-mute-one-seed-a-die-per-number.md), [0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md), [0027](../../docs/adr/0027-custom-sound-recorded-sounds-and-my-sounds.md), [0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md).

---

## 0. How to read this document

**Owner.** There is no column for it: when a property is not in `tickwave`, the *In tickwave*
column says whose it is. There are three possible owners:

- **Library**: `tickwave` (the engine). It is the part that can be tested without a device.
- **App**: preferences and the current state of the app. The app passes the engine what changes
  the sound through its setters, `setSound()` and `startPreset` (§13.1); the engine keeps nothing
  between launches (§5.2).
- **System**: values the device gives (native rate, burst).

The **render**, the part of the app that draws, owns no property in this list. It works with what
the engine leaves in the marks (§10) and with the frame being heard, which the output gives.

**Applies at.** The moment a change reaches the sound, according to
[ENGINE.md §8](../../docs/ENGINE.md):

| Code | Meaning |
|---|---|
| **Immediate** | At once, without waiting for anything. Only for start, pause and stop. |
| **Click** | At the next click. Decision taken by the user for tempo and rhythm (see §15, C1 and C17). |
| **Beat** | At the next beat, like the silence of Random beats (ENGINE §9). |
| **Block** | At the next audio block, about 10 ms (ENGINE §8). |
| **Bar** | At the next bar, like the silence of Mute bars/beats, which is decided at the start of each bar (ENGINE §9). |
| **Start** | At the next `play()`. A preset started with `startPreset` brings its own (§7.1). |
| **Read** | A value that is read, not set. From the engine, the marks are read (§10); from the output, the frame being heard. |

**In tickwave.** Whether the property will be in the library, whether it exists already or not:

- **Yes**: it will be in `tickwave`. If someone else gives it (the app or the output), `tickwave` receives it and uses it.
- **No**: it will not be in `tickwave`. It says whose it is (app, output or render).
- **Pending**: not decided yet; the conflict in §15 is named.

**Implemented.** State of the property in the current library:

- **Yes**: it exists and matches the documentation.
- **Partial**: it exists, but with another scope, another default or another limit.
- **No**: it does not exist yet.
- **—**: does not apply, because it is not `tickwave`'s.

**Units.** Positions in *ticks* (integers, `720 720` per beat) and *frames* (samples, `Long`).
Tempo in micro-BPM (`BPM × 1 000 000`, `Long`). Gains, linear (`0..1+`). Times in
milliseconds. There is no `Float` for positions in the engine (ENGINE §12).

---

## 1. Engine constants (not adjustable)

They are fixed. The engine depends on them, and changing them changes the format.

| Constant | Description | Value | Source | In tickwave | Implemented |
|---|---|---|---|---|---|
| `kTicksPerBeat` | Ticks per beat; each click falls on a whole tick with 1–16 subdivisions. DOMAIN §4, in Kotlin, calls it `TICKS_PER_BEAT` | 720720 (= least common multiple of 1…16) | ADR-0003, DOMAIN §4 | Yes | Yes (`include/tickwave/Mark.hpp`, public: a mark's ticks are read with it) |
| Maximum sample rate | The ceiling `ticksToFrames` supports without overflowing; there is no named constant | 192 000 Hz | ENGINE §4.2 (the largest step is 8.3 × 10¹⁸ at 192 kHz, against a ceiling of 9.2 × 10¹⁸; ADR-0044) | Yes | Yes (implicit in `ticksToFrames`) |
| `Pattern::kMaxBeats` | Beats per bar | 1–16 | ME-1, DOMAIN §3 | Yes | Yes |
| `Pattern::kMaxSubdivisions` | Clicks per beat | 1–16 | ME-2, DOMAIN §3 | Yes | Yes |
| Ticks in a bar | Length of a bar in ticks, implicit in the click calculation | `kTicksPerBeat × beats`, max. 11 531 520 | DOMAIN §4 | Yes | Yes (implicit) |
| `Metronome::kMinTempo` / `kMaxTempo` | Tempo range, in micro-BPM | 1 – 900 BPM | DOMAIN §3 (`Tempo.MIN`, `ABSOLUTE_MAX`), METRONOMY-FILE §6 | Yes | Yes |
| `Metronome::kMinTempoPercent` / `kMaxTempoPercent` | Range of the tempo percentage | 10 – 200 % | TP-9 | Yes | Yes |
| `Metronome::kMinCountIn` / `kMaxCountIn` | Length of the count-in, in bars or in beats | 1 – 99 | TM-5 | Yes | Yes |
| `Metronome::kMinTimerBars` / `kMaxTimerBars` / `kMaxTimerSeconds` | Timer limits | 1 – 9999 bars; 0 – 5999 s (99:59) | TM-1, TM-2, DOMAIN §6 | Yes | Yes |
| `Metronome::kMinMuteBars` / `kMaxMuteBars`, `kMinMutePercent` / `kMaxMutePercent` / `kMutePercentStep` | Mute bars/beats limits | N and M: 1 – 99; percentage: 5 – 95, in steps of 5 | ST-7 to ST-9, ADR-0025 | Yes | Yes |
| `Metronome::kMaxMarks` | Marks the ring keeps; a new one is written over the oldest (§10) | 64 | ENGINE §3, ADR-0021 | Yes | Yes |
| `Pattern::kAccentBit` / `kBeatBit` / `kSubdivisionBit` | Sound bits of a click: accent, beat, subdivision; no repeats | 0 – 3 sounds | DOMAIN §3, METRONOMY-FILE §6 | Yes | Yes |
| `MAX_VOICES` | Clicks at once in the mix: the one sounding and the ones fading out where another click cut them; in tickwave, `Metronome::kMaxVoices` | **4** | ENGINE §5, ADR-0037 | Yes | Yes |
| `ClickLibrary::kMaxClicksPerSecond` | Most clicks per second: 900 BPM × 16 clicks per beat. The shortest version of a sound lasts `sampleRate / 240` frames or less, the shortest gap (4.2 ms) | 240 | ADR-0037 | Yes | Yes |
| `ClickLibrary::kCutFadeMs` | How long a click takes to fade out when the next one comes sooner than planned | 1.5 ms | ADR-0037 | Yes | Yes |
| `kCutFadeMs` | The fade at the end of a cut sound (`lengthMs`), down to 0. Not the one above | 2 ms | ADR-0028, ADR-0029 | Yes | Yes (`tickwave/SoundSet.hpp`) |
| `kPrepareVersion` | Version of the preparation: raised when the same `SoundSet` would be prepared into other samples, so bytes kept by the app are prepared again (§5.2) | 1 | ADR-0038 | Yes | Yes (`tickwave/SoundSet.hpp`) |
| `Metronome::kMinVolume` / `kMaxVolume` | Range of the master volume and of the faders | 0 – 150 % | SN-3, SN-4 | Yes | Yes |
| `Metronome::kGainRampMs` | How long a change of volume or of a fader takes to reach its new gain (§5) | 5 ms | §5 | Yes | Yes |
| `Metronome::kLimiterKnee` | Where the limiter starts to bend the output (§5) | 0.9 | ENGINE §5 | Yes | Yes |
| `Metronome::kPreviewSetGapMs` | The space between the three sounds of `previewSet()` | 250 ms | ADR-0023 | Yes | Yes |

### Precision

- Positions are measured in *ticks*, 720 720 per beat (ADR-0003, DOMAIN §4). That number is
  divisible by 1 to 16, so any subdivision falls on a whole tick.
- The frame of each click is worked out from the last reference point (the last tempo change),
  with exact integer arithmetic, and rounded down. The error does not build up.
- `ticksToFrames` does not overflow with sample rates of up to 192 kHz and more than a billion
  beats in a row without a tempo change.
- Nothing is carried from bar to bar: every click is worked out from the anchor, the start or
  the last tempo change, as ENGINE §4 says since [ADR-0044](../../docs/adr/0044-engine-plays-the-pattern-from-the-last-tempo-change.md) (C13).
  `tests/TimingTest.cpp` checks it: every cell of bars of 1 to 16 beats with 1 to 16 cells at
  tempos from 1 to 900 BPM and rates from 44.1 to 192 kHz, a million bars at 137 BPM, 300 random
  patterns and 30 minutes at 1, 60, 300 and 900 BPM, every click on its exact frame.

---

## 2. What the engine receives from the output (owner: system, through `AudioSink`)

| Property | Description | Type and unit | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `sampleRate` | The rate the engine writes at; the device gives it | Int, Hz | The device's native rate: that of the Oboe stream, which is opened without asking for a rate (`getSampleRate()`) | 44 100, 48 000, 96 000 (tested); up to 192 000 | EN-2, ENGINE §6, TESTING §4 | Start | Yes: the app passes it in `SoundSet.sampleRate` (ADR-0028); if the output changes rate between two playbacks, the app calls `setSound()` again | Yes: `SoundSet.sampleRate`, 48 000 by default |
| `framesPerBlock` | Frames the output asks for in each call to `render` | Int, frames | One device burst: Oboe calls once per burst, and the number can vary from one call to the next | Bursts of 96–256 frames | ENGINE §5, §6 | Start | Yes: it receives it from the output, which picks the size | Yes: the `frames` argument of `render`, of any size |

The engine always writes one channel, mono (ENGINE §5). The output (`:core:audio`, with Oboe, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) is not
tickwave: it owns the audio thread, calls `render` on each block, turns those frames into stereo and
takes them to the speaker (ENGINE §6). What is only the output's is not in this
list, because the engine does not use it:

- the buffer (`audio_buffer_profile`), which is chosen at start and never changes during
  playback: ENGINE §6, PREFERENCES *Audio buffer*;
- underruns, which only the tests count, with `getXRunCount()` where Oboe counts them (ENGINE §6, and §12 here);
- the frame being heard (`presentedFrame`), which the output works out and the render uses (ENGINE §7);
- panning (SN-6), which the output applies when turning to stereo (ENGINE §6).

The latency offset (EN-5) and the output type that picks it only move what is seen: they belong to
the render (ENGINE §7).

---

## 3. Tempo

| Property | Description | Type and unit | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `tempo` | Base tempo of the run | Long, micro-BPM | 120 BPM (`120 000 000`) | 1 – 900 BPM (`1 000 000 … 900 000 000`) | TP-1, DOMAIN §3, METRONOMY-FILE §6 | Click | Yes | Yes (`setTempo`) |
| `tempoPercent` | Percentage of the tempo that sounds | Int, % | 100 | 10 – 200 (100 fixed) | TP-9, DOMAIN §6 | Click | Yes | Yes (`setTempoPercent`) |
| `tempoAfterPercent` | Tempo that sounds: the base tempo scaled by the percentage | Long, micro-BPM | `tempo × tempoPercent / 100` | Clamped to 1 – 900 BPM, what the engine can play. It can go past `maxBpm`. Recalculated with each change of tempo (also those of the speed trainer) or of percentage | DOMAIN §6, TP-9 | Click | Yes | Yes (`getTempoAfterPercent()`) |

Rule: when the tempo changes, the next click comes at the new distance from the last click that
sounded. If that position has already passed, it sounds at the current moment (EN-4). There is a
test for both cases. ENGINE §8 says the same since [ADR-0043](../../docs/adr/0043-tempo-changes-at-next-click-from-last-click.md), which
dropped the phase kept as a fraction of the bar (C17).

---

## 4. Rhythm: bar, beats and subdivisions

| Property | Description | Type and unit | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `pattern` | Rhythm of one bar: list of beats with their clicks and sounds | List of beats; each beat is a group of sounds or a sublist of groups | `[a, b, b, b]` | 1–16 beats; sublist of 1–16 clicks; groups of `a`, `b`, `c` with no repeats; `s` alone | ME-1, ME-2, ME-3, MO-3, DOMAIN §5 | Click (decision C1) | Yes | Yes (`Pattern`) |
| `beatsPerBar` | Beats per bar | Int | 4 | 1 – 16 | ME-1 | Derived from `pattern` | Yes | Yes (`Pattern::getBeats`) |
| `clicksPerBeat` | Clicks of each beat | Int | 1 | 1 – 16 | ME-2 | Per beat (ADR-0019); Clicks/beat sets every beat | Yes | Yes (`Pattern::getSubdivisions`) |
| `soundsOfClick` | Sounds that play on one click (accent, beat, subdivision) | Bits: accent, beat, subdivision (0 = silence) | From `pattern` | 0 – 3 sounds at once | DOMAIN §3 and §5.2, MO-3 | Click | Yes | Yes (`Pattern::getSounds`) |
| `polyrhythmSpec` | A/B/C spec of a polyrhythm; the app turns it into a `pattern` | A = beats per bar (1–16); B = clicks per bar (1–16); C = optional, null = two voices | — | Clicks per beat = lcm(A, B, C) ÷ A, which must be ≤ 16 (DOMAIN §5.3) | MO-4, UI-SPEC §4.2 | The app writes it; the engine receives the `pattern` | No: it is the app's (the engine only receives the `pattern`) | — |

Rule: in `Advanced` and `Standard` the editors write the same `Pattern`, and the engine plays it as
it is, with no compile step (ADR-0004, [ADR-0044](../../docs/adr/0044-engine-plays-the-pattern-from-the-last-tempo-change.md)). A standard pattern and its equivalent grid sound the
same.

### 4.1 `Pattern` notation

A rhythm is a list in square brackets with **between 1 and 16 beats**. Each element is a beat:

- **a group of letters**: the beat plays all those letters at once;
- **a sublist**: the beat is split into equal parts, one for each group in the sublist.

```
[a, b, b, b]                  4 beats
[abc, abc, ab, ab, ac]        5 beats with several sounds at once
[a, [b,c,c], b, [b,s,c]]      4 beats; the 2nd and the 4th are split in 3
```

| Letter | Sound | What it does |
|---|---|---|
| `a` | Accent | Sounds as an accent. There is no automatic accent. |
| `b` | Beat | Sounds as a beat. |
| `c` | Subdivision | Sounds as a subdivision. |
| `s` | Silence | Nothing sounds, but it takes up its time. Written alone. |

| Rule | Value | Source |
|---|---|---|
| Beats per bar | `1` to `16` | REQUIREMENTS ME-1 |
| Clicks per beat (sublist) | `1` to `16` | REQUIREMENTS ME-2 |
| Letters in a group | `1` to `3` of `a`, `b` and `c`, no repeats. A click with no sound is written `s` | DOMAIN §3 (cell); METRONOMY-FILE §6 (0–3, no repeats) |
| `s` mixed with other letters | Not allowed | A silence cannot sound at the same time as something else |
| Sublists inside sublists | Not allowed | DOMAIN §4: one subdivision per beat |
| Upper case | Allowed: `A` is `a` | — |
| Spaces | Ignored between elements, but not inside a group | — |
| Trailing comma | Allowed (`[a, b,]`) | — |

### 4.2 Changing the rhythm while it plays

The change applies at the next click. The clicks that have already sounded do not change.

When the number of beats or the grouping changes, the following beats are counted from the start
of the bar that was playing
([ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md)).

Example: going from 7 beats to 3. The next click is beat 6 (index 5, marked), and the new bars
are counted from the start of the bar that was playing:

```
before:  a b b b b [b] b          ([b] is beat 6, the next to sound)
after:   | a b b | b b [b] | a b b | ...  (beat 6 is the 3rd of its new bar)
```

The tempo does not change with the rhythm: the distance between the next click and the previous
one is still the tempo's.

---

## 5. Sound

| Property | Description | Type and unit | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `soundSet` (preference) | The chosen sound set: a built-in one or the custom sound | Id of a built-in set, or `custom` | `knock` | Ids from SN-1 | SN-1, PREFERENCES *Sound set* | Start (ADR-0018) | Yes: it receives its three sounds already decoded, in a `SoundSet` (§5.2). The id and the files are the app's (ADR-0028) | Yes (`setSound()`) |
| `customSound[accent, beat, subdivision]` | The recorded sound of each type in the custom sound: a built-in one or one from *My sounds* | `ClickSound.sample`: `shared_ptr<const DecodedSound>`, mono, at its own rate | Knock, Knock, Knock | The built-in ones (two groups) or the user's, up to 2 s | SN-2, SN-9, PREFERENCES *Custom sound*, ADR-0027 | Start (ADR-0018) | Yes: it receives it decoded. Choosing, reading and decoding it is the app's job; tickwave keeps nothing (ADR-0028) | Yes |
| `customAccentHz` | Pitch of the custom sound's accent. The sound is treated as C4 (`kC4Hz`, 261.63 Hz): at that frequency it sounds as recorded, untouched, and at another it goes up or down **without changing its length** (`pitchShift`, below; ADR-0027, [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)) | Float, Hz (`ClickSound.hz`) | `kC4Hz` (261.6256): as recorded | C1 – C7: 32.70 – 2 093.00 | SN-2, DATA-FORMAT §3 | Start (C2) | Yes | Yes |
| `customBeatHz` | Pitch of the custom sound's beat, same as `customAccentHz` | Float, Hz (`ClickSound.hz`) | `kC4Hz` | C1 – C7 | SN-2 | Start (C2) | Yes | Yes |
| `customSubdivisionHz` | Pitch of the custom sound's subdivision, same as `customAccentHz` | Float, Hz (`ClickSound.hz`) | `kC4Hz` | C1 – C7 | SN-2 | Start (C2) | Yes | Yes |
| `customAccentLengthMs` | Cut of the custom sound's accent, with a linear fade of `kCutFadeMs` (2 ms) that ends at zero. `0` = uncut: it plays whole, as in the sets. A length longer than the sound also leaves it whole. The pitch does not change the sound's length ([ADR-0029](../../docs/adr/0029-custom-sound-length-per-role-to-uncut.md), ADR-0030) | Float, ms (`ClickSound.lengthMs`) | `0`: uncut | `0`, or 5 – 2 000 | SN-2, DATA-FORMAT §3 | Start (C2) | Yes | Yes |
| `customBeatLengthMs` | Cut of the custom sound's beat, same as `customAccentLengthMs` | Float, ms (`ClickSound.lengthMs`) | `0` | `0`, or 5 – 2 000 | SN-2 | Start (C2) | Yes | Yes |
| `customSubdivisionLengthMs` | Cut of the custom sound's subdivision, same as `customAccentLengthMs` | Float, ms (`ClickSound.lengthMs`) | `0` | `0`, or 5 – 2 000 | SN-2 | Start (C2) | Yes | Yes |
| `clickGain[accent, beat, subdivision]` | Gain of each sound type | Float, linear (`ClickSound.gain`) | `1.0`; in the default set, `1.0`, `0.7` and `0.45` (tickwave's values; no document sets them) | 0 – 1+ | DOMAIN §5 (`gain` field), SN-3 | Start (goes in the `SoundSet`, ADR-0018) | Yes | Yes: applied when mixing, not when preparing, so a change of gain prepares nothing again |
| `attackMs` | Initial rise of the synthesized click. Since ADR-0028 it only exists in the default set: a recorded sound starts on its first frame, resampling does not move it and the pitch change moves it less than 2 ms (0.38 ms measured, ADR-0030) | Float, ms | 1 (tickwave's own) | ≥ 0 | EN-6 (first click whole) | Start | Only in `defaultSoundSet()` | Yes (`attackMs`, ADR-0028 item 5) |
| `masterVolume` | Master volume: the final gain of each block | Int, % | 100 | 0 – 150 | SN-4, DOMAIN §6, UI-SPEC §4.2 | Block, with a short ramp (rules, below) | Yes (master gain, ENGINE §5) | Yes (`setMasterVolume`) |
| `mixerFader[accent, beat, subdivision]` | Mix of each sound type | Int, %, per sound | 100 each | 0 – 150 | SN-3, UI-SPEC §4.2 | Block, with the same ramp | Yes | Yes (`setMixerFader`); not to the count-in's clicks, which only the master volume reaches (C7) |
| `limiter` | Soft limiter: the output never goes past ±1.0 | Output ceiling, 1.0 | — | The output never goes past ±1.0 | ENGINE §5, TESTING §3 (150 % without going over) | Block | Yes | Yes: as it is up to 0.9 (`kLimiterKnee`); above it, bent along a tanh towards 1.0, never past it. A NaN comes out as 0 |
| `pitchShift` | Pitch change of each sound **without changing its length**, with Signalsmith Stretch: 30 ms blocks, a new one every 7.5 ms, and above 8 kHz it is treated as noise, not pitch. Exactly the same number of frames comes out. At `kC4Hz` it is not touched. Upward it is exact (±3 cents); downward, less so the lower it ends up: up to 70 cents three octaves down (ADR-0030) | Factor `hz / kC4Hz`, from 1/8 to 8 | — | C1 – C7 | ENGINE §5, ADR-0030 | Start: in `setSound()`, once, at the file's rate | Yes (`shiftPitch`, §13.3) | Yes |
| `sampleConversion` | Resampling of each sound, already at its pitch, to the output rate, with a windowed sinc; if the output is slower than the file, it first removes what would fold above the new Nyquist. The first frame is still the recording's | Factor `sound rate / output rate` (rates only; pitch no longer comes into it, ADR-0030) | — | Any file rate, up to 192 kHz output | ENGINE §5, ADR-0026, ADR-0028 | Start: in `setSound()`, once | Yes (ADR-0028) | Yes: a Kaiser-windowed sinc, 64 zero crossings of the lower rate each side; what would fold back comes out below −80 dB (−98 dB measured) |
| `preview` | Test click: a single sound, to hear what is being adjusted (§5.1) | `{ sound: SoundSet, type: ClickType }` (ADR-0028) | Nothing | Only with the metronome stopped | SN-2, SN-3, SN-6, UI-SPEC §4.1, §4.2, §4.4, ADR-0023 | Immediate | Yes | Yes (`preview`, `previewSet`) |

Rules:

- Muting (SN-5, VI-5) is not an engine property: the app sets `masterVolume` to 0 and, when
  unmuting, puts back the volume it had. Volume and mute are two app states, saved separately
  (PREFERENCES §1, *Not preferences*). `render()` keeps being called, so the marks continue and
  the render has something to follow (ADR-0021). The *Vibration only* mode
  (PREFERENCES *Vibration*) uses the same mute.
- A change of `masterVolume` does not jump at once: the gain moves to the new value over a ramp of
  5 ms (`kGainRampMs`), so that a change in the middle of a click is not heard as a pop; a fader
  too. With nothing sounding, the new value is taken at once. It is the
  same thing `attackMs` does at the start of each click. The ramp only changes the amplitude: it
  moves no click.

### 5.1 Preview

Several screens play a click so the user hears what they are adjusting: the custom sound, the
list of sets, the mixer and the row names of the grid
([ADR-0023](../../docs/adr/0023-previews-only-while-stopped.md)). tickwave plays that click with
`preview(sound, type)` (§13.1).

Examples, with the metronome stopped:

- In the mixer you lower *Subdivision* to 40 % and tap its name. The app calls
  `preview(getSound(), ClickType::Subdivision)` and a subdivision click plays at 40 %.
- In the custom sound, each role has its ▶, beside its sound (view 5.2.2). You raise the accent an
  octave, to 523.25 Hz (C5): nothing plays and the app calls `setSound()`. You press the accent's
  ▶: the app calls `preview(getSound(), ClickType::Accent)`, and the accent plays with its pitch
  and its length.

Rules:

- **Only with the metronome stopped.** Playing or paused, `preview` returns `false` and does
  nothing. The app already makes sure of this: opening Preferences or Sounds stops the metronome,
  switching between the Metronome and Pattern tabs does too, and the mixer only plays a name with
  the metronome stopped (ADR-0023).
- **It receives the whole sound**, not just the type: that way the custom sound being edited
  plays, or a set before choosing it.
- **It does not change `getSound()`.** To keep the new sound, the app also calls `setSound()`,
  which is heard at the next `play()` (ADR-0018).
- **It comes out through `render()`**, like any click: it is affected by `masterVolume`, its
  sound's `mixerFader` and the `limiter`, and then the output pans it (§2).
- **It writes no marks** (§10): it is not a playback and there is nothing to show.
- **A new one cuts the one playing, with no fade.** Each preview comes from a tap, so this only
  happens if you press twice while the first is still sounding: an uncut sound can last up to
  2 s (ADR-0030). While a slider is being dragged
  nothing plays.
- **`play()` cuts it** and starts normal playback.
- **The sound swap is done by `preview()`**, on the control thread, with two atomic flags:
  *swapping*, which `preview()` sets, and *mixing*, which `render()` sets at the start of each
  block and clears at its end. `preview()` sets *swapping*, waits while *mixing* is set (at most
  one block, about 5 ms), frees the old sound, puts in the new one, clears *swapping* and leaves
  the request. While it sees *swapping*, `render()` does not touch the preview sound. `render()`
  never waits, allocates or frees memory (R2, §16). If the output is not calling `render()`,
  *mixing* is clear and `preview()` swaps the sound without waiting.
- **The output plays it.** When stopped, nobody calls `render()`. For a test click, the output
  opens the stream, calls `render()` while `isPreviewing()` is `true` and releases it. When to open
  and release it is up to the output.

---

### 5.2 How the sound arrives ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md), [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md), [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md))

tickwave keeps nothing between one app launch and the next: no files and no preferences.
What the app keeps is the sound already prepared, as bytes tickwave gives it ([ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)).
The app reads each sound with `load()` on the loading thread and passes tickwave all three in a
`SoundSet` (§13.3), each with its pitch, its gain and its cut, plus the output rate. It is
written in a single call; whatever is left out stays as recorded (`hz = kC4Hz`), whole
(`lengthMs = 0`) and with gain 1. A built-in set arrives the same way as the custom sound: one sound, the
accent a fifth up (G4), the beat as it is and the subdivision a fourth down (G3), with no cut
([ADR-0047](../../docs/adr/0047-built-in-sets-are-the-metronome-sounds-at-three-pitches.md)).

```cpp
met.setSound({
    .sampleRate  = 48000,                                                          // the output rate
    .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 523.25f },       // an octave up, whole
    .beat        = { .sample = tickwave::load("woodblock.ogg"), .lengthMs = 60 },  // as recorded, cut at 60 ms
    .subdivision = { .sample = tickwave::load("beep.ogg") },                       // as recorded and whole
});                                                                                // ready for the next play()
```

On Android the built-in sounds are inside the APK and have no path: the app reads the bytes with
`AAssetManager` (those from *My sounds*, from `filesDir/sounds/`) and calls `load(bytes, size)`.
It keeps each decoded sound in its cache, by id.

Rules:

- **`setSound()` prepares the sound, in three steps**, for each click type: it changes the pitch
  with `shiftPitch` (`pitchShift`, §5), without changing the length, if it is not `kC4Hz`; it
  converts it to the output rate (`sampleConversion`, §5), if that is different; and it cuts it at
  its `lengthMs`, with its fade, if that is not 0 (ADR-0029, ADR-0030). If the sound and the pitch
  of a type have not changed since last time, it reuses the already-tuned sound and only cuts
  again.
- **And then, in several lengths** ([ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)):
  version 0 is the whole sound, already prepared; each one after it lasts half as long as the one
  before, down to `sampleRate / kMaxClicksPerSecond` frames or less. Each one is made from the
  whole sound with `fitLength` (§13.3): the first 12 ms as they are, the rest squeezed in time
  with Signalsmith Stretch, or cut below 32 ms, and a final fade. Knock,
  180 ms: 180, 90, 45, 23, 11, 6 and 3 ms. All together they take at most twice the whole
  sound, in RAM.
- **It is prepared before Play, never when Play is pressed.** The app calls `setSound()` at launch,
  with the saved preferences, and as soon as a sound, a pitch or a length changes, on the loading
  thread. `setSound()` can run on any thread except the audio one, also at the same time as
  `play()`: `play()` puts into use the last sound that is fully prepared, so the first click is not
  delayed. A sound still being prepared plays at the following `play()` (ADR-0018, ADR-0031).
- **The app keeps what was prepared between launches** ([ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)). `savePrepared()` gives the
  prepared sound, its three types with all their lengths, as bytes; the app keeps them in its
  cache (`cacheDir/tickwave/prepared.bin` on Android, OPFS on the web), a single file that changes
  when the sound changes. At launch it calls `setSound(set, bytes)`: if the bytes came from that
  same `set` and are whole, it uses them without preparing anything. It checks this with the
  *fingerprint*, a 64-bit hash (FNV-1a) of everything the preparation reads (the samples, their
  rate, the pitch, the cut, the output rate) and of `kPrepareVersion`, which tickwave raises when
  the same sound would come out different; and with a CRC-32 of the bytes. If anything does not
  match, it prepares like `setSound(set)` and returns `false`, and the app saves the new ones. Bad
  bytes never throw.
- **`render()` never touches a `shared_ptr`.** It only reads the float arrays already prepared.
  The `shared_ptr`s are copied and released off the audio thread, and the old sound is freed in
  `play()` or in `preview()` after the swap: the render loop frees nothing (R2, §16).
- **Gains are not part of the preparation**: they are applied when mixing, so a change of gain
  alone takes the same bytes and prepares nothing again.
- **Without `setSound()`, the default set plays**: three clicks synthesized in code (1 500,
  1 000 and 750 Hz, 30 ms, 1 ms rise, gains 1.0, 0.7 and 0.45), prepared when the
  `Metronome` is created. That way the tests on the computer
  need no files. The app always calls `setSound()` before the first `play()`.
- **A stereo file** is turned into mono with `Channels::MixDown` (the average of the two
  channels), for *My sounds*: `load()` always does it. `decodeOgg` rejects it by default, and the
  test of the sets still requires that.

## 6. Voices and mixing

| Property | Description | Type | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `oneChannel` | One click sounds at a time: a new one stops the one sounding. The sounds of a single click (`abc`) play together. There is no voice stealing: no click is lost. An `s` or a click silenced by *Mute bars/beats* stops nothing | Fixed | — | — | ENGINE §5, TESTING §3, ADR-0037 | Click | Yes | Yes |
| `clickVersion` | Version of each sound of a click that plays: the longest one that ends before the next click that sounds, with the tempo and rhythm it will have; if none, the shortest. A click silenced by *Mute bars/beats* counts, because it is not known yet. If the next one comes sooner (a later change, `At::Now`), the one sounding fades out over `kCutFadeMs` | Version index | — | 0 (whole) to the shortest | ADR-0037 | Click | Yes | Yes |
| `clickLength` | Length of a click in frames, derived | Frames | That of its version (`clickVersion`): version 0 is the prepared sound, after the pitch change (which does not change it) and resampling, and cut at its `lengthMs` if that is not 0 | Derived | ENGINE §5, ADR-0028, ADR-0037 | Click | Yes | Yes |
| `sumOfSimultaneousSounds` | Sum of the sounds that fall on one click; it can go past 1.0 | Unlimited sum | — | It can go past 1.0; the `limiter` keeps it within ±1.0 (§5) | DOMAIN §5.2, TESTING §3 | Block | Yes | Yes: the sum has no limit, and the `limiter` at the end of the block keeps it within ±1.0 |

---

## 7. Transport and lifecycle

| Property | Description | Type | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `state` | Engine state | Enum `Playing` / `Paused` / `Ended`, in each mark (§10) | Stopped until `play()` | Changed by `play`, `pause`, `resume`, `stop` and the end of the timer | TM-6, ENGINE §3, §10, ADR-0021 | Immediate | Yes | Yes: in each mark, and `isRunning()` and `isPaused()` |
| `countIn` | Count-in before bar 1: whether it plays, in bars or in beats, and how many | `CountIn { enabled, unit: Bars \| Beats, n }` | Off, `Bars`, 1 | `n`: 1 – 99 | TM-5, ENGINE §9, UI-SPEC §4.2, DOMAIN §6 | Start | Yes | Yes (`setCountIn`) |

Rules (ENGINE §9, §10):

- The count-in is not an engine state: it is the beats before bar 1. While it plays, the
  position is below zero, the timer does not run and played frames do not count.
- Turning `countIn` off keeps its unit and its length: the engine only takes it into account if `enabled` is true.
- Sound of `countIn`: with `Bars`, accent on the first beat of each bar and beat on the rest; with `Beats`, beat on all of them (ENGINE §9). It does not follow the `pattern`: neither its silences nor its subdivisions.
- The mixer's faders do not apply to the count-in: only `masterVolume`, and mute with it, so it is
  always heard, also with the accent or the beat at 0 % (C7).
- A count-in bar lasts as long as the `pattern` at `play()`. A new `pattern` during the
  count-in does not change it, and starts playing at bar 1.
- While paused, the position, the timer and the played frames do not move. The clicks that were
  sounding finish and nothing new plays, so after `resume()` the next click sounds where it would
  have sounded: not earlier, and not twice, even if the pause falls right on a beat (EN-7).
- `resume()` carries on from there without adding another count-in. If the pause fell during the
  count-in, the count-in carries on where it was. The app decides when to offer pause: UI-SPEC §3
  does not offer it during the count-in.
- A tempo or rhythm change made while paused applies at the next click after `resume()`,
  as if it had been made at that moment.
- Each `play()` starts from zero, also from pause: position, timer and played
  frames.
- When the timer is reached, the engine ends and writes an `Ended` mark at that frame, unless
  there is a pending preset (§7.1). `stop()` also writes an `Ended` mark, where it stops.

The screen states (`IDLE`, `COUNT_IN`, `PLAYING`, `PAUSED`, UI-SPEC §3), what is left of the
count-in and what is kept after stopping (`keep_counters_after_stop`) are worked out by the render
from the marks (ENGINE §7).

The actions that change `state` are methods: `play()`, `pause()`, `resume()` and `stop()` (§13.1).

### 7.1 Presets within a run ([ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md))

In live mode, a setlist plays in a single run: `play()` starts it, `stop()` ends it and the
presets change inside it, without stopping. `startPreset(preset, At)` starts another preset from
its beginning, with its count-in, at a musical moment:

| `At` | When it starts |
|---|---|
| `EndOfBar` | On the first frame of the next bar. During a count-in, when the count-in ends |
| `EndOfPreset` | When the timer of the playing preset is reached: at that frame if it is in bars, and at the end of that bar if it is in seconds. With no timer, never |
| `Now` | At the next block |

Example, with the setlist of view 4.5:

```cpp
const tickwave::Preset slowBlues{
    .pattern = tickwave::Pattern::parse("[a, b, s, b]"),
    .tempo   = tickwave::bpm(74),
    .countIn = {.enabled = true, .n = 2},              // the unit is left out: bars
    .timer   = {.enabled = true, .bars = 12},
};                                                     // no mute: off, as in live mode

met.startPreset(slowBlues, tickwave::At::Now);         // stopped: what the next play() starts
met.play();                                            // the count-in and then bar 1
met.startPreset(funkGroove, tickwave::At::EndOfPreset);  // when the 12 bars end
met.startPreset(funkGroove, tickwave::At::EndOfBar);     // ⏭: at the end of this bar
met.cancelPending();                                   // withdraws the waiting one: nothing starts
met.stop();                                            // the pending one is dropped
```

Rules:

- The first click of the new preset falls exactly where the next first beat of the one playing
  would have fallen: no gap and no double click.
- There the position, the played frames and the timer start again, and a mark says so
  (§10): `preset` goes up by one and `runPlayedFrames` keeps adding up.
- The tempo percentage and the sound are not part of the preset: they stay as they were.
- There is a single pending preset: another `startPreset` replaces it and `stop()` drops it.
- `cancelPending()` withdraws the waiting preset, whatever its `At`: nothing starts and the run
  goes on as if it had not been asked for. If there is none, it does nothing; it also does nothing
  when stopped, where `startPreset` does not leave a preset waiting but the one the next `play()`
  will start. A preset that has already started is not undone: the mark with the next `preset`
  says so. It is safe while playing. If the timer had already been reached with the preset
  waiting, the run ends at the end of that bar. The last thing asked for (the reads and what the
  next `play()` starts) does not change: it is still the withdrawn preset's until something asks
  for another.
- A setter called while a preset is pending changes what is playing, not the waiting preset.
  One called before the `startPreset` no longer applies once the preset has started.
- When the timer is reached with nothing pending, the run ends. With a pending preset, whatever
  its `At`, that preset starts at the end of the bar where the timer is reached.
- While paused, the pending preset waits. With `Now` it moves to its beginning, still paused, and
  `resume()` plays its count-in.
- When stopped, `startPreset` sets the preset the next `play()` will start, whatever its `At`.
- `getTempo()`, `getPattern()` and what the next `play()` starts are the last thing asked for,
  with a setter or with `startPreset`.
- It returns `false` and changes nothing if a value of the preset is out of range, like the setters.
- The main screen uses the setters. A library preset tapped while playing is
  `startPreset(…, At::EndOfBar)`, like a row in live mode.

---

## 8. Measured time: timer and played frames

Everything is measured in **frames**, never with a wall clock (ENGINE §9, ADR-0002).

| Property | Description | Type | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `timer` | Timer: whether it is armed, in bars or in seconds, and how many | `Timer { enabled, unit: Bars \| Time, bars, seconds }` | Off, `Bars`, 16, 0 | `bars`: 1 – 9999; `seconds`: 0 – 5999 (99:59); 0 = no time | TM-1, TM-2, ENGINE §9, DOMAIN §6 | Start | Yes | Yes (`setTimer`) |
| `timerExpiryFrame` | Frame at which the timer ends the sound: in bars, the first frame of the bar after the last one; in seconds, the exact frame at which the played frames reach them | Long, frames | — (derived) | — | TM-1, TM-2, TESTING §2.4 | Start | Yes | Yes (the `Ended` mark is on it) |
| `playedFrames` | Frames actually played since bar 1 of the preset, without pauses or count-in | Long, frames | 0 | From the first frame of bar 1, without count-in or pauses; starts again with each preset. It goes in each mark (§10) | TM-4, ENGINE §9 | Read | Yes | Yes |
| `runPlayedFrames` | Frames played in the whole run, since `play()`, adding up each preset, without pauses or count-ins | Long, frames | 0 | It goes in each mark (§10) | TM-7, ADR-0020 | Read | Yes | Yes |

Rules (ENGINE §9, TESTING §2.4):

- Played frames start on the first beat of bar 1 and do not move while paused.
- The count-in does not count towards the played frames.
- A timer of N seconds ends exactly on the frame of N seconds.
- Pausing right on a beat does not move the timer forward.
- The timer is only armed if `enabled` is true and, with `Time`, if `seconds` is greater than 0. Turning it off keeps its values.
- `setTimer` applies at the next `play()`; a preset started with `startPreset` brings its own.
- With a pending preset, the timer does not end the run: that preset starts (§7.1).

The counters (TM-8), the elapsed time (TM-4), the live-mode times (TM-7), the bar counter reset
and what is kept after stopping (TM-9) belong to the render: it makes them from `playedFrames` and
the position in the marks (ENGINE §7). Their preferences are not here. The setlist time comes from
`runPlayedFrames`, which also goes in each mark (ADR-0020).

---

## 9. Tempo trainer

The tempo trainer is the speed trainer, which makes the tempo grow or shrink, together with Mute bars/beats, which silences clicks. Each has its own switch; turning it off keeps its values. In live mode neither of the two applies ([ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md)): the app sends Mute bars/beats off and schedules no steps.

The speed trainer is split between the app and the engine (C18): the app decides **which** tempo
plays and **when**; the engine makes sure each step falls **on the exact beat**. Mute bars/beats
belongs entirely to the engine.

### 9.1 Speed trainer: the engine's part

| Property | Description | Type | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `scheduledTempo` | Scheduled step: a base tempo that starts playing on a given beat. Set by `setTempoAt` (§13.1) | `{ tempo: Long micro-BPM, beat: Long }`, or nothing | Nothing | `tempo`: 1 – 900 BPM; `beat`: absolute beat from bar 1 (`tick ÷ kTicksPerBeat`, as in the marks), later than the one playing | ST-1 to ST-4, ENGINE §9 | On the first click of beat `beat` | Yes | Yes (`setTempoAt`) |

Engine rules:

- There is only one pending step: a new `setTempoAt` replaces the previous one. `cancelTempoAt()`
  clears it.
- The step changes the base tempo, like `setTempo()`: what plays is `tempoAfterPercent` (§3).
- Its click comes at the new distance from the click before it, as with a `setTempo()` (§3).
- When it applies, it writes its mark (§10), with the new tempo in `microBpm`; also when that tempo
  is the one sounding, because the app waits for that mark to plan the next step.
- A manual `setTempo()` does not clear the pending step: the app schedules it again from the new
  tempo (§9.2).
- If a manual `setTempo()` and the step fall on the same click, the user's wins and the step is
  dropped; the app schedules the one for the next cycle.
- While paused, the pending step is kept: the beat does not move. `play()` and `stop()` clear it,
  and so does a preset that starts inside the run (§7.1), whose beats count from its own bar 1.
- Stopped, `setTempoAt` returns `false`: there is no run for the beat to be in.

### 9.2 Speed trainer: the app's part

The app keeps and uses these values; the engine does not receive them. Their preferences come from
PREFERENCES and DATA-FORMAT §3. In the `.metronomy` file they go in `speedTrainer`, with these names
([METRONOMY-FILE §3](../../docs/METRONOMY-FILE.md#3-fields)), and in the CLI's `.tickwave` file
([TICKWAVE-FILE §3](../cli/TICKWAVE-FILE.md#3-fields)).

| Value (app) | What it is | Default | Range | Requirements |
|---|---|---|---|---|
| `enabled` | Speed trainer switch | `false` | — | ST-5 |
| `stepBpm` | Size of each step | 5 BPM | `[1, maxBpm]` | ST-1, ST-3 |
| `maximumTempoOn`, `maximumBpm` | The trainer's own ceiling. When off, the ceiling is the Max BPM preference and `maximumBpm` keeps its value | `false`; 135 BPM | `[1, maxBpm]` | ST-3 |
| `trigger` | Every N bars or every N seconds: `{ unit: Bars \| Seconds, bars, seconds }`. Each unit keeps its own number: switching units brings its number back | Every 4 bars; 30 s in seconds | Bars: 1 – 99; seconds: 1 – 600 (10 min). Seconds must work with bars shorter than 1 s | ST-1, ST-2 |
| `shape` | Go up, go down, or go up then down | `Up` | `Up`, `Down`, `UpThenDown` | ST-4 |

How the app schedules it:

- It starts at the current tempo (ST-3) and always schedules **one step ahead** with `setTempoAt`.
  When the step's mark arrives, it schedules the next one.
- **Every N bars:** the step falls on the first beat of the bar that is N bars after the last
  step.
- **Every N seconds:** the app works out on which beat the N played seconds are reached, from
  `playedFrames` and the tempo in the marks, and schedules that beat. The engine has no seconds
  mode. Since the step falls on a beat, there is never more than one per beat: if the seconds are
  less than a beat lasts, the trainer goes up on every beat.
- **The user changes the tempo:** the step stays in the same place, with the new tempo as its base.
  The app calls `setTempoAt` with the same beat and the recalculated tempo. With N seconds, the
  moment does not move, but the beat does, because beats last differently: the app recalculates
  it.
- **The user changes the rhythm:** if the step no longer falls on a first beat, the app reschedules
  it counting the N bars from the last step with the new length; if that beat has already passed,
  on the first beat of the next bar.
- **At the ceiling:** with `Up` it stops going up; with `UpThenDown` it starts going down to the
  starting tempo; with `Down`, it stops at the minimum. If the user sets a tempo at the ceiling or
  above it, the same applies from there.
- **When turned off:** `cancelTempoAt()`, and the tempo stays where it is. The app takes it from the
  last mark as the run's tempo.
- **On each `play()`:** the beat goes back to 0, so the app schedules the first step again.

Example, +5 BPM every 2 bars of 4 beats:

```
beat    0        8        16       24   25       32       40
tempo   100 ──── 105 ──── 110 ──── 115 ─ 130 ──── 135 ──── 140
                                         ↑        ↑
                                 the user sets 130  the step stays on beat 32: 130 + 5
```

### 9.3 Mute bars/beats

These are the fields of `Preset.mute` (`MuteSpec`), and of the `mute` object of the `.metronomy`
file with the same names ([METRONOMY-FILE §3](../../docs/METRONOMY-FILE.md#3-fields)), and of the CLI's
`.tickwave` file ([TICKWAVE-FILE §3](../cli/TICKWAVE-FILE.md#3-fields)); `seed` is not saved.

| Property | Description | Type | Default | Range | Requirements | Applies at | In tickwave | Implemented |
|---|---|---|---|---|---|---|---|---|
| `enabled` | Mute bars/beats switch | Bool | `false` | — | ST-5, ST-7 to ST-9 | Turning it on: next bar or beat. Turning it off: next click | Yes | Yes (`setMute`) |
| `regularBars` | Silences M bars out of every N played | Active; play N bars and silence M | Off; 3 and 1 | N and M: 1 – 99 | ST-7 | Bar | Yes | Yes |
| `randomBars` | Silences bars at random with a percentage that can grow | Active; percentage; `increaseOverSeconds` | Off; 20 %; Off | Percentage: 5 – 95 %, in steps of 5; `increaseOverSeconds`: 0 (Off), 30, 60, 120, 300 | ST-8 | Bar | Yes | Yes |
| `randomBeats` | Silences beats at random with a percentage that can grow | Active; percentage; `increaseOverSeconds` | Off; 20 %; Off | Like `randomBars` | ST-9 | Beat | Yes | Yes |
| `seed` | Seed of the randomness of `randomBars` and `randomBeats`: with the same seed the same bars and beats are always silenced | `uint64`, optional | Empty: tickwave generates one on each `play()` | Any `uint64` | TESTING §2.4 | `play()`; given while playing, from the next bar or beat | Yes | Yes (`getMuteSeed`) |

Mute bars/beats rules (ENGINE §9, [ADR-0025](../../docs/adr/0025-mute-one-seed-a-die-per-number.md)):

- The three modes combine and a click is silent if any of them silences it. A silenced beat also silences its subdivisions.
- **`regularBars`** starts its cycle at bar 1, and again at the bar where a change comes in when it is turned on or N or M change, playing its N bars first. A rhythm change does not restart it.
- **`randomBars` and `randomBeats`** roll a die at the start of each bar or beat. Bars and beats are numbered from bar 1, without the count-in; beats in a row, without going back to 0 on each bar. The die mixes the seed, the mode (bars or beats), the preset (the mark's `preset`: 1 after `play()` and one more for each preset started within the run, so it does not repeat its beginning, §7.1) and the number, and gives 0 to 9999, always the same for the same four. It silences if the result is below the probability in force, in hundredths of a point: 20 % is 2000. The two dice are independent: one mode never changes what the other silences. It keeps no state and allocates no memory.
- **`increaseOverSeconds`** raises the percentage from 0 % over that played time, measured in played frames from where the rise starts: bar 1, or the bar or beat where the mode is turned on or its `increaseOverSeconds` changes. Changing only the percentage does not restart it: it carries on where it was, towards the new percentage. Example: `randomBars` at 20 % with 2 minutes, turned on at minute 5 of the run: 0 % at 5, 10 % at 6 and 20 % at 7.
- **The seed:** a `setMute()` without a seed while playing keeps the run's seed, so moving a slider never re-draws. With a seed, it is used from the next bar or beat and on every `play()` afterwards, until a `setMute()` without one. `getMuteSeed()` also returns it after `stop()`.
- **Changes while playing:** turning on or changing a value applies at the next bar (`regularBars`, `randomBars`) or the next beat (`randomBeats`); turning Mute bars/beats off, or unticking the mode that is silencing what plays, at the next click.
- Only the sound is silenced: the position, the timer and the speed trainer carry on, and with them the render's lights and counters. The flash and the vibration go quiet with the sound (the `muted` field of the marks, §10). The count-in is never silenced.

---

## 10. Marks: what the engine says about its sound

They are the only thing the engine publishes while it plays (ENGINE §3,
[ADR-0021](../../docs/adr/0021-sound-only-engine.md)). A mark says: *from this frame on, this
plays*. One is written each time that changes, at the frame where the change takes effect: at start,
on reaching bar 1 after the count-in, when the tempo or the rhythm changes (also with a scheduled
step of the speed trainer, §9.1), when Mute
bars/beats starts or stops silencing, on a pause, on resuming, when another preset starts (§7.1)
and at the end, with `stop()` or with the timer. And between two clicks, when the engine takes a
change that makes the next click sound later than the tempo in force would reach it: that mark
holds the position before the click (`holdTick`, C20).

| Field | Type | What it says | What the render uses it for | In tickwave | Implemented |
|---|---|---|---|---|---|
| `frame` | Long, frames | First frame at which it holds. Counted from `play()`, all of them, also those of the pause: it is the count the output reports as heard | Picking the mark that holds for the frame being heard | Yes | Yes |
| `state` | `Playing` / `Paused` / `Ended` | Whether the position moves (§7) | The screen state (UI-SPEC §3) | Yes | Yes |
| `microBpm` | Long, micro-BPM | Tempo from that frame | Moving the position; the BPM reading while the speed trainer moves it | Yes | Yes |
| `pattern` | `Pattern` | Rhythm from that frame | Lights, grid, flash, vibration | Yes | Yes |
| `tick` | Long, ticks | Position at that frame, from the first beat of bar 1; negative during the count-in | Everything that moves; what is left of the count-in (TM-5) | Yes | Yes |
| `bar`, `barTick` | Long | Bar `bar` (0 is bar 1) starts at tick `barTick` | Bar and Beat (TM-8) | Yes | Yes |
| `countInBar` | Int | Beats between two accents of the count-in; 0 if there is none | The count-in in bars: 4.4 … 1.1 (TM-5) | Yes | Yes |
| `playedFrames` | Long, frames | Played frames of the preset up to that frame (§8) | The elapsed time and what is kept after stopping (TM-4, TM-9) | Yes | Yes |
| `muted` | Bool | Whether Mute bars/beats silences the bar or beat that starts at that frame (§9) | Giving no flash or vibration on what does not sound | Yes | Yes |
| `preset` | Int | 1 after `play()`, one more for each preset started within the run (§7.1) | In the mark of the frame being heard, the preset playing; in the newest, that the preset has already started | Yes | Yes |
| `runPlayedFrames` | Long, frames | Frames played in the whole run up to that frame (§8) | The setlist time (TM-7) | Yes | Yes |
| `holdTick` | Long, ticks | The position stays before this tick while the mark holds: the next cell of `pattern` after the last click, when a change taken since makes the next click sound later than `microBpm` would reach it. `kNoHold` otherwise. Counted like `tick` | Not lighting, flashing or vibrating for a cell before it sounds (C20) | Yes | Yes |

Rules:

- The position of a mark is absolute, never a step from the previous one. Losing a mark only
  misleads the reader until the next one.
- The audio thread writes them into a fixed ring, without allocating memory or waiting on a lock.
  They are read whole, from any thread.
- The ring keeps 64 marks (`kMaxMarks`). With the ring full, the new mark is written over the
  oldest: the audio thread never waits for room and never drops the new one.
- `marks(out, max)` copies the newest ones, at most `max`, from oldest to newest, and
  returns how many.
- **A change that moves the next click later is said at once** (C20). A slower tempo or tempo %,
  a step of the speed trainer down, or a rhythm with fewer cells applies at the next click, which
  then sounds later than the tempo in force would reach it. In the block where the engine takes
  the change, or at the click before a step, it writes a mark with `holdTick`, and the position
  waits before that click. The click writes its own mark, also when the change was withdrawn
  before it. One such mark between two clicks, however many changes come; none for a faster
  one, whose click comes before the position.
- Nothing for the screen: no counters, no formatted times, no remaining count-in, no button
  state.

Visuals and haptics are not the engine's: the latency offset (EN-5), the animation limit
(VI-3), the flash (VI-4) and the vibration (SN-8). The render works them out from the position
`tickwave_sync` gives at the frame being heard (§10.1, ENGINE §7). Their preferences are in
PREFERENCES and in DATA-FORMAT §3.

### 10.1 Where the music is at a frame: `tickwave_sync` ([ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md))

**Exists**, with its tests (`tests/SyncAloneTest.cpp`, `tests/SyncTest.cpp`). A library of its own
beside the engine, as `tickwave_ogg` is: target `tickwave_sync`, header `include/tickwave/Sync.hpp`,
source `src/Sync.cpp`. It reads marks and answers where the music is at a frame. It makes no sound,
starts no thread, holds no state, reads no clock and allocates nothing, and it needs nothing of the
engine but its headers: `SyncAloneTest` links it without the engine. The `Metronome` does not use
it.

| Function | What it does |
|---|---|
| `markAt(marks, count, frame)` | The mark that holds for `frame`: the newest one not after it, from marks oldest first as `marks()` copies them; `nullptr` if there is none |
| `positionAt(mark, frame, sampleRate)` | Where the music is at `frame`, from that mark: a `Position` |

`Position`:

| Field | What it says |
|---|---|
| `state` | That of the mark; the position moves only while `Playing` |
| `tick` | The last tick whose frame has been reached, from the first beat of bar 1: the clicks up to it have sounded. Negative in a count-in |
| `bar`, `beat`, `cell` | Where `tick` is, from 0. From bar 1 on, bar 0 is bar 1. In a count-in `bar` is negative, −1 being the last bar before bar 1, and `cell` is 0; a count-in in beats has no bars, so each of its beats is a bar of one beat |
| `beatTick`, `cellTick` | Where that beat and that cell start; a new `cellTick` is the next click |
| `sounds` | What that cell plays (`Pattern::kAccentBit`, `kBeatBit`, `kSubdivisionBit`); 0 for a silent cell. A count-in plays an accent on the first beat of each of its bars, and beats otherwise |
| `muted` | Whether Mute bars/beats silences it |
| `microBpm` | The tempo |
| `playedFrames`, `runPlayedFrames` | The frames played inside bars up to that frame, of the preset and of the run |
| `preset` | The preset sounding |

Rules:

- `tick` is the exact inverse of `ticksToFrames`: the largest tick whose frame, worked out as the
  engine works it out, is not after the frame asked for, in 64-bit integers with the product in 128
  bits (`src/MulDiv.hpp`, shared with the engine). From a mark where the tempo began (the start of a
  preset, a change of tempo) every click comes out on its own frame exactly; from a mark written at
  another click (a change of rhythm, bar 1, Mute bars/beats) at most one frame early; from a mark
  written between clicks (a resume) at most one frame late.
- A count-in's beats come out with no division of a negative number left to the reader: `bar` and
  `beat` as above.
- From the count-in's own mark past bar 1, as for a reader that has not yet read the mark of bar 1,
  the bars of the pattern count from tick 0 and the frames played from bar 1.
- Nothing for the screen, as in §10: no formatted times, no remaining count-in, no counter reset, no
  colours. The app takes the latency offset (EN-5) off the frame before asking.
- Android calls it through JNI, iOS through the C functions over tickwave, and the web loads it on the
  page as a WebAssembly module of its own, built with the worklet's tickwave. The C functions come with
  each platform's bridge.
- A mark with `holdTick` keeps the position before it: after a slower tempo, a step down or fewer
  cells, nothing moves on before the next click sounds, and the frames played go on (C20).
- `kTicksPerBeat` is public, in `Mark.hpp`, since a mark's ticks are read with it; `Pattern`'s default
  constructor is in its header, so that a `Mark` can be made from the headers alone.

---

## 11. External controls (the app)

The notification, pedals, keys, MIDI and orientation belong to the app and do not change what
plays. Their preferences are in PREFERENCES §4 to §6 and in DATA-FORMAT §3.

What reaches the engine are their actions (DATA-FORMAT §3.1), which the app turns into calls:
`PLAY_STOP` into `play()` or `stop()`; `TEMPO_UP_1`, `TEMPO_UP_5`, `TEMPO_DOWN_1` and
`TEMPO_DOWN_5` into `setTempo()`; `TAP_TEMPO` into `setTempo()`, with the tempo the app works out
from the taps (TP-6), and also into `play()` at the second tap if stopped and the preference asks
for it (TP-7); `MUTE`
into `masterVolume` at 0, or back to the volume it had (§5); and `PREVIOUS_ITEM` / `NEXT_ITEM`, in
live mode, into a preset change (`startPreset` with `At::EndOfBar`, §7.1). The engine does not
know where they come from (PREFERENCES §5).

Tap tempo belongs to the app: it measures the taps with the event time, and the engine does not
use wall clocks (R1, §16). A tap while playing changes only the tempo, at the next click
(ADR-0043); realigning the beat with the taps (TP-8) was dropped (C16).

---

## 12. Diagnostics

No engine property. Underruns belong to the output, and the app does not watch them: it never
suggests a bigger buffer, and the buffer changes only when the user changes it (ENGINE §6,
PREFERENCES *Audio buffer*, [ADR-0048](../../docs/adr/0048-no-dropout-warning-minimum-buffer-everywhere.md)). Only the tests count them, where Oboe
counts them (with AAudio; not with OpenSL ES, on Android 8.0).

---

## 13. Methods

What is asked of the library today. A setter changes a property: only its signature and what it
does with an invalid value go here. The default value, the range and when it applies are in the
property's row. The properties `tickwave` does not have yet will get their method when they are
implemented.

**Names.** So that what reads and what does something can be told apart at a glance: what changes
a value starts with `set` (`setTempo`), what reads it with `get` (`getTempo`) and a yes-or-no
question with `is` (`isPaused`). Actions are a verb (`play`, `render`, `mixClick`), and a
conversion that does not read the object says what it turns into what (`ticksToFrames`).

### 13.1 `Metronome`

It is created with no arguments, with 120 BPM, the rhythm `[a, b, b, b]` and the default sound,
and it cannot be copied. The `ClickLibrary` is prepared by `setSound()` and put into use by
`play()` (ADR-0028).

**Setters**

| Method | Property | With an invalid value |
|---|---|---|
| `setTempo(int64)` | `tempo` (§3), in micro-BPM: `setTempo(bpm(78))`, or `setTempo(123300000)` for 123.3 BPM | Returns `false` and changes nothing |
| `setTempoPercent(int)` | `tempoPercent` (§3) | Returns `false` and changes nothing |
| `setPattern(Pattern)` | `pattern` (§4). Copies the rhythm | There is none: `Pattern::parse` already validated the rhythm (§13.2) |
| `setSound(SoundSet)` | The sound (§5, §5.2). Prepares it right away (pitch, rate, cut and all its lengths, ADR-0037) and it plays at the next `play()`. It can be called from the loading thread, also at the same time as `play()` (§13.4) | Throws `std::invalid_argument` and changes nothing (§13.3) |
| `setSound(SoundSet, span<const uint8_t> saved)` | Like `setSound(SoundSet)`, but uses `saved`, the bytes of an earlier `savePrepared()`, if they came from that same sound and are whole, without preparing anything, and returns `true`. Otherwise it prepares and returns `false` (§5.2, [ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)) | Throws `std::invalid_argument` if the sound is not valid, like `setSound()`. Bad bytes do not throw: it returns `false` |
| `savePrepared()` | `std::vector<uint8_t>`: the last sound `setSound()` prepared, with all its lengths, for the app to keep (§5.2, [ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)) | Takes no values |
| `setCountIn(CountInUnit, int)` | `countIn` (§7): the unit (`CountInUnit::Bars` or `Beats`) and the length. Turns it on | Returns `false` and changes nothing |
| `setCountIn(bool)` | `countIn.enabled` (§7). Turns it off or on without changing the unit or the length | — |
| `setTempoAt(int64 tempo, int64 beat)` | `scheduledTempo` (§9.1) | Returns `false` and changes nothing if the tempo is out of range, nothing is playing or paused, or the beat has already been reached |
| `cancelTempoAt()` | Clears `scheduledTempo` (§9.1) | — |
| `setMasterVolume(int)` | `masterVolume` (§5), 0 – 150 | Returns `false` and changes nothing |
| `setMixerFader(ClickType, int)` | `mixerFader` of that click type (§5), 0 – 150 | Returns `false` and changes nothing |
| `setTimer(const Timer&)` | `timer` (§8). Applies at the next `play()` | Returns `false` and changes nothing if `bars` is not between 1 and 9999 or `seconds` between 0 and 5999 |
| `setMute(const MuteSpec&)` | All of Mute bars/beats (§9.3): `enabled`, `regularBars`, `randomBars`, `randomBeats` and `seed`. Replaces everything: what is not filled in goes back to its default, so the app always sends its full copy | Returns `false` and changes nothing if N or M is not between 1 and 99, a percentage is not between 5 and 95 or not a multiple of 5, or `increaseOverSeconds` is not 0, 30, 60, 120 or 300 |

**Presets** (§7.1, ADR-0020)

| Method | What it does | With an invalid value |
|---|---|---|
| `startPreset(const Preset&, At)` | Starts another preset from its beginning, without stopping, at the moment `At`: `EndOfBar`, `EndOfPreset` or `Now`. When stopped, sets the preset the next `play()` starts | Returns `false` and changes nothing if the preset's tempo, count-in, timer or Mute bars/beats is out of range |
| `cancelPending()` | Withdraws the waiting preset, whatever its `At`. With no preset waiting, or when stopped, it does nothing. A preset that has already started stays | Takes no values |

- `tickwave::bpm(n)` gives *n* BPM in micro-BPM: `bpm(120)` is `120 000 000`.
- If a setter is called several times before it applies, the last value wins.

**Reads.** They return the last thing asked for, with a setter or with `startPreset` (§7.1), which
may not be playing yet.

| Method | Returns |
|---|---|
| `getTempo()` | `int64`, in micro-BPM: the tempo asked for, without the percentage |
| `getTempoPercent()` | `int`: the percentage asked for |
| `getTempoAfterPercent()` | `int64`, in micro-BPM: the tempo with the percentage (§3) |
| `getPattern()` | `const Pattern&` |
| `getSound()` | `SoundSet`: the last one `setSound()` prepared. A copy, because `setSound()` can change it from another thread |
| `getMasterVolume()` | `int`: the master volume asked for |
| `getMixerFader(ClickType)` | `int`: the fader of that click type asked for |
| `getMuteSeed()` | `std::optional<uint64_t>`: the Mute bars/beats seed in use, given or generated, also after `stop()`; empty before the first `play()`, because 0 is a valid seed (§9.3) |
| `marks(Mark*, size_t max)` | `size_t`: copies the newest marks into the array, at most `max` and `kMaxMarks`, from oldest to newest, and returns how many (§10). From any thread; each copied mark is whole |

**Transport**

| Method | What it does | Requirements | Applies at |
|---|---|---|---|
| `play()` | Puts into use the sound `setSound()` prepared and starts from the first beat, or from the count-in if it is on. Always from the beginning, also when paused | EN-6 | Immediate |
| `pause()` | Freezes the position: the clicks that were sounding finish and nothing new plays. Does nothing if stopped | EN-7, TM-6 | Immediate; the pause does not move the timer forward |
| `resume()` | Carries on from where the pause left off, without adding a count-in. Does nothing if not paused | EN-7, TM-6 | Immediate |
| `stop()` | Ends the run: drops the pending preset, the tempo step and the clicks still sounding, and writes an `Ended` mark. Silence until the next `play()` | — | Immediate |
| `isRunning()` | `true` between `play()` and `stop()` or the end of the timer, also when paused | — | Read |
| `isPaused()` | `true` between `pause()` and `resume()`, `play()` or `stop()` | — | Read |

The rules for pause and count-in are in §7.

**Preview** (§5.1, ADR-0023)

| Method | What it does | With an invalid value |
|---|---|---|
| `preview(SoundSet, ClickType)` | With the metronome stopped, plays once the `type` sound of that `SoundSet`, right away, prepared as in `setSound()`. Does not change `getSound()`. It is safe while `render()` runs: if it is mixing, it waits at most one block (§5.1) | Returns `false` and does nothing if it is not stopped or if the sound is not valid (the same cases in which `setSound()` throws) |
| `previewSet(SoundSet)` | Like `preview`, but plays the accent, the beat and the subdivision, in that order, 250 ms apart (ADR-0023) | Same as `preview` |
| `isPreviewing()` | `true` while the test click still has samples to write. From any thread | — |

**Audio**

| Method | What it does |
|---|---|
| `render(float* dst, size_t frames)` | Audio thread. Overwrites `dst` with `frames` mono samples: the run's clicks and the preview's, through the faders, the master volume and the limiter. Accepts blocks of any size. Silence if stopped and not previewing |
| `ticksToFrames(ticks, microBpm, sampleRate)` | Static. Frame of a position `ticks` after the reference point, rounded down and exact (§1, *Precision*) |

### 13.2 `Pattern`

The notation is in §4.1.

| Method | What it does |
|---|---|
| `Pattern::parse(text)` | Reads the notation. Throws `std::invalid_argument` if the text is not valid |
| `Pattern()` | Default rhythm: `[a, b, b, b]` |
| `getBeats()` | Number of beats in the bar |
| `getSubdivisions(beat)` | Number of clicks of that beat (1 if it is not a sublist) |
| `getSounds(beat, click)` | Sounds of that click as bits: `kAccentBit` (1), `kBeatBit` (2), `kSubdivisionBit` (4). `0` is silence |

`getSubdivisions` and `getSounds` do not check that the beat and the click exist in the rhythm.

### 13.3 `SoundSet`, `ClickSound`, `ClickLibrary` and `decodeOgg`

Decided in [ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md), with the cut of
each sound from [ADR-0029](../../docs/adr/0029-custom-sound-length-per-role-to-uncut.md), the pitch and
the ranges from [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md) and `load()`
from [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md). `SoundSet`, `ClickSound` and
`defaultSoundSet` are in `tickwave/SoundSet.hpp`. `ClickConfig`, the parameters of a synthesized
tone that `setSound()` took before, is gone.

**`SoundSet`** is the sound: what `setSound()`, `preview()` and `previewSet()` receive.

| Field | Type | Default | Constraint | Description | Property |
|---|---|---|---|---|---|
| `sampleRate` | `int` | `48000` | 1 – 192 000 | The output rate | `sampleRate` (§2) |
| `accent`, `beat`, `subdivision` | `ClickSound` | — | Each one valid (below) | The sound of each click type | `customSound`, `customAccentHz`… (§5) |

**`ClickSound`** is what plays on one click type.

| Field | Type | Default | Constraint | Description | Property |
|---|---|---|---|---|---|
| `sample` | `shared_ptr<const DecodedSound>` | — | Not null, not empty, with a rate | The decoded sound, shared and never copied | `customSound` (§5) |
| `hz` | `float` | `kC4Hz` (261.6256) | C1 – C7: 32.70 – 2 093.00 | The pitch; at `kC4Hz` it sounds as recorded, untouched. Changing it does not change the length | `customAccentHz`… (§5) |
| `gain` | `float` | `1.0` | none | Amplitude | `clickGain` (§5) |
| `lengthMs` | `float` | `0` | `0`, or 5 – 2 000 | The cut, with a fade; `0` = whole. If it is longer than the sound, it also plays whole | `customAccentLengthMs`… (§5) |

Written in one call, as in §5.2: `met.setSound({ .sampleRate = …, .accent = { .sample = …,
.hz = …, .lengthMs = … }, … })`. The fields go in this order; whatever is left out keeps its
default.

**`DecodedSound`** (`sampleRate`, the file's; `samples`, mono, one float per frame) is in its
own core header, `tickwave/DecodedSound.hpp`, so that the core receives it without
depending on `tickwave_ogg`. **Exists**; `OggDecoder.hpp` includes it.

**Constants** (`tickwave/PitchShift.hpp` holds the pitch ones): `kC4Hz` = 261.6256;
`kMinPitchHz` / `kMaxPitchHz` = `kC4Hz / 8` / `kC4Hz * 8` (C1 / C7, 32.70 / 2 093.00). In
`tickwave/SoundSet.hpp`: `kMinLengthMs` / `kMaxLengthMs` = 5 / 2 000 (the longest sound allowed,
ADR-0027); `kCutFadeMs` = 2; `kMinSampleRate` / `kMaxSampleRate` = 1 / 192 000; `kPrepareVersion`.

- `setSound()` throws `std::invalid_argument`, and `preview()` and `previewSet()` return `false`,
  if the output rate is not between 1 and 192 000, if a `sample` is null, empty or has no
  rate, if an `hz` is outside C1 – C7, or if a `lengthMs` is neither 0 nor between
  5 and 2 000.
- Gains **are not validated**: above `1.0`, the click can clip.
- `defaultSoundSet(sampleRate)` gives the default set: three synthesized clicks (§5.2).

**`ClickLibrary`** holds the three prepared sounds. The `Metronome` creates it; it does not change
after it is built, so it can be read from any thread. The gain of each sound is not in its samples:
the mixing functions apply it.

| Method | What it does |
|---|---|
| `ClickLibrary(SoundSet)` | Prepares the three sounds: pitch, resampling and cut, and each one in all its lengths (§5.2, ADR-0037). `versionFor(type, gap)` gives the longest one that fits in `gap` frames, `getVersionCount`, `getSamples(type, version)` and `getLength(type, version)` each one, and `mixClick(…, version, cut)` mixes it, fading it out from `cut`. Throws `std::invalid_argument` if the sound is not valid |
| `ClickLibrary(SoundSet, {libraries})` | The same, taking from those libraries what does not have to be done again (ADR-0031 item 3): a sound with the same sample, pitch, length and rate is shared; one with the same sample, pitch and rate is only cut again. The same sample, pitch and length in two roles is prepared once. `setSound()` and `preview()` pass it the last sound each prepared |
| `restore(SoundSet, bytes)` | Static. The library `save()` gave, if the bytes match `SoundSet` in every check of §5.2; `nullptr` otherwise. Never throws for bad bytes, and allocates nothing larger than they hold |
| `save()` | The bytes of every length of the three sounds (§5.2): `TWPS`, the format (1), the fingerprint, the output rate, the lengths and samples of each sound, little-endian, and a CRC-32 |
| `getGain(ClickType)` | The gain the `SoundSet` gives that sound |
| `getSamples(ClickType)` | Mono PCM of that click (`Accent`, `Beat` or `Subdivision`), already prepared |
| `getLength(ClickType)` | Number of samples of that click |
| `getSampleRate()` | Output rate |
| `mixInto(dst, dstFrames, dstOffset, type, gain)` | Adds the click into `dst` from `dstOffset`, scaled by its sound's gain and by `gain`. Trims whatever falls outside the block |
| `mixClick(dst, dstFrames, clickStart, type, gain)` | The same, but `clickStart` can be negative (the click started before the block) |
| `mixClick(…, version, cut, GainRamp)` | The same, with a gain that moves in a straight line along the block: the faders' ramp |

The mixing functions **add** the click into the buffer: they do not replace what was there.

**`shiftPitch`** (core, `tickwave/PitchShift.hpp`, [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)).
**Exists**, with its tests (`tests/PitchShiftTest.cpp`).
Signalsmith Stretch is copied as is into `third_party/signalsmith/` (three headers, MIT, with
its commit and its SHA-256 in that folder's README) and only `src/PitchShift.cpp` and
`src/FitLength.cpp` include it.

| Function | What it does |
|---|---|
| `shiftPitch(sound, hz)` | Returns the sound at `hz` instead of C4, with the same length, frame for frame: Knock at 523.25 Hz sounds an octave higher and still lasts 180 ms. At `kC4Hz` it returns it untouched. It allocates memory and takes a few milliseconds: it is called at load time, never on the audio thread. Throws `std::invalid_argument` if `hz` is out of range or the sound is empty or has no rate |

**`fitLength`** (core, `tickwave/FitLength.hpp`, [ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)).
**Exists**, with its tests (`tests/OneChannelTest.cpp`). It also includes Signalsmith Stretch.

| Function | What it does |
|---|---|
| `fitLength(sound, frames)` | Returns the sound `frames` long, without changing its pitch. If it is already that short, untouched. Otherwise, it leaves the first 12 ms as recorded and squeezes the rest in time with Signalsmith Stretch (30 ms blocks), joined with a 3 ms crossfade at the same loudness; below 32 ms, it cuts it. It ends with a fade of up to 4 ms, at 0. It allocates memory and takes a few milliseconds: it is called at load time, never on the audio thread. Throws `std::invalid_argument` if the sound is empty or has no rate, or `frames` is 0 |

**`decodeOgg`** and **`load`** (optional library `tickwave_ogg`, [ADR-0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md), [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).
Both **exist**, with their tests (`tests/OggDecoderTest.cpp`); `channels` is from ADR-0028 and
`load()` from ADR-0031.

| Function | What it does |
|---|---|
| `load(path)` | Reads a file from disk and does the same as `load(data, size)`. For the tests and for using tickwave on a computer. Also throws if the path cannot be read |
| `load(data, size)` | Decodes bytes already read, turns a stereo file into mono (`Channels::MixDown`) and returns a `shared_ptr<const DecodedSound>`, ready for `.sample`. On Android, with the bytes the app reads from the APK or from `filesDir/sounds/`. Throws where `decodeOgg` throws |
| `decodeOgg(data, size, channels = Channels::MonoOnly)` | Decodes a whole Ogg Vorbis file that is already in memory. Called at load time, never on the audio thread. Returns a `DecodedSound` at the file's rate. Throws `std::invalid_argument` if it is not Ogg Vorbis, if it is cut off in the headers or if it yields no samples. A file cut off inside the audio is not detected: it is decoded as far as it goes, and the sounds test catches it when comparing the length (TESTING §3). With `MonoOnly` it rejects a stereo file; with `Channels::MixDown` it turns it into mono with the average of the two channels (ADR-0028). More than two channels is always rejected |

### 13.4 Threads

| Who calls | Methods |
|---|---|
| Control thread (UI) | `setTempo`, `setTempoPercent`, `setPattern`, `setCountIn`, `setTimer`, `setMute`, `setTempoAt`, `cancelTempoAt`, `setMasterVolume`, `setMixerFader`, `startPreset`, `cancelPending`, `play`, `pause`, `resume`, `stop`, `preview`, `previewSet` and the reads |
| Loading thread (IO), or any other that is not the audio one | `setSound` ([ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)) and `savePrepared` ([ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)), and the functions `load`, `decodeOgg` and `shiftPitch` |
| Audio thread: the output's, which on Android is the Oboe callback ([ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) | `render` |
| Any thread | `marks`, `isPreviewing` |

- All setters, `setTempoAt`, `cancelTempoAt`, `startPreset`, `cancelPending`, `pause` and `resume`
  are safe while playing.
- The Mute bars/beats seed is generated in `play()`, on the control thread: `std::random_device`
  can take time, and the audio thread cannot wait.
- **`setSound()` can run at the same time as `play()`** (ADR-0031). It prepares the sound without
  touching what `play()` and `render()` read, and hands it over when done, with a lock that only
  `setSound()`, `preview()` and `play()` share, never `render()`. `play()` uses the last fully
  prepared sound. Two `setSound()` calls at once run one after the other, and the last one wins.
- `preview` and `previewSet` are safe even while `render()` is running: they wait at most one
  block for `render()` to let go of the preview sound (§5.1).
- **`play()` and `stop()` cannot run at the same time as `render()`.** If the UI calls them
  directly, they have to be sent to the audio thread.
- `render` does not allocate memory and does not wait on any lock (R2, §16). The settings reach it
  as a whole copy of the configuration, and the pending preset in another, each in two slots and an
  atomic index (ADR-0020): if the control thread is writing exactly the slot it reads,
  `render` keeps what it had and takes it on the next block (C14). The only allocation, the
  `ClickLibrary` with all its lengths, happens in `setSound()` and in `preview()`, off the audio
  thread. `render` never copies or releases a `shared_ptr` (§5.2). The master volume and the
  faders reach it in a third copy, the same way.

### 13.5 Example

```cpp
#include "tickwave/Metronome.hpp"
#include "tickwave/OggDecoder.hpp"                                 // load()

tickwave::Metronome met;
met.setSound({                                                     // on the loading thread, before play()
    .sampleRate  = 44100,
    .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 2 * tickwave::kC4Hz },  // an octave up
    .beat        = { .sample = tickwave::load("woodblock.ogg") },                         // as recorded
    .subdivision = { .sample = tickwave::load("beep.ogg"), .lengthMs = 120 },             // cut at 120 ms
});
met.setPattern(tickwave::Pattern::parse("[abc, [b,c,c], b, [b,s,c]]"));
met.setTempo(tickwave::bpm(96));
met.play();

// On the audio thread, on each block:
met.render(block, frames);

// In the UI, while it plays:
met.setTempo(tickwave::bpm(84));                                   // at the next click
met.setPattern(tickwave::Pattern::parse("[a, b, b]"));             // at the next click
met.pause();                                                       // stays where it is
met.resume();                                                      // carries on from there
met.startPreset({.pattern = tickwave::Pattern::parse("[a, b, b]"),
                 .tempo   = tickwave::bpm(120)},
                tickwave::At::EndOfBar);                           // another preset, at the end of the bar

// On any thread, to draw:
tickwave::Mark marks[tickwave::Metronome::kMaxMarks];
const std::size_t n = met.marks(marks, tickwave::Metronome::kMaxMarks);    // from oldest to newest
```

---

## 14. Traceability: engine requirements and the properties that meet them

| Requirement | Properties | In tickwave | Implemented |
|---|---|---|---|
| EN-1 Exact scheduling, no drift | `kTicksPerBeat`, `ticksToFrames`, `tempo` | Yes | Yes |
| EN-2 Low output latency | `sampleRate`: the engine writes at the native rate. The buffer and the Oboe callback belong to the output (§2, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) | Only `sampleRate`; the buffer and the latency belong to the output | Yes: `sampleRate` comes in the `SoundSet`; the output is not tickwave's |
| EN-3 Engine in C++, no allocations in the loop | Rules of `render` (in tickwave, no allocation) | Yes | Yes: engine in C++20 (ADR-0016) and `render` without allocation, with its test: 10 000 blocks with everything that can change, 0 allocations (`tests/AllocationTest.cpp`) |
| EN-4 Live changes without stopping or losing phase (except the sound) | `tempo`, `pattern` (C1); the sound at the next start (ADR-0018) | Yes | Yes: tempo and rhythm |
| EN-6 First beat whole | Start on the first frame; a recorded sound starts on its first frame, resampling does not move it (ADR-0028) and the pitch change moves it less than 2 ms (ADR-0030); the sound is prepared before `play()` (ADR-0031); `attackMs` in the default set | Yes | Yes |
| EN-7 Pause without double trigger | `pause()` (§13.1), `timerExpiryFrame` | Yes | Yes |
| TP-1 Tempo range | `tempo` (1 – 900 BPM). The ceiling of the Max BPM preference is applied by the app before calling `setTempo()` | Yes: the 1–900 range. Max BPM is the app's | Yes |
| TP-6 and TP-7 Tap tempo and tap-to-start | `tempo` (`setTempo()`), `play()` | No: the app works out the tempo from the taps and calls the engine (§11) | — |
| TP-9 Percentages | `tempoPercent`, `tempoAfterPercent`. The button values (TP-10) belong to the interface | Yes: the percentage. The buttons are the app's | Yes |
| ME-1 and ME-2 Beats and subdivisions | `beatsPerBar`, `clicksPerBeat`, `pattern` | Yes | Yes (ADR-0019) |
| ME-3 Model with no fixed time signature | `tempo` and `pattern` with no assumption about note values | Yes | Yes |
| ME-5 Accent per beat | `pattern`: the app writes the state of each beat with `a`, `b` or `s` | Yes | Partial: with `a`, `b` and `s` in the `pattern` |
| ME-6 Bar only audible through accents | A `pattern` rule | Yes | Yes |
| MO-3 Advanced grid | `soundsOfClick`, `pattern` | Yes | Yes (ADR-0019) |
| MO-4 Polyrhythm generator | `polyrhythmSpec` (in the app) | No: it is the app's | — |
| What is seen: VI-1 to VI-4, EN-5, TM-3, TM-8, TM-9, and on screen TM-4 and TM-5 | The marks (§10). The rest belongs to the render | Only the marks; the rest belongs to the render | Yes: the marks |
| VI-5 Silent mode | `masterVolume` at 0, set by the app (§5). `render()` keeps writing frames, so the render has something to follow | Yes: `masterVolume`. Muting is the app's | Yes |
| SN-1 Sound sets | `soundSet`, `sampleConversion`; the `SoundSet` (§5.2) | Yes: it receives the decoded sounds. The app reads the files (ADR-0028) | Yes |
| SN-2 Custom sound | `customSound`, `customAccentHz`, `customBeatHz`, `customSubdivisionHz`, `customAccentLengthMs`, `customBeatLengthMs`, `customSubdivisionLengthMs`, `pitchShift`, `sampleConversion`; the test click, with `preview` (§5.1) | Yes | Yes |
| SN-9 My sounds | `decodeOgg` with `Channels::MixDown` (§13.3). The files, the list and the limits (Ogg Vorbis, 1 MB, 2 s) are the app's | Only the decoding | Yes: `load()`, and `decodeOgg` with `Channels::MixDown` |
| SN-3 Mixer per click type | `mixerFader`; tapping a name, with `preview` (§5.1) | Yes | Yes |
| SN-4 Master volume up to 150 % | `masterVolume`, `limiter` | Yes | Yes |
| SN-5 Mute | `masterVolume` at 0, set by the app (§5) | Yes: `masterVolume`. Muting is the app's | Yes |
| SN-6 Panning | None: the output applies it when turning to stereo (§2). The test clicks are panned too, because they come out through `render()` (§5.1) | No: it is the output's | — |
| ST-1 to ST-4 Speed trainer | `scheduledTempo` (§9.1); in the app, `enabled`, `stepBpm`, `maximumTempoOn`, `maximumBpm`, `trigger`, `shape` (§9.2) | Only `scheduledTempo`; the rest is the app's (C18) | Yes: `setTempoAt`, `cancelTempoAt` |
| ST-7 to ST-9 Mute bars/beats | `enabled`, `regularBars`, `randomBars`, `randomBeats`, `seed`; `setMute()`, `getMuteSeed()` ([ADR-0025](../../docs/adr/0025-mute-one-seed-a-die-per-number.md)) | Yes | Yes |
| TM-1 and TM-2 Timer | `timer`, `timerExpiryFrame` | Yes | Yes |
| TM-4 Elapsed time | `playedFrames` (§8) | Yes: `playedFrames`. What is seen belongs to the render | Yes |
| TM-5 Count-in | `countIn` | Yes: the clicks. What is seen belongs to the render | Yes |
| TM-6 Pause | `pause()`, `resume()` (§13.1) | Yes | Yes |
| TM-7 Live mode: timer and times | `startPreset` with `At::EndOfPreset` (§7.1), `runPlayedFrames` (§8) | Yes: the preset change and the run's frames. What is seen belongs to the render | Yes |
| NF-1 Accuracy over 30 min at 1, 60, 300 and 900 BPM | `kTicksPerBeat`, `ticksToFrames` | Yes | Yes: 30 minutes at each of the four tempos, every click on its exact frame (`tests/TimingTest.cpp`) |
| NF-4 Stability in fragile cases (1 beat, extreme numbers) | Range validation | Yes | Partial |

---

## 15. Conflicts and pending decisions

These are the differences between the documentation and what is implemented in tickwave, or
gaps that have to be decided before implementing.

**C1. When tempo and pattern changes apply. Resolved (2026-11-05): next click.**
ENGINE §8 says that `beatsPerBar`, `clicksPerBeat` and the pattern change at the **next
bar**. You asked for the **next click**, and that is how it is implemented. According to
[docs/adr/README.md](../../docs/adr/README.md), a change of decision is recorded with a new ADR
that supersedes the previous one. Done: [ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md) supersedes the ENGINE §8 rule for rhythm. For tempo, [ADR-0043](../../docs/adr/0043-tempo-changes-at-next-click-from-last-click.md) does the same (2026-11-28, C17).

**C2. When sound changes apply. Resolved (2026-11-05): next start, [ADR-0018](../../docs/adr/0018-sound-changes-at-next-start.md). EN-4 amended: only BPM, time signature and subdivision change live.**
ENGINE §8 and PREFERENCES say that changing the sound (set or custom sound) applies at the
**next block**, and that the clicks that are sounding finish with the previous sound. In tickwave
it applies at the **next `play()`**. A change at the block would have required publishing a new
`ClickLibrary` without blocking the audio (ADR-0006).

**C3. Variable subdivisions per beat. Resolved (2026-11-05): flexible, [ADR-0019](../../docs/adr/0019-flexible-beat-cells.md).**
Each beat can have any number of clicks (1–16), and each click any combination of sounds, in any position. Clicks/beat sets every beat at once. The engine already did it this way; the change affects the documentation. New clicks sound as subdivision. Silencing a beat also silences all its clicks.
Before, DOMAIN and DATA-FORMAT required a rectangular grid. Now they describe it as decided.

**C4. Number of voices and voice stealing. Resolved (2026-11-27): a single channel, [ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md).**
ENGINE §5 set `MAX_VOICES = 16` with stealing of the oldest voice, TESTING §3 required that stealing
never lose an accent, and tickwave used 64 voices with no priority. Now one click sounds at a time,
with the version of each sound that ends before the next one: there is no stealing, and no click is
lost.

**C5. Output limiter. Resolved (2026-11-28): implemented.**
ENGINE §5 (`finish`: master gain and soft limiter) and TESTING §3 (150 % does not go past
±1.0) require it, and tickwave summed without limit. With the faders and the master volume at 150 %, a click can come out 2.25 times louder than its sample. Now, at the end of each block, the
master volume and then a soft limiter with no state and no delay: up to 0.9 (`kLimiterKnee`) it
leaves the output as it is; above it, it bends it along a tanh towards 1.0, never past it. Nothing
comes out late, and the block size does not change the result.

**C6. Default accent. Resolved (2026-11-13), [ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md).**
DATA-FORMAT set `custom_accent_hz` at 2 000 Hz, and tickwave used 1 500 Hz. Since ADR-0028, the
1 500 Hz belong to the synthesized default set, which is not the custom sound: the pitch of the
custom sound is passed by the app in the `SoundSet`. Since
[ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md) it is C4 by default
(`kC4Hz`, 261.63 Hz), the sound as recorded, for the three roles (DATA-FORMAT §3).

**C7. Count-in clicks. Resolved (2026-11-05): they do not follow the run's pattern.**
In bars, the first beat of each bar uses the accent and the rest the beat. In beats, all of them
use the beat (ENGINE §9). The global mute does silence them: it is `masterVolume` at 0, which applies
to the whole output (§5). The mixer does not (decided 2026-11-29): the faders of the accent and
the beat do not reach the count-in's clicks, so a fader at 0 % never takes the count-in away;
with the beat at 0 %, a count-in in beats would have been silent. Only the master volume, and
mute with it, applies to them (§7). `tests/MixTest.cpp` checks it.

**C8. Values the documentation does not define.**
They have to be decided before implementing:

- Nothing pending.

Decided (2026-11-12): the mixer faders start at 100 % (§5). On 2026-11-13 their range goes from 0 – 100 % to 0 – 150 %, like the master volume (§5, SN-3); the speed trainer, at
`stepBpm` 5 BPM and `maximumBpm` 135 BPM (§9.2), which are the app's (C18); and Mute bars/beats goes with N
and M from 1 to 99 and the percentage from 5 to 95 %, in steps of 5 (§9.3).

Three undefined values are no longer the engine's: the underrun threshold, the output's (ENGINE §6), since dropped with the warning (ADR-0048); the
length of the vibration pulses, the render's (PREFERENCES §8); and the window and the rejection of
extreme values in tap tempo, the app's (TP-6, TESTING §2.4).

**C9. Sound sets. Resolved (2026-11-13): [ADR-0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md) and [ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md).**
ENGINE §5 and SN-1 asked for three WAVs per set, generated by a script in the repository, and tickwave only
synthesized. Decided: the sets are Ogg Vorbis and `tickwave_ogg` decodes them (ADR-0026); the app
reads the files, decodes them and passes tickwave the three sounds in a `SoundSet`, which
`setSound()` prepares (ADR-0028, §5.2). The custom sound arrives the same way (ADR-0027). Since
[ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md), the pitch no longer goes in the
same step as the rate: first `shiftPitch`, which does not change the length, then the output
rate and then the cut. Implemented (2026-11-28).

**C10. Parts of the engine tickwave did not have. Resolved (2026-11-28).**
`setTempoAt` (§9.1), master volume, mixer, limiter and `preview` (§5.1) exist since 2026-11-28; the
timer, Mute bars/beats, the played frames, the marks and `startPreset` since 2026-11-24
(ADR-0020). The master volume and the limiter are at the end of `render()`, as `finish` is in
ENGINE §5.

The count-in already plays; what is seen of it belongs to the render. Output to the device is not
tickwave's: it is `:core:audio`, which receives the mono blocks from `render()`, turns them into stereo, takes them
to the speaker and knows which frame is being heard (ADR-0005, ADR-0021, ENGINE §6).

**C11. Engine language. Resolved (2026-11-05, ADR-0016).**
The engine is a C++17 library. ADR-0016 supersedes ADR-0001 (Kotlin). REQUIREMENTS EN-3, ENGINE.md,
TESTING.md, DOMAIN.md, README.md and ADRs 0005, 0006 and 0013 have been updated to match.
Changed (2026-11-13): C++20 instead of C++17, to write structs with names,
`{.tempo = bpm(74)}` (ADR-0016, amended).

**C12. Output backend on Android. Resolved (2026-11-13): Oboe with a callback, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md).**
ADR-0016 sets the engine in C++, but did not decide how the audio reaches the speaker from C++: AudioTrack via
JNI, or AAudio/Oboe. ADR-0001 ruled out Oboe on latency grounds, and the REQUIREMENTS MVP says «native Oboe
engine». Decided: Oboe, because the lowest latency on Android is one of the two reasons for ADR-0016, and
with a data callback, not with blocking writes: Oboe calls `render` on its own thread each time the
device needs a block, so tickwave has no thread of its own and `render` never waits (R2).
If the stream disconnects in the middle of a run (headphones or Bluetooth change), the output
opens another at the run's rate and Oboe converts if the new device runs at another one, so
tickwave never finds out; the next `play()` opens at the new device's native rate.
The frame being heard carries on where it was: the new stream counts from 0, and the output adds to it the
frames tickwave had reached when its first callback arrived. What the old stream had queued
is lost (about 32 ms with Balanced): a stumble, and then the beat carries on exact. And there is a fourth
buffer profile, Minimum (2 bursts), offered on every device since ADR-0048.

**C13. Shape of the engine: BarSchedule or Pattern. Resolved (2026-11-28): the `Pattern`, [ADR-0044](../../docs/adr/0044-engine-plays-the-pattern-from-the-last-tempo-change.md).**
DOMAIN §5 and ADR-0004 said the engine only understands a `BarSchedule` compiled off the audio thread.
tickwave reads the `Pattern` directly and works out the next click.
The arithmetic goes with the shape: ENGINE §4.2 to §4.4 placed each click from the start of its bar, with the
remainder carry of §4.3; tickwave places it from the last tempo change, with `ticksToFrames`
(§1, *Precision*). Both have an error of less than one sample that does not build up.
Decided: the engine plays the `Pattern`, as tickwave does; it works, and with it a change of rhythm
at the next click is simple. ADR-0044 supersedes the `BarSchedule` of ADR-0004 and DOMAIN §5 and the
per-bar arithmetic of ENGINE §4, and ENGINE §4, DOMAIN §5 and TESTING §2.1 to §2.3 now describe
tickwave. Nothing changes in tickwave but a new test, `tests/TimingTest.cpp`.

**C14. Freeing the configuration snapshots. Resolved (2026-11-24), [ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md).**
ADR-0006 and ENGINE §3 use an atomic reference to an immutable snapshot. The audio thread cannot
free the previous snapshot, so it has to be decided how it is freed (retire queue, double buffer or
another mechanism).
Decided: the snapshot is tickwave's. Each setter publishes the whole configuration, a value with
nothing on the heap (`Pattern` has a fixed size), in two slots and an atomic index, so there is
nothing to free. The rhythm's `std::mutex` and `try_lock` no longer exist.

**C15. Marks ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Resolved (2026-11-28): `tickwave_sync`, [ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md).**
The fields in §10 are the ones the render needs today. Decided (2026-11-24): the ring keeps 64
marks and a new one is written over the oldest; the marks also carry `preset` and
`runPlayedFrames` (ADR-0020). Decided (2026-11-28): tickwave gives the conversion of a mark and a
frame into a position, in a library of its own beside the engine, `tickwave_sync` (§10.1): one copy
for Android, iOS and the web, tested against `render` on the host. The engine's API does not
change, and nothing for the screen enters it. Decided (2026-11-11): the flash and the vibration go quiet with Mute bars/beats, so
the mark carries `muted`, because the random bars and beats are drawn inside tickwave.

**C16. Realigning with taps (TP-8). Resolved (2026-11-28): dropped.**
While playing, a tap was to move the phase so that the beat falls where it is tapped. The app
knows how to measure the taps and which frame is being heard, but the engine has no method to move the phase
without changing the tempo. Decided: TP-8 is dropped, and `TP-8` is a gap in REQUIREMENTS. While
playing the Tap tempo button is not on screen, so it was reached only by a pedal, a key or MIDI; a
tap is 20 to 30 ms off the beat it means; and a recording seldom keeps the metronome's exact
tempo, so the beat drifts away again after a few bars. It was P2. A tap while playing changes only
the tempo, with `setTempo()`, at the next click (ADR-0043), and tap-to-start (TP-7) starts at the
second tap, at once, with `setTempo()` and `play()`. Nothing changes in tickwave. Should it come
back, it is a new anchor at the same tempo (ADR-0044).

**C17. When a tempo change applies. Resolved (2026-11-28): tickwave's rule, [ADR-0043](../../docs/adr/0043-tempo-changes-at-next-click-from-last-click.md).**
§3 and tickwave place the next click at the new distance from the last one that sounded (decision
C1). ENGINE §8 asked to keep the phase: the position within the bar kept as a fraction. And
ADR-0017, which changed the rule for rhythm, said tempo kept the ENGINE §8 rule. The two
rules give different clicks: at 60 BPM, if the tempo goes to 120 BPM half a beat after the last
click, tickwave plays the next one at that moment and ENGINE §8, 0.25 s later. Decided: ENGINE
describes the engine, and the engine is tickwave, so tickwave's rule holds. ADR-0043 supersedes the
phase-preserving change of ENGINE §8 and the tempo line of ADR-0017; ENGINE §8, UI-SPEC and
REQUIREMENTS follow it. Nothing changes in tickwave.

**C18. The speed trainer, split between the engine and the app. Resolved (2026-11-12), [ADR-0022](../../docs/adr/0022-speed-trainer-split-app-engine.md).**
ENGINE §2 and §9 put the whole speed trainer in the engine. Now it is split like this (§9.1 and §9.2):

- **The app** decides **which** tempo plays and **when**: the ceiling, the step, how often, the direction,
  what happens when it is turned off and what happens when the user changes the tempo or the rhythm. It works out each step and
  schedules it one ahead.
- **The engine** makes sure each step falls **on the exact beat**: it receives it with
  `setTempoAt(tempo, beat)`, applies it on that beat even if the app's thread is running late, and
  writes the mark.

That way the app always knows the tempo that is playing, and the engine keeps the precision ENGINE §9 asks for.
With `setTempo()` alone, the app could not pick the click on which the change falls. ADR-0022 supersedes
that part of ENGINE §2 and §9, and ENGINE.md, ADR-0021, DOMAIN, DATA-FORMAT, TESTING and UI-SPEC already
reflect it.

**C19. Preview. Resolved (2026-11-12), [ADR-0023](../../docs/adr/0023-previews-only-while-stopped.md).**
Several screens play a test click, and panning has to apply to it too
(PREFERENCES *Panning*). No document said who played it or what happened with the
metronome playing. Decided:

- Opening Preferences or Sounds stops the metronome. Audio latency starts it again with its
  own button.
- Switching between the Metronome and Pattern tabs stops the metronome, in both directions.
- In the mixer, tapping a name only plays with the metronome stopped.
- tickwave plays the click with `preview(sound, type)` (§5.1, §13.1), only with the metronome
  stopped.
- The Play of the advanced grid is the normal `play()`: the grid and the Pattern tab use the
  same `pattern`, and a change applies at the next click.
- In the custom sound, each role has its ▶, which plays its sound with its pitch and its length
  ([ADR-0029](../../docs/adr/0029-custom-sound-length-per-role-to-uncut.md) took away the length's
  own ▶). While a slider is being dragged nothing plays.
- A new `preview` cuts the one playing, with no fade.
- The sound swap is done by the library, inside `preview()`, with two atomic flags (§5.1).
  For preview, that resolved what C14 had open for the snapshots. The
  same mechanism could lift from `play()` and `stop()` the rule of not running at the same time as
  `render()` (§13.4); it is not decided.

Settled since, so nothing is left open:

- Tapping a set in the list plays its three sounds in a row, 250 ms apart: `previewSet(sound)`,
  which spaces them in tickwave (§13.1, ADR-0023).
- The mixer click sounds right, with the master volume and the faders (C10), and a set is tried
  with its sounds in a `SoundSet` (C9).


**C20. A slower tempo, before its click. Resolved (2026-11-29): a mark that holds the position.**
A change of tempo applies at the next click, at the distance of the new tempo from the last click
(ADR-0043), and its mark is written at that click. Until then the mark before still held, and
`positionAt` ran on at the tempo before. Slowing down, the position therefore reached the next click
before it sounded. At 120 BPM, with the tempo set to 60 BPM just after a click at 1 s, the next click
sounds at 2 s; 120 BPM would have put it at 1.5 s. From 1.5 s to 2 s the position said it had
sounded: a light or a flash half a second early, and nothing new at 2 s, when it sounds. With a
larger drop it ran several beats ahead and jumped back: from 120 to 30 BPM it reached bar 2 before
beat 4 of bar 1 sounded. The same with the tempo %, the slider, a step of the speed trainer down,
and a change of rhythm to fewer cells. Faster is fine: the click comes before the position reaches
it. Decided: when the engine takes a change that moves the next click later, it writes a mark at
once, in the block where it takes it (for a step, at the click before), with `holdTick`, the next
cell of the pattern in force, and `positionAt` keeps the position before it until the click writes
its own mark (§10, §10.1). The engine's own position, for a pause or a stop, does not pass it
either. `tests/SyncTest.cpp` checks every frame: slower, much slower, in a count-in, fewer cells, a
step down, several changes before one click, a change withdrawn and a pause.

**C21. Putting in use a sound prepared elsewhere (the web). Pending.**
On the web the sound is prepared in a Web Worker, with a second copy of tickwave, which sends the
AudioWorklet the bytes of `savePrepared()` ([ADR-0040](../../docs/adr/0040-web-app-lit-typescript-tickwave-in-audioworklet.md)
item 4). The worklet's `Metronome` can take them only with `setSound(set, saved)` (§5.2), which
needs the `SoundSet`, decoded, to work out the fingerprint: in the worklet that costs the time of
several blocks, about 2.7 ms each. ADR-0040 asks tickwave for one more method before the web is
built: one that puts the bytes in use without the `SoundSet`, checking only that they are whole,
while the Worker checks the fingerprint. To decide with it: what `getSound()` returns then, with
no `SoundSet` in the worklet, and where `preview()` and `previewSet()` take their sound from.
Android and iOS prepare on a thread of the same process and need none of this.

---

## 16. Rules that are not properties

They are engine constraints. Any change has to meet them (ENGINE §1, §5 and §12):

- **R1.** Positions are computed in integers from an index. They never accumulate, never come from a wall clock and are never `Float`.
- **R2.** The render loop does not allocate memory, does not block and never waits: it runs inside the output's callback ([ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)).
- **R3.** A configuration is only published when everything it references is already loaded (ADR-0006, ENGINE §3).
- **R4.** A new change must have its application point defined in the table of ENGINE §8 (ENGINE §12).
  If it moves the tempo, the rhythm or the position, it writes its mark (ENGINE §3).
- **R5.** What is only seen or felt is not the engine's (ADR-0021).
