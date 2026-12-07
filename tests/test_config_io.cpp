#include "ecosim/ConfigIO.hpp"
#include "ecosim/SimulationConfig.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using Catch::Matchers::ContainsSubstring;
using ecosim::parseConfig;
using ecosim::SimulationConfig;
using ecosim::toJson;

namespace {

/// Bit-for-bit equality of two floats (== would say 0.0f == -0.0f).
bool sameBits(float a, float b) {
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

/// Every field compared bit for bit. Update it when SimulationConfig changes.
bool sameConfig(const SimulationConfig& a, const SimulationConfig& b) {
    return a.initialAgentCount == b.initialAgentCount &&
           a.initialFoodCount == b.initialFoodCount &&
           sameBits(a.initialEnergy, b.initialEnergy) &&
           sameBits(a.agentSpeed, b.agentSpeed) &&
           sameBits(a.moveCostPerUnit, b.moveCostPerUnit) &&
           sameBits(a.metabolismPerSecond, b.metabolismPerSecond) &&
           sameBits(a.foodEnergy, b.foodEnergy) &&
           sameBits(a.eatRadius, b.eatRadius) &&
           sameBits(a.foodSpawnPerSecond, b.foodSpawnPerSecond) &&
           a.maxFood == b.maxFood &&
           sameBits(a.perceptionRadius, b.perceptionRadius) &&
           sameBits(a.wanderTurnRate, b.wanderTurnRate) &&
           sameBits(a.perceptionCostPerUnit, b.perceptionCostPerUnit) &&
           sameBits(a.reproductionThreshold, b.reproductionThreshold) &&
           sameBits(a.offspringEnergyFraction, b.offspringEnergyFraction) &&
           sameBits(a.mutationStdDev, b.mutationStdDev) &&
           sameBits(a.genomeBounds.min.maxSpeed, b.genomeBounds.min.maxSpeed) &&
           sameBits(a.genomeBounds.min.perceptionRadius, b.genomeBounds.min.perceptionRadius) &&
           sameBits(a.genomeBounds.max.maxSpeed, b.genomeBounds.max.maxSpeed) &&
           sameBits(a.genomeBounds.max.perceptionRadius, b.genomeBounds.max.perceptionRadius) &&
           sameBits(a.gridCellSize, b.gridCellSize);
}

/// A configuration where every field differs from its default.
SimulationConfig unusualConfig() {
    SimulationConfig c;
    c.initialAgentCount = 1234;
    c.initialFoodCount = 0;
    c.initialEnergy = 77.7f;
    c.agentSpeed = 0.0f;
    c.moveCostPerUnit = 0.125f;
    c.metabolismPerSecond = 1e-7f;
    c.foodEnergy = 12345.678f;
    c.eatRadius = 0.3f;
    c.foodSpawnPerSecond = 0.0f;
    c.maxFood = 1'000'000;
    c.perceptionRadius = 33.3f;
    c.wanderTurnRate = 0.0f;
    c.perceptionCostPerUnit = 0.07f;
    c.reproductionThreshold = std::numeric_limits<float>::max();
    c.offspringEnergyFraction = 0.999f;
    c.mutationStdDev = 0.0f;
    c.genomeBounds.min = {1.1f, 2.2f};
    c.genomeBounds.max = {3.3f, 4.4f};
    c.gridCellSize = 7.5f;
    return c;
}

std::string uniqueTempPath(const std::string& name) {
    return (std::filesystem::temp_directory_path() / ("ecosim_test_" + name)).string();
}

} // namespace

// ---------------------------------------------------------------------------
// Writing and round trip
// ---------------------------------------------------------------------------

TEST_CASE("The default configuration survives a round trip", "[config][json]") {
    const SimulationConfig original;
    REQUIRE(sameConfig(parseConfig(toJson(original)), original));
}

TEST_CASE("A configuration where every field changed survives a round trip", "[config][json]") {
    const SimulationConfig original = unusualConfig();
    REQUIRE_NOTHROW(ecosim::validate(original));
    REQUIRE(sameConfig(parseConfig(toJson(original)), original));
}

TEST_CASE("Any float survives a round trip, bit for bit", "[config][json][property]") {
    // Random bit patterns: covers tiny, huge, subnormal and "ugly" floats.
    std::mt19937 rng(123);
    std::uniform_int_distribution<std::uint32_t> bits;
    std::size_t tested = 0;
    while (tested < 5000) {
        const float value = std::bit_cast<float>(bits(rng));
        if (!std::isfinite(value) || value <= 0.0f) continue; // initialEnergy must be > 0
        SimulationConfig config;
        config.initialEnergy = value;
        const SimulationConfig back = parseConfig(toJson(config));
        if (!sameBits(back.initialEnergy, value)) {
            CAPTURE(value, toJson(config));
            FAIL("the float changed in the round trip");
        }
        ++tested;
    }
}

TEST_CASE("The one float hurt by double rounding survives a round trip", "[config][json]") {
    // Its shortest text, read as a double then rounded to float, gives the
    // next float up. An exhaustive search over all finite floats finds only
    // this one: the random test above is very unlikely to hit it.
    const float value = 0x1.5c87fap-84f;
    SimulationConfig config;
    config.initialEnergy = value;
    config.reproductionThreshold = value; // also on a field that is not the first float
    const SimulationConfig back = parseConfig(toJson(config));
    REQUIRE(sameBits(back.initialEnergy, value));
    REQUIRE(sameBits(back.reproductionThreshold, value));
}

TEST_CASE("toJson() writes the shortest form of each float", "[config][json]") {
    const std::string json = toJson(SimulationConfig{});
    // Not 0.10000000149011612: the float 0.1f is written as a human would.
    REQUIRE_THAT(json, ContainsSubstring("\"mutationStdDev\": 0.1"));
    REQUIRE_THAT(json, ContainsSubstring("\"eatRadius\": 1.5"));
    REQUIRE_THAT(json, ContainsSubstring("\"perceptionCostPerUnit\": 0.05"));
    REQUIRE_THAT(json, !ContainsSubstring("0000000"));
}

TEST_CASE("toJson() writes every field, in declaration order", "[config][json]") {
    const std::string json = toJson(SimulationConfig{});
    // If you add a field to SimulationConfig, add it here and in ConfigIO.cpp.
    const std::vector<std::string> keys = {
        "\"initialAgentCount\"", "\"initialFoodCount\"", "\"initialEnergy\"", "\"agentSpeed\"",
        "\"moveCostPerUnit\"", "\"metabolismPerSecond\"", "\"foodEnergy\"", "\"eatRadius\"",
        "\"foodSpawnPerSecond\"", "\"maxFood\"", "\"perceptionRadius\"", "\"wanderTurnRate\"",
        "\"perceptionCostPerUnit\"", "\"reproductionThreshold\"", "\"offspringEnergyFraction\"",
        "\"mutationStdDev\"", "\"genomeBounds\"", "\"min\"", "\"maxSpeed\"",
        "\"perceptionRadius\"", "\"max\"", "\"maxSpeed\"", "\"perceptionRadius\"", "\"gridCellSize\""};

    std::size_t from = 0;
    for (const std::string& key : keys) {
        CAPTURE(key);
        const std::size_t at = json.find(key, from);
        REQUIRE(at != std::string::npos);
        from = at + key.size();
    }
}

TEST_CASE("toJson() is indented by 4 spaces and ends with a newline", "[config][json]") {
    const std::string json = toJson(SimulationConfig{});
    REQUIRE(json.rfind("{\n    \"initialAgentCount\": 50,\n", 0) == 0);
    REQUIRE(json.back() == '\n');
    REQUIRE_THAT(json, ContainsSubstring("\n        \"min\": {\n            \"maxSpeed\": 0.5,"));
}

// ---------------------------------------------------------------------------
// Reading: missing keys, comments, integers
// ---------------------------------------------------------------------------

TEST_CASE("An empty object gives the default configuration", "[config][json]") {
    REQUIRE(sameConfig(parseConfig("{}"), SimulationConfig{}));
    REQUIRE(sameConfig(parseConfig("  \n { } \n"), SimulationConfig{}));
}

TEST_CASE("Missing keys keep their default value", "[config][json]") {
    const SimulationConfig config = parseConfig(R"({
        "initialAgentCount": 7,
        "eatRadius": 2.25,
        "genomeBounds": { "max": { "maxSpeed": 30 } }
    })");

