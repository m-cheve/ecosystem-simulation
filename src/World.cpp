#include "ecosim/World.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <numbers>
#include <algorithm>
#include <utility>

namespace ecosim {

namespace {

/// Returns @p size if it is finite and strictly positive, throws otherwise.
float validateSize(float size) {
    if (!(std::isfinite(size) && size > 0.0f)) {
        throw std::invalid_argument("The width and height must be finite and strictly positive");
    }
    return size;
}

/// @brief Throws an exception if @p dt is infinite or <= 0
/// @param dt the elapsed time
/// @throws std::invalid_argument if dt is not finite (NaN or infinity)
///         or not strictly positive. The world is left unchanged.
void validateDt(double dt) {
    if (!(std::isfinite(dt) && dt > 0.0)) {
        throw std::invalid_argument("The elapsed time must be finite and > 0");
    }
}

/// Validate @p config
/// @throw std::invalid_argument naming the first invalid parameter.
SimulationConfig validateConfig(const SimulationConfig& config) {
    validate(config);
    return config;
}

/// Wraps @p value into the range [0, size). @p size must be finite and > 0.
float wrapCoordinate(float value, float size) noexcept {
    if (value >= 0.0f && value < size) return value;

    float r = std::fmod(value, size);
    if (r < 0.0f) r += size;
    // A tiny negative r can round up to exactly size in float.
    if (r >= size) r = 0.0f;

    return r;
}

} // namespace

World::World(float width, float height, const SimulationConfig& config, std::uint64_t seed)
    : width_(validateSize(width)),
      height_(validateSize(height)),
      config_(validateConfig(config)),
      rng_(seed),
      foodGrid_(width_, height_, config_.gridCellSize)
{}

float World::width() const noexcept {
    return width_;
}

float World::height() const noexcept {
    return height_;
}

std::uint64_t World::tickCount() const noexcept {
    return tickCount_;
}

double World::elapsedTime() const noexcept {
    return elapsedTime_;
}

const SimulationConfig& World::config() const noexcept {
    return config_;
}

const std::vector<Agent>& World::agents() const noexcept {
    return agents_;
}

const std::vector<Food>& World::food() const noexcept {
    return food_;
}

const SpatialGrid& World::foodGrid() const noexcept {
    return foodGrid_;
}

void World::populate() {
    // All randomness comes from rng_, the world's only random engine.
    std::uniform_real_distribution<float> gen_x(0.0f, width_);
    std::uniform_real_distribution<float> gen_y(0.0f, height_);
    const float pi = std::numbers::pi_v<float>;
    std::uniform_real_distribution<float> gen_angle(0.0f, 2.0f * pi);

    for (std::size_t a = 0; a < config_.initialAgentCount; a++) {
        const float agent_x = gen_x(rng_);
        const float agent_y = gen_y(rng_);
        const float agent_angle = gen_angle(rng_);

        const Vec2 direction = {std::cos(agent_angle), std::sin(agent_angle)};

        // spawnAgent() wraps the position: no need to do it here.
        const Genome genome = {config_.agentSpeed, config_.perceptionRadius};
        spawnAgent(Agent{{agent_x, agent_y}, direction * genome.maxSpeed, config_.initialEnergy, genome});
    }

    for (std::size_t f = 0; f < config_.initialFoodCount; f++) {
        const float food_x = gen_x(rng_);
        const float food_y = gen_y(rng_);

        spawnFood(Food{{food_x, food_y}, config_.foodEnergy});
    }
}

void World::spawnAgent(const Agent& agent) {
    Agent wrappedAgent = agent;
    wrappedAgent.position = wrap(agent.position);
    agents_.push_back(wrappedAgent);
}

void World::spawnFood(const Food& food) {
    Food wrappedFood = {World::wrap(food.position), food.energy};
    food_.push_back(wrappedFood);
    foodGrid_.insert(food_.size() - 1, wrappedFood.position);
}

PopulationStats World::stats() const {
    PopulationStats result;
    result.agentCount = agents_.size();
    result.foodCount = food_.size();
    if (agents_.empty()) return result; // the means stay 0, not 0 / 0 = NaN

    // Sum in double: a float sum stops growing once it is large compared to
    // each term (1e8f + 1.0f == 1e8f), which skews the mean of big populations.
    double totalEnergy = 0.0;
    double totalSpeed = 0.0;
    double totalPerception = 0.0;
    for (const Agent& agent : agents_) {
        totalEnergy += agent.energy;
        totalSpeed += agent.genome.maxSpeed;
        totalPerception += agent.genome.perceptionRadius;
    }

    const double count = static_cast<double>(agents_.size());
    result.meanEnergy = static_cast<float>(totalEnergy / count);
    result.meanSpeed = static_cast<float>(totalSpeed / count);
    result.meanPerception = static_cast<float>(totalPerception / count);
    return result;
}

void World::step(double dt) {
    validateDt(dt);

    steerAgents(dt);
    moveAgents(dt);
    feedAgents();
    removeDeadAgents();
    reproduceAgents();
    spawnRandomFood(dt);

    tickCount_++;
    elapsedTime_ += dt;
}

float World::wrapX(float x) const noexcept {
    return wrapCoordinate(x, width_);
}

float World::wrapY(float y) const noexcept {
    return wrapCoordinate(y, height_);
}

Vec2 World::wrap(Vec2 position) const noexcept {
    return {wrapX(position.x), wrapY(position.y)};
}

float World::distanceSquared(Vec2 a, Vec2 b) const noexcept {
    return lengthSquared(delta(a, b));
}

Vec2 World::delta(Vec2 from, Vec2 to) const noexcept {
    float dx = to.x - from.x;
    if (dx >  width_ * 0.5f) dx -= width_;
    else if (dx < -width_ * 0.5f) dx += width_;

    float dy = to.y - from.y;
    if (dy >  height_ * 0.5f) dy -= height_;
    else if (dy < -height_ * 0.5f) dy += height_;

    return {dx, dy};
}

std::optional<std::size_t> World::nearestFood(Vec2 position,
                                              float radius) const {
    if (!(std::isfinite(radius) && radius >= 0.0f))
        throw std::invalid_argument("The radius must be finite and >= 0");

    // TODO(step 5): replace the scan of the whole vector below with
    // foodGrid_.query(position, radius, queryBuffer_), then check the exact
    // distance of each candidate only.
    // Careful: the candidates come in no particular order. A scan by index
    // keeps the lowest index on a tie; the new loop must do the same, or the
    // simulation stops being identical (see test_food_grid.cpp).
    std::optional<std::size_t> result = std::nullopt;

    foodGrid_.query(position, radius, queryBuffer_);

    // Any food within the radius is strictly closer than this.
    float bestDistance = radius * radius;

    for (std::size_t foodID : queryBuffer_) {
        const float foodDistance = distanceSquared(position, food_[foodID].position);
        if (foodDistance == bestDistance && result) {
            result = result < foodID ? result: foodID;
            continue;
        }
        if (foodDistance < bestDistance) {
            bestDistance = foodDistance;
            result = foodID;
        }
    }
    return result;
}

void World::steerAgents(double dt) {
    // dt was already validated by step().
    const float fdt = static_cast<float>(dt);
    const float maxTurn = config_.wanderTurnRate * fdt;
    std::uniform_real_distribution<float> gen_angle(-maxTurn, maxTurn);

    for (Agent& agent : agents_) {
        if (const auto index = nearestFood(agent.position, agent.genome.perceptionRadius)) {
            const Food& nearest = food_[*index];

            if (agent.position == nearest.position) continue;

            const Vec2 path = delta(agent.position, nearest.position);
            agent.velocity = length(agent.velocity) * normalized(path);
        } else if (maxTurn > 0.0f) {
            // As documented: no random number is drawn when the agent cannot turn.
            agent.velocity = rotated(agent.velocity, gen_angle(rng_));
        }
    }
}

void World::reproduceAgents() {
    const float pi = std::numbers::pi_v<float>;
    std::uniform_real_distribution<float> gen_angle(0.0f, 2.0f * pi);

    // Only the agents alive at the start of this phase may reproduce: children
    // are pushed to agents_ during the loop and must wait for the next step.
    const std::size_t parentCount = agents_.size();

    for (std::size_t i = 0; i < parentCount; ++i) {
        // `parent` is only valid until spawnAgent(): push_back may reallocate
        // agents_ and leave it dangling. Everything the child needs is copied
        // into locals first, and `parent` is not used after the spawn.
        Agent& parent = agents_[i];
        if (!(parent.energy >= config_.reproductionThreshold)) continue;

        const float childEnergy = parent.energy * config_.offspringEnergyFraction;
        parent.energy -= childEnergy;

        // As documented: the mutation draws come first, then the direction.
        const Genome childGenome = mutated(parent.genome, config_.mutationStdDev,
                                           config_.genomeBounds, rng_);
        const float angle = gen_angle(rng_);
        const Vec2 direction = {std::cos(angle), std::sin(angle)};
        const Vec2 birthPlace = parent.position;

        spawnAgent(Agent{birthPlace, direction * childGenome.maxSpeed, childEnergy, childGenome});
        // Do not touch `parent` below this line.
    }
}

void World::moveAgents(double dt) {
    const float fdt = static_cast<float>(dt);

    for (Agent& agent : agents_) {
        const Vec2 newPosition = wrap(agent.position + agent.velocity * fdt);
        const float energyCost = (config_.moveCostPerUnit * length(agent.velocity) +
                config_.metabolismPerSecond +
                config_.perceptionCostPerUnit *
                agent.genome.perceptionRadius
            ) * fdt;

        agent.position = newPosition;
        agent.energy -= energyCost;
    }
}

void World::feedAgents() {
    // TODO(step 5): use foodGrid_ instead of scanning every piece for every agent.
    // Hints:
    //  - erase() inside the loop shifts the indices and makes the grid wrong:
    //    mark the eaten food instead (a std::vector<char> of flags), and
    //    remove it in one pass after the loop, keeping the order of the rest
    //    (O(n) instead of O(n) per erase()).
    //  - For each agent, query the grid with eatRadius, and process the
    //    candidates in increasing index order (sort them): float additions
    //    in another order would change the last bits of the energy.
    //  - The indices have changed after the removal: rebuild the grid
    //    (clear() then insert() every piece). Only when something was eaten.
    const float eatRadiusSquare = config_.eatRadius * config_.eatRadius;


    std::vector<char> eaten(food_.size(), 0);
    bool anyEaten = false;

    for (Agent& agent : agents_) {
        foodGrid_.query(agent.position, config_.eatRadius, queryBuffer_);

        std::sort(queryBuffer_.begin(), queryBuffer_.end());

        for (const std::size_t foodID: queryBuffer_) {
            const Food& food = food_[foodID];

            if (distanceSquared(agent.position, food.position) < eatRadiusSquare
                             && eaten[foodID] == 0) {
                agent.energy += food.energy;
                eaten[foodID] = 1;
                anyEaten = true;
            }
        }
    }

    if (anyEaten) {
        foodGrid_.clear();
        std::size_t kept = 0;
        for (std::size_t i = 0; i < eaten.size(); ++i) {
            if (eaten[i] == 0) {
                std::swap(food_[kept], food_[i]);
                foodGrid_.insert(kept, food_[kept].position);
                ++kept;
            }
        }
        food_.resize(kept);
    }
}

void World::removeDeadAgents() {
    std::erase_if(agents_, [](const Agent& agent) { return agent.energy <= 0.0f; });
}

void World::spawnRandomFood(double dt) {
    foodSpawnAccumulator_ += static_cast<double>(config_.foodSpawnPerSecond) * dt;

    // Compare while still a double: the accumulator can be far larger than
    // any std::size_t (foodSpawnPerSecond may be as large as FLT_MAX), and
    // converting such a value to an integer is undefined behaviour.
    const double due = std::floor(foodSpawnAccumulator_);
    const std::size_t room = food_.size() < config_.maxFood ? config_.maxFood - food_.size() : 0;

    std::size_t toSpawn = 0;
    if (due > static_cast<double>(room)) {
        // Not everything fits: fill up to maxFood and discard the rest.
        toSpawn = room;
        foodSpawnAccumulator_ = 0.0;
    } else {
        toSpawn = static_cast<std::size_t>(due); // safe: due <= room
        foodSpawnAccumulator_ -= due;
    }

    std::uniform_real_distribution<float> gen_x(0.0f, width_);
    std::uniform_real_distribution<float> gen_y(0.0f, height_);

    for (std::size_t i = 0; i < toSpawn; ++i) {
        const float foodX = gen_x(rng_);
        const float foodY = gen_y(rng_);
        spawnFood(Food{{foodX, foodY}, config_.foodEnergy});
    }
}

} // namespace ecosim
