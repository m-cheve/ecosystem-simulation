#pragma once

#include "ecosim/Agent.hpp"
#include "ecosim/SimulationConfig.hpp"
#include "ecosim/SpatialGrid.hpp"
#include "ecosim/Stats.hpp"
#include "ecosim/Vec2.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

namespace ecosim {

/**
 * @brief The 2D simulation world.
 *
 * The world is a toroidal rectangle: an entity leaving through one edge
 * comes back through the opposite edge. It advances in fixed time steps
 * and knows nothing about rendering.
 *
 * All randomness comes from one random engine owned by the world and seeded
 * at construction: the same size, configuration and seed always produce
 * exactly the same simulation.
 */
class World {
public:
    /**
     * @brief Creates an empty world (no agent, no food) of the given size.
     *
     * @param width  Width of the world, in world units. Must be finite and > 0.
     * @param height Height of the world, in world units. Must be finite and > 0.
     * @param config Parameters of the simulation. Must pass validate().
     * @param seed   Seed of the random engine. Same seed, same simulation.
     * @throws std::invalid_argument if width or height is not finite
     *         (NaN or infinity) or not strictly positive, or if @p config
     *         is invalid.
     */
    World(float width, float height, const SimulationConfig& config = {}, std::uint64_t seed = 0);

    /// @brief Returns the width of the world, in world units.
    [[nodiscard]] float width() const noexcept;

    /// @brief Returns the height of the world, in world units.
    [[nodiscard]] float height() const noexcept;

    /// @brief Returns how many times step() has been called since creation.
    [[nodiscard]] std::uint64_t tickCount() const noexcept;

    /// @brief Returns the total simulated time since creation, in seconds.
    [[nodiscard]] double elapsedTime() const noexcept;

    /// @brief Returns the configuration given at construction.
    [[nodiscard]] const SimulationConfig& config() const noexcept;

    /// @brief Returns the living agents, in creation order.
    [[nodiscard]] const std::vector<Agent>& agents() const noexcept;

    /// @brief Returns the food currently lying in the world, in creation order.
    [[nodiscard]] const std::vector<Food>& food() const noexcept;

    /**
     * @brief Fills the world with its initial population.
     *
     * Adds config().initialAgentCount agents and config().initialFoodCount
     * pieces of food, at uniformly random positions inside the world.
     * Each agent gets config().initialEnergy, a genome of
     * {config().agentSpeed, config().perceptionRadius} (not clamped), and a
     * velocity of length genome.maxSpeed in a uniformly random direction.
     * Each piece of food gets config().foodEnergy.
     */
    void populate();

    /**
     * @brief Adds one agent. Its position is wrapped into the world first.
     */
    void spawnAgent(const Agent& agent);

    /**
     * @brief Adds one piece of food. Its position is wrapped into the world first.
     *
     * Its index (food().size() - 1 after the call) is inserted into foodGrid().
     *
     * @throws std::invalid_argument if a coordinate of the position is not
     *         finite (NaN or infinity). The world is left unchanged.
     */
    void spawnFood(const Food& food);

    /**
     * @brief Returns the spatial grid of the food.
     *
     * Built with the size of the world and config().gridCellSize.
     * Invariant, true between any two public calls: the grid holds exactly
     * the indices 0 .. food().size() - 1, each once, in the cell of the
     * position of that food. Exposed so the tests can check this invariant.
     */
    [[nodiscard]] const SpatialGrid& foodGrid() const noexcept;

    /**
     * @brief Returns a snapshot of the population: counts and means.
     *
     * The means are computed over the living agents; they are all 0 when
     * there is no agent.
     */
    [[nodiscard]] PopulationStats stats() const;

