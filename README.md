# tickwave

C++20 library for the app's metronome. It prepares the click sounds (accent, beat and
subdivision) from recorded sounds, with their pitch and their cut, and plays them as mono PCM
at the times of the tempo and the bar. Without sounds, it plays a few clicks synthesized in code.
The core (`tickwave`) only uses Signalsmith Stretch, copied into `third_party/`, to change the
pitch of a sound without changing its length (see *Changing the pitch*) and to shorten it without
cutting it off (see *One channel*). The optional piece
`tickwave_ogg` decodes OGG sounds with stb_vorbis, also copied into `third_party/` (see
*OGG sounds*). The optional piece `tickwave_sync` says where the music is in a frame, from
the marks (see *Where the music is*).

## Usage

The rhythm of a bar is written as a list. Each element is a beat (1 to 16 per
bar). Inside a beat, letters written together sound at the same time, and a sublist
divides the beat into equal parts:

```
[a, b, b, b]                  4 beats: accent, beat, beat, beat
[abc, abc, ab, ab, ac]        5 beats; each one sounds with several sounds at once
[a, [b,c,c], b, [b,s,c]]      4 beats; the 2nd and the 4th are divided into 3 clicks
```

Letters: `a` accent, `b` beat, `c` subdivision, `s` silence (alone, never mixed).
There is no automatic accent: what you write with `a` sounds as an accent.

```cpp
#include "tickwave/Metronome.hpp"

tickwave::Metronome met;                                  // 120 BPM, [a, b, b, b]
met.setPattern(tickwave::Pattern::parse("[a, [b,c,c], b, [b,s,c]]"));
met.setTempo(tickwave::bpm(78));                          // 1 to 900 beats per minute
met.play();                                               // takes the prepared sound and starts

// On the audio thread, in each block of `frames` samples:
met.render(block, frames);

met.pause();                                              // stays where it is
met.resume();                                             // goes on from there, no count-in
met.stop();
```

- `setTempo` (micro-BPM: `bpm(78)` is 78 BPM, from 1 to 900) and `setPattern` apply on the **next click**.
- `setTempo` accepts decimals: `setTempo(123300000)` is 123.3 BPM.
- `setTempoPercent` (10-200 %) scales the tempo for practice: `setTempo(bpm(137))` and
  `setTempoPercent(90)` sound at 123.3 BPM. It applies on the **next click**, and each tempo
  change is scaled again with the active percentage. `getTempoAfterPercent()` gives the tempo that
  sounds; it can go past the app's maximum, but not past 900 BPM.
- `setSound` takes the sound in a `SoundSet`: the output's sample rate and, for each kind of
  click, the decoded sound, its pitch, its gain and its cut
  ([ADR-0028](../docs/adr/0028-sound-reaches-tickwave-decoded.md),
  [ADR-0031](../docs/adr/0031-sound-loaded-and-prepared-ahead.md)). What is not set stays as
  recorded (`kC4Hz`), whole (`lengthMs = 0`) and with gain 1:

  ```cpp
  met.setSound({
      .sampleRate  = 48000,                                                          // the output's
      .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 523.25f },       // an octave up
      .beat        = { .sample = tickwave::load("woodblock.ogg"), .lengthMs = 60 },  // cut to 60 ms
      .subdivision = { .sample = tickwave::load("beep.ogg") },                       // as recorded
  });                                                                                // sounds on the next play()
  ```

  It prepares it at that moment: it changes the pitch (`shiftPitch`), moves it to the output's
  sample rate (a windowed sinc, which filters what would fold back) and cuts it with a 2 ms fade;
  then it makes all its lengths (see *One channel*). What has not changed since the last time is
  not done again. It is called from the loading thread, also while `play()` is being called, which
  takes the last sound that is fully prepared, so Play does not wait. An invalid sound throws
  `std::invalid_argument` and keeps the one that was there. Without `setSound()`, an emergency sound synthesized in code plays.
- `setCountIn` sets the count-in and applies on the next `play()`:
  `setCountIn(CountInUnit::Bars, 2)` or `setCountIn(CountInUnit::Beats, 4)`, from 1 to 99.
  `setCountIn(false)` turns it off and `setCountIn(true)` turns it on again with the same value.
  In bars the first beat of each bar is accented; in beats, none.
