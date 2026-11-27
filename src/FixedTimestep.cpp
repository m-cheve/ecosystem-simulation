#include "ecosim/FixedTimestep.hpp"

#include <cmath>
#include <stdexcept>

namespace ecosim {

FixedTimestep::FixedTimestep(double stepSeconds, int maxStepsPerFrame)
    : stepSeconds_(stepSeconds), maxStepsPerFrame_(maxStepsPerFrame) {
    if (!(std::isfinite(stepSeconds) && stepSeconds > 0.0))
        throw std::invalid_argument("The duration of a simulation step must be finite and > 0");

    if (maxStepsPerFrame < 1)
        throw std::invalid_argument("The maximum steps per frame must be >= 1");
}

double FixedTimestep::stepSeconds() const noexcept {
    return stepSeconds_;
}

int FixedTimestep::maxStepsPerFrame() const noexcept {
    return maxStepsPerFrame_;
}

double FixedTimestep::accumulator() const noexcept {
    return accumulator_;
}

double FixedTimestep::alpha() const noexcept {
    return FixedTimestep::accumulator() / FixedTimestep::stepSeconds();
}

int FixedTimestep::advance(double frameSeconds) {
    if (!(std::isfinite(frameSeconds) && frameSeconds >= 0.0))
        throw std::invalid_argument("The time spent must be finite and >= 0");

    const double total = accumulator_ + frameSeconds;

    // Compare while still a double: the ratio can be far larger than INT_MAX,
    // and converting it to int would be undefined behaviour.
    const double due = std::floor(total / stepSeconds_);
    if (due > maxStepsPerFrame_) {
        accumulator_ = 0.0;
        return maxStepsPerFrame_;
    }

    // The remainder is derived from the step count (not from a separate
    // fmod), so steps * stepSeconds + remainder always equals total.
    int steps = static_cast<int>(due);
    double remainder = total - steps * stepSeconds_;

    // The division may have rounded up or down by one step.
    if (remainder < 0.0) {
        --steps;
        remainder += stepSeconds_;
    } else if (remainder >= stepSeconds_) {
        ++steps;
        remainder -= stepSeconds_;
    }
    // Keep the documented range [0, stepSeconds) despite float rounding.
    if (remainder < 0.0 || remainder >= stepSeconds_) remainder = 0.0;

    if (steps > maxStepsPerFrame_) {
        accumulator_ = 0.0;
        return maxStepsPerFrame_;
    }

    accumulator_ = remainder;
    return steps;
}

} // namespace ecosim
