#pragma once

#include <random>

namespace ecosim {

/**
 * @brief The heritable traits of an agent.
 *
 * Plain data. A child gets a mutated copy of its parent's genome, so these
 * values evolve over generations under natural selection.
 */
struct Genome {
    float maxSpeed = 0.0f;          ///< Speed of the agent, in world units per second.
    float perceptionRadius = 0.0f;  ///< The agent sees food strictly closer than this distance.
};

/**
 * @brief The range allowed for each trait of a genome.
 *
 * Mutation never produces a value outside [min, max]. Without bounds, a
 * trait could drift to absurd values (a negative speed, an infinite radius).
 */
struct GenomeBounds {
    Genome min{0.5f, 0.0f};    ///< Smallest value of each trait.
    Genome max{50.0f, 50.0f};  ///< Largest value of each trait.
};

/**
 * @brief Returns @p genome with each trait clamped into [bounds.min, bounds.max].
 *
 * A NaN trait becomes the minimum of its range, so the result is always
 * inside the bounds. Each min should be <= the matching max (validate()
 * checks it for SimulationConfig::genomeBounds); otherwise that trait
 * becomes its min.
 */
[[nodiscard]] Genome clamped(const Genome& genome, const GenomeBounds& bounds) noexcept;

/**
 * @brief Returns a mutated copy of @p parent.
 *
 * Each trait is multiplied by (1 + n), where n is drawn from a normal
 * distribution of mean 0 and standard deviation @p stdDev. The draws happen
 * in the declaration order of the traits (maxSpeed, then perceptionRadius).
 * The result is then clamped into @p bounds.
 *
 * The mutation is relative: with stdDev = 0.1, a trait typically changes by
 * about 10%, whatever its scale.
 *
 * When @p stdDev is 0, no random number is drawn and the result is
 * clamped(parent, bounds).
 *
 * Because the change is a multiplication, a trait equal to 0 stays 0 forever:
 * a blind lineage never regains sight.
 *
 * @param parent The genome to copy.
 * @param stdDev Standard deviation of the relative change. Must be finite and >= 0.
 * @param bounds The allowed range of each trait.
 * @param rng    The random engine to draw from. It is passed by reference:
 *               a copy would replay the same numbers again and again.
 * @throws std::invalid_argument if @p stdDev is not finite (NaN or infinity)
 *         or is < 0. No random number is drawn.
 */
[[nodiscard]] Genome mutated(const Genome& parent, float stdDev, const GenomeBounds& bounds,
                             std::mt19937_64& rng);

} // namespace ecosim
