#include "PatternTools.hpp"

#include <numeric>
#include <stdexcept>
#include <vector>

namespace cli {

namespace {

using tickwave::Pattern;

std::string group(std::uint8_t bits) {
    if (bits == 0) return "s";
    std::string text;
    if (bits & Pattern::kAccentBit) text += 'a';
    if (bits & Pattern::kBeatBit) text += 'b';
    if (bits & Pattern::kSubdivisionBit) text += 'c';
    return text;
}

// Writes the cells as a pattern and reads it back, so the one place that knows the notation is
// Pattern::parse.
Pattern fromCells(const std::vector<std::vector<std::uint8_t>>& beats) {
    std::string text = "[";
    for (std::size_t beat = 0; beat < beats.size(); ++beat) {
        if (beat > 0) text += ", ";
        if (beats[beat].size() == 1) {
            text += group(beats[beat][0]);
            continue;
        }
        text += '[';
        for (std::size_t click = 0; click < beats[beat].size(); ++click) {
            if (click > 0) text += ',';
            text += group(beats[beat][click]);
        }
        text += ']';
    }
    return Pattern::parse(text + "]");
}

void checkVoice(const char* name, int value, const char* unit) {
    if (value < 1 || value > 16) {
        throw std::invalid_argument(std::string("voice ") + name + " goes from 1 to 16 " + unit);
    }
}

}  // namespace

std::string toNotation(const Pattern& pattern) {
    std::string text = "[";
    for (int beat = 0; beat < pattern.getBeats(); ++beat) {
        if (beat > 0) text += ", ";
        const int clicks = pattern.getSubdivisions(beat);
        if (clicks == 1) {
            text += group(pattern.getSounds(beat, 0));
            continue;
        }
        text += '[';
        for (int click = 0; click < clicks; ++click) {
            if (click > 0) text += ',';
            text += group(pattern.getSounds(beat, click));
        }
        text += ']';
    }
    return text + "]";
}

Pattern barPattern(int beatsPerBar, int clicksPerBeat) {
    if (beatsPerBar < 1 || beatsPerBar > Pattern::kMaxBeats) {
        throw std::invalid_argument("beatsPerBar goes from 1 to 16");
    }
    if (clicksPerBeat < 1 || clicksPerBeat > Pattern::kMaxSubdivisions) {
        throw std::invalid_argument("clicksPerBeat goes from 1 to 16");
    }
    std::vector<std::vector<std::uint8_t>> beats(static_cast<std::size_t>(beatsPerBar));
    for (int beat = 0; beat < beatsPerBar; ++beat) {
        for (int click = 0; click < clicksPerBeat; ++click) {
            std::uint8_t bits = Pattern::kSubdivisionBit;
            if (click == 0) bits = beat == 0 ? Pattern::kAccentBit : Pattern::kBeatBit;
            beats[static_cast<std::size_t>(beat)].push_back(bits);
        }
    }
    return fromCells(beats);
}

int clicksPerBeatOf(const Pattern& pattern) {
    const int first = pattern.getSubdivisions(0);
    for (int beat = 1; beat < pattern.getBeats(); ++beat) {
        if (pattern.getSubdivisions(beat) != first) return 0;
    }
    return first;
}

PolyrhythmSpec parsePolyrhythm(const std::string& text) {
    PolyrhythmSpec spec;
    std::vector<int> voices;
    std::size_t start = 0;
    for (;;) {
        const std::size_t colon = text.find(':', start);
        const std::string part = text.substr(start, colon == std::string::npos ? colon : colon - start);
        std::size_t used = 0;
        int value = 0;
        try {
            value = std::stoi(part, &used);
        } catch (const std::exception&) {
            used = 0;
        }
        if (part.empty() || used != part.size()) {
            throw std::invalid_argument("'" + text + "' is not a polyrhythm: write the voices with colons, 3:2 or 4:3:5");
        }
        voices.push_back(value);
        if (colon == std::string::npos) break;
        start = colon + 1;
    }
    if (voices.size() < 2 || voices.size() > 3) {
        throw std::invalid_argument("a polyrhythm has two or three voices, like 3:2 or 4:3:5");
    }
    spec.beats = voices[0];
    spec.voiceB = voices[1];
    if (voices.size() == 3) spec.voiceC = voices[2];
    return spec;
}

Pattern polyrhythm(const PolyrhythmSpec& spec) {
    checkVoice("A", spec.beats, "beats per bar");
    checkVoice("B", spec.voiceB, "clicks per bar");
    if (spec.voiceC) checkVoice("C", *spec.voiceC, "clicks per bar");

    // The smallest grid in which every voice lands on a cell: lcm(A, B, C) / A cells in a beat.
    long long common = std::lcm(static_cast<long long>(spec.beats), static_cast<long long>(spec.voiceB));
    if (spec.voiceC) common = std::lcm(common, static_cast<long long>(*spec.voiceC));
    const long long clicksPerBeat = common / spec.beats;
    if (clicksPerBeat > Pattern::kMaxSubdivisions) {
        throw std::invalid_argument("this polyrhythm needs " + std::to_string(clicksPerBeat) +
                                    " clicks per beat, and the most is 16");
    }

    const int cpb = static_cast<int>(clicksPerBeat);
    const int cells = spec.beats * cpb;
    std::vector<std::vector<std::uint8_t>> beats(static_cast<std::size_t>(spec.beats),
                                                 std::vector<std::uint8_t>(static_cast<std::size_t>(cpb), 0));
    // A voice of n clicks per bar sits on every (cells / n)-th cell, starting with the first.
    auto place = [&](int voice, std::uint8_t bit) {
        const int every = cells / voice;
        for (int cell = 0; cell < cells; cell += every) {
            beats[static_cast<std::size_t>(cell / cpb)][static_cast<std::size_t>(cell % cpb)] |= bit;
        }
    };
    place(spec.beats, Pattern::kAccentBit);
    place(spec.voiceB, Pattern::kBeatBit);
    if (spec.voiceC) place(*spec.voiceC, Pattern::kSubdivisionBit);
    return fromCells(beats);
}

}  // namespace cli