    /**
     * @brief Advances the simulation by one fixed time step.
     *
     * In this order:
     *  1. steerAgents(dt)
     *  2. moveAgents(dt)
     *  3. feedAgents()
     *  4. removeDeadAgents()
     *  5. reproduceAgents()
     *  6. spawnRandomFood(dt)
     *  7. increments the tick counter and adds @p dt to the elapsed time.
     *
     * Because agents eat before dead agents are removed, an agent whose
     * energy dropped to 0 or below while moving onto food survives if that
     * food brings it back above 0.
     *
     * @param dt Duration of the step, in seconds. Must be finite and > 0.
     * @throws std::invalid_argument if dt is not finite (NaN or infinity)
     *         or not strictly positive. The world is left unchanged.
     */
    void step(double dt);

    /**
     * @brief Wraps an x coordinate into the range [0, width).
     *
     * Examples with width = 100: 105 -> 5, -5 -> 95, 100 -> 0.
     *
     * @param x Any x coordinate, possibly outside the world.
     * @return The equivalent coordinate inside the world.
     */
    [[nodiscard]] float wrapX(float x) const noexcept;

    /**
     * @brief Wraps a y coordinate into the range [0, height).
     *
     * Same rule as wrapX(), using the height of the world.
     *
     * @param y Any y coordinate, possibly outside the world.
     * @return The equivalent coordinate inside the world.
     */
    [[nodiscard]] float wrapY(float y) const noexcept;

    /// @brief Wraps both coordinates of @p position into the world.
    [[nodiscard]] Vec2 wrap(Vec2 position) const noexcept;

    /**
     * @brief Returns the squared shortest distance between two points of the world.
     *
     * On a torus, the shortest path may cross an edge: in a world of width 100,
     * x = 1 and x = 99 are only 2 units apart. On each axis, the distance is
     * the smaller of |a - b| and size - |a - b|.
     *
     * @param a A point inside the world.
     * @param b A point inside the world.
     */
    [[nodiscard]] float distanceSquared(Vec2 a, Vec2 b) const noexcept;

    /**
     * @brief Returns the shortest displacement from @p from to @p to on the torus.
     *
     * On each axis, the result is the difference to - from, shifted by one
     * world size when that gives a shorter path, so each component lies in
     * [-size / 2, size / 2]. Example in a world of width 100: from x = 99 to
     * x = 1, the displacement is +2 (through the edge), not -98.
     * lengthSquared(delta(a, b)) equals distanceSquared(a, b).
     *
     * @param from A point inside the world.
     * @param to   A point inside the world.
     */
    [[nodiscard]] Vec2 delta(Vec2 from, Vec2 to) const noexcept;

    /**
     * @brief Finds the piece of food closest to @p position, within @p radius.
     *
     * Only food strictly closer than @p radius counts (using distanceSquared(),
     * so the search goes through the edges of the world). When several pieces
     * are at exactly the same distance, the one with the lowest index wins.
     *
     * Uses foodGrid(): only the food in the cells around @p position is
     * checked. The result is exactly the one of a scan of the whole food()
     * vector, ties included.
     *
     * @param position A point inside the world.
     * @param radius   The search radius. Must be finite and >= 0; 0 never
     *                 finds anything.
     * @return The index of that food in food(), or std::nullopt if there is none.
     * @throws std::invalid_argument if the radius is not finite (NaN or
     *         infinity) or is < 0.
     */
    [[nodiscard]] std::optional<std::size_t> nearestFood(Vec2 position, float radius) const;

    /**
     * @brief Returns the energy @p agent loses per second at its current velocity.
     *
     * moveCostPerUnit * length(velocity) + metabolismPerSecond
     *   + perceptionCostPerUnit * genome.perceptionRadius.
     * step(dt) removes exactly this value * dt from each agent (before eating).
     * Always >= 0 for a valid configuration.
     *
     * @param agent  Any agent: it does not have to be in this world.
     * @return The energy cost per second of @p agent, with this world's configuration.
     */
    [[nodiscard]] float energyCostPerSecond(const Agent& agent) const noexcept;

private:
    /**
     * @brief Chooses the direction of every agent for this step.
     *
     * Steering changes the direction of the velocity, never its length: each
     * agent keeps its current speed. For each agent, in order:
     *  - If nearestFood(position, genome.perceptionRadius) finds food, the velocity
     *    points straight at it, along the shortest path on the torus (delta()).
     *    If that food is exactly at the agent's position, the velocity is
     *    left unchanged.
     *  - Otherwise the agent wanders: its velocity is rotated by an angle drawn
     *    uniformly in [-wanderTurnRate * dt, +wanderTurnRate * dt] from rng_.
     *    When wanderTurnRate is 0, the velocity is left unchanged and no random
     *    number is drawn.
     * An agent with a zero velocity stays still.
     *
     * @param dt Duration of the step, in seconds. It is not checked here:
     *           step() has already validated it (finite and > 0).
     */
    void steerAgents(double dt);

