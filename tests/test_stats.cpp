#include "ecosim/Stats.hpp"
#include "ecosim/World.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <ios>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>

using Catch::Matchers::WithinAbs;
using ecosim::Agent;
using ecosim::Food;
using ecosim::Genome;
using ecosim::PopulationStats;
using ecosim::SimulationConfig;
using ecosim::World;

// ---------------------------------------------------------------------------
// CSV output
// ---------------------------------------------------------------------------

TEST_CASE("writeCsvHeader() writes the column names", "[stats][csv]") {
    std::ostringstream out;
    ecosim::writeCsvHeader(out);
    REQUIRE(out.str() == "time,agents,food,meanEnergy,meanSpeed,meanPerception\n");
}

TEST_CASE("writeCsvRow() writes one line with 3 decimals", "[stats][csv]") {
    std::ostringstream out;

    SECTION("typical values, rounded to 3 decimals") {
        ecosim::writeCsvRow(out, 12.5, PopulationStats{48, 203, 87.25f, 10.7314f, 9.9036f});
        REQUIRE(out.str() == "12.500,48,203,87.250,10.731,9.904\n");
    }
    SECTION("an empty population") {
        ecosim::writeCsvRow(out, 0.0, PopulationStats{});
        REQUIRE(out.str() == "0.000,0,0,0.000,0.000,0.000\n");
    }
    SECTION("several rows follow each other") {
        ecosim::writeCsvHeader(out);
        ecosim::writeCsvRow(out, 1.0, PopulationStats{2, 3, 4.0f, 5.0f, 6.0f});
        ecosim::writeCsvRow(out, 2.0, PopulationStats{1, 0, 0.5f, 0.25f, 0.125f});
        REQUIRE(out.str() ==
                "time,agents,food,meanEnergy,meanSpeed,meanPerception\n"
                "1.000,2,3,4.000,5.000,6.000\n"
                "2.000,1,0,0.500,0.250,0.125\n");
    }
}

TEST_CASE("writeCsvRow() leaves the stream formatting as it found it", "[stats][csv]") {
    std::ostringstream out;
    const auto flagsBefore = out.flags();
    const auto precisionBefore = out.precision();

    ecosim::writeCsvRow(out, 1.0, PopulationStats{});

    REQUIRE(out.flags() == flagsBefore);
    REQUIRE(out.precision() == precisionBefore);

    // So the caller's next numbers use the default formatting again.
    out.str("");
    out << 0.5 << ' ' << 1.0 / 3.0;
    REQUIRE(out.str() == "0.5 0.333333");
}

namespace {
/// A French-style number format: "1 234,5" instead of "1234.5".
struct CommaDecimal : std::numpunct<char> {
    char do_decimal_point() const override { return ','; }
    char do_thousands_sep() const override { return ' '; }
    std::string do_grouping() const override { return "\3"; }
};
} // namespace

TEST_CASE("writeCsvRow() ignores the locale of the stream", "[stats][csv][edge]") {
    // With a ',' decimal separator, "12,500" would be read as two CSV columns.
    std::ostringstream out;
    out.imbue(std::locale(std::locale::classic(), new CommaDecimal));

    ecosim::writeCsvRow(out, 12.5, PopulationStats{12345, 2000, 87.25f, 10.5f, 9.0f});

    REQUIRE(out.str() == "12.500,12345,2000,87.250,10.500,9.000\n");
    // The caller's locale is restored.
    REQUIRE(std::use_facet<std::numpunct<char>>(out.getloc()).decimal_point() == ',');
}

TEST_CASE("writeCsvRow() ignores the formatting flags of the stream", "[stats][csv][edge]") {
    std::ostringstream out;
    const PopulationStats stats{48, 203, 87.25f, 10.7314f, 9.9036f};
    const std::string expected = "12.500,48,203,87.250,10.731,9.904\n";

    SECTION("showpos") {
        out << std::showpos;
        ecosim::writeCsvRow(out, 12.5, stats);
        REQUIRE(out.str() == expected);
        REQUIRE((out.flags() & std::ios_base::showpos) != 0);
    }
    SECTION("hex for the counts, scientific and uppercase for the floats") {
        out << std::hex << std::scientific << std::uppercase;
        ecosim::writeCsvRow(out, 12.5, stats);
        REQUIRE(out.str() == expected);
        REQUIRE((out.flags() & std::ios_base::hex) != 0);
    }
    SECTION("a pending setw does not pad the first column") {
        out << std::setw(10) << std::setfill('#');
        ecosim::writeCsvRow(out, 12.5, stats);
        REQUIRE(out.str() == expected);
        REQUIRE(out.width() == 10); // restored for the caller's next output
    }
}

