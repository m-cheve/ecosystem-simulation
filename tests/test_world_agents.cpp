#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>
#include <cstddef>
#include <stdexcept>

using Catch::Matchers::WithinAbs;
using ecosim::Agent;
using ecosim::Food;
using ecosim::Genome;
using ecosim::SimulationConfig;
using ecosim::Vec2;
using ecosim::World;

namespace {

/// A configuration where nothing happens on its own: no initial population,
/// no energy cost, no food spawning. Each test turns on only what it checks.
SimulationConfig quietConfig() {
    SimulationConfig config;
    config.initialAgentCount = 0;
    config.initialFoodCount = 0;
    config.moveCostPerUnit = 0.0f;
    config.metabolismPerSecond = 0.0f;
    config.foodSpawnPerSecond = 0.0f;
    config.perceptionRadius = 0.0f; // agents see nothing...
    config.wanderTurnRate = 0.0f;   // ...and go straight ahead
    config.reproductionThreshold = std::numeric_limits<float>::max(); // never reproduce
    return config;
}

bool isInside(Vec2 p, const World& world) {
    return p.x >= 0.0f && p.x < world.width() && p.y >= 0.0f && p.y < world.height();
}

} // namespace

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

TEST_CASE("A new world has no agent and no food", "[world][agents]") {
    const World world(100.0f, 50.0f, SimulationConfig{}, 42);

    REQUIRE(world.agents().empty());
    REQUIRE(world.food().empty());
}

TEST_CASE("A world keeps the configuration it was given", "[world][agents]") {
    SimulationConfig config;
    config.eatRadius = 3.0f;
    config.maxFood = 7;

    const World world(100.0f, 50.0f, config);

    REQUIRE_THAT(world.config().eatRadius, WithinAbs(3.0, 1e-6));
    REQUIRE(world.config().maxFood == 7);
}

TEST_CASE("A world rejects an invalid configuration", "[world][agents]") {
    SimulationConfig config;
    config.eatRadius = 0.0f;

    REQUIRE_THROWS_AS(World(100.0f, 50.0f, config), std::invalid_argument);
}

// ---------------------------------------------------------------------------
// Geometry on the torus
// ---------------------------------------------------------------------------

TEST_CASE("wrap() wraps both coordinates of a position", "[world][wrap]") {
    const World world(100.0f, 50.0f);

    const Vec2 p = world.wrap(Vec2{105.0f, -5.0f});
    REQUIRE_THAT(p.x, WithinAbs(5.0, 1e-5));
    REQUIRE_THAT(p.y, WithinAbs(45.0, 1e-5));
}

TEST_CASE("distanceSquared() takes the shortest path on the torus", "[world][distance]") {
    const World world(100.0f, 50.0f);

    SECTION("two points far from the edges") {
        REQUIRE_THAT(world.distanceSquared({10.0f, 10.0f}, {13.0f, 14.0f}), WithinAbs(25.0, 1e-4));
    }
    SECTION("the shortest path crosses the left/right edge") {
        REQUIRE_THAT(world.distanceSquared({1.0f, 10.0f}, {99.0f, 10.0f}), WithinAbs(4.0, 1e-4));
    }
    SECTION("the shortest path crosses the top/bottom edge") {
        REQUIRE_THAT(world.distanceSquared({10.0f, 1.0f}, {10.0f, 48.0f}), WithinAbs(9.0, 1e-4));
    }
    SECTION("the shortest path crosses a corner") {
        // dx = 2 through the edge, dy = 2 through the edge.
        REQUIRE_THAT(world.distanceSquared({1.0f, 1.0f}, {99.0f, 49.0f}), WithinAbs(8.0, 1e-4));
    }
    SECTION("exactly half the world away") {
        REQUIRE_THAT(world.distanceSquared({0.0f, 0.0f}, {50.0f, 0.0f}), WithinAbs(2500.0, 1e-2));
    }
    SECTION("it is symmetric and zero for the same point") {
        const Vec2 a{3.0f, 47.0f};
        const Vec2 b{96.0f, 2.0f};
        REQUIRE_THAT(world.distanceSquared(a, b), WithinAbs(world.distanceSquared(b, a), 1e-5));
        REQUIRE_THAT(world.distanceSquared(a, a), WithinAbs(0.0, 1e-6));
    }
}

// ---------------------------------------------------------------------------
// Spawning
// ---------------------------------------------------------------------------

