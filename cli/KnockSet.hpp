#ifndef TICKWAVE_CLI_KNOCK_SET_HPP
#define TICKWAVE_CLI_KNOCK_SET_HPP

// The default sound of tickwave-cli: Knock as a built-in set, its one sound at three pitches
// (ADR-0047). prepare.cpp prepares it at build time and main.cpp at run time, both from this
// function, so the fingerprint of the saved bytes matches and setSound(set, bytes) takes them.

#include "tickwave/SoundSet.hpp"

#include <memory>

namespace cli {

inline tickwave::SoundSet knockSet(std::shared_ptr<const tickwave::DecodedSound> knock, int sampleRate) {
    return {
        .sampleRate  = sampleRate,
        .accent      = {.sample = knock, .hz = 392.00f},  // G4, a fifth up
        .beat        = {.sample = knock},                 // C4, as recorded
        .subdivision = {.sample = knock, .hz = 196.00f},  // G3, a fourth down
    };
}

}  // namespace cli

#endif  // TICKWAVE_CLI_KNOCK_SET_HPP
