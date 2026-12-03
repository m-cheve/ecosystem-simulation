// The world uses a spatial grid to find food. These tests check that the grid
// changes nothing but the speed: every result must be exactly the one of a
// scan of the whole food vector.

#include "ecosim/SimulationConfig.hpp"
#include "ecosim/SpatialGrid.hpp"
#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using ecosim::Agent;
using ecosim::Food;
using ecosim::Genome;
using ecosim::SimulationConfig;
using ecosim::Vec2;
using ecosim::World;

namespace {

SimulationConfig quietConfig() {
    SimulationConfig config;
    config.initialAgentCount = 0;
    config.initialFoodCount = 0;
    config.moveCostPerUnit = 0.0f;
    config.metabolismPerSecond = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.foodSpawnPerSecond = 0.0f;
    config.wanderTurnRate = 0.0f;
    config.reproductionThreshold = std::numeric_limits<float>::max();
    return config;
}

/// The reference: a scan of the whole vector, lowest index first.
std::optional<std::size_t> nearestByScan(const World& world, Vec2 position, float radius) {
    std::optional<std::size_t> best;
    float bestDistance = radius * radius;
    for (std::size_t i = 0; i < world.food().size(); ++i) {
        const float d = world.distanceSquared(position, world.food()[i].position);
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

/// Checks the invariant of World::foodGrid(): exactly the indices of food(),
/// each in the cell of its food.
void requireGridInSync(const World& world) {
    const ecosim::SpatialGrid& grid = world.foodGrid();
    REQUIRE(grid.size() == world.food().size());
    std::vector<std::size_t> ids;
    for (std::size_t i = 0; i < world.food().size(); ++i) {
        CAPTURE(i);
        grid.query(world.food()[i].position, 0.0f, ids); // radius 0: just its cell
        REQUIRE(std::count(ids.begin(), ids.end(), i) == 1);
    }
}

bool sameBits(const World& a, const World& b) {
    if (a.agents().size() != b.agents().size() || a.food().size() != b.food().size()) return false;
    for (std::size_t i = 0; i < a.agents().size(); ++i) {
        const Agent& x = a.agents()[i];
        const Agent& y = b.agents()[i];
        if (!(x.position == y.position && x.velocity == y.velocity && x.energy == y.energy &&
              x.genome.maxSpeed == y.genome.maxSpeed &&
              x.genome.perceptionRadius == y.genome.perceptionRadius)) {
            return false;
        }
    }
    for (std::size_t i = 0; i < a.food().size(); ++i) {
        if (!(a.food()[i].position == b.food()[i].position)) return false;
    }
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

TEST_CASE("gridCellSize must be finite and > 0", "[config][grid]") {
    SimulationConfig config;
    REQUIRE(config.gridCellSize > 0.0f);
    for (const float bad : {0.0f, -1.0f, std::numeric_limits<float>::quiet_NaN(),
                            std::numeric_limits<float>::infinity()}) {
        CAPTURE(bad);
        config.gridCellSize = bad;
        REQUIRE_THROWS_WITH(ecosim::validate(config), ContainsSubstring("gridCellSize"));
    }
}

TEST_CASE("The food grid uses the size of the world and gridCellSize", "[world][grid]") {
    SimulationConfig config = quietConfig();
    config.gridCellSize = 10.0f;
    const World world(200.0f, 100.0f, config);
    REQUIRE(world.foodGrid().columns() == 20);
    REQUIRE(world.foodGrid().rows() == 10);
}

// ---------------------------------------------------------------------------
// The grid stays in sync with food()
// ---------------------------------------------------------------------------

TEST_CASE("spawnFood() inserts the food into the grid", "[world][grid]") {
    World world(100.0f, 50.0f, quietConfig());
    requireGridInSync(world);

    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});
    world.spawnFood(Food{{-1.0f, 51.0f}, 1.0f}); // wrapped to (99, 1) before insertion
    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f}); // same place as the first one

    requireGridInSync(world);
}

