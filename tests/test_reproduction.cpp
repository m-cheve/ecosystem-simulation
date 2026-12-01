#include "ecosim/SimulationConfig.hpp"
#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using ecosim::Agent;
using ecosim::Food;
using ecosim::Genome;
using ecosim::GenomeBounds;
using ecosim::SimulationConfig;
using ecosim::Vec2;
using ecosim::World;

namespace {

/// Nothing happens on its own except reproduction, with no mutation.
SimulationConfig breedingConfig() {
    SimulationConfig config;
    config.initialAgentCount = 0;
    config.initialFoodCount = 0;
    config.moveCostPerUnit = 0.0f;
    config.metabolismPerSecond = 0.0f;
    config.foodSpawnPerSecond = 0.0f;
    config.perceptionRadius = 0.0f;
    config.wanderTurnRate = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.reproductionThreshold = 100.0f;
    config.offspringEnergyFraction = 0.5f;
    config.mutationStdDev = 0.0f;
    return config;
}

bool sameGenome(const Genome& a, const Genome& b) {
    return a.maxSpeed == b.maxSpeed && a.perceptionRadius == b.perceptionRadius;
}

} // namespace

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

TEST_CASE("The new parameters are validated", "[config][reproduction]") {
    constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInf = std::numeric_limits<float>::infinity();

    SECTION("the default configuration is valid") {
        REQUIRE_NOTHROW(validate(SimulationConfig{}));
    }
    SECTION("perceptionCostPerUnit must be finite and >= 0") {
        SimulationConfig config;
        config.perceptionCostPerUnit = 0.0f;
        REQUIRE_NOTHROW(validate(config));
        for (const float bad : {-0.1f, kNaN, kInf}) {
            config.perceptionCostPerUnit = bad;
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("perceptionCostPerUnit"));
        }
    }
    SECTION("reproductionThreshold must be finite and > 0") {
        SimulationConfig config;
        for (const float bad : {0.0f, -1.0f, kNaN, kInf}) {
            config.reproductionThreshold = bad;
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("reproductionThreshold"));
        }
    }
    SECTION("offspringEnergyFraction must be strictly between 0 and 1") {
        SimulationConfig config;
        config.offspringEnergyFraction = 0.001f;
        REQUIRE_NOTHROW(validate(config));
        config.offspringEnergyFraction = 0.999f;
        REQUIRE_NOTHROW(validate(config));
        for (const float bad : {0.0f, 1.0f, -0.5f, 1.5f, kNaN}) {
            CAPTURE(bad);
            config.offspringEnergyFraction = bad;
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("offspringEnergyFraction"));
        }
    }
    SECTION("mutationStdDev must be finite and >= 0") {
        SimulationConfig config;
        config.mutationStdDev = 0.0f;
        REQUIRE_NOTHROW(validate(config));
        for (const float bad : {-0.1f, kNaN, kInf}) {
            config.mutationStdDev = bad;
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("mutationStdDev"));
        }
    }
    SECTION("genomeBounds must be finite, >= 0, and min <= max") {
        SimulationConfig config;

        config.genomeBounds = GenomeBounds{Genome{5.0f, 5.0f}, Genome{5.0f, 5.0f}}; // min == max is fine
        REQUIRE_NOTHROW(validate(config));

        config.genomeBounds = GenomeBounds{Genome{10.0f, 0.0f}, Genome{5.0f, 50.0f}}; // min speed > max speed
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds"));

        config.genomeBounds = GenomeBounds{Genome{0.5f, 20.0f}, Genome{50.0f, 10.0f}}; // min perception > max
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds"));

        config.genomeBounds = GenomeBounds{Genome{-1.0f, 0.0f}, Genome{50.0f, 50.0f}}; // negative
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds"));

        config.genomeBounds = GenomeBounds{Genome{0.5f, 0.0f}, Genome{kInf, 50.0f}}; // infinite
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds"));

        config.genomeBounds = GenomeBounds{Genome{0.5f, kNaN}, Genome{50.0f, 50.0f}}; // NaN
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds"));
    }
    SECTION("the initial traits do not have to be inside genomeBounds") {
        SimulationConfig config;
        config.agentSpeed = 0.0f;         // below the default minimum speed
        config.perceptionRadius = 500.0f; // above the default maximum perception
        REQUIRE_NOTHROW(validate(config));
    }
}

