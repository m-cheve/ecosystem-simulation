#include "ecosim/SimulationConfig.hpp"
#include "ecosim/Vec2.hpp"
#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using ecosim::Agent;
using ecosim::Food;
using ecosim::Genome;
using ecosim::SimulationConfig;
using ecosim::Vec2;
using ecosim::World;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

/// Nothing happens on its own; each test turns on only what it checks.
SimulationConfig quietConfig() {
    SimulationConfig config;
    config.initialAgentCount = 0;
    config.initialFoodCount = 0;
    config.moveCostPerUnit = 0.0f;
    config.metabolismPerSecond = 0.0f;
    config.foodSpawnPerSecond = 0.0f;
    config.perceptionRadius = 0.0f;
    config.wanderTurnRate = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.reproductionThreshold = std::numeric_limits<float>::max(); // never reproduce
    return config;
}

/// Agents never wander and eat only very close food. What an agent sees
/// depends on its own genome: see seer() below.
SimulationConfig seekingConfig() {
    SimulationConfig config = quietConfig();
    config.eatRadius = 0.5f;
    return config;
}

/// An agent whose genome sees food within 10 units.
Agent seer(Vec2 position, Vec2 velocity, float energy) {
    return Agent{position, velocity, energy, ecosim::Genome{length(velocity), 10.0f}};
}

/// Angle of a vector, in radians, in [-pi, pi].
float angleOf(Vec2 v) {
    return std::atan2(v.y, v.x);
}

/// Smallest signed difference between two angles, in [-pi, pi].
float angleDifference(float a, float b) {
    float d = std::fmod(a - b, 2.0f * kPi);
    if (d > kPi) d -= 2.0f * kPi;
    if (d < -kPi) d += 2.0f * kPi;
    return d;
}

} // namespace

// ---------------------------------------------------------------------------
// Vec2 rotation
// ---------------------------------------------------------------------------

TEST_CASE("rotated() turns a vector counter-clockwise", "[vec2][rotate]") {
    const Vec2 right{1.0f, 0.0f};

    SECTION("a quarter turn") {
        const Vec2 r = rotated(right, kPi / 2.0f);
        REQUIRE_THAT(r.x, WithinAbs(0.0, 1e-6));
        REQUIRE_THAT(r.y, WithinAbs(1.0, 1e-6));
    }
    SECTION("a half turn") {
        const Vec2 r = rotated(right, kPi);
        REQUIRE_THAT(r.x, WithinAbs(-1.0, 1e-6));
        REQUIRE_THAT(r.y, WithinAbs(0.0, 1e-6));
    }
    SECTION("a negative angle turns clockwise") {
        const Vec2 r = rotated(right, -kPi / 2.0f);
        REQUIRE_THAT(r.x, WithinAbs(0.0, 1e-6));
        REQUIRE_THAT(r.y, WithinAbs(-1.0, 1e-6));
    }
    SECTION("a zero angle changes nothing") {
        REQUIRE(rotated(Vec2{3.0f, -4.0f}, 0.0f) == Vec2{3.0f, -4.0f});
    }
    SECTION("the length is preserved") {
        const Vec2 r = rotated(Vec2{3.0f, 4.0f}, 1.234f);
        REQUIRE_THAT(length(r), WithinAbs(5.0, 1e-5));
    }
    SECTION("the zero vector stays zero") {
        REQUIRE(rotated(Vec2{}, 1.0f) == Vec2{});
    }
}

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

TEST_CASE("perceptionRadius and wanderTurnRate must be finite and >= 0", "[config][behaviour]") {
    float SimulationConfig::*const fields[] = {
        &SimulationConfig::perceptionRadius,
        &SimulationConfig::wanderTurnRate,
    };
    const char* const names[] = {"perceptionRadius", "wanderTurnRate"};

    for (std::size_t i = 0; i < 2; ++i) {
        CAPTURE(names[i]);
        SimulationConfig config;

        config.*fields[i] = 0.0f;
        REQUIRE_NOTHROW(validate(config));

        for (const float bad : {-1.0f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity()}) {
            CAPTURE(bad);
            config.*fields[i] = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring(names[i]));
        }
    }
}

// ---------------------------------------------------------------------------
// delta(): shortest displacement on the torus
// ---------------------------------------------------------------------------