TEST_CASE("populate() and random spawning keep the grid in sync", "[world][grid]") {
    SimulationConfig config = quietConfig();
    config.initialFoodCount = 200;
    config.foodSpawnPerSecond = 100.0f;
    config.maxFood = 1000;
    World world(150.0f, 80.0f, config, 3);
    world.populate();
    requireGridInSync(world);

    world.step(1.0); // 100 more pieces
    REQUIRE(world.food().size() == 300);
    requireGridInSync(world);
}

TEST_CASE("Eating keeps the grid in sync", "[world][grid][feed]") {
    World world(100.0f, 50.0f, quietConfig());
    for (int i = 0; i < 20; ++i) {
        world.spawnFood(Food{{static_cast<float>(i) * 5.0f, 25.0f}, 1.0f});
    }
    // Two agents sitting on pieces 3 and 12: those disappear, the indices of
    // every piece after them shift.
    world.spawnAgent(Agent{{15.0f, 25.0f}, {}, 10.0f, Genome{}});
    world.spawnAgent(Agent{{60.0f, 25.0f}, {}, 10.0f, Genome{}});

    world.step(0.1);

    REQUIRE(world.food().size() == 18);
    requireGridInSync(world);
}

// ---------------------------------------------------------------------------
// nearestFood(): same results as a scan
// ---------------------------------------------------------------------------

TEST_CASE("nearestFood() on a tie picks the lowest index, whatever the cells", "[world][grid][perception]") {
    SimulationConfig config = quietConfig();
    config.gridCellSize = 5.0f;
    World world(100.0f, 50.0f, config);

    SECTION("lowest index on the right") {
        world.spawnFood(Food{{53.0f, 25.0f}, 1.0f}); // index 0, another cell
        world.spawnFood(Food{{47.0f, 25.0f}, 1.0f}); // index 1, same distance
        REQUIRE(world.nearestFood({50.0f, 25.0f}, 10.0f) == 0u);
    }
    SECTION("lowest index on the left") {
        world.spawnFood(Food{{47.0f, 25.0f}, 1.0f});
        world.spawnFood(Food{{53.0f, 25.0f}, 1.0f});
        REQUIRE(world.nearestFood({50.0f, 25.0f}, 10.0f) == 0u);
    }
    SECTION("tie across the edge of the world") {
        world.spawnFood(Food{{3.0f, 25.0f}, 1.0f});  // index 0, 3 to the right
        world.spawnFood(Food{{97.0f, 25.0f}, 1.0f}); // index 1, 3 to the left through the edge
        world.spawnFood(Food{{97.0f, 25.0f}, 1.0f}); // index 2, same place as 1
        REQUIRE(world.nearestFood({0.0f, 25.0f}, 10.0f) == 0u);
        REQUIRE(world.nearestFood({99.0f, 25.0f}, 10.0f) == 1u);
    }
}