- `setTimer` sets the timer and applies on the next `play()`: `setTimer({.enabled =
  true, .bars = 16})` to stop after 16 bars, `setTimer({.enabled = true, .unit =
  tickwave::TimerUnit::Time, .seconds = 90})` after 1:30 played, at that exact frame. It counts
  from bar 1, without the count-in or the pauses.
- `setMute` sets the whole of Mute bars/beats: regular bars (play N, mute M) and random bars and
  beats, with a percentage that can grow from 0 % (*Increase over*). Muting a beat
  mutes its subdivisions; the count-in is never muted. With the same seed (`.seed`) the same ones
  are always muted; without it, tickwave draws one at each `play()`, and `getMuteSeed()` returns it.
- `play()` always starts from the beginning, also when paused. `pause()` freezes the
  position: the clicks that were sounding end and nothing new sounds. `resume()` goes on from there,
  with no count-in. `stop()` ends the session.
- `setMasterVolume(0..150)` is the master volume and `setMixerFader(type, 0..150)` the one of each
  kind of click. They apply in the next block, with a 5 ms ramp so that no
  click is heard. The app's mute is the volume at 0: `render()` goes on, and so do the marks.
  The count-in does not go through the faders, only through the master volume, so it is always heard:
  with the beat at 0 %, a count-in in beats sounds the same.
- If several sounds play at once, they are added. At the end of each block, a soft limiter keeps the
  output within ±1.0: below 0.9 it does nothing, and above it the curve bends toward 1.0 without passing it.
- `setTempoAt(tempo, beat)` is the speed trainer's step: the base tempo changes at the first click
  of that beat, counted from bar 1, as `setTempo()` does, and it writes its mark.
  `cancelTempoAt()` takes it back. The app decides which tempo and when; tickwave makes it fall on that beat
  ([ADR-0022](../docs/adr/0022-speed-trainer-split-app-engine.md)).
- `play()` and `stop()` cannot be called at the same time as `render()`; the settings, `startPreset`,
  `setTempoAt`, `pause()`, `resume()` and `preview()` can. `setSound()` and `savePrepared()` are called
  from any thread but the audio one. `marks()` and `isPreviewing()`, from any.

The complete reference of properties and methods is in [docs/PROPERTIES.md](docs/PROPERTIES.md)
(in Spanish, [docs/PROPERTIES-ES.md](docs/PROPERTIES-ES.md)).

## Preview

With the metronome stopped, `preview(sound, type)` makes one sound of a `SoundSet` play once,
to hear what is being adjusted, and `previewSet(sound)` the three in a row, 250 ms apart
([ADR-0023](../docs/adr/0023-previews-only-while-stopped.md)):

```cpp
tickwave::SoundSet trying = met.getSound();
trying.accent.hz = 600.0f;
met.preview(trying, tickwave::ClickType::Accent);  // sounds now; getSound() does not change
```

- It goes out through `render()`: the volume, the fader of its sound and the limiter affect it. While
  `isPreviewing()` is `true`, the output calls `render()` even if the metronome is stopped.
- While playing or paused it returns `false` and does nothing. A new one cuts the one that is sounding, and `play()`
  does too. It writes no marks.

## Presets within a session

In live mode, a setlist plays without stopping from one song to the next
([ADR-0020](../docs/adr/0020-live-mode-switches-presets-in-one-run.md)). `startPreset` starts
another preset from its beginning, with its count-in, at a musical moment, and its first click falls
exactly where the next first beat would have fallen:

```cpp
const tickwave::Preset slowBlues{
    .pattern = tickwave::Pattern::parse("[a, b, s, b]"),
    .tempo   = tickwave::bpm(74),
    .countIn = {.enabled = true, .n = 2},           // what is not set stays at its default
    .timer   = {.enabled = true, .bars = 12},
};

met.startPreset(slowBlues, tickwave::At::Now);       // stopped: what the next play() starts
met.play();
met.startPreset(funkGroove, tickwave::At::EndOfPreset);  // when the 12 bars are over
met.startPreset(funkGroove, tickwave::At::EndOfBar);     // ⏭: at the end of this bar
met.startPreset(encore, tickwave::At::Now);              // ⏭ again: now
met.cancelPending();                                     // takes back the one that waits: nothing starts
```

- There is only one pending preset: another `startPreset` replaces it, `cancelPending()` takes it
  back and `stop()` discards it. If there is none, `cancelPending()` does nothing. A preset that has
  already started is not undone.