// ---------------------------------------------------------------------------
// Genome of the initial population and cost of perception
// ---------------------------------------------------------------------------

TEST_CASE("populate() gives every agent the initial genome", "[world][populate][genome]") {
    SimulationConfig config = breedingConfig();
    config.initialAgentCount = 30;
    config.agentSpeed = 7.0f;
    config.perceptionRadius = 4.0f;
    World world(100.0f, 50.0f, config, 11);

    world.populate();

    REQUIRE(world.agents().size() == 30);
    for (const Agent& agent : world.agents()) {
        REQUIRE(sameGenome(agent.genome, Genome{7.0f, 4.0f}));
        REQUIRE_THAT(length(agent.velocity), WithinAbs(7.0, 1e-4));
    }
}

TEST_CASE("populate() does not clamp the initial genome", "[world][populate][genome]") {
    SimulationConfig config = breedingConfig();
    config.initialAgentCount = 3;
    config.agentSpeed = 0.1f;        // below genomeBounds.min.maxSpeed (0.5)
    config.perceptionRadius = 80.0f; // above genomeBounds.max.perceptionRadius (50)
    World world(100.0f, 50.0f, config, 11);

    world.populate();

    for (const Agent& agent : world.agents()) {
        REQUIRE(sameGenome(agent.genome, Genome{0.1f, 80.0f}));
    }
}

TEST_CASE("Seeing far costs energy every second", "[world][move][genome]") {
    SimulationConfig config = breedingConfig();
    config.perceptionCostPerUnit = 0.1f;
    config.metabolismPerSecond = 1.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 50.0f, Genome{1.0f, 10.0f}}); // radius 10
    world.spawnAgent(Agent{{30.0f, 10.0f}, {}, 50.0f, Genome{1.0f, 0.0f}});  // blind

    world.step(0.5);

    // (1.0 + 0.1 * 10) * 0.5 = 1.0 for the first, 1.0 * 0.5 = 0.5 for the blind one.
    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(49.0, 1e-5));
    REQUIRE_THAT(world.agents().at(1).energy, WithinAbs(49.5, 1e-5));
}

// ---------------------------------------------------------------------------
// Reproduction
// ---------------------------------------------------------------------------

TEST_CASE("An agent below the threshold does not reproduce", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 99.9f, Genome{4.0f, 3.0f}});

    world.step(0.1);

    REQUIRE(world.agents().size() == 1);
    REQUIRE_THAT(world.agents()[0].energy, WithinAbs(99.9, 1e-4));
}

TEST_CASE("An agent at the threshold splits its energy with one child", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 100.0f, Genome{4.0f, 3.0f}});

    world.step(0.1);

    REQUIRE(world.agents().size() == 2);
    const Agent& parent = world.agents()[0];
    const Agent& child = world.agents()[1];

    REQUIRE_THAT(parent.energy, WithinAbs(50.0, 1e-4));
    REQUIRE_THAT(child.energy, WithinAbs(50.0, 1e-4));
    REQUIRE(child.position == parent.position);
    REQUIRE(sameGenome(child.genome, Genome{4.0f, 3.0f})); // no mutation in this config
    REQUIRE_THAT(length(child.velocity), WithinAbs(4.0, 1e-4)); // speed = its own maxSpeed
}

TEST_CASE("offspringEnergyFraction sets the child's share", "[world][reproduction]") {
    SimulationConfig config = breedingConfig();
    config.offspringEnergyFraction = 0.25f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 160.0f, Genome{4.0f, 3.0f}});

    world.step(0.1);

    REQUIRE_THAT(world.agents().at(0).energy, WithinAbs(120.0, 1e-4));
    REQUIRE_THAT(world.agents().at(1).energy, WithinAbs(40.0, 1e-4));
}

