#ifndef TICKWAVE_CLI_PATTERN_TOOLS_HPP
#define TICKWAVE_CLI_PATTERN_TOOLS_HPP

// What the CLI does with a Pattern that tickwave does not: write it back as text, build the usual
// bar from `beatsPerBar` and `clicksPerBeat`, and turn a polyrhythm into one (PROPERTIES-CLI,
// DOMAIN §5.3). In Metronomy the app does these; here the CLI is the app.

#include "tickwave/Pattern.hpp"

#include <optional>
#include <string>

namespace cli {

// The notation of PROPERTIES §4.1 in the one form DATA-FORMAT §2.1 gives: lower case, the letters
// of a click in the order a, b, c, a comma and one space between beats, a comma and no space
// inside a sublist. Pattern::parse(toNotation(p)) is p.
std::string toNotation(const tickwave::Pattern& pattern);

// `beatsPerBar` beats of `clicksPerBeat` clicks each: the first click of the bar is the accent,
// the first click of every other beat is a beat and the rest are subdivisions.
//   barPattern(3, 2) is [[a,c], [b,c], [b,c]]
// Throws std::invalid_argument if either is outside 1 to 16.
tickwave::Pattern barPattern(int beatsPerBar, int clicksPerBeat);

// The clicks per beat when every beat has the same number; 0 when they differ.
int clicksPerBeatOf(const tickwave::Pattern& pattern);

// Two or three voices over one bar (DOMAIN §5.3). A is the pulse, in beats per bar; B and C are
// clicks per bar.
struct PolyrhythmSpec {
    int beats = 0;
    int voiceB = 0;
    std::optional<int> voiceC;
};

// "3:2" or "4:3:5". Throws std::invalid_argument saying what is wrong.
PolyrhythmSpec parsePolyrhythm(const std::string& text);

// The pattern of a polyrhythm: voice A on the accent, B on the beat and C on the subdivision.
// Throws std::invalid_argument if a voice is outside 1 to 16 or the clicks per beat that all of
// them need would pass 16.
tickwave::Pattern polyrhythm(const PolyrhythmSpec& spec);

}  // namespace cli

#endif  // TICKWAVE_CLI_PATTERN_TOOLS_HPP