- The tempo percentage and the sound do not belong to the preset: they stay as they were.
- A setting made while a preset is pending changes what sounds, not the preset that waits.

## Marks

tickwave only makes sound. What is seen is worked out by the app from the marks and the frame that is heard.
A mark says *from this frame, this sounds*: the tempo, the rhythm, the position, the frames played
and the preset. It is written when any of that changes, at the frame where it changes:

```cpp
tickwave::Mark marks[tickwave::Metronome::kMaxMarks];
const std::size_t n = met.marks(marks, tickwave::Metronome::kMaxMarks);  // from the oldest to the newest
```

The ring keeps 64 marks; when the ring is full, the new one is written over the oldest.

## Where the music is

`tickwave_sync` is a separate library ([ADR-0045](../docs/adr/0045-tickwave-sync-says-where-the-music-is.md)):
with the marks and the frame that is heard, which the output gives, it says which click is sounding. It makes no sound,
keeps nothing and does not need the engine, only its headers, so on the web the page loads it alone,
as a small WebAssembly.

```cpp
#include "tickwave/Sync.hpp"

if (const tickwave::Mark* mark = tickwave::markAt(marks, n, frameHeard)) {
    const tickwave::Position pos = tickwave::positionAt(*mark, frameHeard, sampleRate);
    // pos.bar, pos.beat, pos.cell: bar, beat and cell, from 0
    // pos.sounds: what that cell plays; pos.muted: whether Mute silences it
    // a new pos.cellTick is the next click
}
```

During the count-in `pos.bar` is negative: −1 is the last bar before bar 1. Each click
comes out less than one frame away from where the engine played it. What is shown (lights,
counters, times, the latency offset) is decided by the app. When the tempo goes down, the next click
sounds later: the engine says so at once with a mark that holds the position before that click
(`holdTick`), so nothing runs ahead (PROPERTIES C20).

```cmake
target_link_libraries(my_app PRIVATE tickwave tickwave_sync)
```

## One channel

One click sounds at a time: a new click cuts the one that was sounding
([ADR-0037](../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)). The sounds of one same
click, like an `abc` cell, sound together. So that a click is not cut off abruptly, `setSound()`
prepares each sound in several lengths, each half the one before, down to the shortest gap
possible (900 BPM with 16 clicks per beat: 4.2 ms). Each click sounds with the longest one that
ends before the next click that sounds:

```
Knock, 180 ms: versions of 180, 90, 45, 23, 11, 6 and 3 ms
 120 BPM, a click every 500 ms  →  sounds whole
 400 BPM, a click every 150 ms  →  the 90 ms one
 900 BPM, a click every 67 ms   →  the 45 ms one
```

- Each version leaves the first 12 ms, the strike, as recorded, and compresses the rest in
  time with Signalsmith Stretch, without changing the pitch (`fitLength`, in
  `tickwave/FitLength.hpp`). Below 32 ms there is no room for Signalsmith and it is cut.
  It always ends with a fade.
- A silence (`s`) does not shorten the click before it: the next click that sounds counts. A click
  that *Mute bars/beats* silences does count, because when the one before starts it is not yet known.
- If the next click arrives earlier than expected (a tempo or a rhythm changed after
  the click started, a preset with `At::Now`), the one that was sounding is faded out in 1.5 ms.
- The versions are in memory (RAM): all together, at most twice the whole sound.
  `render()` only picks one and copies it; it does not allocate memory.
- tickwave does not write to disk, but the app can keep the prepared sound between one launch
  and the next ([ADR-0038](../docs/adr/0038-prepared-sound-kept-between-launches.md)): `savePrepared()` gives it as bytes, and at launch
  `setSound(set, saved)` uses them if they came from that same sound, or prepares it again. The
  bytes carry a fingerprint (64-bit FNV-1a) of everything the preparation reads and of
  `kPrepareVersion`, and a CRC-32; bytes that are cut, damaged or from another sound never throw.

  ```cpp
  std::vector<std::uint8_t> saved = readFile(cache / "prepared.bin");  // empty if there is none
  if (!met.setSound(set, saved)) {                        // they were no good: prepared again
      writeFile(cache / "prepared.bin", met.savePrepared());
  }
  ```

## Changing the pitch

