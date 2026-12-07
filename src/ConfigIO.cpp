#include "ecosim/ConfigIO.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ecosim {

namespace {

// The JSON library, with the two kinds of object it offers:
//  - nlohmann::json keeps the keys in alphabetical order (a std::map inside);
//  - nlohmann::ordered_json keeps them in insertion order: use it in toJson().
using Json = nlohmann::json;
using OrderedJson = nlohmann::ordered_json;

const std::vector<std::string> configKeys = {
    "initialAgentCount",
    "initialFoodCount",
    "initialEnergy",
    "agentSpeed",
    "moveCostPerUnit",
    "metabolismPerSecond",
    "foodEnergy",
    "eatRadius",
    "foodSpawnPerSecond",
    "maxFood",
    "perceptionRadius",
    "wanderTurnRate",
    "perceptionCostPerUnit",
    "reproductionThreshold",
    "offspringEnergyFraction",
    "mutationStdDev",
    "genomeBounds",
    "gridCellSize"
};

const std::vector<std::string> genomeBoundsKeys = {
    "min",
    "max"
};

const std::vector<std::string> genomeKeys = {
    "maxSpeed",
    "perceptionRadius"
};

/// @return the joined path of @p prefix and @p key .
std::string join(const std::string& prefix, const std::string& key) {
    if (prefix.empty()) return key;
    return prefix + "." + key;
}

/// Verify if every key in @p object is in @p keysList and returns an error if an unkown key is encountered.
void rejectUnknownKeys(const Json& object, const std::vector<std::string>& keysList, const std::string& prefix) {
    for (const auto& item: object.items()) {
        if (std::find(keysList.begin(), keysList.end(), item.key()) == keysList.end()) {
            throw std::invalid_argument("Unknown key: " + join(prefix, item.key()));
        }
    }
}

/// Parses @p jsonText, rejecting a key that appears twice in the same object.
/// The library would silently keep the last value: { "eatRadius": 1, "eatRadius": 2 }
/// gives 2, and a second "genomeBounds" would discard all of the first one.
Json parseRejectingDuplicates(std::string_view jsonText) {
    struct Level {
        std::string path;
        std::set<std::string> keys;
    };
    std::vector<Level> levels;
    std::string lastKey;

    const Json::parser_callback_t callback =
        [&levels, &lastKey](int /*depth*/, Json::parse_event_t event, Json& parsed) {
            switch (event) {
            case Json::parse_event_t::object_start:
                levels.push_back({levels.empty() ? std::string{} : join(levels.back().path, lastKey), {}});
                break;
            case Json::parse_event_t::object_end:
                if (!levels.empty()) levels.pop_back();
                break;
            case Json::parse_event_t::key:
                lastKey = parsed.get<std::string>();
                if (!levels.empty() && !levels.back().keys.insert(lastKey).second) {
                    throw std::invalid_argument("Duplicate key: " + join(levels.back().path, lastKey));
                }
                break;
            default:
                break;
            }
            return true;
        };

    try {
        return Json::parse(jsonText, callback, true, true);
    } catch (const Json::parse_error& e) {
        throw std::invalid_argument(std::string("malformed JSON: ") + e.what());
    }
}

/// Read the @p key in the @p object as a `std::size_t` and save the result in @p out .
void readCount(const Json& object, const std::string& key, const std::string& prefix, std::size_t& out) {
    const auto it = object.find(key);
    if (it == object.end()) return;

    // -0 is a JSON integer equal to 0, but the library stores it as signed.
    const bool minusZero = it->is_number_integer() && it->get<std::int64_t>() == 0;
    if (!it->is_number_unsigned() && !minusZero) {
        throw std::invalid_argument(join(prefix, key) + ": must be an unsigned integer" );
    }

    // The library stores unsigned integers as std::uint64_t: on a platform
    // where std::size_t is narrower, get<std::size_t>() would silently truncate.
    const std::uint64_t value = it->get<std::uint64_t>();
    if (value > std::numeric_limits<std::size_t>::max()) {
        throw std::invalid_argument(join(prefix, key) + ": is too large");
    }
    out = static_cast<std::size_t>(value);
}

/// Read the @p key in the @p object as a float and save the result in @p out .
void readFloat(const Json& object, const std::string& key, const std::string& prefix, float& out) {
    const auto it = object.find(key);
    if (it == object.end()) return;

    if (!(it->is_number())) {
        throw std::invalid_argument(join(prefix, key) + ": must be a number" );
    }

    // Get as a double to handle edge case values (> FLT_MAX)
    const double value = it->get<double>();

    constexpr double kMax = std::numeric_limits<float>::max(); // FLT_MAX
    constexpr double kOverflow = kMax + 0x1p103;               // FLT_MAX + 2^103

    if (std::abs(value) >= kOverflow) {
        throw std::invalid_argument(join(prefix, key) + ": is out of the range of a float");
    }

    if (std::abs(value) > kMax) {
        out = (value < 0.0) ? -kMax:  kMax;
        return;
    }

    out = static_cast<float>(value);
}

/// Read the @p key in the @p object as a genome and save the result in @p out .
void readGenome(const Json& object, const std::string& key, const std::string& prefix, Genome& out) {
    const std::string path = join(prefix, key);

    const auto root = object.find(key);
    if (root == object.end()) return;

    if (!(root->is_object())) {
        throw std::invalid_argument(path + ": must be a JSON Genome object");
    }

    rejectUnknownKeys(*root, genomeKeys, path);

    readFloat(*root, "maxSpeed", path, out.maxSpeed);
    readFloat(*root, "perceptionRadius", path, out.perceptionRadius);
}

/// Read the @p key in the @p object as a genomeBound and save the result in @p out .
void readGenomeBounds(const Json& object, const std::string& key, const std::string& prefix, GenomeBounds& out) {
    const std::string path = join(prefix, key);

    const auto root = object.find(key);
    if (root == object.end()) return;

    if (!(root->is_object())) {
        throw std::invalid_argument(path + ": must be a JSON GenomeBounds object");
    }

    rejectUnknownKeys(*root, genomeBoundsKeys, path);

    readGenome(*root, "min", path, out.min);
    readGenome(*root, "max", path, out.max);
}


/// The shortest decimal form of @p f that reads back as the same float, as a double.
///
/// The reader converts the text to a double, then the double to a float.
/// That double rounding can land on the neighbouring float: among all the
/// finite floats, it happens for exactly one, 0x1.5c87fap-84 (and its
/// negative). For it, the exact value of the float is written instead,
/// which is longer but always reads back correctly.
double shortestDecimal(float f) {
    const double exact = static_cast<double>(f);
    char buffer[32];
    const auto [end, error] = std::to_chars(buffer, buffer + sizeof buffer, f);
    if (error != std::errc{}) return exact;

    double shortest = exact;
    const auto [ptr, parseError] = std::from_chars(buffer, end, shortest);
    if (parseError != std::errc{} || static_cast<float>(shortest) != f) return exact;
    return shortest;
}

} // namespace