TEST_CASE("spawnAgent() and spawnFood() add entities with wrapped positions", "[world][spawn]") {
    World world(100.0f, 50.0f, quietConfig());

    world.spawnAgent(Agent{{110.0f, 60.0f}, {1.0f, 2.0f}, 42.0f, Genome{}});
    world.spawnFood(Food{{-10.0f, 5.0f}, 7.0f});

    REQUIRE(world.agents().size() == 1);
    const Agent& agent = world.agents()[0];
    REQUIRE_THAT(agent.position.x, WithinAbs(10.0, 1e-5));
    REQUIRE_THAT(agent.position.y, WithinAbs(10.0, 1e-5));
    REQUIRE(agent.velocity == Vec2{1.0f, 2.0f});
    REQUIRE_THAT(agent.energy, WithinAbs(42.0, 1e-6));

    REQUIRE(world.food().size() == 1);
    REQUIRE_THAT(world.food()[0].position.x, WithinAbs(90.0, 1e-5));
    REQUIRE_THAT(world.food()[0].energy, WithinAbs(7.0, 1e-6));
}

TEST_CASE("populate() creates the initial population described by the configuration", "[world][populate]") {
    SimulationConfig config;
    config.initialAgentCount = 200;
    config.initialFoodCount = 150;
    config.initialEnergy = 80.0f;
    config.agentSpeed = 4.0f;
    config.foodEnergy = 12.0f;

    World world(100.0f, 50.0f, config, 7);
    world.populate();

    REQUIRE(world.agents().size() == 200);
    REQUIRE(world.food().size() == 150);

    for (const Agent& agent : world.agents()) {
        REQUIRE(isInside(agent.position, world));
        REQUIRE_THAT(agent.energy, WithinAbs(80.0, 1e-5));
        REQUIRE_THAT(length(agent.velocity), WithinAbs(4.0, 1e-4));
    }
    for (const Food& food : world.food()) {
        REQUIRE(isInside(food.position, world));
        REQUIRE_THAT(food.energy, WithinAbs(12.0, 1e-6));
    }

    // The positions and directions really are random, not all the same.
    REQUIRE_FALSE(world.agents()[0].position == world.agents()[1].position);
    REQUIRE_FALSE(world.agents()[0].velocity == world.agents()[1].velocity);
}

// ---------------------------------------------------------------------------
// Determinism
// ---------------------------------------------------------------------------

TEST_CASE("The same seed gives exactly the same simulation", "[world][determinism]") {
    World a(100.0f, 100.0f, SimulationConfig{}, 1234);
    World b(100.0f, 100.0f, SimulationConfig{}, 1234);
    a.populate();
    b.populate();

    for (int i = 0; i < 300; ++i) {
        a.step(1.0 / 60.0);
        b.step(1.0 / 60.0);
    }

    REQUIRE(a.agents().size() == b.agents().size());
    REQUIRE(a.food().size() == b.food().size());
    for (std::size_t i = 0; i < a.agents().size(); ++i) {
        CAPTURE(i);
        // Exact equality on purpose: determinism means bit-for-bit identical.
        REQUIRE(a.agents()[i].position == b.agents()[i].position);
        REQUIRE(a.agents()[i].energy == b.agents()[i].energy);
    }
    for (std::size_t i = 0; i < a.food().size(); ++i) {
        CAPTURE(i);
        REQUIRE(a.food()[i].position == b.food()[i].position);
    }
}

TEST_CASE("Different seeds give different simulations", "[world][determinism]") {
    World a(100.0f, 100.0f, SimulationConfig{}, 1);
    World b(100.0f, 100.0f, SimulationConfig{}, 2);
    a.populate();
    b.populate();

    REQUIRE_FALSE(a.agents().empty());
    REQUIRE_FALSE(b.agents().empty());
    REQUIRE_FALSE(a.agents()[0].position == b.agents()[0].position);
}

// ---------------------------------------------------------------------------
// Movement and energy
// ---------------------------------------------------------------------------

TEST_CASE("energyCostPerSecond adds the movement, metabolism and perception costs", "[world][move]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 0.5f;
    config.metabolismPerSecond = 1.0f;
    config.perceptionCostPerUnit = 0.1f;
    const World world(100.0f, 50.0f, config);

    // 0.5 * 5 (speed of {3, 4}: the length, not each axis) + 1 + 0.1 * 20 = 5.5.
    // The perception cost uses genome.perceptionRadius (20), not config.perceptionRadius (0).
    const Agent agent{{10.0f, 10.0f}, {3.0f, 4.0f}, 10.0f, Genome{5.0f, 20.0f}};
    REQUIRE_THAT(world.energyCostPerSecond(agent), WithinAbs(5.5, 1e-5));
}