    SimulationConfig expected;
    expected.initialAgentCount = 7;
    expected.eatRadius = 2.25f;
    expected.genomeBounds.max.maxSpeed = 30.0f;
    REQUIRE(sameConfig(config, expected));
}

TEST_CASE("Comments are allowed", "[config][json]") {
    const SimulationConfig config = parseConfig(R"({
        // Bigger agents see further.
        "perceptionRadius": 20, /* a block
                                   comment */
        "maxFood": 10
    })");
    REQUIRE(config.perceptionRadius == 20.0f);
    REQUIRE(config.maxFood == 10);
}

TEST_CASE("Float fields accept integers, counts accept large integers", "[config][json]") {
    const SimulationConfig config = parseConfig(R"({ "foodEnergy": 40, "maxFood": 4000000000 })");
    REQUIRE(config.foodEnergy == 40.0f);
    REQUIRE(config.maxFood == 4'000'000'000u);
}

// ---------------------------------------------------------------------------
// Reading: errors
// ---------------------------------------------------------------------------

TEST_CASE("Malformed JSON is rejected", "[config][json][error]") {
    for (const char* bad : {"", "{", "{\"eatRadius\": }", "{\"eatRadius\": 1,}", "{'eatRadius': 1}",
                            "{\"eatRadius\": NaN}", "{\"eatRadius\": 1} extra"}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(parseConfig(bad), std::invalid_argument);
    }
}

TEST_CASE("The top level must be an object", "[config][json][error]") {
    for (const char* bad : {"[]", "3", "\"text\"", "null", "true"}) {
        CAPTURE(bad);
        REQUIRE_THROWS_AS(parseConfig(bad), std::invalid_argument);
    }
}

TEST_CASE("Unknown keys are rejected, with their full path", "[config][json][error]") {
    REQUIRE_THROWS_WITH(parseConfig(R"({ "eatRadus": 2 })"), ContainsSubstring("eatRadus"));
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": { "mid": {} } })"),
                        ContainsSubstring("genomeBounds.mid"));
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": { "min": { "speed": 1 } } })"),
                        ContainsSubstring("genomeBounds.min.speed"));
}

