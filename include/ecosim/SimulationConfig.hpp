#pragma once

#include <cstddef>

namespace ecosim {

/**
 * @brief All the tunable parameters of a simulation.
 *
 * Plain data with sensible defaults. Later, it will be loaded from a JSON
 * file and edited live from the user interface, so no value is hard-coded
 * anywhere else in the simulation.
 */
struct SimulationConfig {
    std::size_t initialAgentCount = 50;   ///< Agents created by World::populate().
    std::size_t initialFoodCount = 100;   ///< Food created by World::populate().
    float initialEnergy = 100.0f;         ///< Energy of each agent created by populate().
    float agentSpeed = 10.0f;             ///< Speed of agents created by populate(), in units per second.
    float moveCostPerUnit = 0.5f;         ///< Energy lost per world unit travelled.
    float metabolismPerSecond = 1.0f;     ///< Energy lost per second just by being alive.
    float foodEnergy = 30.0f;             ///< Energy of each piece of food.
    float eatRadius = 1.5f;               ///< An agent eats food closer than this distance.
    float foodSpawnPerSecond = 5.0f;      ///< Pieces of food added per second of simulated time.
    std::size_t maxFood = 300;            ///< No food is spawned while this many pieces exist.
    float perceptionRadius = 10.0f;       ///< Agents see food strictly closer than this distance. 0 means blind.
    float wanderTurnRate = 3.0f;          ///< Maximum random turn per second, in radians, when no food is seen. 0 means straight lines.
};

/**
 * @brief Checks that every parameter of @p config is usable.
 *
 * Rules: every float must be finite (no NaN, no infinity); initialEnergy,
 * foodEnergy and eatRadius must be > 0; agentSpeed, moveCostPerUnit,
 * metabolismPerSecond, foodSpawnPerSecond, perceptionRadius and
 * wanderTurnRate must be >= 0. The counts can be
 * any value, including 0.
 *
 * @throws std::invalid_argument naming the first invalid parameter.
 */
void validate(const SimulationConfig& config);

} // namespace ecosim