TEST_CASE("delta() gives the shortest displacement on the torus", "[world][delta]") {
    const World world(100.0f, 50.0f, quietConfig());

    SECTION("far from the edges, it is a plain difference") {
        REQUIRE(world.delta({10.0f, 10.0f}, {13.0f, 14.0f}) == Vec2{3.0f, 4.0f});
        REQUIRE(world.delta({13.0f, 14.0f}, {10.0f, 10.0f}) == Vec2{-3.0f, -4.0f});
    }
    SECTION("through the left/right edge") {
        const Vec2 toLeft = world.delta({1.0f, 10.0f}, {99.0f, 10.0f});
        REQUIRE_THAT(toLeft.x, WithinAbs(-2.0, 1e-5));
        REQUIRE_THAT(toLeft.y, WithinAbs(0.0, 1e-5));

        const Vec2 toRight = world.delta({99.0f, 10.0f}, {1.0f, 10.0f});
        REQUIRE_THAT(toRight.x, WithinAbs(2.0, 1e-5));
    }
    SECTION("through the top/bottom edge") {
        const Vec2 d = world.delta({10.0f, 48.0f}, {10.0f, 1.0f});
        REQUIRE_THAT(d.x, WithinAbs(0.0, 1e-5));
        REQUIRE_THAT(d.y, WithinAbs(3.0, 1e-5));
    }
    SECTION("its squared length is distanceSquared()") {
        const Vec2 points[] = {{1.0f, 1.0f}, {99.0f, 49.0f}, {50.0f, 25.0f}, {3.0f, 40.0f}, {70.0f, 2.0f}};
        for (const Vec2 a : points) {
            for (const Vec2 b : points) {
                CAPTURE(a.x, a.y, b.x, b.y);
                REQUIRE_THAT(lengthSquared(world.delta(a, b)), WithinAbs(world.distanceSquared(a, b), 1e-3));
            }
        }
    }
}

// ---------------------------------------------------------------------------
// nearestFood(): perception
// ---------------------------------------------------------------------------

TEST_CASE("nearestFood() finds the closest food within the radius", "[world][perception]") {
    World world(100.0f, 50.0f, quietConfig());

    SECTION("no food at all") {
        REQUIRE_FALSE(world.nearestFood({10.0f, 10.0f}, 5.0f).has_value());
    }
    SECTION("food exists but is too far") {
        world.spawnFood(Food{{30.0f, 10.0f}, 1.0f});
        REQUIRE_FALSE(world.nearestFood({10.0f, 10.0f}, 5.0f).has_value());
    }
    SECTION("the closest of several pieces wins, whatever its index") {
        world.spawnFood(Food{{14.0f, 10.0f}, 1.0f}); // index 0, 4 units away
        world.spawnFood(Food{{30.0f, 10.0f}, 1.0f}); // index 1, too far
        world.spawnFood(Food{{10.0f, 12.0f}, 1.0f}); // index 2, 2 units away
        const auto index = world.nearestFood({10.0f, 10.0f}, 5.0f);
        REQUIRE(index.has_value());
        REQUIRE(*index == 2);
    }
    SECTION("the search goes through the edges of the world") {
        world.spawnFood(Food{{97.0f, 10.0f}, 1.0f}); // 4 units away through the left edge
        world.spawnFood(Food{{8.0f, 10.0f}, 1.0f});  // 6 units away directly
        const auto index = world.nearestFood({1.0f, 10.0f}, 10.0f);
        REQUIRE(index.has_value());
        REQUIRE(*index == 0);
    }
    SECTION("food exactly at the radius is not seen") {
        world.spawnFood(Food{{15.0f, 10.0f}, 1.0f});
        REQUIRE_FALSE(world.nearestFood({10.0f, 10.0f}, 5.0f).has_value());
    }
    SECTION("a tie goes to the lowest index") {
        world.spawnFood(Food{{13.0f, 10.0f}, 1.0f});
        world.spawnFood(Food{{7.0f, 10.0f}, 1.0f});
        const auto index = world.nearestFood({10.0f, 10.0f}, 5.0f);
        REQUIRE(index.has_value());
        REQUIRE(*index == 0);
    }
    SECTION("a radius of 0 never finds anything") {
        world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});
        REQUIRE_FALSE(world.nearestFood({10.0f, 10.0f}, 0.0f).has_value());
    }
}

