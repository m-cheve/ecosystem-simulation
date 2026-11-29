#include "ecosim/SimulationConfig.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

using ecosim::Genome;
using ecosim::GenomeBounds;
using ecosim::SimulationConfig;
using ecosim::validate;
using Catch::Matchers::ContainsSubstring;

// The tests below loop over several fields of SimulationConfig using
// pointers to members: `float SimulationConfig::*` points to "a float field
// of SimulationConfig", and `config.*field` accesses that field of `config`.

namespace {
constexpr float kInf = std::numeric_limits<float>::infinity();
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kTiny = std::numeric_limits<float>::denorm_min(); // smallest float > 0
constexpr float kMax = std::numeric_limits<float>::max();         // largest finite float

struct NamedField {
    float SimulationConfig::*field;
    const char* name;
};

/// Each of these must be finite and > 0.
constexpr NamedField kPositiveFields[] = {
    {&SimulationConfig::initialEnergy, "initialEnergy"},
    {&SimulationConfig::foodEnergy, "foodEnergy"},
    {&SimulationConfig::eatRadius, "eatRadius"},
    {&SimulationConfig::reproductionThreshold, "reproductionThreshold"},
};

/// Each of these must be finite and >= 0.
constexpr NamedField kNonNegativeFields[] = {
    {&SimulationConfig::agentSpeed, "agentSpeed"},
    {&SimulationConfig::moveCostPerUnit, "moveCostPerUnit"},
    {&SimulationConfig::metabolismPerSecond, "metabolismPerSecond"},
    {&SimulationConfig::foodSpawnPerSecond, "foodSpawnPerSecond"},
    {&SimulationConfig::perceptionRadius, "perceptionRadius"},
    {&SimulationConfig::wanderTurnRate, "wanderTurnRate"},
    {&SimulationConfig::perceptionCostPerUnit, "perceptionCostPerUnit"},
    {&SimulationConfig::mutationStdDev, "mutationStdDev"},
};

/// A trait of genomeBounds: which bound (min or max) and which trait.
struct NamedBound {
    Genome GenomeBounds::*bound;
    float Genome::*trait;
    const char* name;
};

/// Each of these must be finite and >= 0.
constexpr NamedBound kBoundFields[] = {
    {&GenomeBounds::min, &Genome::maxSpeed, "genomeBounds.min.maxSpeed"},
    {&GenomeBounds::min, &Genome::perceptionRadius, "genomeBounds.min.perceptionRadius"},
    {&GenomeBounds::max, &Genome::maxSpeed, "genomeBounds.max.maxSpeed"},
    {&GenomeBounds::max, &Genome::perceptionRadius, "genomeBounds.max.perceptionRadius"},
};

float& boundOf(SimulationConfig& config, const NamedBound& b) {
    return config.genomeBounds.*(b.bound).*(b.trait);
}
} // namespace

TEST_CASE("The default configuration is valid", "[config]") {
    REQUIRE_NOTHROW(validate(SimulationConfig{}));
}

TEST_CASE("Counts of zero are valid", "[config]") {
    SimulationConfig config;
    config.initialAgentCount = 0;
    config.initialFoodCount = 0;
    config.maxFood = 0;

    REQUIRE_NOTHROW(validate(config));
}

TEST_CASE("Parameters that may be zero accept zero but not negative values", "[config]") {
    for (const auto& [field, name] : kNonNegativeFields) {
        CAPTURE(name);
        SimulationConfig config;

        config.*field = 0.0f;
        REQUIRE_NOTHROW(validate(config));

        config.*field = -1.0f;
        REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
    }
}

TEST_CASE("Parameters that must be positive reject zero and negative values", "[config]") {
    for (const auto& [field, name] : kPositiveFields) {
        CAPTURE(name);
        SimulationConfig config;

        config.*field = 0.0f;
        REQUIRE_THROWS_AS(validate(config), std::invalid_argument);

        config.*field = -1.0f;
        REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
    }
}

