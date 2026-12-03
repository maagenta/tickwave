#ifndef TICKWAVE_CLI_SOUND_FILE_HPP
#define TICKWAVE_CLI_SOUND_FILE_HPP

// --sound: the sound of each kind of click, as JSON, in a file or written in the command
// (README.md, *The sound*):
//
//     {
//       "accent":      { "sound": "claves.ogg", "hz": 500, "lengthMs": 200, "gain": 1.2 },
//       "beat":        { "sound": "metronome.woodblock" },
//       "subdivision": { "sound": "drums.hi_hat_closed", "hz": 196 }
//     }
//
// "sound" is a built-in id or the path of an Ogg Vorbis file, relative to the JSON file (or to the
// current folder when the JSON is in the command). Inside a kind, what is left out is tickwave's
// default: Knock, as recorded (C4) and whole. A kind left out is Knock's, as without --sound.

#include "tickwave/SoundSet.hpp"

#include <memory>
#include <string>

namespace cli {

// The embedded Knock, decoded.
std::shared_ptr<const tickwave::DecodedSound> decodeKnock();

// The SoundSet --sound describes, every sound already read and decoded and every value checked,
// at `sampleRate`. `arg` is JSON if it starts with `{`, and the path of a JSON file if not.
// Throws std::runtime_error with a message for the user, saying where the mistake is; it starts
// with `label`, the name of what was being set (`--sound` at launch, `sound` at the prompt).
tickwave::SoundSet readSound(const std::string& arg, int sampleRate, const std::string& label = "--sound");

}  // namespace cli

#endif  // TICKWAVE_CLI_SOUND_FILE_HPP
