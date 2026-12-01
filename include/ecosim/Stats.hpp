#pragma once

#include <cstddef>
#include <iosfwd>

namespace ecosim {

/**
 * @brief A snapshot of the population at one moment, for plotting evolution.
 *
 * Plain data, computed by World::stats(). All means are 0 when there is no agent.
 */
struct PopulationStats {
    std::size_t agentCount = 0;   ///< Number of living agents.
    std::size_t foodCount = 0;    ///< Number of pieces of food in the world.
    float meanEnergy = 0.0f;      ///< Mean energy of the agents.
    float meanSpeed = 0.0f;       ///< Mean genome.maxSpeed of the agents.
    float meanPerception = 0.0f;  ///< Mean genome.perceptionRadius of the agents.
};

/**
 * @brief Writes the CSV header line, followed by a newline:
 *        time,agents,food,meanEnergy,meanSpeed,meanPerception
 *
 * @param out Any output stream: a std::ofstream for a file, or a
 *            std::ostringstream in the tests.
 */
void writeCsvHeader(std::ostream& out);

/**
 * @brief Writes one CSV line for @p stats at simulated time @p time, followed by a newline.
 *
 * The counts are written as integers. The time and the means are written in
 * fixed notation with exactly 3 decimals, for example:
 *   12.500,48,203,87.250,10.731,9.904
 *
 * The output does not depend on the state of @p out: its flags (showpos,
 * hex, scientific...), a pending width and its locale (a decimal separator
 * other than '.') are ignored. They are all restored before returning, even
 * if writing throws, so the caller's stream is left as it was.
 *
 * @param out   The stream to write to.
 * @param time  Simulated time, in seconds.
 * @param stats The values to write.
 */
void writeCsvRow(std::ostream& out, double time, const PopulationStats& stats);

} // namespace ecosim
