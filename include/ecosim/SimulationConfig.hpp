#pragma once

#include "ecosim/Genome.hpp"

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
    float agentSpeed = 10.0f;             ///< genome.maxSpeed of agents created by populate(), in units per second.
    float moveCostPerUnit = 0.5f;         ///< Energy lost per world unit travelled.
    float metabolismPerSecond = 1.0f;     ///< Energy lost per second just by being alive.
    float foodEnergy = 30.0f;             ///< Energy of each piece of food.
    float eatRadius = 1.5f;               ///< An agent eats food closer than this distance.
    float foodSpawnPerSecond = 5.0f;      ///< Pieces of food added per second of simulated time.
    std::size_t maxFood = 300;            ///< No food is spawned while this many pieces exist.
    float perceptionRadius = 10.0f;       ///< genome.perceptionRadius of agents created by populate(). 0 means blind.
    float wanderTurnRate = 3.0f;          ///< Maximum random turn per second, in radians, when no food is seen. 0 means straight lines.
    float perceptionCostPerUnit = 0.05f;  ///< Energy lost per second per unit of genome.perceptionRadius: seeing far is not free.
    float reproductionThreshold = 150.0f; ///< An agent with at least this much energy reproduces.
    float offspringEnergyFraction = 0.5f; ///< Fraction of the parent's energy given to its child.
    float mutationStdDev = 0.1f;          ///< Standard deviation of the relative mutation of each trait (see mutated()).
    GenomeBounds genomeBounds;            ///< Range allowed for each trait after a mutation.
    float gridCellSize = 10.0f;           ///< Smallest side of a cell of the spatial grid (see SpatialGrid). Only changes speed, never results.
};

/**
 * @brief Checks that every parameter of @p config is usable.
 *
 * Rules: every float must be finite (no NaN, no infinity); initialEnergy,
 * foodEnergy and eatRadius must be > 0; agentSpeed, moveCostPerUnit,
 * metabolismPerSecond, foodSpawnPerSecond, perceptionRadius,
 * wanderTurnRate, perceptionCostPerUnit and mutationStdDev must be >= 0;
 * reproductionThreshold must be > 0; offspringEnergyFraction must be
 * strictly between 0 and 1. In genomeBounds, every value must be finite and
 * >= 0, and each min must be <= the matching max. The counts can be any
 * value, including 0. gridCellSize must be > 0.
 *
 * agentSpeed and perceptionRadius do not have to lie inside genomeBounds:
 * the bounds only apply to mutated genomes.
 *
 * @throws std::invalid_argument naming the first invalid parameter.
 */
void validate(const SimulationConfig& config);

} // namespace ecosim