TEST_CASE("energyCostPerSecond of a stopped agent is the metabolism and perception only", "[world][move]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 0.5f;
    config.metabolismPerSecond = 1.0f;
    config.perceptionCostPerUnit = 0.1f;
    const World world(100.0f, 50.0f, config);

    // 1 + 0.1 * 20 = 3
    const Agent agent{{10.0f, 10.0f}, {0.0f, 0.0f}, 10.0f, Genome{5.0f, 20.0f}};
    REQUIRE_THAT(world.energyCostPerSecond(agent), WithinAbs(3.0, 1e-5));
}

TEST_CASE("energyCostPerSecond is 0 when every cost is 0", "[world][move]") {
    SimulationConfig config = quietConfig();
    config.perceptionCostPerUnit = 0.0f; // quietConfig() keeps the default perception cost
    const World world(100.0f, 50.0f, config);
    const Agent agent{{10.0f, 10.0f}, {3.0f, 4.0f}, 10.0f, Genome{5.0f, 20.0f}};

    REQUIRE(world.energyCostPerSecond(agent) == 0.0f);
}

TEST_CASE("step(dt) removes exactly energyCostPerSecond * dt", "[world][move]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 0.5f;
    config.metabolismPerSecond = 1.0f;
    config.perceptionCostPerUnit = 0.1f;
    const double dt = GENERATE(1.0 / 60.0, 0.25, 1.0);
    World world(100.0f, 50.0f, config);
    // perceptionRadius 20 but no food: the agent goes straight, its velocity does not change.
    world.spawnAgent(Agent{{10.0f, 10.0f}, {3.0f, 4.0f}, 100.0f, Genome{5.0f, 20.0f}});
    const float expectedCost = world.energyCostPerSecond(world.agents().at(0)) * static_cast<float>(dt);

    world.step(dt);

    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(100.0 - expectedCost, 1e-4));
}

TEST_CASE("Agents move by velocity * dt and pay for it in energy", "[world][move]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 0.5f;
    config.metabolismPerSecond = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {2.0f, 0.0f}, 10.0f, Genome{}});

    world.step(0.5);

    const Agent& agent = world.agents().at(0);
    REQUIRE_THAT(agent.position.x, WithinAbs(11.0, 1e-5));
    REQUIRE_THAT(agent.position.y, WithinAbs(10.0, 1e-5));
    // 10 - 0.5 * (1 unit travelled) - 1.0 * (0.5 s alive) = 9
    REQUIRE_THAT(agent.energy, WithinAbs(9.0, 1e-5));
}

TEST_CASE("The movement cost uses the distance, not each axis", "[world][move]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {3.0f, 4.0f}, 100.0f, Genome{}}); // speed 5

    world.step(1.0);

    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(95.0, 1e-4));
}

TEST_CASE("Agents wrap around the edges when they move", "[world][move]") {
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{99.5f, 1.0f}, {2.0f, -4.0f}, 10.0f, Genome{}});

    world.step(0.5);

    const Agent& agent = world.agents().at(0);
    REQUIRE_THAT(agent.position.x, WithinAbs(0.5, 1e-4));
    REQUIRE_THAT(agent.position.y, WithinAbs(49.0, 1e-4));
}

// ---------------------------------------------------------------------------
// Eating
// ---------------------------------------------------------------------------

TEST_CASE("An agent eats food within the eating radius only", "[world][eat]") {
    SimulationConfig config = quietConfig();
    config.eatRadius = 1.5f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 5.0f, Genome{}});
    world.spawnFood(Food{{11.0f, 10.0f}, 30.0f}); // 1 unit away: eaten
    world.spawnFood(Food{{12.0f, 10.0f}, 30.0f}); // 2 units away: too far

    world.step(0.1);

    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(35.0, 1e-5));
    REQUIRE(world.food().size() == 1);
    REQUIRE_THAT(world.food()[0].position.x, WithinAbs(12.0, 1e-5));
}

TEST_CASE("Food exactly at the eating radius is not eaten", "[world][eat]") {
    SimulationConfig config = quietConfig();
    config.eatRadius = 2.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 5.0f, Genome{}});
    world.spawnFood(Food{{12.0f, 10.0f}, 30.0f});

    world.step(0.1);

    REQUIRE(world.food().size() == 1);
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(5.0, 1e-5));
}

TEST_CASE("An agent eats all the food within its radius", "[world][eat]") {
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnFood(Food{{10.5f, 10.0f}, 2.0f});
    world.spawnFood(Food{{10.0f, 10.5f}, 3.0f});

    world.step(0.1);

    REQUIRE(world.food().empty());
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(6.0, 1e-5));
}