TEST_CASE("Values of the wrong type are rejected, naming the key", "[config][json][error]") {
    for (const char* value : {"\"big\"", "true", "null", "[1]", "{}"}) {
        CAPTURE(value);
        REQUIRE_THROWS_WITH(parseConfig(std::string("{\"eatRadius\": ") + value + "}"),
                            ContainsSubstring("eatRadius"));
        REQUIRE_THROWS_WITH(parseConfig(std::string("{\"maxFood\": ") + value + "}"),
                            ContainsSubstring("maxFood"));
    }
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": 3 })"), ContainsSubstring("genomeBounds"));
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": { "max": [] } })"),
                        ContainsSubstring("genomeBounds.max"));
}

TEST_CASE("Counts must be integers >= 0", "[config][json][error]") {
    for (const char* value : {"-1", "2.5", "2.0", "1e3", "-0.0"}) {
        CAPTURE(value);
        REQUIRE_THROWS_WITH(parseConfig(std::string("{\"initialAgentCount\": ") + value + "}"),
                            ContainsSubstring("initialAgentCount"));
    }
    // Larger than any 64-bit integer.
    REQUIRE_THROWS_WITH(parseConfig(R"({ "initialFoodCount": 99999999999999999999 })"),
                        ContainsSubstring("initialFoodCount"));
}

TEST_CASE("A count of -0 is the integer 0", "[config][json]") {
    REQUIRE(parseConfig(R"({ "maxFood": -0 })").maxFood == 0);
}

TEST_CASE("Duplicate keys are rejected, with their full path", "[config][json][error]") {
    // The JSON library would keep the last value without a word.
    REQUIRE_THROWS_WITH(parseConfig(R"({ "eatRadius": 1, "eatRadius": 2 })"),
                        ContainsSubstring("eatRadius"));
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": { "min": { "maxSpeed": 1, "maxSpeed": 2 } } })"),
                        ContainsSubstring("genomeBounds.min.maxSpeed"));
    // A second genomeBounds would silently discard the whole first one.
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": { "min": { "maxSpeed": 1 } }, "genomeBounds": {} })"),
                        ContainsSubstring("genomeBounds"));
    REQUIRE_THROWS_AS(parseConfig(R"({ "eatRadius": 1, "eatRadius": 1 })"), std::invalid_argument);
    // The same name in two different objects is not a duplicate.
    REQUIRE_NOTHROW(parseConfig(R"({ "perceptionRadius": 5,
        "genomeBounds": { "min": { "perceptionRadius": 1 }, "max": { "perceptionRadius": 9 } } })"));
}

TEST_CASE("Floats out of the range of float are rejected, not undefined behaviour", "[config][json][error]") {
    for (const char* value : {"1e39", "-1e39", "1e308"}) {
        CAPTURE(value);
        REQUIRE_THROWS_WITH(parseConfig(std::string("{\"foodEnergy\": ") + value + "}"),
                            ContainsSubstring("foodEnergy"));
    }
    // The largest float itself is fine (reproductionThreshold may be that large).
    REQUIRE(parseConfig(R"({ "reproductionThreshold": 3.4028234663852886e+38 })").reproductionThreshold ==
            std::numeric_limits<float>::max());
    // Its shortest text, as written by toJson(), is slightly above it as a
    // double, but still means that float: it must not be rejected.
    REQUIRE(parseConfig(R"({ "reproductionThreshold": 3.4028235e+38 })").reproductionThreshold ==
            std::numeric_limits<float>::max());
    // FLT_MAX + 2^103 is where rounding to float gives infinity: rejected.
    REQUIRE_THROWS_WITH(parseConfig(R"({ "reproductionThreshold": 3.4028236692093846e+38 })"),
                        ContainsSubstring("reproductionThreshold"));
}

