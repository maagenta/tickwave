#ifndef TICKWAVE_CLI_EMBEDDED_HPP
#define TICKWAVE_CLI_EMBEDDED_HPP

// What is inside the tickwave-cli binary. embed.cmake writes the definitions at build time, in
// embedded.cpp in the build folder.

#include <cstdint>
#include <span>
#include <string_view>

namespace cli::embedded {

// A built-in sound: its id (sounds/README.md) and its Ogg Vorbis file, byte for byte.
struct Sound {
    std::string_view id;
    std::span<const std::uint8_t> ogg;
};

// Every file in sounds/metronome/ and sounds/drums/, in that order.
extern const std::span<const Sound> builtInSounds;

// sounds/metronome/000_Knock.ogg: the same bytes as metronome.knock in builtInSounds.
extern const std::span<const std::uint8_t> knockOgg;

// Knock prepared at one output rate: savePrepared() of knockSet(), every length of the three.
struct Prepared {
    int sampleRate;
    std::span<const std::uint8_t> bytes;
};

// One per rate in TICKWAVE_CLI_PREPARED_RATES.
extern const std::span<const Prepared> knockPrepared;

}  // namespace cli::embedded

#endif  // TICKWAVE_CLI_EMBEDDED_HPP
