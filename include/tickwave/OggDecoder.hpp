#ifndef TICKWAVE_OGG_DECODER_HPP
#define TICKWAVE_OGG_DECODER_HPP

#include <cstddef>

#include "tickwave/DecodedSound.hpp"

namespace tickwave {

// Decodes a whole Ogg Vorbis file that is already in memory.
//
// Part of the optional tickwave_ogg library, built on stb_vorbis
// (third_party/stb_vorbis). Metronome does not need it.
//
// Call it while loading, before play(): it allocates and takes time, so it must
// never run on the audio thread. The file must be mono. The samples come out at
// the file's own rate, unconverted, and as long as the file says: the frames the
// encoder adds at the end are dropped. Lossy coding can put a peak slightly
// outside [-1, 1]; nothing is clamped.
//
// Throws std::invalid_argument if the bytes are not an Ogg Vorbis stream (a file
// cut inside its headers is not one), the sound is not mono, or it decodes to no
// samples. A file cut later, inside its audio, is not detected: it decodes as far
// as it goes. The sound asset test (metronomy TESTING §3) checks the lengths.
DecodedSound decodeOgg(const unsigned char* data, std::size_t size);

}  // namespace tickwave

#endif  // TICKWAVE_OGG_DECODER_HPP
