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

std::runtime_error error(const std::string& where, const std::string& what) {
    return std::runtime_error("--sound: " + where + ": " + what);
}

std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%g", value);
    return text;
}

bool isBuiltInId(std::string_view sound) {
    return sound.starts_with("metronome.") || sound.starts_with("drums.");
}

// Reads and decodes each sound once: the same file in two kinds is one sample, which tickwave
// then prepares once (ADR-0031).
class Sounds {
public:
    explicit Sounds(std::filesystem::path base) : base_(std::move(base)) {}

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
                throw error(where, "no hay ningún sonido incorporado «" + sound +
                                       "». tickwave-cli --list-sounds los muestra");
            }
        } else {
            try {
                decoded = tickwave::load(key.c_str());
            } catch (const std::exception& e) {
                throw error(where, "no se pudo leer «" + key + "»: " + e.what());
            }
        }
        cache_.emplace(key, decoded);
        return decoded;
    }

private:
    std::filesystem::path base_;
    std::map<std::string, std::shared_ptr<const tickwave::DecodedSound>> cache_;
};

// One kind of click: {"sound": …, "hz": …, "ms": …}, each optional.
tickwave::ClickSound readKind(const Json& kind, const std::string& name, Sounds& sounds) {
    if (!kind.is_object()) throw error(name, "tiene que ser un objeto: {\"sound\": …, \"hz\": …, \"ms\": …}");

    tickwave::ClickSound click{.sample = sounds.get("metronome.knock", name)};
    for (const auto& [key, value] : kind.items()) {
        const std::string where = name + "." + key;
        if (key == "sound") {
            if (!value.is_string()) throw error(where, "tiene que ser un texto: un id o la ruta de un .ogg");
            click.sample = sounds.get(value.get<std::string>(), where);
        } else if (key == "hz") {
            if (!value.is_number()) throw error(where, "tiene que ser un número");
            const double hz = value.get<double>();
            if (hz < tickwave::kMinPitchHz || hz > tickwave::kMaxPitchHz) {
                throw error(where, number(hz) + " está fuera de rango: de " + number(tickwave::kMinPitchHz) +
                                       " (C1) a " + number(tickwave::kMaxPitchHz) + " (C7)");
            }
            click.hz = static_cast<float>(hz);
        } else if (key == "ms") {
            if (!value.is_number()) throw error(where, "tiene que ser un número");
            const double ms = value.get<double>();
            if (ms != 0 && (ms < tickwave::kMinLengthMs || ms > tickwave::kMaxLengthMs)) {
                throw error(where, number(ms) + " está fuera de rango: 0 (entero), o de " +
                                       number(tickwave::kMinLengthMs) + " a " + number(tickwave::kMaxLengthMs));
            }
            click.lengthMs = static_cast<float>(ms);
        } else {
            throw error(where, "no existe. Cada tipo de clic admite sound, hz y ms");
        }
    }
    return click;
}

}  // namespace

std::shared_ptr<const tickwave::DecodedSound> decodeKnock() {
    return tickwave::load(embedded::knockOgg.data(), embedded::knockOgg.size());
}

tickwave::SoundSet readSound(const std::string& arg, int sampleRate) {
    const auto start = arg.find_first_not_of(" \t\r\n");
    const bool inCommand = start != std::string::npos && arg[start] == '{';

    std::string text = arg;
    std::filesystem::path base;  // empty: the current folder
    if (!inCommand) {
        std::ifstream file(arg, std::ios::binary);
        if (!file) throw std::runtime_error("--sound: no se pudo abrir «" + arg + "»");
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
            "--sound: el JSON no es válido, cerca del carácter " + std::to_string(e.byte) +
            ". Los nombres y los textos van entre comillas dobles: {\"accent\": {\"hz\": 500}}" +
            (inCommand ? ", y todo entre comillas simples en el comando" : ""));
    }
    if (!json.is_object()) throw std::runtime_error("--sound: tiene que ser un objeto: {\"accent\": {…}, …}");

    Sounds sounds(base);
    auto set = knockSet(sounds.get("metronome.knock", "metronome.knock"), sampleRate);
    for (const auto& [key, value] : json.items()) {
        if (key == "accent") {
            set.accent = readKind(value, key, sounds);
        } else if (key == "beat") {
            set.beat = readKind(value, key, sounds);
        } else if (key == "subdivision") {
            set.subdivision = readKind(value, key, sounds);
        } else {
            throw error(key, "no existe. Los tipos de clic son accent, beat y subdivision");
        }
    }
    return set;
}

}  // namespace cli
