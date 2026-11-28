#ifndef TICKWAVE_DETAIL_COUNTERS_HPP
#define TICKWAVE_DETAIL_COUNTERS_HPP

// For the tests only, not part of the API: how often tickwave did a piece of slow work, so a test
// can show that setSound() reuses what did not change (ADR-0031 item 3).

#include <cstdint>

namespace tickwave::detail {

// Calls to shiftPitch() that changed the pitch (at kC4Hz nothing is done, and nothing counted).
std::uint64_t getShiftPitchCount() noexcept;

}  // namespace tickwave::detail

#endif  // TICKWAVE_DETAIL_COUNTERS_HPP
