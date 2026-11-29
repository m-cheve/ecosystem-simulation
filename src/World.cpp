#include "ecosim/World.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <numbers>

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
      rng_(seed)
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

void World::populate() {
    std::mt19937 gen(rng_());
    std::uniform_real_distribution<float> gen_x(0.0f, width_);
    std::uniform_real_distribution<float> gen_y(0.0f, height_);
    const float pi = std::numbers::pi_v<float>;
    std::uniform_real_distribution<float> gen_angle(0, 2 * pi);

    for (size_t a = 0; a < config_.initialAgentCount; a++) {
        float agent_x = gen_x(gen);
        float agent_y = gen_y(gen);
        float agent_angle = gen_angle(gen);

        Vec2 position = {agent_x, agent_y};
        Vec2 velocity = {std::cos(agent_angle), std::sin(agent_angle)};

        Agent agent = {World::wrap(position), velocity * config_.agentSpeed, config_.initialEnergy};
        spawnAgent(agent);
    }

    for (size_t f = 0; f < config_.initialFoodCount; f++) {
        float food_x = gen_x(gen);
        float food_y = gen_y(gen);

        Vec2 position = {food_x, food_y};
        Food food = {World::wrap(position), config_.foodEnergy};
        spawnFood(food);
    }
}

void World::spawnAgent(const Agent& agent) {
    Agent wrappedAgent = {World::wrap(agent.position), agent.velocity, agent.energy};
    agents_.push_back(wrappedAgent);
}

void World::spawnFood([[maybe_unused]] const Food& food) {
    Food wrappedFood = {World::wrap(food.position), food.energy};
    food_.push_back(wrappedFood);
}

void World::step(double dt) {
    validateDt(dt);

    steerAgents(dt);
    moveAgents(dt);
    feedAgents();
    removeDeadAgents();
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

    std::optional<std::size_t> result = std::nullopt;
    float distance = radius; // Any food within the radius will be lower than current distance
    distance *= distance;

    for (auto&& food = food_.begin(); food != food_.end(); ++food) {
        float foodDistance = distanceSquared(position, food->position);
        if (foodDistance < distance) {
            distance = foodDistance;
            result = static_cast<size_t>(food - food_.begin());
        }
    }

    return result;
}

void World::steerAgents(double dt) {
    validateDt(dt);

    for (auto &&agent : agents_) {
        if (const auto index = nearestFood(agent.position, config_.perceptionRadius)) {
            Food nearest = food_.at(*index);

            if (agent.position == nearest.position) continue;

            Vec2 path = delta(agent.position, nearest.position);
            agent.velocity = length(agent.velocity) * normalized(path);
        } else {
            std::mt19937 gen(rng_());
            float wanderTurnRate = config_.wanderTurnRate;
            float fdt = static_cast<float>(dt);
            std::uniform_real_distribution<float> gen_angle(
                                        -wanderTurnRate * fdt,
                                         wanderTurnRate * fdt);
            float angle = gen_angle(gen);
            agent.velocity = rotated(agent.velocity, angle);
        }
    }
}

void World::moveAgents(double dt) {
    for (auto &&agent : agents_) {
        float fdt = static_cast<float>(dt);

        Vec2 newPosition = World::wrap(agent.position + agent.velocity * fdt);
        float distanceTravelled = length(agent.velocity) * fdt;
        float energyCost = config_.moveCostPerUnit * distanceTravelled + config_.metabolismPerSecond * fdt;

        agent.position = newPosition;
        agent.energy -= energyCost;
    }
}

void World::feedAgents() {
    for (auto &&agent : agents_) {
        for (auto food = food_.begin(); food != food_.end(); ) {
            float distance = World::distanceSquared(agent.position, food->position);
            float eatRadiusSquare = config_.eatRadius * config_.eatRadius;

            if (distance < eatRadiusSquare) {
                agent.energy += food->energy;
                food = food_.erase(food);
            } else {
                ++food;
            }
        }
    }
}

void World::removeDeadAgents() {
    std::erase_if(agents_, [](Agent agent) {return agent.energy <= 0.0f;});
}

void World::spawnRandomFood([[maybe_unused]] double dt) {
    foodSpawnAccumulator_ += static_cast<double>(config_.foodSpawnPerSecond) * dt;
    size_t foodToSpawn = static_cast<size_t>(foodSpawnAccumulator_);

    std::mt19937 gen(rng_());
    std::uniform_real_distribution<float> gen_x(0.0f, width_);
    std::uniform_real_distribution<float> gen_y(0.0f, height_);

    for (size_t i = 0; i < foodToSpawn; ++i) {
        if (food_.size() >= config_.maxFood) {
            foodSpawnAccumulator_ = 0.0;
            return;
        }

        float foodX = gen_x(gen);
        float foodY = gen_y(gen);
        Food food = {wrap({foodX, foodY}), config_.foodEnergy};
        World::spawnFood(food);

        foodSpawnAccumulator_ -= 1.0;
    }
}

} // namespace ecosim