TEST_CASE("The result is validated", "[config][json][error]") {
    REQUIRE_THROWS_WITH(parseConfig(R"({ "eatRadius": -1 })"), ContainsSubstring("eatRadius"));
    REQUIRE_THROWS_WITH(parseConfig(R"({ "offspringEnergyFraction": 1 })"),
                        ContainsSubstring("offspringEnergyFraction"));
    REQUIRE_THROWS_WITH(parseConfig(R"({ "genomeBounds": { "min": { "maxSpeed": 60 } } })"),
                        ContainsSubstring("genomeBounds"));
}

// ---------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------

TEST_CASE("saveConfig() then loadConfig() gives back the same configuration", "[config][json][file]") {
    const std::string path = uniqueTempPath("roundtrip.json");
    const SimulationConfig original = unusualConfig();

    ecosim::saveConfig(original, path);
    REQUIRE(sameConfig(ecosim::loadConfig(path), original));

    // The file holds exactly toJson().
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    REQUIRE(text.str() == toJson(original));

    // Saving again replaces the file.
    ecosim::saveConfig(SimulationConfig{}, path);
    REQUIRE(sameConfig(ecosim::loadConfig(path), SimulationConfig{}));

    in.close();
    std::filesystem::remove(path);
}

TEST_CASE("loadConfig() on a missing file names the file", "[config][json][file][error]") {
    const std::string path = uniqueTempPath("does_not_exist.json");
    std::filesystem::remove(path);
    REQUIRE_THROWS_AS(ecosim::loadConfig(path), std::runtime_error);
    REQUIRE_THROWS_WITH(ecosim::loadConfig(path), ContainsSubstring("does_not_exist.json"));
}

TEST_CASE("loadConfig() on invalid content names the file and the key", "[config][json][file][error]") {
    const std::string path = uniqueTempPath("invalid.json");
    {
        std::ofstream out(path);
        out << "{ \"eatRadius\": \"far\" }";
    }
    REQUIRE_THROWS_AS(ecosim::loadConfig(path), std::invalid_argument);
    REQUIRE_THROWS_WITH(ecosim::loadConfig(path), ContainsSubstring("invalid.json") &&
                                                  ContainsSubstring("eatRadius"));
    std::filesystem::remove(path);
}

TEST_CASE("saveConfig() into a missing directory fails", "[config][json][file][error]") {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ecosim_no_such_dir" / "config.json";
    std::filesystem::remove_all(path.parent_path());
    REQUIRE_THROWS_AS(ecosim::saveConfig(SimulationConfig{}, path), std::runtime_error);
}

TEST_CASE("loadConfig() on an empty file reports invalid content", "[config][json][file][error]") {
    const std::string path = uniqueTempPath("empty.json");
    { std::ofstream out(path); }
    REQUIRE_THROWS_AS(ecosim::loadConfig(path), std::invalid_argument);
    REQUIRE_THROWS_WITH(ecosim::loadConfig(path), ContainsSubstring("empty.json"));
    std::filesystem::remove(path);
}

TEST_CASE("loadConfig() on a directory is a read error, not malformed JSON", "[config][json][file][error]") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ecosim_test_dir.json";
    std::filesystem::create_directories(dir);
    REQUIRE_THROWS_AS(ecosim::loadConfig(dir), std::runtime_error);
    REQUIRE_THROWS_WITH(ecosim::loadConfig(dir), ContainsSubstring("ecosim_test_dir.json"));
    std::filesystem::remove(dir);
}

TEST_CASE("saveConfig() reports a failed write, not only a failed open", "[config][json][file][error]") {
    // /dev/full opens fine but every write fails with "no space left".
    if (!std::filesystem::exists("/dev/full")) {
        SKIP("no /dev/full on this platform");
    }
    REQUIRE_THROWS_AS(ecosim::saveConfig(SimulationConfig{}, "/dev/full"), std::runtime_error);
    REQUIRE_THROWS_WITH(ecosim::saveConfig(SimulationConfig{}, "/dev/full"), ContainsSubstring("/dev/full"));
}