TEST_CASE("nearestFood() matches a scan of every piece (random check)", "[world][grid][perception][property]") {
    for (const float cellSize : {10.0f, 2.5f, 37.0f, 1000.0f}) {
        CAPTURE(cellSize);
        SimulationConfig config = quietConfig();
        config.gridCellSize = cellSize;
        World world(173.0f, 91.0f, config);

        std::mt19937_64 rng(7);
        std::uniform_real_distribution<float> rx(0.0f, 173.0f);
        std::uniform_real_distribution<float> ry(0.0f, 91.0f);
        std::uniform_real_distribution<float> rr(0.0f, 50.0f);
        std::uniform_int_distribution<int> grid(0, 17); // integer positions make ties likely
        for (int i = 0; i < 600; ++i) {
            if (i % 2 == 0) {
                world.spawnFood(Food{{rx(rng), ry(rng)}, 1.0f});
            } else {
                world.spawnFood(Food{{static_cast<float>(grid(rng)) * 10.0f,
                                      static_cast<float>(grid(rng)) * 5.0f}, 1.0f});
            }
        }

        for (int q = 0; q < 2000; ++q) {
            const Vec2 position = (q % 3 == 0)
                ? Vec2{static_cast<float>(grid(rng)) * 10.0f + 5.0f, static_cast<float>(grid(rng)) * 5.0f}
                : Vec2{rx(rng), ry(rng)};
            const float radius = (q % 11 == 0) ? 1000.0f : rr(rng);
            // CAPTURE formats strings each time it runs: only reach it on a failure.
            if (world.nearestFood(position, radius) != nearestByScan(world, position, radius)) {
                CAPTURE(q, position.x, position.y, radius);
                REQUIRE(world.nearestFood(position, radius) == nearestByScan(world, position, radius));
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Feeding: same results as a scan
// ---------------------------------------------------------------------------

TEST_CASE("Feeding matches a scan of every piece (random check)", "[world][grid][feed][property]") {
    SimulationConfig config = quietConfig();
    config.eatRadius = 4.0f;
    config.gridCellSize = 3.0f; // smaller than the eat radius on purpose
    World world(60.0f, 40.0f, config);

    std::mt19937_64 rng(99);
    std::uniform_real_distribution<float> rx(0.0f, 60.0f);
    std::uniform_real_distribution<float> ry(0.0f, 40.0f);
    std::uniform_real_distribution<float> re(0.1f, 10.0f);
    std::vector<Agent> agents;
    std::vector<Food> food;
    for (int i = 0; i < 150; ++i) {
        // Still agents (no velocity, blind): only feeding changes anything.
        agents.push_back(Agent{{rx(rng), ry(rng)}, {}, 1.0f, Genome{}});
        world.spawnAgent(agents.back());
    }
    for (int i = 0; i < 400; ++i) {
        food.push_back(Food{{rx(rng), ry(rng)}, re(rng)});
        world.spawnFood(food.back());
    }

    // The expected result, by the rule documented in World::feedAgents().
    const float r2 = config.eatRadius * config.eatRadius;
    std::vector<bool> eaten(food.size(), false);
    for (Agent& agent : agents) {
        for (std::size_t i = 0; i < food.size(); ++i) {
            if (!eaten[i] && world.distanceSquared(agent.position, food[i].position) < r2) {
                agent.energy += food[i].energy;
                eaten[i] = true;
            }
        }
    }
    std::vector<Food> remaining;
    for (std::size_t i = 0; i < food.size(); ++i) {
        if (!eaten[i]) remaining.push_back(food[i]);
    }
    REQUIRE(remaining.size() < food.size());   // the test does test something...
    REQUIRE_FALSE(remaining.empty());          // ...and not everything was eaten

    world.step(0.1);

    REQUIRE(world.agents().size() == agents.size());
    for (std::size_t i = 0; i < agents.size(); ++i) {
        CAPTURE(i);
        REQUIRE(world.agents()[i].energy == agents[i].energy); // exact: same additions, same order
    }
    REQUIRE(world.food().size() == remaining.size());
    for (std::size_t i = 0; i < remaining.size(); ++i) {
        CAPTURE(i);
        REQUIRE(world.food()[i].position == remaining[i].position); // order kept
        REQUIRE(world.food()[i].energy == remaining[i].energy);
    }
    requireGridInSync(world);
}

TEST_CASE("An agent eats food through the edge of the world", "[world][grid][feed][torus]") {
    SimulationConfig config = quietConfig();
    config.eatRadius = 2.0f;
    World world(100.0f, 50.0f, config);
    world.spawnFood(Food{{99.5f, 49.5f}, 5.0f});
    world.spawnAgent(Agent{{0.5f, 0.5f}, {}, 1.0f, Genome{}});

    world.step(0.1);

    REQUIRE(world.food().empty());
    REQUIRE(world.agents().at(0).energy == 6.0f);
}

// ---------------------------------------------------------------------------
// The whole simulation
// ---------------------------------------------------------------------------

TEST_CASE("The size of the cells never changes the simulation", "[world][grid][determinism]") {
    // Everything on: steering, wandering, eating, dying, reproducing, spawning.
    SimulationConfig config;
    config.initialAgentCount = 150;
    config.initialFoodCount = 300;
    config.foodSpawnPerSecond = 30.0f;
    config.maxFood = 500;

    SimulationConfig coarse = config;
    coarse.gridCellSize = 1000.0f; // a single cell: the grid is a plain scan
    SimulationConfig fine = config;
    // Cells smaller than every perception radius of this run (the smallest
    // one stays above 6), so each query spans several cells. 5 rather than
    // 3: as fine-grained for what is checked, twice as fast in a debug build.
    fine.gridCellSize = 5.0f;

    World reference(200.0f, 150.0f, coarse, 77);
    World a(200.0f, 150.0f, config, 77);
    World b(200.0f, 150.0f, fine, 77);
    REQUIRE(reference.foodGrid().columns() == 1);
    reference.populate();
    a.populate();
    b.populate();

    for (int i = 0; i < 600; ++i) {
        reference.step(1.0 / 60.0);
        a.step(1.0 / 60.0);
        b.step(1.0 / 60.0);
    }

    REQUIRE_FALSE(reference.agents().empty());
    REQUIRE(sameBits(reference, a));
    REQUIRE(sameBits(reference, b));
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("spawnFood() rejects a position that is not finite", "[world][grid][spawn][edge]") {
    // wrap() turns an infinity into NaN, which has no cell in the grid.
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInf = std::numeric_limits<float>::infinity();
    World world(100.0f, 50.0f, quietConfig());
    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});

    for (const Vec2 bad : {Vec2{kNaN, 10.0f}, Vec2{10.0f, kNaN}, Vec2{kInf, 10.0f}, Vec2{10.0f, -kInf}}) {
        CAPTURE(bad.x, bad.y);
        REQUIRE_THROWS_AS(world.spawnFood(Food{bad, 1.0f}), std::invalid_argument);
        // Left unchanged: no half-added food, the grid still matches.
        REQUIRE(world.food().size() == 1);
        requireGridInSync(world);
    }

    // Huge but finite coordinates are still wrapped and accepted.
    world.spawnFood(Food{{std::numeric_limits<float>::max(), -1e30f}, 1.0f});
    REQUIRE(world.food().size() == 2);
    requireGridInSync(world);
}

TEST_CASE("Eating every piece empties the grid, which then fills again", "[world][grid][feed][edge]") {
    SimulationConfig config = quietConfig();
    config.eatRadius = 3.0f;
    World world(100.0f, 50.0f, config);
    for (int i = 0; i < 5; ++i) {
        world.spawnFood(Food{{50.0f + static_cast<float>(i) * 0.5f, 25.0f}, 1.0f});
    }
    world.spawnAgent(Agent{{51.0f, 25.0f}, {}, 1.0f, Genome{}});

    world.step(0.1);
    REQUIRE(world.food().empty());
    REQUIRE(world.foodGrid().size() == 0);
    REQUIRE_FALSE(world.nearestFood({51.0f, 25.0f}, 1000.0f).has_value());

    // The indices start from 0 again.
    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});
    requireGridInSync(world);
    REQUIRE(world.nearestFood({11.0f, 10.0f}, 2.0f) == 0u);
}

TEST_CASE("An eat radius larger than the world: the first agent eats everything", "[world][grid][feed][edge]") {
    // The query covers the whole grid (each cell once): no piece counted twice.
    SimulationConfig config = quietConfig();
    config.eatRadius = std::numeric_limits<float>::max(); // eatRadius^2 is infinite
    config.gridCellSize = 7.0f;
    World world(100.0f, 50.0f, config);

    std::mt19937_64 rng(5);
    std::uniform_real_distribution<float> rx(0.0f, 100.0f);
    std::uniform_real_distribution<float> ry(0.0f, 50.0f);
    std::uniform_real_distribution<float> re(0.1f, 3.0f);
    float expected = 1.0f;
    for (int i = 0; i < 100; ++i) {
        const Food piece{{rx(rng), ry(rng)}, re(rng)};
        world.spawnFood(piece);
        expected += piece.energy; // same order as feedAgents(): by index
    }
    world.spawnAgent(Agent{{50.0f, 25.0f}, {}, 1.0f, Genome{}});
    world.spawnAgent(Agent{{0.0f, 0.0f}, {}, 1.0f, Genome{}});

    world.step(0.1);

    REQUIRE(world.food().empty());
    REQUIRE(world.foodGrid().size() == 0);
    REQUIRE(world.agents().at(0).energy == expected); // exact
    REQUIRE(world.agents().at(1).energy == 1.0f);
}

TEST_CASE("nearestFood() matches a scan with extreme radii", "[world][grid][perception][edge]") {
    SimulationConfig config = quietConfig();
    config.gridCellSize = 4.0f;
    World world(100.0f, 50.0f, config);
    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});
    world.spawnFood(Food{{90.0f, 40.0f}, 1.0f});
    world.spawnFood(Food{{30.0f, 25.0f}, 1.0f});

    for (const float radius : {0.0f, 1e-30f /* radius^2 is 0 in float */, 1e-3f, 49.0f, 1e20f,
                               std::numeric_limits<float>::max()}) {
        for (const Vec2 position : {Vec2{10.0f, 10.0f}, Vec2{0.0f, 0.0f}, Vec2{99.9f, 49.9f}}) {
            CAPTURE(radius, position.x, position.y);
            REQUIRE(world.nearestFood(position, radius) == nearestByScan(world, position, radius));
        }
    }
    // On the food itself: distance 0 < any radius whose square is > 0.
    REQUIRE(world.nearestFood({10.0f, 10.0f}, 1e-3f) == 0u);
    REQUIRE_FALSE(world.nearestFood({10.0f, 10.0f}, 1e-30f).has_value());
}

