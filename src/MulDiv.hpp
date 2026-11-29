#ifndef TICKWAVE_SRC_MULDIV_HPP
#define TICKWAVE_SRC_MULDIV_HPP

// Internal: shared by the engine (Metronome.cpp) and tickwave_sync (Sync.cpp), so that both turn
// frames into ticks with the same arithmetic.

#include <cstdint>

namespace tickwave::detail {

// a × b / c, rounded down, with the product worked out in 128 bits so that it cannot overflow.
// The remainder goes to `rest` when it is given. For c below 2^63 and a quotient that fits in 64
// bits. Plain 64-bit operations only, so it builds the same everywhere, WebAssembly included.
inline std::uint64_t mulDiv(std::uint64_t a, std::uint64_t b, std::uint64_t c,
                            std::uint64_t* rest = nullptr) noexcept {
    constexpr std::uint64_t kLow = 0xFFFFFFFFu;
    const std::uint64_t ll = (a & kLow) * (b & kLow);
    const std::uint64_t lh = (a & kLow) * (b >> 32);
    const std::uint64_t hl = (a >> 32) * (b & kLow);
    const std::uint64_t hh = (a >> 32) * (b >> 32);
    const std::uint64_t mid = (ll >> 32) + (lh & kLow) + (hl & kLow);
    const std::uint64_t lo = (ll & kLow) | (mid << 32);
    const std::uint64_t hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);

    // Long division, one bit at a time. The remainder stays below c, so it never overflows.
    std::uint64_t quotient = 0;
    std::uint64_t r = 0;
    for (int i = 127; i >= 0; --i) {
        const std::uint64_t bit = i >= 64 ? (hi >> (i - 64)) & 1u : (lo >> i) & 1u;
        r = (r << 1) | bit;
        if (r >= c) {
            r -= c;
            if (i < 64) {
                quotient |= std::uint64_t{1} << i;
            }
        }
    }
    if (rest != nullptr) {
        *rest = r;
    }
    return quotient;
}

}  // namespace tickwave::detail

#endif  // TICKWAVE_SRC_MULDIV_HPP