// ---------------------------------------------------------------------------
// Seeking food
// ---------------------------------------------------------------------------

TEST_CASE("An agent turns towards the food it sees, before moving", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({10.0f, 10.0f}, {1.0f, 0.0f}, 100.0f)); // going right
    world.spawnFood(Food{{10.0f, 15.0f}, 1.0f});                   // food above

    world.step(0.1);

    const Agent& agent = world.agents().at(0);
    REQUIRE_THAT(agent.velocity.x, WithinAbs(0.0, 1e-5));
    REQUIRE_THAT(agent.velocity.y, WithinAbs(1.0, 1e-5));
    // Steering happens before moving: this step already went up.
    REQUIRE_THAT(agent.position.x, WithinAbs(10.0, 1e-5));
    REQUIRE_THAT(agent.position.y, WithinAbs(10.1, 1e-5));
}

TEST_CASE("Seeking keeps the speed of the agent", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({10.0f, 10.0f}, {3.0f, 4.0f}, 100.0f)); // speed 5
    world.spawnFood(Food{{18.0f, 10.0f}, 1.0f});

    world.step(0.01);

    const Agent& agent = world.agents().at(0);
    REQUIRE_THAT(agent.velocity.x, WithinAbs(5.0, 1e-4));
    REQUIRE_THAT(agent.velocity.y, WithinAbs(0.0, 1e-4));
}

TEST_CASE("An agent seeks the closest food it sees", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({50.0f, 25.0f}, {0.0f, 2.0f}, 100.0f));
    world.spawnFood(Food{{58.0f, 25.0f}, 1.0f}); // 8 units to the right
    world.spawnFood(Food{{47.0f, 25.0f}, 1.0f}); // 3 units to the left: closer

    world.step(0.01);

    const Agent& agent = world.agents().at(0);
    REQUIRE_THAT(agent.velocity.x, WithinAbs(-2.0, 1e-4));
    REQUIRE_THAT(agent.velocity.y, WithinAbs(0.0, 1e-4));
}

TEST_CASE("An agent seeks food through an edge of the world", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({1.0f, 10.0f}, {1.0f, 0.0f}, 100.0f)); // going right
    world.spawnFood(Food{{97.0f, 10.0f}, 1.0f});                  // 4 units to the left, through the edge

    world.step(0.01);

    REQUIRE_THAT(world.agents().at(0).velocity.x, WithinAbs(-1.0, 1e-4));
}

TEST_CASE("An agent ignores food outside its perception", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({10.0f, 10.0f}, {1.0f, 0.0f}, 100.0f));
    world.spawnFood(Food{{10.0f, 30.0f}, 1.0f}); // 20 units away, perception is 10

    world.step(0.1);

    REQUIRE(world.agents().at(0).velocity == Vec2{1.0f, 0.0f});
}

TEST_CASE("Food exactly at the agent's position leaves its velocity unchanged", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({10.0f, 10.0f}, {1.0f, 0.0f}, 100.0f));
    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});

    world.step(0.1);

    REQUIRE(world.agents().at(0).velocity == Vec2{1.0f, 0.0f});
}

TEST_CASE("An agent with no velocity stays still even when it sees food", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({10.0f, 10.0f}, {}, 100.0f));
    world.spawnFood(Food{{15.0f, 10.0f}, 1.0f});

    world.step(0.1);

    const Agent& agent = world.agents().at(0);
    REQUIRE(agent.velocity == Vec2{});
    REQUIRE(agent.position == Vec2{10.0f, 10.0f});
}

TEST_CASE("A seeking agent reaches and eats food it was not heading to", "[world][steer][seek]") {
    World world(100.0f, 50.0f, seekingConfig());
    world.spawnAgent(seer({10.0f, 10.0f}, {0.0f, 5.0f}, 100.0f)); // going up
    world.spawnFood(Food{{15.0f, 10.0f}, 30.0f});                  // 5 units to the right

    for (int i = 0; i < 40 && !world.food().empty(); ++i) {
        world.step(0.05); // 0.25 units per step: 2 seconds is plenty
    }

    REQUIRE(world.food().empty());
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(130.0, 1e-4));
}