Each sound is treated as C4 (`kC4Hz`, 261.63 Hz): at that frequency it sounds as recorded.
`shiftPitch` sets it to another frequency, from C1 to C7, **without changing its length**
([ADR-0030](../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)):

```cpp
#include "tickwave/PitchShift.hpp"

// At load time (never on the audio thread): it takes a few milliseconds
tickwave::DecodedSound high = tickwave::shiftPitch(knock, 523.25f);     // an octave up
// high.samples.size() == knock.samples.size(): it still lasts the same
```

- It uses Signalsmith Stretch with 30 ms blocks, which keep the strike crisp: in the test, a click
  raised three octaves moves its attack by 0.38 ms.
- Upward the pitch is exact; downward, less so the lower it goes: up to 70 cents three
  octaves down.
- At `kC4Hz` it returns the sound untouched.
- The range goes from C1 to C7: `kMinPitchHz` (32.70 Hz) to `kMaxPitchHz` (2,093 Hz).
- Signalsmith Stretch: commits, SHA-256 and how to update it in
  [third_party/signalsmith/README.md](third_party/signalsmith/README.md).

## OGG sounds

The app's sound sets are Ogg Vorbis files
([ADR-0026](../docs/adr/0026-sound-sets-ogg-vorbis.md)). `tickwave_ogg` turns them into mono
samples, once, at load time:

```cpp
#include "tickwave/OggDecoder.hpp"

// At load time (never on the audio thread): file bytes → mono samples
tickwave::DecodedSound s = tickwave::decodeOgg(bytes.data(), bytes.size());
// s.sampleRate: the file's sample rate, not converted
// s.samples: one float per frame, as long as the file says
```

- It throws `std::invalid_argument` if it is not an OGG Vorbis, if it has more than two channels or if it is
  stereo. With `decodeOgg(data, size, tickwave::Channels::MixDown)` a stereo file comes out as the
  average of its two channels, for *My sounds*.
- A file cut inside the audio is not detected: it is decoded as far as it goes.
- It sounds like the original except for the loss of compression: in the test, the decoded click
  has the same length and starts at the same frame, with a correlation of 0.999.
- `load()` does in one step what the app needs: `load("knock.ogg")` reads the file, decodes it,
  turns it to mono if it is stereo and returns it ready for `.sample`. On Android, where
  the sounds are inside the APK and have no path, it is used with the bytes: `load(bytes, size)`
  ([ADR-0031](../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).
- stb_vorbis: version, commit and how to update it in
  [third_party/stb_vorbis/README.md](third_party/stb_vorbis/README.md).
- The recorded sounds that the app brings for the user's own sound are in `sounds/`, in two groups,
  named after what their id comes from: see [sounds/README.md](sounds/README.md). tickwave does not use them.

```cmake
target_link_libraries(my_app PRIVATE tickwave tickwave_ogg)
```

## Building and testing

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The terminal metronome has its own tests (the commands, the properties, the speed trainer and the
taps); they are built and run with the rest when the CLI is on, `cmake -S . -B build -DTICKWAVE_BUILD_CLI=ON`
([cli/README.md](cli/README.md)).

The tests that call from two threads (sound, preview, marks) are also run with
ThreadSanitizer, and all of them with AddressSanitizer and UBSan, in another folder:

```sh
cmake -S . -B build-tsan -DTICKWAVE_SANITIZE=thread && cmake --build build-tsan && ctest --test-dir build-tsan
cmake -S . -B build-asan -DTICKWAVE_SANITIZE=address,undefined && cmake --build build-asan && ctest --test-dir build-asan
```

## Note on the architecture

The main project decides that the audio engine is this C++20 library
([ADR-0016](../docs/adr/0016-cpp-audio-engine.md)). It replaces
[ADR-0001](../docs/adr/0001-pure-kotlin-audio-engine.md), which fixed an engine in Kotlin.
The engine's contract is in [ENGINE.md](../docs/ENGINE.md).

tickwave only makes sound ([ADR-0021](../docs/adr/0021-sound-only-engine.md)): it decides at which frame
each click sounds and writes it there. What is seen while playing (lights, counters, times, what
is left of the count-in) is worked out by the app from the frames that have sounded and from the marks
(see *Marks*). Where the music is at each frame is said by `tickwave_sync`, beside the engine (see *Where
the music is*).
