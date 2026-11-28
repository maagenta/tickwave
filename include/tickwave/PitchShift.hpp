#ifndef TICKWAVE_PITCH_SHIFT_HPP
#define TICKWAVE_PITCH_SHIFT_HPP

#include "tickwave/DecodedSound.hpp"

namespace tickwave {

constexpr float kC4Hz = 261.6256f;   // every sound is treated as C4: at this pitch it plays as recorded

// Three octaves each way from C4 (ADR-0030): C1, 32.70 Hz, to C7, 2 093.00 Hz.
constexpr float kMinPitchHz = kC4Hz / 8.0f;
constexpr float kMaxPitchHz = kC4Hz * 8.0f;

// Plays `sound` at `hz` instead of C4, keeping its length to the frame.
//
// An octave up (523.25 Hz) sounds an octave higher and lasts exactly as long as the recording.
// Built on Signalsmith Stretch (third_party/signalsmith), with 30 ms blocks, which keep the
// attack of a click sharp. At kC4Hz the sound comes back untouched. Going up it is exact within
// 3 cents; going down less so, the lower it ends: up to 70 cents three octaves down.
//
// Allocates and takes a few milliseconds: call it while loading, never on the audio thread.
// Throws std::invalid_argument if `hz` is outside kMinPitchHz–kMaxPitchHz, or the sound is
// empty or has no sample rate.
DecodedSound shiftPitch(const DecodedSound& sound, float hz);

}  // namespace tickwave

#endif  // TICKWAVE_PITCH_SHIFT_HPP