TEST_CASE("Each agent sees with its own perception radius", "[world][steer][seek][genome]") {
    World world(100.0f, 50.0f, seekingConfig()); // config.perceptionRadius is 0 here
    world.spawnAgent(Agent{{10.0f, 10.0f}, {1.0f, 0.0f}, 100.0f, ecosim::Genome{1.0f, 10.0f}}); // sees 10
    world.spawnAgent(Agent{{10.0f, 30.0f}, {1.0f, 0.0f}, 100.0f, ecosim::Genome{1.0f, 2.0f}});  // sees 2
    world.spawnFood(Food{{10.0f, 15.0f}, 1.0f}); // 5 units above the first agent
    world.spawnFood(Food{{10.0f, 35.0f}, 1.0f}); // 5 units above the second agent

    world.step(0.01);

    // The first agent sees its food and turns up; the second one is too short-sighted.
    REQUIRE_THAT(world.agents().at(0).velocity.y, WithinAbs(1.0, 1e-5));
    REQUIRE(world.agents().at(1).velocity == Vec2{1.0f, 0.0f});
}

// ---------------------------------------------------------------------------
// Wandering
// ---------------------------------------------------------------------------

TEST_CASE("A wandering agent turns by at most wanderTurnRate * dt per step", "[world][steer][wander]") {
    SimulationConfig config = quietConfig();
    config.wanderTurnRate = 2.0f;
    World world(100.0f, 50.0f, config, 99);
    world.spawnAgent(Agent{{50.0f, 25.0f}, {3.0f, 4.0f}, 100.0f, Genome{}});

    bool turnedAtLeastOnce = false;
    for (int i = 0; i < 100; ++i) {
        const float before = angleOf(world.agents().at(0).velocity);
        world.step(0.1);
        const float after = angleOf(world.agents().at(0).velocity);

        const float turn = std::fabs(angleDifference(after, before));
        CAPTURE(i, turn);
        REQUIRE(turn <= 2.0f * 0.1f + 1e-4f);
        if (turn > 1e-6f) turnedAtLeastOnce = true;
    }
    REQUIRE(turnedAtLeastOnce);
}

TEST_CASE("Wandering keeps the speed of the agent", "[world][steer][wander]") {
    SimulationConfig config = quietConfig();
    config.wanderTurnRate = 3.0f;
    World world(100.0f, 50.0f, config, 5);
    world.spawnAgent(Agent{{50.0f, 25.0f}, {3.0f, 4.0f}, 100.0f, Genome{}});

    for (int i = 0; i < 200; ++i) {
        world.step(0.1);
    }

    REQUIRE_THAT(length(world.agents().at(0).velocity), WithinAbs(5.0, 1e-3));
}

TEST_CASE("Seeing food takes priority over wandering", "[world][steer][wander]") {
    SimulationConfig config = seekingConfig();
    config.wanderTurnRate = 100.0f; // would turn wildly if it wandered
    World world(100.0f, 50.0f, config, 3);
    world.spawnAgent(seer({10.0f, 10.0f}, {1.0f, 0.0f}, 100.0f));
    world.spawnFood(Food{{10.0f, 15.0f}, 1.0f});

    world.step(0.1);

    REQUIRE_THAT(world.agents().at(0).velocity.x, WithinAbs(0.0, 1e-5));
    REQUIRE_THAT(world.agents().at(0).velocity.y, WithinAbs(1.0, 1e-5));
}

TEST_CASE("Wandering is deterministic for a given seed", "[world][steer][wander][determinism]") {
    SimulationConfig config = quietConfig();
    config.wanderTurnRate = 3.0f;

    auto run = [&config](std::uint64_t seed) {
        World world(100.0f, 50.0f, config, seed);
        world.spawnAgent(Agent{{50.0f, 25.0f}, {1.0f, 0.0f}, 100.0f, Genome{}});
        for (int i = 0; i < 50; ++i) {
            world.step(0.1);
        }
        return world.agents().at(0);
    };

    const Agent a = run(42);
    const Agent b = run(42);
    const Agent c = run(43);

    REQUIRE(a.velocity == b.velocity);
    REQUIRE(a.position == b.position);
    REQUIRE_FALSE(a.velocity == c.velocity);
}