TEST_CASE("An agent eats food across an edge of the world", "[world][eat]") {
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{0.2f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnFood(Food{{99.6f, 10.0f}, 10.0f}); // 0.6 units away through the edge

    world.step(0.1);

    REQUIRE(world.food().empty());
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(11.0, 1e-5));
}

TEST_CASE("A piece of food is eaten only once, by the first agent", "[world][eat]") {
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnFood(Food{{10.0f, 10.0f}, 10.0f});

    world.step(0.1);

    REQUIRE(world.food().empty());
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(11.0, 1e-5));
    REQUIRE_THAT(world.agents().at(1).energy, WithinAbs(1.0, 1e-5));
}

// ---------------------------------------------------------------------------
// Death
// ---------------------------------------------------------------------------

TEST_CASE("An agent dies when its energy reaches zero or less", "[world][death]") {
    SimulationConfig config = quietConfig();
    config.metabolismPerSecond = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 0.4f, Genome{}});  // -0.1 after the step: dies
    world.spawnAgent(Agent{{20.0f, 10.0f}, {}, 0.5f, Genome{}});  // exactly 0 after the step: dies
    world.spawnAgent(Agent{{30.0f, 10.0f}, {}, 0.75f, Genome{}}); // 0.25 after the step: lives

    world.step(0.5);

    REQUIRE(world.agents().size() == 1);
    REQUIRE_THAT(world.agents()[0].position.x, WithinAbs(30.0, 1e-5));
    REQUIRE_THAT(world.agents()[0].energy, WithinAbs(0.25, 1e-5));
}

TEST_CASE("Surviving agents keep their order", "[world][death]") {
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnAgent(Agent{{20.0f, 10.0f}, {}, 0.0f, Genome{}}); // already dead
    world.spawnAgent(Agent{{30.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnAgent(Agent{{40.0f, 10.0f}, {}, -5.0f, Genome{}}); // already dead
    world.spawnAgent(Agent{{50.0f, 10.0f}, {}, 1.0f, Genome{}});

    world.step(0.1);

    REQUIRE(world.agents().size() == 3);
    REQUIRE_THAT(world.agents()[0].position.x, WithinAbs(10.0, 1e-5));
    REQUIRE_THAT(world.agents()[1].position.x, WithinAbs(30.0, 1e-5));
    REQUIRE_THAT(world.agents()[2].position.x, WithinAbs(50.0, 1e-5));
}

TEST_CASE("An agent that reaches food on its last breath survives", "[world][death][eat]") {
    SimulationConfig config = quietConfig();
    config.metabolismPerSecond = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 0.25f, Genome{}}); // -0.25 after moving...
    world.spawnFood(Food{{10.0f, 10.0f}, 30.0f});      // ...but eats before dying

    world.step(0.5);

    REQUIRE(world.agents().size() == 1);
    REQUIRE_THAT(world.agents()[0].energy, WithinAbs(29.75, 1e-5));
}

// ---------------------------------------------------------------------------
// Food spawning
// ---------------------------------------------------------------------------

TEST_CASE("Food spawns at a steady rate", "[world][food]") {
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = 2.0f;
    config.foodEnergy = 9.0f;
    World world(100.0f, 50.0f, config);

    world.step(0.25); // 0.5 piece due
    REQUIRE(world.food().empty());

    world.step(0.25); // 1.0 piece due
    REQUIRE(world.food().size() == 1);

    world.step(0.25);
    world.step(0.25);
    REQUIRE(world.food().size() == 2);

    for (const Food& food : world.food()) {
        REQUIRE(isInside(food.position, world));
        REQUIRE_THAT(food.energy, WithinAbs(9.0, 1e-6));
    }
}

TEST_CASE("Food spawning stops at maxFood", "[world][food]") {
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = 100.0f;
    config.maxFood = 3;
    World world(100.0f, 50.0f, config);

    world.step(1.0);
    REQUIRE(world.food().size() == 3);

    world.step(1.0);
    REQUIRE(world.food().size() == 3);
}

TEST_CASE("A rejected step leaves the agents untouched", "[world][step]") {
    SimulationConfig config = quietConfig();
    config.metabolismPerSecond = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {1.0f, 0.0f}, 5.0f, Genome{}});

    REQUIRE_THROWS_AS(world.step(-1.0), std::invalid_argument);

    REQUIRE(world.agents().at(0).position == Vec2{10.0f, 10.0f});
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(5.0, 1e-6));
}
