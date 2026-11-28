#include "ecosim/SimulationConfig.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstddef>
#include <iterator>
#include <limits>
#include <stdexcept>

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
    // Each of these must be finite and >= 0.
    float SimulationConfig::*const fields[] = {
        &SimulationConfig::agentSpeed,
        &SimulationConfig::moveCostPerUnit,
        &SimulationConfig::metabolismPerSecond,
        &SimulationConfig::foodSpawnPerSecond,
    };

    for (std::size_t i = 0; i < std::size(fields); ++i) {
        CAPTURE(i);
        SimulationConfig config;

        config.*fields[i] = 0.0f;
        REQUIRE_NOTHROW(validate(config));

        config.*fields[i] = -1.0f;
        REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
    }
}

TEST_CASE("Parameters that must be positive reject zero and negative values", "[config]") {
    // Each of these must be finite and > 0.
    float SimulationConfig::*const fields[] = {
        &SimulationConfig::initialEnergy,
        &SimulationConfig::foodEnergy,
        &SimulationConfig::eatRadius,
    };

    for (std::size_t i = 0; i < std::size(fields); ++i) {
        CAPTURE(i);
        SimulationConfig config;

        config.*fields[i] = 0.0f;
        REQUIRE_THROWS_AS(validate(config), std::invalid_argument);

        config.*fields[i] = -1.0f;
        REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
    }
}

TEST_CASE("Every float parameter rejects NaN and infinity", "[config]") {
    float SimulationConfig::*const fields[] = {
        &SimulationConfig::initialEnergy,
        &SimulationConfig::agentSpeed,
        &SimulationConfig::moveCostPerUnit,
        &SimulationConfig::metabolismPerSecond,
        &SimulationConfig::foodEnergy,
        &SimulationConfig::eatRadius,
        &SimulationConfig::foodSpawnPerSecond,
    };

    for (std::size_t i = 0; i < std::size(fields); ++i) {
        for (const float bad : {kNaN, kInf, -kInf}) {
            CAPTURE(i, bad);
            SimulationConfig config;
            config.*fields[i] = bad;
            REQUIRE_THROWS_AS(validate(config), std::invalid_argument);
        }
    }
}

// ---------------------------------------------------------------------------
// Edge cases
// ---------------------------------------------------------------------------

namespace {
struct NamedField {
    float SimulationConfig::*field;
    const char* name;
};

constexpr NamedField kPositiveFields[] = {
    {&SimulationConfig::initialEnergy, "initialEnergy"},
    {&SimulationConfig::foodEnergy, "foodEnergy"},
    {&SimulationConfig::eatRadius, "eatRadius"},
};

constexpr NamedField kNonNegativeFields[] = {
    {&SimulationConfig::agentSpeed, "agentSpeed"},
    {&SimulationConfig::moveCostPerUnit, "moveCostPerUnit"},
    {&SimulationConfig::metabolismPerSecond, "metabolismPerSecond"},
    {&SimulationConfig::foodSpawnPerSecond, "foodSpawnPerSecond"},
};
} // namespace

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
    SimulationConfig config;
    config.agentSpeed = -1.0f;   // declared before eatRadius
    config.eatRadius = kNaN;

    REQUIRE_THROWS_WITH(validate(config), ContainsSubstring("agentSpeed"));
}