SimulationConfig parseConfig(std::string_view jsonText) {
    const Json root = parseRejectingDuplicates(jsonText);

    if (!(root.is_object())) {
        throw std::invalid_argument("JSON parsing error: root is not an object");
    }
    rejectUnknownKeys(root, configKeys, "");

    SimulationConfig result;

    readCount(root, "initialAgentCount",        "", result.initialAgentCount);
    readCount(root, "initialFoodCount",         "", result.initialFoodCount);
    readFloat(root, "initialEnergy",            "", result.initialEnergy);
    readFloat(root, "agentSpeed",               "", result.agentSpeed);
    readFloat(root, "moveCostPerUnit",          "", result.moveCostPerUnit);
    readFloat(root, "metabolismPerSecond",      "", result.metabolismPerSecond);
    readFloat(root, "foodEnergy",               "", result.foodEnergy);
    readFloat(root, "eatRadius",                "", result.eatRadius);
    readFloat(root, "foodSpawnPerSecond",       "", result.foodSpawnPerSecond);
    readCount(root, "maxFood",                  "", result.maxFood);
    readFloat(root, "perceptionRadius",         "", result.perceptionRadius);
    readFloat(root, "wanderTurnRate",           "", result.wanderTurnRate);
    readFloat(root, "perceptionCostPerUnit",    "", result.perceptionCostPerUnit);
    readFloat(root, "reproductionThreshold",    "", result.reproductionThreshold);
    readFloat(root, "offspringEnergyFraction",  "", result.offspringEnergyFraction);
    readFloat(root, "mutationStdDev",           "", result.mutationStdDev);
    readGenomeBounds(root, "genomeBounds",      "", result.genomeBounds);
    readFloat(root, "gridCellSize",             "", result.gridCellSize);

    validate(result);
    return result;
}

