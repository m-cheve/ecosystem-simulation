#pragma once

#include "ecosim/Genome.hpp"
#include "ecosim/Vec2.hpp"

namespace ecosim {

/**
 * @brief One living creature of the simulation.
 *
 * Plain data, stored by value in a std::vector inside World: no virtual
 * functions, no pointers. The behaviour lives in World, which runs over all
 * agents at once.
 */
struct Agent {
    Vec2 position;        ///< Position in the world, always inside [0, width) x [0, height).
    Vec2 velocity;        ///< Movement per second, in world units.
    float energy = 0.0f;  ///< The agent dies when this reaches 0 or less.
    Genome genome;        ///< Heritable traits. Default: speed 0 and blind.
};

/**
 * @brief A piece of food lying in the world, waiting to be eaten.
 */
struct Food {
    Vec2 position;        ///< Position in the world, always inside [0, width) x [0, height).
    float energy = 0.0f;  ///< Energy given to the agent that eats it.
};

} // namespace ecosim