TEST_CASE("An agent at a NaN position neither sees nor eats food", "[world][grid][edge]") {
    // spawnAgent() wraps an infinite position to NaN. The queries of this
    // agent cover the whole grid; every distance is NaN, so nothing matches.
    SimulationConfig config = quietConfig();
    config.eatRadius = 5.0f;
    World world(100.0f, 50.0f, config);
    world.spawnFood(Food{{10.0f, 10.0f}, 1.0f});
    world.spawnAgent(Agent{{std::numeric_limits<float>::infinity(), 10.0f}, {1.0f, 0.0f}, 1.0f,
                           Genome{1.0f, 1000.0f}});

    REQUIRE_FALSE(world.nearestFood(world.agents().at(0).position, 1000.0f).has_value());
    world.step(0.1);
    REQUIRE(world.food().size() == 1);
    requireGridInSync(world);
}

TEST_CASE("The grid stays in sync over a long run", "[world][grid][property]") {
    // Everything on, small cells: eating, spawning and maxFood mix every step.
    SimulationConfig config;
    config.initialAgentCount = 80;
    config.initialFoodCount = 200;
    config.foodSpawnPerSecond = 60.0f;
    config.maxFood = 250;
    config.gridCellSize = 3.0f;
    World world(120.0f, 90.0f, config, 11);
    world.populate();

    std::size_t eatenSteps = 0;
    for (int i = 0; i < 300; ++i) {
        const std::size_t before = world.food().size();
        world.step(1.0 / 30.0);
        if (world.food().size() < before) ++eatenSteps;
        if (i % 25 == 0) {
            CAPTURE(i);
            requireGridInSync(world);
        }
    }
    requireGridInSync(world);
    REQUIRE(eatenSteps > 0); // the run did remove food at some point
}

TEST_CASE("A copied world has its own grid", "[world][grid]") {
    SimulationConfig config = quietConfig();
    config.eatRadius = 2.0f;
    World original(100.0f, 50.0f, config);
    original.spawnFood(Food{{10.0f, 10.0f}, 1.0f});
    original.spawnFood(Food{{60.0f, 30.0f}, 1.0f});

    World copy = original;
    copy.spawnAgent(Agent{{10.0f, 10.0f}, {}, 1.0f, Genome{}});
    copy.step(0.1); // eats piece 0: the grid of the copy is rebuilt
    copy.spawnFood(Food{{80.0f, 5.0f}, 1.0f});

    REQUIRE(original.food().size() == 2);
    requireGridInSync(original);
    REQUIRE(original.nearestFood({10.0f, 10.0f}, 1.0f) == 0u);
    REQUIRE(copy.food().size() == 2);
    requireGridInSync(copy);
}