std::string toJson(const SimulationConfig& config) {
    OrderedJson minGB;
    minGB["maxSpeed"] = shortestDecimal(config.genomeBounds.min.maxSpeed);
    minGB["perceptionRadius"] = shortestDecimal(config.genomeBounds.min.perceptionRadius);

    OrderedJson maxGB;
    maxGB["maxSpeed"] = shortestDecimal(config.genomeBounds.max.maxSpeed);
    maxGB["perceptionRadius"] = shortestDecimal(config.genomeBounds.max.perceptionRadius);

    OrderedJson genomeBounds;
    genomeBounds["min"] = minGB;
    genomeBounds["max"] = maxGB;

    OrderedJson resultJson;
    resultJson["initialAgentCount"]         = config.initialAgentCount;
    resultJson["initialFoodCount"]          = config.initialFoodCount;
    resultJson["initialEnergy"]             = shortestDecimal(config.initialEnergy);
    resultJson["agentSpeed"]                = shortestDecimal(config.agentSpeed);
    resultJson["moveCostPerUnit"]           = shortestDecimal(config.moveCostPerUnit);
    resultJson["metabolismPerSecond"]       = shortestDecimal(config.metabolismPerSecond);
    resultJson["foodEnergy"]                = shortestDecimal(config.foodEnergy);
    resultJson["eatRadius"]                 = shortestDecimal(config.eatRadius);
    resultJson["foodSpawnPerSecond"]        = shortestDecimal(config.foodSpawnPerSecond);
    resultJson["maxFood"]                   = config.maxFood;
    resultJson["perceptionRadius"]          = shortestDecimal(config.perceptionRadius);
    resultJson["wanderTurnRate"]            = shortestDecimal(config.wanderTurnRate);
    resultJson["perceptionCostPerUnit"]     = shortestDecimal(config.perceptionCostPerUnit);
    resultJson["reproductionThreshold"]     = shortestDecimal(config.reproductionThreshold);
    resultJson["offspringEnergyFraction"]   = shortestDecimal(config.offspringEnergyFraction);
    resultJson["mutationStdDev"]            = shortestDecimal(config.mutationStdDev);
    resultJson["genomeBounds"]              = genomeBounds;
    resultJson["gridCellSize"]              = shortestDecimal(config.gridCellSize);

    return resultJson.dump(4) + "\n";
}

SimulationConfig loadConfig(const std::filesystem::path& path) {
    // On Linux, opening a directory succeeds and only the read fails: without
    // this check, the error would be "malformed JSON" (invalid_argument).
    std::error_code ignored;
    if (std::filesystem::is_directory(path, ignored)) {
        throw std::runtime_error(path.string() + ": is a directory, not a file");
    }

    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error(path.string() + ": failed to open the file");
    }
    std::ostringstream content;
    content << file.rdbuf();
    // An empty file sets failbit on content (nothing was copied): that one is
    // reported by parseConfig() as malformed JSON. badbit is a real read error.
    if (file.bad() || content.bad()) {
        throw std::runtime_error(path.string() + ": failed to read the file");
    }

    try {
        return parseConfig(content.str());
    } catch (const std::invalid_argument& e) {
        throw std::invalid_argument(path.string() + ": " + e.what());
    }
}

void saveConfig(const SimulationConfig& config, const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        throw std::runtime_error(path.string() + ": failed to open the file");
    }
    // The write is buffered: a full disk is only noticed at flush() or
    // close(), so the stream must be checked after both.
    file << toJson(config);
    file.flush();
    file.close();
    if (file.fail()) {
        throw std::runtime_error(path.string() + ": failed to write the file");
    }
}

} // namespace ecosim
