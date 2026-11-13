#include "tickwave/OggDecoder.hpp"

#include <climits>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

// Only the declarations: the code is compiled once, in the stb_vorbis target.
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

namespace tickwave {

namespace {

struct VorbisCloser {
    void operator()(stb_vorbis* v) const noexcept { stb_vorbis_close(v); }
};
using VorbisHandle = std::unique_ptr<stb_vorbis, VorbisCloser>;

constexpr int kChunkFrames = 4096;

}  // namespace

DecodedSound decodeOgg(const unsigned char* data, std::size_t size) {
    if (data == nullptr || size == 0) {
        throw std::invalid_argument("decodeOgg: no data");
    }
    if (size > static_cast<std::size_t>(INT_MAX)) {
        throw std::invalid_argument("decodeOgg: file too large");
    }

    int error = 0;
    VorbisHandle vorbis(stb_vorbis_open_memory(data, static_cast<int>(size), &error, nullptr));
    if (!vorbis) {
        throw std::invalid_argument("decodeOgg: not an Ogg Vorbis stream");
    }
    const stb_vorbis_info info = stb_vorbis_get_info(vorbis.get());
    if (info.channels != 1) {
        throw std::invalid_argument("decodeOgg: the sound must be mono");
    }

    DecodedSound sound;
    sound.sampleRate = static_cast<int>(info.sample_rate);
    // The length the file declares (0 if it does not say): one allocation for the whole sound.
    sound.samples.reserve(stb_vorbis_stream_length_in_samples(vorbis.get()));

    std::vector<float> chunk(kChunkFrames);
    for (;;) {
        const int frames = stb_vorbis_get_samples_float_interleaved(
            vorbis.get(), 1, chunk.data(), kChunkFrames);
        if (frames <= 0) {
            break;
        }
        sound.samples.insert(sound.samples.end(), chunk.begin(), chunk.begin() + frames);
    }
    if (sound.samples.empty()) {
        throw std::invalid_argument("decodeOgg: the stream has no samples");
    }
    return sound;
}

}  // namespace tickwave
