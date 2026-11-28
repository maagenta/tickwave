#include "tickwave/OggDecoder.hpp"

#include <climits>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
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

DecodedSound decodeOgg(const unsigned char* data, std::size_t size, Channels channels) {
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
    if (info.channels > 2) {
        throw std::invalid_argument("decodeOgg: more than two channels");
    }
    if (info.channels == 2 && channels == Channels::MonoOnly) {
        throw std::invalid_argument("decodeOgg: the sound must be mono");
    }
    if (info.channels < 1) {
        throw std::invalid_argument("decodeOgg: no channels");
    }
    const int count = info.channels;

    DecodedSound sound;
    sound.sampleRate = static_cast<int>(info.sample_rate);
    // The length the file declares (0 if it does not say): one allocation for the whole sound.
    sound.samples.reserve(stb_vorbis_stream_length_in_samples(vorbis.get()));

    std::vector<float> chunk(static_cast<std::size_t>(kChunkFrames) * count);
    for (;;) {
        const int frames = stb_vorbis_get_samples_float_interleaved(
            vorbis.get(), count, chunk.data(), kChunkFrames * count);
        if (frames <= 0) {
            break;
        }
        if (count == 1) {
            sound.samples.insert(sound.samples.end(), chunk.begin(), chunk.begin() + frames);
        } else {
            // Stereo, mixed down: the average of the two channels.
            for (int i = 0; i < frames; ++i) {
                sound.samples.push_back(0.5f * (chunk[2 * i] + chunk[2 * i + 1]));
            }
        }
    }
    if (sound.samples.empty()) {
        throw std::invalid_argument("decodeOgg: the stream has no samples");
    }
    return sound;
}

std::shared_ptr<const DecodedSound> load(const unsigned char* data, std::size_t size) {
    return std::make_shared<const DecodedSound>(decodeOgg(data, size, Channels::MixDown));
}

std::shared_ptr<const DecodedSound> load(const char* path) {
    if (path == nullptr) {
        throw std::invalid_argument("load: no path");
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::invalid_argument(std::string("load: cannot read ") + path);
    }
    const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(in),
                                           std::istreambuf_iterator<char>()};
    if (in.bad()) {
        throw std::invalid_argument(std::string("load: cannot read ") + path);
    }
    return load(bytes.data(), bytes.size());
}

}  // namespace tickwave
