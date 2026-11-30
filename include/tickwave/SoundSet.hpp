#ifndef TICKWAVE_SOUND_SET_HPP
#define TICKWAVE_SOUND_SET_HPP

#include "tickwave/DecodedSound.hpp"
#include "tickwave/PitchShift.hpp"

#include <cstdint>
#include <memory>

namespace tickwave {

// The cut of a sound (ADR-0029, ADR-0030): 0 plays it whole; otherwise 5 to 2 000 ms, the
// longest sound allowed (ADR-0027). The cut ends with a straight fade of kCutFadeMs down to 0.
constexpr float kMinLengthMs = 5.0f;
constexpr float kMaxLengthMs = 2000.0f;
constexpr float kCutFadeMs = 2.0f;

// The output rates a SoundSet can ask for.
constexpr int kMinSampleRate = 1;
constexpr int kMaxSampleRate = 192000;

// Raised whenever the same SoundSet would be prepared into different samples: a change to
// shiftPitch, the rate conversion, the cut, fitLength, Signalsmith Stretch or the rule of the
// lengths. Bytes kept by the app from another version are then prepared again (ADR-0038).
constexpr std::uint32_t kPrepareVersion = 1;

// What one click type plays (ADR-0028, ADR-0029). Write it with designated initializers: what is
// left out plays as recorded (kC4Hz), whole (0) and at gain 1.
struct ClickSound {
    std::shared_ptr<const DecodedSound> sample;  // never null; shared, never copied
    float hz = kC4Hz;       // kMinPitchHz–kMaxPitchHz; at kC4Hz it plays as recorded, untouched
    float gain = 1.0f;      // amplitude; not validated, so above 1.0 a click can clip
    float lengthMs = 0.0f;  // 0: whole; kMinLengthMs–kMaxLengthMs: cut there, with a fade
};

// The sound of a run: the output's rate and what each click type plays. setSound(), preview()
// and previewSet() take it.
//
//   met.setSound({
//       .sampleRate  = 48000,
//       .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 523.25f },
//       .beat        = { .sample = tickwave::load("woodblock.ogg"), .lengthMs = 60 },
//       .subdivision = { .sample = tickwave::load("beep.ogg") },
//   });
struct SoundSet {
    int sampleRate = 48000;  // the output's rate, kMinSampleRate–kMaxSampleRate
    ClickSound accent;
    ClickSound beat;
    ClickSound subdivision;
};

// The sound a Metronome plays until setSound() is called, so that it sounds with no files: three
// clicks synthesised at `sampleRate` (1 500, 1 000 and 750 Hz, 30 ms, a 1 ms rise), at gains 1.0,
// 0.7 and 0.45, as recorded and whole (ADR-0028 item 5).
SoundSet defaultSoundSet(int sampleRate = 48000);

}  // namespace tickwave

#endif  // TICKWAVE_SOUND_SET_HPP