TEST_CASE("writeCsvRow() writes non-finite means as nan or inf", "[stats][csv][edge]") {
    // Documents the current behaviour: nothing is hidden, a broken mean shows up in the file.
    std::ostringstream out;
    constexpr float kInf = std::numeric_limits<float>::infinity();
    ecosim::writeCsvRow(out, 1.0, PopulationStats{1, 0, kInf, -kInf, 0.0f});
    REQUIRE(out.str() == "1.000,1,0,inf,-inf,0.000\n");
}

// ---------------------------------------------------------------------------
// World::stats()
// ---------------------------------------------------------------------------

namespace {
SimulationConfig emptyConfig() {
    SimulationConfig config;
    config.initialAgentCount = 0;
    config.initialFoodCount = 0;
    return config;
}
} // namespace

TEST_CASE("stats() of a world without agents", "[stats][world]") {
    World world(100.0f, 50.0f, emptyConfig());
    world.spawnFood(Food{{1.0f, 1.0f}, 1.0f});
    world.spawnFood(Food{{2.0f, 2.0f}, 1.0f});

    const PopulationStats s = world.stats();

    REQUIRE(s.agentCount == 0);
    REQUIRE(s.foodCount == 2);
    // No agent: the means are 0, not NaN (0 / 0).
    REQUIRE(s.meanEnergy == 0.0f);
    REQUIRE(s.meanSpeed == 0.0f);
    REQUIRE(s.meanPerception == 0.0f);
}

TEST_CASE("stats() averages energy and traits over the agents", "[stats][world]") {
    World world(100.0f, 50.0f, emptyConfig());
    world.spawnAgent(Agent{{1.0f, 1.0f}, {}, 10.0f, Genome{2.0f, 6.0f}});
    world.spawnAgent(Agent{{2.0f, 2.0f}, {}, 20.0f, Genome{4.0f, 0.0f}});
    world.spawnAgent(Agent{{3.0f, 3.0f}, {}, 60.0f, Genome{9.0f, 3.0f}});

    const PopulationStats s = world.stats();

    REQUIRE(s.agentCount == 3);
    REQUIRE(s.foodCount == 0);
    REQUIRE_THAT(s.meanEnergy, WithinAbs(30.0, 1e-5));
    REQUIRE_THAT(s.meanSpeed, WithinAbs(5.0, 1e-5));
    REQUIRE_THAT(s.meanPerception, WithinAbs(3.0, 1e-5));
}

TEST_CASE("stats() stays accurate for large sums", "[stats][world][edge]") {
    // In float, 1e8f + 1.0f == 1e8f: summing in float would lose all the 1s
    // and give a mean of 100000 instead of 100000.999.
    World world(100.0f, 50.0f, emptyConfig());
    world.spawnAgent(Agent{{1.0f, 1.0f}, {}, 1e8f, Genome{1.0f, 1.0f}});
    for (int i = 0; i < 999; ++i) {
        world.spawnAgent(Agent{{1.0f, 1.0f}, {}, 1.0f, Genome{1.0f, 1.0f}});
    }

    const PopulationStats s = world.stats();

    REQUIRE(s.agentCount == 1000);
    REQUIRE_THAT(s.meanEnergy, WithinAbs(100000.999, 0.01));
}

TEST_CASE("stats() counts the children born in the last step", "[stats][world][reproduction]") {
    SimulationConfig config = emptyConfig();
    config.moveCostPerUnit = 0.0f;
    config.metabolismPerSecond = 0.0f;
    config.perceptionCostPerUnit = 0.0f;
    config.foodSpawnPerSecond = 0.0f;
    config.wanderTurnRate = 0.0f;
    config.mutationStdDev = 0.0f;
    config.reproductionThreshold = 100.0f;
    World world(100.0f, 50.0f, config);
    world.spawnAgent(Agent{{1.0f, 1.0f}, {}, 200.0f, Genome{4.0f, 2.0f}});

    world.step(0.1);
    const PopulationStats s = world.stats();

    REQUIRE(s.agentCount == 2);
    REQUIRE_THAT(s.meanEnergy, WithinAbs(100.0, 1e-4)); // reproduction conserves energy
    REQUIRE_THAT(s.meanSpeed, WithinAbs(4.0, 1e-5));
    REQUIRE_THAT(s.meanPerception, WithinAbs(2.0, 1e-5));
}
