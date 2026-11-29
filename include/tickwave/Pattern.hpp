#ifndef TICKWAVE_PATTERN_HPP
#define TICKWAVE_PATTERN_HPP

#include <cstdint>
#include <string>

namespace tickwave {

// The rhythm of one bar: a list of 1 to 16 beats.
//
//   [a, b, b, b]                 4 beats: accent, beat, beat, beat
//   [abc, abc, ab, ab, ac]       5 beats; a beat can play several sounds at once
//   [a, [b,c,c], b, [b,s,c]]     4 beats; the 2nd and 4th are split into 3 equal clicks
//
// Letters: a = accent, b = beat, c = subdivision, s = silence.
//
// A beat is either a group of letters, or a sublist of groups that splits the beat
// into equal clicks. A group is one or more of a, b and c, each at most once, and all
// of them sound at the same moment. 's' alone is silence; it cannot be mixed with
// other letters. Nothing is accented unless the pattern says so with 'a'.
class Pattern {
public:
    // Limits from the product documents: 1–16 beats per bar (REQUIREMENTS ME-1),
    // 1–16 clicks per beat (ME-2).
    static constexpr int kMaxBeats = 16;
    static constexpr int kMaxSubdivisions = 16;

    // Bits in getSounds(). A click plays the sum of its bits; 0 is silence.
    static constexpr std::uint8_t kAccentBit = 1;
    static constexpr std::uint8_t kBeatBit = 2;
    static constexpr std::uint8_t kSubdivisionBit = 4;

    // Default: [a, b, b, b]. Here in the header, so that a Mark can be made with no more than
    // the headers, as tickwave_sync is built (ADR-0045).
    Pattern() noexcept {
        beats_ = 4;
        cells_[0].bits[0] = kAccentBit;
        cells_[1].bits[0] = kBeatBit;
        cells_[2].bits[0] = kBeatBit;
        cells_[3].bits[0] = kBeatBit;
    }

    // Throws std::invalid_argument if the text is not a valid pattern.
    static Pattern parse(const std::string& text);

    int getBeats() const noexcept { return beats_; }
    int getSubdivisions(int beat) const noexcept { return cells_[beat].count; }
    std::uint8_t getSounds(int beat, int sub) const noexcept { return cells_[beat].bits[sub]; }

private:
    struct Cell {
        int count = 1;
        std::uint8_t bits[kMaxSubdivisions] = {};
    };

    int beats_ = 0;
    Cell cells_[kMaxBeats];
};

}  // namespace tickwave

#endif  // TICKWAVE_PATTERN_HPP
