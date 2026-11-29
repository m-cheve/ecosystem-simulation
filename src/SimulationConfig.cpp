#include "ecosim/SimulationConfig.hpp"

#include <cmath>
#include <stdexcept>

namespace ecosim {

    namespace floatvalidation {
        bool isValidFloat(float f, bool canBeZero) {
            return std::isfinite(f) && f >= 0 && (canBeZero || f > 0);
        }
    }


void validate(const SimulationConfig& config) {
    // TODO: check each rule documented in SimulationConfig.hpp and throw
    // std::invalid_argument with a message naming the faulty parameter.
    // Hint: two small helpers in an anonymous namespace ("finite and > 0",
    // "finite and >= 0") keep this function short.
    bool canBeZero = true;
    bool cannotBeZero = false;

    if (!(floatvalidation::isValidFloat(config.initialEnergy, cannotBeZero)))
        throw std::invalid_argument("initialEnergy must be finite and > 0");

    if (!(floatvalidation::isValidFloat(config.agentSpeed, canBeZero)))
        throw std::invalid_argument("agentSpeed must be finite and >= 0");

    if (!(floatvalidation::isValidFloat(config.moveCostPerUnit, canBeZero)))
        throw std::invalid_argument("moveCostPerUnit must be finite and >= 0");

    if (!(floatvalidation::isValidFloat(config.metabolismPerSecond, canBeZero)))
        throw std::invalid_argument("metabolismPerSecond must be finite and >= 0");

    if (!(floatvalidation::isValidFloat(config.foodEnergy, cannotBeZero)))
        throw std::invalid_argument("foodEnergy must be finite and > 0");

    if (!(floatvalidation::isValidFloat(config.eatRadius, cannotBeZero)))
        throw std::invalid_argument("eatRadius must be finite and > 0");

    if (!(floatvalidation::isValidFloat(config.foodSpawnPerSecond, canBeZero)))
        throw std::invalid_argument("foodSpawnPerSecond must be finite and >= 0");

    if (!(floatvalidation::isValidFloat(config.perceptionRadius, canBeZero)))
        throw std::invalid_argument("perceptionRadius must be finite and >= 0");

    if (!(floatvalidation::isValidFloat(config.wanderTurnRate, canBeZero)))
        throw std::invalid_argument("wanderTurnRate must be finite and >= 0");
}

} // namespace ecosim
