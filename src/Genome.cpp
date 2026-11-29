#include "ecosim/Genome.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ecosim {

namespace {

/// Clamps @p value into [lo, hi]. NaN gives @p lo.
/// Unlike std::clamp, this is defined even if lo > hi (the result is then lo).
float clampTrait(float value, float lo, float hi) noexcept {
    if (std::isnan(value)) return lo;
    return std::max(lo, std::min(value, hi));
}

} // namespace

Genome clamped(const Genome& genome, const GenomeBounds& bounds) noexcept {
    return {
        clampTrait(genome.maxSpeed, bounds.min.maxSpeed, bounds.max.maxSpeed),
        clampTrait(genome.perceptionRadius, bounds.min.perceptionRadius, bounds.max.perceptionRadius),
    };
}

Genome mutated(const Genome& parent, float stdDev,
               const GenomeBounds& bounds,
               std::mt19937_64& rng) {
    // std::normal_distribution requires stdDev > 0: anything else is undefined behaviour.
    if (!(std::isfinite(stdDev) && stdDev >= 0.0f)) {
        throw std::invalid_argument("The mutation standard deviation must be finite and >= 0");
    }
    // no random number is drawn when there is no mutation.
    if (stdDev == 0.0f) return clamped(parent, bounds);

    std::normal_distribution<float> distribution(0.0f, stdDev);
    const float maxSpeedChange = distribution(rng);
    const float perceptionRadiusChange = distribution(rng);
    const Genome result = {
        parent.maxSpeed * (1.0f + maxSpeedChange),
        parent.perceptionRadius * (1.0f + perceptionRadiusChange),
    };
    return clamped(result, bounds);
}

} // namespace ecosim
