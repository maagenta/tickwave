#ifndef TICKWAVE_FIT_LENGTH_HPP
#define TICKWAVE_FIT_LENGTH_HPP

#include <cstddef>

#include "tickwave/DecodedSound.hpp"

namespace tickwave {

// Returns `sound` made `frames` long, so that it ends before a click that comes that soon
// (ADR-0037). The pitch does not change.
//
// - Already that short: returned untouched.
// - Long enough to work on: its first 12 ms, the attack, stay as they are, and the rest is
//   squeezed into what is left with Signalsmith Stretch (third_party/signalsmith), time only,
//   joined to the attack with a 3 ms crossfade. It decays as the whole sound did, only faster.
// - Too short for Signalsmith's 30 ms blocks, under 32 ms: cut.
// Either way it ends with a fade of at most 4 ms, so the last frame is 0.
//
// Allocates and takes a few milliseconds: call it while loading, never on the audio thread.
// Throws std::invalid_argument if the sound is empty or has no sample rate, or `frames` is 0.
DecodedSound fitLength(const DecodedSound& sound, std::size_t frames);

}  // namespace tickwave

#endif  // TICKWAVE_FIT_LENGTH_HPP
