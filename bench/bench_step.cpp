// Measures the duration of World::step() for growing populations.
//
// Build and run it in Release (the debug preset adds sanitizers, which make
// everything several times slower and the numbers meaningless):
//   cmake --preset release && cmake --build --preset release
//   ./build/release/bench/ecosim_bench
//
// The density of agents and food is the same for every size (that of the
// default 200 x 200 world with 50 agents), so only the population changes.
// Nobody dies, reproduces or starves: the population stays constant and the
// numbers compare like with like.
//
// The fingerprint is a hash of the whole final state. An optimisation must
// not change it: same fingerprint before and after = bit-identical simulation.

#include "ecosim/World.hpp"

#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>

namespace {

struct BenchCase {
    std::size_t population; // agents, and as much food
    int steps;              // fewer steps for the big cases, or the naive version takes minutes
};

constexpr BenchCase kCases[] = {
    {1'000, 300},
    {5'000, 60},
    {20'000, 10},
};

constexpr double kDt = 1.0 / 60.0;

ecosim::SimulationConfig benchConfig(std::size_t population) {
    ecosim::SimulationConfig config;
    config.initialAgentCount = population;
    config.initialFoodCount = population;
    config.maxFood = population;
    config.foodSpawnPerSecond = static_cast<float>(population); // eaten food comes back quickly
    config.moveCostPerUnit = 0.0f;
    config.metabolismPerSecond = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.reproductionThreshold = std::numeric_limits<float>::max();
    return config;
}

/// FNV-1a: a simple, well-known hash. Floats are hashed by their bits.
class Fingerprint {
public:
    void add(float value) noexcept { add(std::bit_cast<std::uint32_t>(value)); }
    void add(std::uint32_t value) noexcept {
        for (int i = 0; i < 4; ++i) {
            hash_ ^= (value >> (8 * i)) & 0xFFu;
            hash_ *= 1099511628211ull;
        }
    }
    [[nodiscard]] std::uint64_t value() const noexcept { return hash_; }

private:
    std::uint64_t hash_ = 14695981039346656037ull;
};

std::uint64_t fingerprint(const ecosim::World& world) {
    Fingerprint f;
    for (const ecosim::Agent& a : world.agents()) {
        f.add(a.position.x); f.add(a.position.y);
        f.add(a.velocity.x); f.add(a.velocity.y);
        f.add(a.energy);
    }
    for (const ecosim::Food& food : world.food()) {
        f.add(food.position.x); f.add(food.position.y);
    }
    return f.value();
}

} // namespace

int main() {
    using Clock = std::chrono::steady_clock;

    std::cout << std::setw(10) << "agents" << std::setw(8) << "steps"
              << std::setw(14) << "ms/step" << "   fingerprint\n";

    for (const BenchCase& c : kCases) {
        // Same density as 50 agents in 200 x 200.
        const float side = 200.0f * std::sqrt(static_cast<float>(c.population) / 50.0f);
        ecosim::World world(side, side, benchConfig(c.population), 42);
        world.populate();

        const Clock::time_point start = Clock::now();
        for (int i = 0; i < c.steps; ++i) world.step(kDt);
        const std::chrono::duration<double, std::milli> elapsed = Clock::now() - start;

        std::cout << std::setw(10) << c.population << std::setw(8) << c.steps
                  << std::setw(14) << std::fixed << std::setprecision(3)
                  << elapsed.count() / c.steps
                  << "   " << std::hex << fingerprint(world) << std::dec << '\n';
    }
    return 0;
}
