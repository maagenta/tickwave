#include "tickwave/Pattern.hpp"

#include <cctype>
#include <cstddef>
#include <stdexcept>

namespace tickwave {

namespace {

[[noreturn]] void fail(const std::string& why) {
    throw std::invalid_argument("Pattern: " + why);
}

// Reads one group at text[i]: letters a, b, c (each at most once, all sounding
// together), or 's' alone. Returns the sound bits; silence is 0.
std::uint8_t readGroup(const std::string& text, std::size_t& i) {
    std::uint8_t bits = 0;
    int letters = 0;
    bool silence = false;
    while (i < text.size() && std::isalpha(static_cast<unsigned char>(text[i]))) {
        const char ch = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
        ++i;
        ++letters;
        std::uint8_t bit = 0;
        switch (ch) {
            case 'a': bit = Pattern::kAccentBit; break;
            case 'b': bit = Pattern::kBeatBit; break;
            case 'c': bit = Pattern::kSubdivisionBit; break;
            case 's': silence = true; break;
            default: fail(std::string("unknown sound '") + ch + "' (use a, b, c or s)");
        }
        if ((bits & bit) != 0) {
            fail(std::string("sound '") + ch + "' repeated in one click");
        }
        bits = static_cast<std::uint8_t>(bits | bit);
    }
    if (letters == 0) {
        fail("expected a sound (a, b, c or s)");
    }
    if (silence && letters > 1) {
        fail("'s' (silence) cannot be combined with other sounds");
    }
    return silence ? std::uint8_t{0} : bits;
}

}  // namespace

Pattern::Pattern() noexcept {
    beats_ = 4;
    cells_[0].bits[0] = kAccentBit;
    cells_[1].bits[0] = kBeatBit;
    cells_[2].bits[0] = kBeatBit;
    cells_[3].bits[0] = kBeatBit;
}

Pattern Pattern::parse(const std::string& text) {
    Pattern p;
    p.beats_ = 0;
    const std::size_t n = text.size();
    std::size_t i = 0;

    auto skipSpaces = [&] {
        while (i < n && std::isspace(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
    };

    skipSpaces();
    if (i >= n || text[i] != '[') {
        fail("a pattern starts with '['");
    }
    ++i;

    for (;;) {
        skipSpaces();
        if (i >= n) {
            fail("missing ']'");
        }
        if (text[i] == ']') {
            ++i;
            break;
        }
        if (p.beats_ == kMaxBeats) {
            fail("too many beats (max 16)");
        }

        Cell& cell = p.cells_[p.beats_];
        if (text[i] == '[') {
            // A sublist: each group is one equal part of the beat.
            ++i;
            cell.count = 0;
            for (;;) {
                skipSpaces();
                if (i >= n) {
                    fail("missing ']' in a sublist");
                }
                if (text[i] == ']') {
                    ++i;
                    break;
                }
                if (text[i] == '[') {
                    fail("sublists cannot be nested");
                }
                if (cell.count == kMaxSubdivisions) {
                    fail("too many clicks in a sublist (max 16)");
                }
                cell.bits[cell.count++] = readGroup(text, i);
                skipSpaces();
                if (i < n && text[i] == ',') {
                    ++i;
                } else if (i >= n || text[i] != ']') {
                    fail("expected ',' or ']' in a sublist");
                }
            }
            if (cell.count == 0) {
                fail("empty sublist");
            }
        } else {
            cell.count = 1;
            cell.bits[0] = readGroup(text, i);
        }
        ++p.beats_;

        skipSpaces();
        if (i < n && text[i] == ',') {
            ++i;
        } else if (i >= n || text[i] != ']') {
            fail("expected ',' or ']'");
        }
    }

    if (p.beats_ == 0) {
        fail("empty pattern");
    }
    skipSpaces();
    if (i != n) {
        fail("unexpected text after ']'");
    }
    return p;
}

}  // namespace tickwave
