#include "ecosim/World.hpp"

#include <cmath>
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
    if (!(std::isfinite(dt) && dt > 0.0)) {
        throw std::invalid_argument("The elapsed time must be finite and > 0");
    }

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

float World::distanceSquared([[maybe_unused]] Vec2 a, [[maybe_unused]] Vec2 b) const noexcept {
    float distanceX = std::min(std::abs(a.x - b.x), width_ - std::abs(a.x - b.x));
    float distanceY = std::min(std::abs(a.y - b.y), height_ - std::abs(a.y - b.y));

    return lengthSquared({distanceX, distanceY});
}

void World::moveAgents([[maybe_unused]] double dt) {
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
