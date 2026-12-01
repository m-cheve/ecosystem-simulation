#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;
using ecosim::Agent;
using ecosim::Food;
using ecosim::Genome;
using ecosim::SimulationConfig;
using ecosim::Vec2;
using ecosim::World;

namespace {

/// Nothing happens on its own: each test turns on only what it checks.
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
// maxFood only limits random spawning
// ---------------------------------------------------------------------------

TEST_CASE("spawnFood() is not limited by maxFood", "[world][spawn][edge]") {
    // maxFood is documented on spawnRandomFood() only: a manual spawn always adds.
    SimulationConfig config = quietConfig();
    config.maxFood = 2;
    World world(100.0f, 50.0f, config);

    for (int i = 0; i < 5; ++i) {
        world.spawnFood(Food{{10.0f * static_cast<float>(i), 10.0f}, 1.0f});
    }

    REQUIRE(world.food().size() == 5);
}

TEST_CASE("populate() creates initialFoodCount pieces even above maxFood", "[world][populate][edge]") {
    SimulationConfig config = quietConfig();
    config.initialFoodCount = 10;
    config.maxFood = 3;
    World world(100.0f, 50.0f, config);

    world.populate();

    REQUIRE(world.food().size() == 10);
}

TEST_CASE("No random food spawns when maxFood is 0", "[world][food][edge]") {
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = 50.0f;
    config.maxFood = 0;
    World world(100.0f, 50.0f, config);

    world.step(1.0);

    REQUIRE(world.food().empty());
}

TEST_CASE("Food that could not spawn at maxFood is discarded, not spawned later", "[world][food][edge]") {
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = 10.0f;
    config.maxFood = 1;
    config.eatRadius = 1000.0f; // the agent eats every piece of food in the world
    World world(100.0f, 50.0f, config);

    world.step(1.0); // 10 pieces due, only 1 fits: the other 9 are dropped
    REQUIRE(world.food().size() == 1);

    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.step(0.01); // the agent eats the piece, then only 0.1 piece is due

    REQUIRE(world.food().empty());
}

TEST_CASE("Several pieces of food can spawn in one step", "[world][food][edge]") {
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = 10.0f;
    World world(100.0f, 50.0f, config);

    world.step(1.0);

    REQUIRE(world.food().size() == 10);
    for (const Food& food : world.food()) {
        REQUIRE(isInside(food.position, world));
    }
}

TEST_CASE("Food spawning does not lose pieces to rounding with a 60 Hz step", "[world][food][edge]") {
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = 6.0f;
    World world(100.0f, 50.0f, config);

    for (int i = 0; i < 600; ++i) {
        world.step(1.0 / 60.0);
    }

    // 10 seconds at 6 per second. Rounding may delay the last piece by one tick
    // at most, so 59 or 60 is fine, but not fewer.
    REQUIRE(world.food().size() >= 59);
    REQUIRE(world.food().size() <= 60);
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------

TEST_CASE("A fast agent pays for the whole distance, not the shortcut through the edge", "[world][move][edge]") {
    // 80 units in a world 100 wide: the agent ends up 20 units "behind" its
    // start on the torus, but it really travelled 80 units.
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {80.0f, 0.0f}, 1000.0f, Genome{}});

    world.step(1.0);

    REQUIRE_THAT(world.agents().at(0).position.x, WithinAbs(90.0, 1e-4));
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(920.0, 1e-3));
}

TEST_CASE("An agent crossing the world several times in one step stays inside", "[world][move][edge]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {-350.0f, 125.0f}, 1000.0f, Genome{}});

    world.step(1.0);

    const Agent& agent = world.agents().at(0);
    REQUIRE(isInside(agent.position, world));
    REQUIRE_THAT(agent.position.x, WithinAbs(60.0, 1e-3)); // 10 - 350 = -340 -> 60
    REQUIRE_THAT(agent.position.y, WithinAbs(35.0, 1e-3)); // 10 + 125 = 135 -> 35
    // Distance travelled: |(-350, 125)| ~= 371.65
    REQUIRE_THAT(agent.energy, WithinAbs(1000.0 - std::hypot(350.0, 125.0), 1e-2));
}

TEST_CASE("A still agent only pays its metabolism", "[world][move][edge]") {
    SimulationConfig config = quietConfig();
    config.moveCostPerUnit = 100.0f;
    config.metabolismPerSecond = 2.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 10.0f, Genome{}});

    world.step(0.5);

    REQUIRE(world.agents().at(0).position == Vec2{10.0f, 10.0f});
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(9.0, 1e-5));
}

// ---------------------------------------------------------------------------
// Eating and death
// ---------------------------------------------------------------------------