    /**
     * @brief Moves every agent by velocity * dt, wraps it into the world, and
     *        removes from its energy:
     *        moveCostPerUnit * (distance travelled)
     *        + (metabolismPerSecond + perceptionCostPerUnit * genome.perceptionRadius) * dt.
     */
    void moveAgents(double dt);

    /**
     * @brief Lets agents eat the food within eatRadius.
     *
     * Agents are processed in order; each agent eats every piece of food
     * strictly closer than eatRadius (using distanceSquared()), gaining its
     * energy. A piece of food is eaten at most once: an agent earlier in the
     * vector has priority. An agent eating several pieces in the same step
     * adds their energies in increasing index order (float additions are not
     * associative: another order would change the last bits).
     *
     * Uses foodGrid() to find the candidates. The eaten food is removed
     * afterwards, keeping the order of the remaining food, and the grid is
     * rebuilt if anything was eaten.
     */
    void feedAgents();

    /// @brief Removes every agent whose energy is <= 0.
    void removeDeadAgents();

    /**
     * @brief Lets every agent with enough energy give birth to one child.
     *
     * Only the agents alive at the start of this phase are considered: a
     * child born during this step does not reproduce in the same step.
     * For each agent, in order, whose energy is >= reproductionThreshold:
     *  - the child receives energy * offspringEnergyFraction, which the
     *    parent loses;
     *  - the child's genome is mutated(parent genome, mutationStdDev,
     *    genomeBounds, rng_);
     *  - the child starts at the parent's position, with a velocity of length
     *    child genome.maxSpeed in a uniformly random direction drawn from rng_
     *    (after the mutation draws).
     * Children are added at the end of agents(), in the order of their parents.
     */
    void reproduceAgents();

    /**
     * @brief Adds food at random positions at a steady rate.
     *
     * Adds foodSpawnPerSecond * dt to an accumulator, then spawns one piece of
     * food for every whole unit in it, keeping the fractional part for the
     * next step. Each piece gets config().foodEnergy and a uniformly random
     * position inside the world, drawn from rng_.
     *
     * food().size() never goes above maxFood. When more whole units are due
     * than there is room left, the world is filled up to maxFood and the whole
     * accumulator, fractional part included, is discarded rather than spawned
     * later.
     */
    void spawnRandomFood(double dt);

    float width_ = 0.0f;                ///< Width of the world, in world units.
    float height_ = 0.0f;               ///< Height of the world, in world units.
    SimulationConfig config_;           ///< Parameters of the simulation.
    std::mt19937_64 rng_;               ///< The only source of randomness of the world.
    std::vector<Agent> agents_;         ///< Living agents.
    std::vector<Food> food_;            ///< Food lying in the world.
    double foodSpawnAccumulator_ = 0.0; ///< Fractional food waiting to be spawned.
    std::uint64_t tickCount_ = 0;       ///< Number of steps performed.
    double elapsedTime_ = 0.0;          ///< Total simulated time, in seconds.
    SpatialGrid foodGrid_;              ///< Index of food_ by position (see foodGrid()).
    /// Scratch buffer for foodGrid_.query(), reused to avoid an allocation per
    /// query. `mutable` because nearestFood() is const: the buffer is not part
    /// of the observable state of the world. (Not thread-safe: two threads
    /// calling nearestFood() on the same world would share it.)
    mutable std::vector<std::size_t> queryBuffer_;
};

} // namespace ecosim
