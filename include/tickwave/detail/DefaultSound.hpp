#ifndef TICKWAVE_DETAIL_DEFAULT_SOUND_HPP
#define TICKWAVE_DETAIL_DEFAULT_SOUND_HPP

// Not part of the API: the emergency sound, for tickwave and its tests.

#include "tickwave/SoundSet.hpp"

namespace tickwave::detail {

// The sound a Metronome plays until setSound() is called, so that it sounds with no files: three
// clicks synthesised at `sampleRate` (1 500, 1 000 and 750 Hz, 30 ms, a 1 ms rise), at gains 1.0,
// 0.7 and 0.45, as recorded and whole (ADR-0028 item 5).
SoundSet defaultSoundSet(int sampleRate = 48000);

}  // namespace tickwave::detail

#endif  // TICKWAVE_DETAIL_DEFAULT_SOUND_HPP
