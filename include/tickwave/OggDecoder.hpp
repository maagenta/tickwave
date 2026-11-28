#ifndef TICKWAVE_OGG_DECODER_HPP
#define TICKWAVE_OGG_DECODER_HPP

#include <cstddef>
#include <memory>

#include "tickwave/DecodedSound.hpp"

namespace tickwave {

// What decodeOgg does with a file of two channels (ADR-0028 item 7).
enum class Channels {
    MonoOnly,  // rejects it: the sound sets must be mono, and their asset test keeps this
    MixDown,   // averages the two channels, for My sounds (ADR-0027)
};

// Decodes a whole Ogg Vorbis file that is already in memory.
//
// Part of the optional tickwave_ogg library, built on stb_vorbis
// (third_party/stb_vorbis). Metronome does not need it.
//
// Call it while loading, before play(): it allocates and takes time, so it must
// never run on the audio thread. The samples come out at the file's own rate,
// unconverted, and as long as the file says: the frames the encoder adds at the
// end are dropped. Lossy coding can put a peak slightly outside [-1, 1]; nothing
// is clamped.
//
// Throws std::invalid_argument if the bytes are not an Ogg Vorbis stream (a file
// cut inside its headers is not one), it decodes to no samples, it has more than
// two channels, or it has two and `channels` is MonoOnly. A file cut later, inside
// its audio, is not detected: it decodes as far as it goes. The sound asset test
// (metronomy TESTING §3) checks the lengths.
DecodedSound decodeOgg(const unsigned char* data, std::size_t size,
                       Channels channels = Channels::MonoOnly);

// Reads a sound for a SoundSet (ADR-0031): decodes the bytes, mixes a stereo file down to mono
// (Channels::MixDown), and returns it ready for ClickSound::sample, shared and never copied.
// On Android, with the bytes the app reads from the APK or from filesDir/sounds/.
// Throws std::invalid_argument where decodeOgg does.
std::shared_ptr<const DecodedSound> load(const unsigned char* data, std::size_t size);

// The same, for a file on disk: for the tests and for tickwave on a computer. Throws
// std::invalid_argument also if the path cannot be read.
std::shared_ptr<const DecodedSound> load(const char* path);

}  // namespace tickwave

#endif  // TICKWAVE_OGG_DECODER_HPP
