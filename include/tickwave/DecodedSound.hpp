#ifndef TICKWAVE_DECODED_SOUND_HPP
#define TICKWAVE_DECODED_SOUND_HPP

#include <vector>

namespace tickwave {

// One recorded sound, mono, ready to play or to process.
struct DecodedSound {
    int sampleRate = 0;          // frames per second, as stored in the file
    std::vector<float> samples;  // mono PCM, one float per frame
};

}  // namespace tickwave

#endif  // TICKWAVE_DECODED_SOUND_HPP
