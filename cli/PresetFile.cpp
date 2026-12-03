#include "PresetFile.hpp"

#include "Properties.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace cli {

namespace {

constexpr const char* kFormat = "tickwave.preset";

// The fields a preset has, in the order the file documents them.
const char* const kPresetFields[] = {"tempo", "pattern", "countIn", "timer", "mute", "speedTrainer"};

}  // namespace

LoadedPreset readPresetText(const std::string& text, const std::string& name) {
    auto fail = [&](const std::string& what) -> Error { return Error(name + ": " + what); };

    if (text.size() > kPresetFileMaxBytes) throw fail("too big: a preset is at most 64 KB");

    Json root;
    try {
        root = Json::parse(text);  // strict: no comments, no trailing commas
    } catch (const Json::parse_error& e) {
        throw fail(std::string("it is not valid JSON, near character ") + std::to_string(e.byte));
    }
    if (!root.is_object()) throw fail("must be a JSON object");

    // The envelope (§1).
    const auto format = root.find("format");
    if (format == root.end() || !format->is_string() || format->get<std::string>() != kFormat) {
        throw fail(std::string("format must be \"") + kFormat + "\"" +
                   (format != root.end() && format->is_string() ? ", and it is \"" + format->get<std::string>() + "\"" : ""));
    }
    const auto version = root.find("formatVersion");
    if (version == root.end() || !version->is_number_integer()) throw fail("formatVersion must be a whole number");
    if (version->get<std::int64_t>() != kPresetFormatVersion) {
        throw fail("formatVersion " + std::to_string(version->get<std::int64_t>()) +
                   " is not one this reader knows: it reads " + std::to_string(kPresetFormatVersion));
    }

    // The preset's fields. A field the format does not have is refused (a misspelt `tempoo`).
    for (auto it = root.begin(); it != root.end(); ++it) {
        const std::string& key = it.key();
        if (key == "format" || key == "formatVersion") continue;
        bool known = false;
        for (const char* field : kPresetFields) known = known || key == field;
        if (!known) throw fail(key + " is not a field of a preset");
    }
    for (const char* required : {"tempo", "pattern"}) {
        if (root.find(required) == root.end()) throw fail(std::string(required) + " is required");
    }

    State state = defaultState();
    try {
        for (const char* field : kPresetFields) {
            const auto it = root.find(field);
            if (it == root.end()) continue;
            if (std::string(field) == "tempo") {
                // The file writes micro-BPM, the one unit of tickwave; the CLI's own `tempo` is BPM.
                if (!it->is_number_integer()) throw Error("tempo must be a whole number of micro-BPM");
                const std::int64_t micro = it->get<std::int64_t>();
                if (micro < tickwave::Metronome::kMinTempo || micro > tickwave::Metronome::kMaxTempo) {
                    throw Error("tempo goes from 1000000 to 900000000 (micro-BPM: 1 to 900 BPM)");
                }
                state.tempo = micro;
                continue;
            }
            setFromJson(state, field, *it, Mode::File);
        }
    } catch (const Error& e) {
        throw fail(e.what());
    }
    return {presetOf(state), state.speedTrainer};
}

LoadedPreset readPresetFile(const std::string& path) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) throw Error("could not open '" + path + "'");
    if (size > kPresetFileMaxBytes) throw Error(path + ": too big: a preset is at most 64 KB");
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Error("could not open '" + path + "'");
    std::ostringstream content;
    content << file.rdbuf();
    return readPresetText(content.str(), path);
}

}  // namespace cli