TEST_CASE("Children are added at the end, in the order of their parents", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 150.0f, Genome{1.0f, 0.0f}}); // reproduces
    world.spawnAgent(Agent{{20.0f, 10.0f}, {}, 10.0f, Genome{2.0f, 0.0f}});  // too weak
    world.spawnAgent(Agent{{30.0f, 10.0f}, {}, 200.0f, Genome{3.0f, 0.0f}}); // reproduces

    world.step(0.1);

    REQUIRE(world.agents().size() == 5);
    REQUIRE_THAT(world.agents()[0].position.x, WithinAbs(10.0, 1e-5));
    REQUIRE_THAT(world.agents()[1].position.x, WithinAbs(20.0, 1e-5));
    REQUIRE_THAT(world.agents()[2].position.x, WithinAbs(30.0, 1e-5));
    // child of the first parent, then child of the third
    REQUIRE_THAT(world.agents()[3].position.x, WithinAbs(10.0, 1e-5));
    REQUIRE_THAT(world.agents()[3].energy, WithinAbs(75.0, 1e-4));
    REQUIRE_THAT(world.agents()[4].position.x, WithinAbs(30.0, 1e-5));
    REQUIRE_THAT(world.agents()[4].energy, WithinAbs(100.0, 1e-4));
}

TEST_CASE("A newborn does not reproduce in the step it was born", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 400.0f, Genome{1.0f, 0.0f}});

    world.step(0.1); // 400 -> parent 200 + child 200: the child is rich enough, but waits
    REQUIRE(world.agents().size() == 2);

    world.step(0.1); // now both reproduce: 4 agents of 100
    REQUIRE(world.agents().size() == 4);
    for (const Agent& agent : world.agents()) {
        REQUIRE_THAT(agent.energy, WithinAbs(100.0, 1e-4));
    }
}

TEST_CASE("Food eaten in a step can trigger reproduction in the same step", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 90.0f, Genome{1.0f, 0.0f}});
    world.spawnFood(Food{{10.0f, 10.0f}, 20.0f});

    world.step(0.1); // eats (110), then reproduces

    REQUIRE(world.agents().size() == 2);
    REQUIRE_THAT(world.agents()[0].energy, WithinAbs(55.0, 1e-4));
}

TEST_CASE("A child's genome is clamped into genomeBounds", "[world][reproduction][genome]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 100.0f, Genome{80.0f, 3.0f}}); // speed above 50

    world.step(0.001);

    REQUIRE(world.agents().size() == 2);
    REQUIRE(sameGenome(world.agents()[1].genome, Genome{50.0f, 3.0f}));
}

TEST_CASE("With mutation, children differ from their parent but stay in bounds", "[world][reproduction][genome]") {
    SimulationConfig config = breedingConfig();
    config.mutationStdDev = 0.2f;
    World world(100.0f, 50.0f, config, 5);
    for (int i = 0; i < 20; ++i) {
        world.spawnAgent(Agent{{static_cast<float>(i) * 4.0f, 10.0f}, {}, 100.0f, Genome{10.0f, 10.0f}});
    }

    world.step(0.001);

    REQUIRE(world.agents().size() == 40);
    int different = 0;
    const GenomeBounds& b = world.config().genomeBounds;
    for (std::size_t i = 20; i < 40; ++i) {
        const Genome& g = world.agents()[i].genome;
        REQUIRE(g.maxSpeed >= b.min.maxSpeed);
        REQUIRE(g.maxSpeed <= b.max.maxSpeed);
        REQUIRE(g.perceptionRadius >= b.min.perceptionRadius);
        REQUIRE(g.perceptionRadius <= b.max.perceptionRadius);
        if (!sameGenome(g, Genome{10.0f, 10.0f})) ++different;
    }
    REQUIRE(different == 20);
}

TEST_CASE("Reproduction draws the mutation first, then the child's direction", "[world][reproduction][determinism]") {
    // In this config, reproduction is the only phase of step() that draws
    // random numbers: replaying the documented order of draws on an engine
    // with the same seed must give exactly the same child.
    SimulationConfig config = breedingConfig();
    config.mutationStdDev = 0.2f;
    config.genomeBounds = GenomeBounds{Genome{0.0f, 0.0f}, Genome{1000.0f, 1000.0f}};
    constexpr std::uint64_t kSeed = 42;
    World world(100.0f, 50.0f, config, kSeed);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 100.0f, Genome{10.0f, 10.0f}});

    world.step(0.1);

    std::mt19937_64 replay(kSeed);
    const Genome expectedGenome = ecosim::mutated(Genome{10.0f, 10.0f}, 0.2f, config.genomeBounds, replay);
    std::uniform_real_distribution<float> angle(0.0f, 2.0f * std::numbers::pi_v<float>);
    const float a = angle(replay);

    REQUIRE(world.agents().size() == 2);
    const Agent& child = world.agents()[1];
    REQUIRE(sameGenome(child.genome, expectedGenome));
    REQUIRE_THAT(child.velocity.x, WithinAbs(std::cos(a) * expectedGenome.maxSpeed, 1e-5));
    REQUIRE_THAT(child.velocity.y, WithinAbs(std::sin(a) * expectedGenome.maxSpeed, 1e-5));
}

