#include "Resample.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tickwave::detail {

namespace {

constexpr double kPi = 3.141592653589793238462643383279502884;

// The kernel, in periods of the lower of the two rates: a sinc with its −6 dB point at 0.475 of
// that rate, under a Kaiser window 64 periods long each side. β = 9 gives about 90 dB in the stop
// band, which starts just below the lower Nyquist frequency.
constexpr int kZeroCrossings = 64;
constexpr int kSteps = 512;          // table points per period, joined by straight lines
constexpr double kCutoff = 0.95;     // of the lower Nyquist frequency
constexpr double kBeta = 9.0;

// Bessel I0, by its series: enough terms for β = 9.
double besselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    const double q = x * x / 4.0;
    for (int k = 1; k < 64; ++k) {
        term *= q / (static_cast<double>(k) * k);
        sum += term;
        if (term < sum * 1e-17) {
            break;
        }
    }
    return sum;
}

// The kernel at 0, 1/kSteps, 2/kSteps ... kZeroCrossings periods, and a 0 past the end. Made once.
const std::vector<double>& kernel() {
    static const std::vector<double> table = [] {
        std::vector<double> t(static_cast<std::size_t>(kZeroCrossings) * kSteps + 2, 0.0);
        const double norm = besselI0(kBeta);
        for (std::size_t i = 0; i + 1 < t.size(); ++i) {
            const double x = static_cast<double>(i) / kSteps;
            const double r = x / kZeroCrossings;
            if (r > 1.0) {
                break;
            }
            const double window = besselI0(kBeta * std::sqrt(1.0 - r * r)) / norm;
            const double arg = kPi * kCutoff * x;
            const double sinc = x == 0.0 ? 1.0 : std::sin(arg) / arg;
            t[i] = kCutoff * sinc * window;
        }
        return t;
    }();
    return table;
}

}  // namespace

std::size_t resampledLength(std::size_t frames, int inRate, int outRate) noexcept {
    if (inRate == outRate || inRate <= 0 || outRate <= 0) {
        return frames;
    }
    const auto in = static_cast<std::uint64_t>(inRate);
    const auto out = static_cast<std::uint64_t>(outRate);
    return static_cast<std::size_t>((static_cast<std::uint64_t>(frames) * out + in - 1) / in);
}

std::vector<float> resample(const std::vector<float>& in, int inRate, int outRate) {
    if (inRate == outRate) {
        return in;
    }
    const std::vector<double>& table = kernel();
    const std::size_t outFrames = resampledLength(in.size(), inRate, outRate);
    std::vector<float> out(outFrames, 0.0f);
    if (in.empty()) {
        return out;
    }

    // Distances in input frames; `scale` turns them into periods of the lower rate.
    const double scale = static_cast<double>(std::min(inRate, outRate)) / inRate;
    const double reach = kZeroCrossings / scale;  // input frames on each side
    const auto last = static_cast<std::int64_t>(in.size()) - 1;
    const auto inR = static_cast<std::int64_t>(inRate);
    const auto outR = static_cast<std::int64_t>(outRate);
    const double tableEnd = static_cast<double>(kZeroCrossings) * kSteps;

    for (std::size_t m = 0; m < outFrames; ++m) {
        // Output frame m is at input time m × inRate / outRate, worked out exactly.
        const std::int64_t num = static_cast<std::int64_t>(m) * inR;
        const std::int64_t whole = num / outR;
        const double t = static_cast<double>(whole) + static_cast<double>(num % outR) / outR;
        const std::int64_t from = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::ceil(t - reach)));
        const std::int64_t to = std::min(last, static_cast<std::int64_t>(std::floor(t + reach)));
        double sum = 0.0;
        for (std::int64_t k = from; k <= to; ++k) {
            const double pos = std::fabs(t - static_cast<double>(k)) * scale * kSteps;
            if (pos >= tableEnd) {
                continue;
            }
            const auto i = static_cast<std::size_t>(pos);
            const double f = pos - static_cast<double>(i);
            const double h = table[i] + (table[i + 1] - table[i]) * f;
            sum += h * in[static_cast<std::size_t>(k)];
        }
        out[m] = static_cast<float>(sum * scale);
    }
    return out;
}

}  // namespace tickwave::detail
