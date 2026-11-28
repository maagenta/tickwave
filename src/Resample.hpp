#ifndef TICKWAVE_SRC_RESAMPLE_HPP
#define TICKWAVE_SRC_RESAMPLE_HPP

// Not part of the API: setSound() uses it to bring a sound to the output's rate (ADR-0028,
// ADR-0030 item 4).

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tickwave::detail {

// Frames that `frames` at `inRate` take at `outRate`: rounded up, so the last frame of the sound
// is still inside. The same length when the rates are equal.
std::size_t resampledLength(std::size_t frames, int inRate, int outRate) noexcept;

// `in`, at `inRate`, converted to `outRate` with a windowed sinc (Kaiser, 64 zero crossings of the
// lower rate each side). Above 0.45 of the lower rate it filters, so a sound converted down does
// not fold back: what lies above the new Nyquist frequency comes out below −80 dB. Output frame 0
// is input frame 0, so the onset does not move. resampledLength() frames come out. Allocates.
std::vector<float> resample(const std::vector<float>& in, int inRate, int outRate);

}  // namespace tickwave::detail

#endif  // TICKWAVE_SRC_RESAMPLE_HPP
