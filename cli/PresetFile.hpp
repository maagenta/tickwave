#ifndef TICKWAVE_CLI_PRESET_FILE_HPP
#define TICKWAVE_CLI_PRESET_FILE_HPP

// Reads a `.tickwave` file: one preset, in the format of docs/TICKWAVE-FILE.md. It is read
// strictly (§4): the first mistake stops it and says where it is, and nothing is guessed, clamped
// or skipped, because a file that is not read whole would play a preset that is not the one written.

#include "SpeedTrainer.hpp"
#include "tickwave/Preset.hpp"

#include <cstddef>
#include <string>

namespace cli {

// A preset as the file holds it: what tickwave plays, and the speed trainer that the CLI runs.
struct LoadedPreset {
    tickwave::Preset preset;
    SpeedTrainerSpec speedTrainer;
};

// The versions of the format this reader knows.
inline constexpr int kPresetFormatVersion = 1;

// The file is at most this big, checked before it is read.
inline constexpr std::size_t kPresetFileMaxBytes = 64 * 1024;

// From the text of a file. `name` is how errors call it. Throws Error.
LoadedPreset readPresetText(const std::string& text, const std::string& name);

// From a path. Throws Error, also if it cannot be opened or is too big.
LoadedPreset readPresetFile(const std::string& path);

}  // namespace cli

#endif  // TICKWAVE_CLI_PRESET_FILE_HPP