TEST_CASE("Each child gets its own random direction", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig(), 3);
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 100.0f, Genome{5.0f, 0.0f}});
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 100.0f, Genome{5.0f, 0.0f}});

    world.step(0.1);

    REQUIRE(world.agents().size() == 4);
    REQUIRE_FALSE(world.agents()[2].velocity == world.agents()[3].velocity);
}

TEST_CASE("The parent keeps its velocity when it reproduces", "[world][reproduction]") {
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {3.0f, 4.0f}, 100.0f, Genome{5.0f, 0.0f}});

    world.step(0.1);

    REQUIRE(world.agents().size() == 2);
    REQUIRE(world.agents()[0].velocity == Vec2{3.0f, 4.0f});
}

TEST_CASE("Many children from many parents: no invalidated reference", "[world][reproduction][edge]") {
    // Each push_back may reallocate the vector of agents; with the sanitizers
    // of the debug preset, a dangling reference to a parent would be caught here.
    World world(100.0f, 50.0f, breedingConfig());
    for (int i = 0; i < 100; ++i) {
        world.spawnAgent(Agent{{static_cast<float>(i), 10.0f}, {}, 200.0f, Genome{1.0f, 0.0f}});
    }

    world.step(0.1);

    REQUIRE(world.agents().size() == 200);
    for (std::size_t i = 0; i < 200; ++i) {
        CAPTURE(i);
        REQUIRE_THAT(world.agents()[i].energy, WithinAbs(100.0, 1e-4));
    }
    for (std::size_t i = 0; i < 100; ++i) {
        REQUIRE(world.agents()[100 + i].position == world.agents()[i].position);
    }
}

TEST_CASE("A child of an agent with speed 0 moves at the minimum speed", "[world][reproduction][genome][edge]") {
    // populate() does not clamp: an initial speed of 0 is allowed, but the
    // child's genome is clamped, so it gets genomeBounds.min.maxSpeed.
    World world(100.0f, 50.0f, breedingConfig());
    world.spawnAgent(Agent{{10.0f, 10.0f}, {}, 100.0f, Genome{0.0f, 0.0f}});

    world.step(0.1);

    const Agent& child = world.agents().at(1);
    REQUIRE(child.genome.maxSpeed == world.config().genomeBounds.min.maxSpeed);
    REQUIRE_THAT(length(child.velocity), WithinAbs(child.genome.maxSpeed, 1e-5));
}

// ---------------------------------------------------------------------------
// Evolution over many steps
// ---------------------------------------------------------------------------

TEST_CASE("Without mutation, the traits never change", "[world][evolution]") {
    SimulationConfig config; // default config: agents eat, move, die, reproduce
    config.mutationStdDev = 0.0f;
    World world(100.0f, 100.0f, config, 77);
    world.populate();

    for (int i = 0; i < 1200; ++i) { // 20 simulated seconds
        world.step(1.0 / 60.0);
    }

    for (const Agent& agent : world.agents()) {
        REQUIRE(sameGenome(agent.genome, Genome{config.agentSpeed, config.perceptionRadius}));
    }
}

TEST_CASE("Evolution is deterministic for a given seed", "[world][evolution][determinism]") {
    auto run = [](std::uint64_t seed) {
        World world(100.0f, 100.0f, SimulationConfig{}, seed);
        world.populate();
        for (int i = 0; i < 1200; ++i) {
            world.step(1.0 / 60.0);
        }
        return world;
    };

    const World a = run(2026);
    const World b = run(2026);

    REQUIRE(a.agents().size() == b.agents().size());
    for (std::size_t i = 0; i < a.agents().size(); ++i) {
        CAPTURE(i);
        REQUIRE(a.agents()[i].position == b.agents()[i].position);
        REQUIRE(a.agents()[i].energy == b.agents()[i].energy);
        REQUIRE(sameGenome(a.agents()[i].genome, b.agents()[i].genome));
    }
}
