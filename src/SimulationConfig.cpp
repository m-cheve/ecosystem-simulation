#include "ecosim/SimulationConfig.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace ecosim {

namespace {

/// Throws std::invalid_argument naming @p name unless @p value is finite and > 0.
void requirePositive(float value, const char* name) {
    if (!(std::isfinite(value) && value > 0.0f)) {
        throw std::invalid_argument(std::string(name) + " must be finite and > 0");
    }
}

/// Throws std::invalid_argument naming @p name unless @p value is finite and >= 0.
void requireNonNegative(float value, const char* name) {
    if (!(std::isfinite(value) && value >= 0.0f)) {
        throw std::invalid_argument(std::string(name) + " must be finite and >= 0");
    }
}

} // namespace

void validate(const SimulationConfig& config) {
    // Checked in the declaration order of SimulationConfig, so the first
    // invalid parameter is the one reported.
    requirePositive(config.initialEnergy, "initialEnergy");
    requireNonNegative(config.agentSpeed, "agentSpeed");
    requireNonNegative(config.moveCostPerUnit, "moveCostPerUnit");
    requireNonNegative(config.metabolismPerSecond, "metabolismPerSecond");
    requirePositive(config.foodEnergy, "foodEnergy");
    requirePositive(config.eatRadius, "eatRadius");
    requireNonNegative(config.foodSpawnPerSecond, "foodSpawnPerSecond");
    requireNonNegative(config.perceptionRadius, "perceptionRadius");
    requireNonNegative(config.wanderTurnRate, "wanderTurnRate");
    requireNonNegative(config.perceptionCostPerUnit, "perceptionCostPerUnit");
    requirePositive(config.reproductionThreshold, "reproductionThreshold");

    if (!(config.offspringEnergyFraction > 0.0f && config.offspringEnergyFraction < 1.0f)) {
        throw std::invalid_argument("offspringEnergyFraction must be strictly between 0 and 1");
    }

    requireNonNegative(config.mutationStdDev, "mutationStdDev");

    requireNonNegative(config.genomeBounds.min.maxSpeed, "genomeBounds.min.maxSpeed");
    requireNonNegative(config.genomeBounds.min.perceptionRadius, "genomeBounds.min.perceptionRadius");
    requireNonNegative(config.genomeBounds.max.maxSpeed, "genomeBounds.max.maxSpeed");
    requireNonNegative(config.genomeBounds.max.perceptionRadius, "genomeBounds.max.perceptionRadius");

    if (config.genomeBounds.min.maxSpeed > config.genomeBounds.max.maxSpeed) {
        throw std::invalid_argument("genomeBounds.min.maxSpeed must be <= genomeBounds.max.maxSpeed");
    }
    if (config.genomeBounds.min.perceptionRadius > config.genomeBounds.max.perceptionRadius) {
        throw std::invalid_argument("genomeBounds.min.perceptionRadius must be <= genomeBounds.max.perceptionRadius");
    }

    requirePositive(config.gridCellSize, "gridCellSize");
}

} // namespace ecosim
