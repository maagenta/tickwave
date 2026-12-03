#include "SoundFile.hpp"

#include "Embedded.hpp"
#include "KnockSet.hpp"
#include "nlohmann/json.hpp"
#include "tickwave/OggDecoder.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace cli {

namespace {

using Json = nlohmann::json;

std::runtime_error error(const std::string& label, const std::string& where, const std::string& what) {
    return std::runtime_error(label + ": " + where + ": " + what);
}

std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%g", value);
    return text;
}

// The loudest a sound may be made, as a multiple of itself. tickwave does not check it, and above
// 1 a click can reach the limiter.
constexpr double kMaxGain = 2.0;

bool isBuiltInId(std::string_view sound) {
    return sound.starts_with("metronome.") || sound.starts_with("drums.");
}

// Reads and decodes each sound once: the same file in two kinds is one sample, which tickwave
// then prepares once (ADR-0031).
class Sounds {
public:
    Sounds(std::filesystem::path base, std::string label) : base_(std::move(base)), label_(std::move(label)) {}

    std::shared_ptr<const tickwave::DecodedSound> get(const std::string& sound, const std::string& where) {
        std::string key = sound;
        if (!isBuiltInId(sound)) key = (base_ / sound).lexically_normal().string();
        if (auto found = cache_.find(key); found != cache_.end()) return found->second;

        std::shared_ptr<const tickwave::DecodedSound> decoded;
        if (isBuiltInId(sound)) {
            for (const auto& builtIn : embedded::builtInSounds) {
                if (builtIn.id == sound) decoded = tickwave::load(builtIn.ogg.data(), builtIn.ogg.size());
            }
            if (!decoded) {
                throw error(label_, where, "there is no built-in sound '" + sound +
                                       "'. listSounds shows them");
            }
        } else {
            try {
                decoded = tickwave::load(key.c_str());
            } catch (const std::exception& e) {
                throw error(label_, where, "could not read '" + key + "': " + e.what());
            }
        }
        cache_.emplace(key, decoded);
        return decoded;
    }

private:
    std::filesystem::path base_;
    std::string label_;
    std::map<std::string, std::shared_ptr<const tickwave::DecodedSound>> cache_;
};

// One kind of click: {"sound": …, "hz": …, "lengthMs": …, "gain": …}, each optional.
tickwave::ClickSound readKind(const Json& kind, const std::string& name, Sounds& sounds, const std::string& label) {
    if (!kind.is_object()) throw error(label, name, "must be an object: {\"sound\": …, \"hz\": …, \"lengthMs\": …}");

    tickwave::ClickSound click{.sample = sounds.get("metronome.knock", name)};
    for (const auto& [key, value] : kind.items()) {
        const std::string where = name + "." + key;
        if (key == "sound") {
            if (!value.is_string()) throw error(label, where, "must be a string: an id or the path of an .ogg");
            click.sample = sounds.get(value.get<std::string>(), where);
        } else if (key == "hz") {
            if (!value.is_number()) throw error(label, where, "must be a number");
            const double hz = value.get<double>();
            if (hz < tickwave::kMinPitchHz || hz > tickwave::kMaxPitchHz) {
                throw error(label, where, number(hz) + " is out of range: from " + number(tickwave::kMinPitchHz) +
                                       " (C1) to " + number(tickwave::kMaxPitchHz) + " (C7)");
            }
            click.hz = static_cast<float>(hz);
        } else if (key == "lengthMs") {
            if (!value.is_number()) throw error(label, where, "must be a number");
            const double ms = value.get<double>();
            if (ms != 0 && (ms < tickwave::kMinLengthMs || ms > tickwave::kMaxLengthMs)) {
                throw error(label, where, number(ms) + " is out of range: 0 (whole), or from " +
                                       number(tickwave::kMinLengthMs) + " to " + number(tickwave::kMaxLengthMs));
            }
            click.lengthMs = static_cast<float>(ms);
        } else if (key == "gain") {
            if (!value.is_number()) throw error(label, where, "must be a number");
            const double gain = value.get<double>();
            if (gain < 0 || gain > kMaxGain) {
                throw error(label, where, number(gain) + " is out of range: from 0 (silent) to " + number(kMaxGain) +
                                              ", where 1 plays the sound as it is");
            }
            click.gain = static_cast<float>(gain);
        } else {
            throw error(label, where, "does not exist. Each kind of click accepts sound, hz, lengthMs and gain");
        }
    }
    return click;
}

}  // namespace

std::shared_ptr<const tickwave::DecodedSound> decodeKnock() {
    return tickwave::load(embedded::knockOgg.data(), embedded::knockOgg.size());
}

tickwave::SoundSet readSound(const std::string& arg, int sampleRate, const std::string& label) {
    const auto start = arg.find_first_not_of(" \t\r\n");
    const bool inCommand = start != std::string::npos && arg[start] == '{';

    std::string text = arg;
    std::filesystem::path base;  // empty: the current folder
    if (!inCommand) {
        std::ifstream file(arg, std::ios::binary);
        if (!file) throw std::runtime_error(label + ": could not open '" + arg + "'");
        std::ostringstream content;
        content << file.rdbuf();
        text = content.str();
        base = std::filesystem::path(arg).parent_path();
    }

    Json json;
    try {
        json = Json::parse(text, nullptr, true, /*ignore_comments=*/true);
    } catch (const Json::parse_error& e) {
        throw std::runtime_error(
            label + ": the JSON is not valid, near character " + std::to_string(e.byte) +
            ". Names and strings go in double quotes: {\"accent\": {\"hz\": 500}}" +
            (inCommand ? ", and all of it in single quotes in the command" : ""));
    }
    if (!json.is_object()) throw std::runtime_error(label + ": must be an object: {\"accent\": {…}, …}");

    Sounds sounds(base, label);
    auto set = knockSet(sounds.get("metronome.knock", "metronome.knock"), sampleRate);
    for (const auto& [key, value] : json.items()) {
        if (key == "accent") {
            set.accent = readKind(value, key, sounds, label);
        } else if (key == "beat") {
            set.beat = readKind(value, key, sounds, label);
        } else if (key == "subdivision") {
            set.subdivision = readKind(value, key, sounds, label);
        } else {
            throw error(label, key, "does not exist. The kinds of click are accent, beat and subdivision");
        }
    }
    return set;
}

}  // namespace cli