TEST_CASE("Every float parameter rejects NaN and infinity", "[config]") {
    for (const float bad : {kNaN, kInf, -kInf}) {
        for (const auto& [field, name] : kPositiveFields) {
            CAPTURE(name, bad);
            SimulationConfig config;
            config.*field = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
        for (const auto& [field, name] : kNonNegativeFields) {
            CAPTURE(name, bad);
            SimulationConfig config;
            config.*field = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
        for (const NamedBound& b : kBoundFields) {
            CAPTURE(b.name, bad);
            SimulationConfig config;
            boundOf(config, b) = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
        {
            CAPTURE(bad);
            SimulationConfig config;
            config.offspringEnergyFraction = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
    }
}

// ---------------------------------------------------------------------------
// offspringEnergyFraction: strictly between 0 and 1
// ---------------------------------------------------------------------------

TEST_CASE("offspringEnergyFraction must be strictly between 0 and 1", "[config]") {
    SimulationConfig config;

    SECTION("values just inside are accepted") {
        config.offspringEnergyFraction = kTiny;
        REQUIRE_NOTHROW(validate(config));
        config.offspringEnergyFraction = std::nextafter(1.0f, 0.0f); // largest float < 1
        REQUIRE_NOTHROW(validate(config));
    }
    SECTION("the limits themselves and values outside are rejected") {
        for (const float bad : {0.0f, -0.0f, 1.0f, -kTiny, std::nextafter(1.0f, 2.0f), -0.5f, 1.5f}) {
            CAPTURE(bad);
            config.offspringEnergyFraction = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("offspringEnergyFraction"));
        }
    }
    SECTION("NaN is rejected") {
        // Every comparison with NaN is false: a check written as
        // (f <= 0 || f >= 1) would wrongly accept it.
        config.offspringEnergyFraction = kNaN;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("offspringEnergyFraction"));
    }
}

// ---------------------------------------------------------------------------
// genomeBounds
// ---------------------------------------------------------------------------

TEST_CASE("genomeBounds values must be finite and >= 0", "[config][genome]") {
    for (const NamedBound& b : kBoundFields) {
        CAPTURE(b.name);
        SimulationConfig config;

        // min is 0, so setting any single value to 0 keeps min <= max.
        config.genomeBounds = GenomeBounds{Genome{0.0f, 0.0f}, Genome{50.0f, 50.0f}};
        boundOf(config, b) = 0.0f;
        REQUIRE_NOTHROW(validate(config));

        for (const float bad : {-1.0f, -kTiny, kNaN, kInf, -kInf}) {
            CAPTURE(bad);
            boundOf(config, b) = bad;
            REQUIRE_THROWS_WITH(validate(config), ContainsSubstring(b.name));
        }
    }
}

TEST_CASE("genomeBounds requires min <= max for each trait", "[config][genome]") {
    SimulationConfig config;

    SECTION("min == max is accepted") {
        config.genomeBounds = GenomeBounds{Genome{5.0f, 5.0f}, Genome{5.0f, 5.0f}};
        REQUIRE_NOTHROW(validate(config));
        config.genomeBounds = GenomeBounds{Genome{0.0f, 0.0f}, Genome{0.0f, 0.0f}};
        REQUIRE_NOTHROW(validate(config));
    }
    SECTION("min > max for maxSpeed is rejected, even by the smallest step") {
        config.genomeBounds = GenomeBounds{Genome{std::nextafter(5.0f, 6.0f), 0.0f}, Genome{5.0f, 50.0f}};
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds.min.maxSpeed"));
    }
    SECTION("min > max for perceptionRadius is rejected, even by the smallest step") {
        config.genomeBounds = GenomeBounds{Genome{0.5f, std::nextafter(10.0f, 11.0f)}, Genome{50.0f, 10.0f}};
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds.min.perceptionRadius"));
    }
    SECTION("the traits are checked independently") {
        // Speed range is fine, perception range is inverted.
        config.genomeBounds = GenomeBounds{Genome{1.0f, 30.0f}, Genome{2.0f, 20.0f}};
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("perceptionRadius"));
    }
    SECTION("the largest finite float is accepted as a bound") {
        config.genomeBounds = GenomeBounds{Genome{kMax, kMax}, Genome{kMax, kMax}};
        REQUIRE_NOTHROW(validate(config));
    }
}

TEST_CASE("The initial traits do not have to lie inside genomeBounds", "[config][genome]") {
    SimulationConfig config;
    config.genomeBounds = GenomeBounds{Genome{5.0f, 5.0f}, Genome{6.0f, 6.0f}};
    config.agentSpeed = 0.0f;         // below min
    config.perceptionRadius = 100.0f; // above max
    REQUIRE_NOTHROW(validate(config));
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

TEST_CASE("Values at the limits of the valid range are accepted", "[config][edge]") {
    SECTION("the smallest positive float is accepted where > 0 is required") {
        for (const auto& [field, name] : kPositiveFields) {
            CAPTURE(name);
            SimulationConfig config;
            config.*field = kTiny;
            REQUIRE_NOTHROW(validate(config));
        }
    }
    SECTION("the largest finite float is accepted everywhere") {
        for (const auto& [field, name] : kPositiveFields) {
            CAPTURE(name);
            SimulationConfig config;
            config.*field = kMax;
            REQUIRE_NOTHROW(validate(config));
        }
        for (const auto& [field, name] : kNonNegativeFields) {
            CAPTURE(name);
            SimulationConfig config;
            config.*field = kMax;
            REQUIRE_NOTHROW(validate(config));
        }
    }
    SECTION("the largest counts are accepted") {
        SimulationConfig config;
        config.initialAgentCount = std::numeric_limits<std::size_t>::max();
        config.initialFoodCount = std::numeric_limits<std::size_t>::max();
        config.maxFood = std::numeric_limits<std::size_t>::max();
        REQUIRE_NOTHROW(validate(config));
    }
    SECTION("counts are independent: maxFood may be below initialFoodCount") {
        SimulationConfig config;
        config.initialFoodCount = 500;
        config.maxFood = 10;
        REQUIRE_NOTHROW(validate(config));
    }
}

TEST_CASE("Values just outside the valid range are rejected", "[config][edge]") {
    SECTION("the smallest negative float is rejected where >= 0 is required") {
        for (const auto& [field, name] : kNonNegativeFields) {
            CAPTURE(name);
            SimulationConfig config;
            config.*field = -kTiny;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
    }
}

TEST_CASE("Negative zero is treated as zero", "[config][edge]") {
    // In IEEE 754, -0.0f == 0.0f: it is zero, not a negative number.
    SECTION("accepted where >= 0 is required") {
        for (const auto& [field, name] : kNonNegativeFields) {
            CAPTURE(name);
            SimulationConfig config;
            config.*field = -0.0f;
            REQUIRE_NOTHROW(validate(config));
        }
        SimulationConfig config;
        config.genomeBounds = GenomeBounds{Genome{-0.0f, -0.0f}, Genome{50.0f, 50.0f}};
        REQUIRE_NOTHROW(validate(config));
    }
    SECTION("rejected where > 0 is required") {
        for (const auto& [field, name] : kPositiveFields) {
            CAPTURE(name);
            SimulationConfig config;
            config.*field = -0.0f;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
    }
}

TEST_CASE("The error message names the invalid parameter", "[config][edge]") {
    for (const auto& [field, name] : kPositiveFields) {
        CAPTURE(name);
        SimulationConfig config;
        config.*field = 0.0f;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring(name));
    }
    for (const auto& [field, name] : kNonNegativeFields) {
        CAPTURE(name);
        SimulationConfig config;
        config.*field = -1.0f;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring(name));
    }
}

TEST_CASE("With several invalid parameters, the first one is reported", "[config][edge]") {
    // "First" follows the declaration order of the fields in SimulationConfig.
    SECTION("agentSpeed before eatRadius") {
        SimulationConfig config;
        config.agentSpeed = -1.0f;
        config.eatRadius = kNaN;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("agentSpeed"));
    }
    SECTION("wanderTurnRate before perceptionCostPerUnit") {
        SimulationConfig config;
        config.wanderTurnRate = -1.0f;
        config.perceptionCostPerUnit = -1.0f;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("wanderTurnRate"));
    }
    SECTION("reproductionThreshold before offspringEnergyFraction") {
        SimulationConfig config;
        config.reproductionThreshold = 0.0f;
        config.offspringEnergyFraction = 2.0f;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("reproductionThreshold"));
    }
    SECTION("offspringEnergyFraction before mutationStdDev") {
        SimulationConfig config;
        config.offspringEnergyFraction = 0.0f;
        config.mutationStdDev = kNaN;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("offspringEnergyFraction"));
    }
    SECTION("mutationStdDev before genomeBounds") {
        SimulationConfig config;
        config.mutationStdDev = -1.0f;
        config.genomeBounds.min.maxSpeed = -1.0f;
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("mutationStdDev"));
    }
    SECTION("an invalid bound value is reported before an inverted range") {
        SimulationConfig config;
        config.genomeBounds = GenomeBounds{Genome{10.0f, 0.0f}, Genome{5.0f, kNaN}};
        REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("genomeBounds.max.perceptionRadius"));
    }
}
