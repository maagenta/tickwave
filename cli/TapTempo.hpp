#ifndef TICKWAVE_CLI_TAP_TEMPO_HPP
#define TICKWAVE_CLI_TAP_TEMPO_HPP

// Tap tempo (TP-6): the tempo of the last taps. It belongs to the app, not to tickwave, which
// uses no clock: each tap comes with the time it happened, in milliseconds on any steady clock.
//
//   - The tempo is the average of the intervals between the last 5 taps (4 intervals); with fewer,
//     of those there are. One tap makes no tempo; the second gives the first one.
//   - A tap more than 2 s after the last starts a new count, and the tempo stays as it was.
//   - From the third tap, an interval more than 25 % away from the average of those before it is
//     set aside and changes nothing. If the next one is also more than 25 % away and within 25 %
//     of the one set aside, the tempo was changed on purpose: the count starts over from those two.
//   - The result is rounded to a whole BPM, inside 1 to 900.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace cli {

class TapTempo {
public:
    static constexpr std::int64_t kResetMs = 2000;
    static constexpr std::size_t kIntervals = 4;
    static constexpr double kTolerance = 0.25;

    // A tap at `nowMs`. The new tempo in BPM, or nothing if this tap makes none: the first of a
    // count, or one set aside.
    std::optional<int> tap(std::int64_t nowMs) {
        if (hasLast_ && nowMs - last_ > kResetMs) {
            intervals_.clear();
            aside_.reset();
            hasLast_ = false;
        }
        if (!hasLast_) {
            last_ = nowMs;
            hasLast_ = true;
            return std::nullopt;
        }
        const double interval = static_cast<double>(nowMs - last_);
        last_ = nowMs;

        if (!intervals_.empty()) {
            const double average = mean();
            if (std::abs(interval - average) > kTolerance * average) {
                if (aside_ && std::abs(interval - *aside_) <= kTolerance * *aside_) {
                    intervals_ = {*aside_, interval};  // the tempo changed on purpose
                    aside_.reset();
                } else {
                    aside_ = interval;
                    return std::nullopt;
                }
            } else {
                aside_.reset();
                push(interval);
            }
        } else {
            push(interval);
        }
        if (mean() <= 0) return std::nullopt;
        return std::clamp(static_cast<int>(std::lround(60000.0 / mean())), 1, 900);
    }

    void reset() {
        intervals_.clear();
        aside_.reset();
        hasLast_ = false;
    }

private:
    void push(double interval) {
        intervals_.push_back(interval);
        if (intervals_.size() > kIntervals) intervals_.erase(intervals_.begin());
    }
    double mean() const {
        double sum = 0;
        for (const double interval : intervals_) sum += interval;
        return sum / static_cast<double>(intervals_.size());
    }

    std::vector<double> intervals_;  // ms between the taps that count
    std::optional<double> aside_;    // an interval set aside, waiting to see if the next is like it
    std::int64_t last_ = 0;          // the last tap, counted or not
    bool hasLast_ = false;
};

}  // namespace cli

#endif  // TICKWAVE_CLI_TAP_TEMPO_HPP