TEST_CASE("An agent that dies this step still has priority on the food", "[world][eat][death][edge]") {
    // Agents eat in vector order, before dead agents are removed: the first
    // agent eats the food even though it dies anyway.
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, -100.0f, Genome{}});
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    world.spawnFood(Food{{10.0f, 10.0f}, 30.0f});

    world.step(0.1);

    REQUIRE(world.food().empty());
    REQUIRE(world.agents().size() == 1);
    REQUIRE_THAT(world.agents()[0].energy, WithinAbs(1.0, 1e-5));
}

TEST_CASE("Agents eat at their position after moving", "[world][eat][move][edge]") {
    World world(100.0f, 50.0f, quietConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {10.0f, 0.0f}, 1.0f, Genome{}});
    world.spawnFood(Food{{10.0f, 10.0f}, 5.0f}); // under the start position
    world.spawnFood(Food{{20.0f, 10.0f}, 7.0f}); // under the end position

    world.step(1.0);

    REQUIRE(world.food().size() == 1);
    REQUIRE_THAT(world.food()[0].position.x, WithinAbs(10.0, 1e-5));
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(8.0, 1e-5));
}

TEST_CASE("Every agent can die in the same step", "[world][death][edge]") {
    SimulationConfig config = quietConfig();
    config.metabolismPerSecond = 10.0f;
    World world(100.0f, 50.0f, config);
    for (int i = 0; i < 4; ++i) {
        world.spawnAgent(Agent{{10.0f * static_cast<float>(i), 10.0f}, {}, 1.0f, Genome{}});
    }

    world.step(1.0);

    REQUIRE(world.agents().empty());
    REQUIRE_NOTHROW(world.step(1.0)); // an empty world keeps running
}

// ---------------------------------------------------------------------------
// populate()
// ---------------------------------------------------------------------------

TEST_CASE("populate() with zero counts adds nothing", "[world][populate][edge]") {
    World world(100.0f, 50.0f, quietConfig());

    world.populate();

    REQUIRE(world.agents().empty());
    REQUIRE(world.food().empty());
}

TEST_CASE("populate() with agentSpeed 0 creates still agents", "[world][populate][edge]") {
    SimulationConfig config = quietConfig();
    config.initialAgentCount = 20;
    config.agentSpeed = 0.0f;
    World world(100.0f, 50.0f, config);

    world.populate();

    for (const Agent& agent : world.agents()) {
        REQUIRE_THAT(length(agent.velocity), WithinAbs(0.0, 1e-6));
    }
}

TEST_CASE("populate() called twice adds a second population", "[world][populate][edge]") {
    SimulationConfig config = quietConfig();
    config.initialAgentCount = 3;
    config.initialFoodCount = 4;
    World world(100.0f, 50.0f, config, 9);

    world.populate();
    world.populate();

    REQUIRE(world.agents().size() == 6);
    REQUIRE(world.food().size() == 8);
    // The random engine moved on: the second batch is not a copy of the first.
    REQUIRE_FALSE(world.agents()[0].position == world.agents()[3].position);
}

TEST_CASE("populate() keeps entities inside a tiny world", "[world][populate][edge]") {
    SimulationConfig config = quietConfig();
    config.initialAgentCount = 500;
    config.initialFoodCount = 500;
    World world(1e-3f, 2e-3f, config, 3);

    world.populate();

    for (const Agent& agent : world.agents()) {
        REQUIRE(isInside(agent.position, world));
    }
    for (const Food& food : world.food()) {
        REQUIRE(isInside(food.position, world));
    }
}

// ---------------------------------------------------------------------------
// distanceSquared()
// ---------------------------------------------------------------------------

TEST_CASE("distanceSquared() at the edges of the world", "[world][distance][edge]") {
    const World world(100.0f, 50.0f);

    SECTION("0 and just below width are neighbours") {
        const float justBelow = std::nextafter(100.0f, 0.0f);
        REQUIRE(world.distanceSquared({0.0f, 0.0f}, {justBelow, 0.0f}) < 1e-6f);
    }
    SECTION("the farthest point is half the world away on both axes") {
        REQUIRE_THAT(world.distanceSquared({0.0f, 0.0f}, {50.0f, 25.0f}), WithinAbs(2500.0 + 625.0, 1e-2));
    }
}

TEST_CASE("A huge spawn rate fills up to maxFood without overflowing", "[world][food][edge]") {
    // foodSpawnPerSecond = FLT_MAX is a valid configuration: the accumulator
    // becomes ~3.4e38, far above any std::size_t. Converting it to an integer
    // would be undefined behaviour (it used to leave the world with no food).
    SimulationConfig config = quietConfig();
    config.foodSpawnPerSecond = std::numeric_limits<float>::max();
    config.maxFood = 3;
    World world(100.0f, 50.0f, config);

    world.step(1.0);
    REQUIRE(world.food().size() == 3);

    world.step(1.0);
    REQUIRE(world.food().size() == 3);
}
