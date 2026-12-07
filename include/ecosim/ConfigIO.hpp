#pragma once

#include "ecosim/SimulationConfig.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace ecosim {

/*
 * Reading and writing a SimulationConfig as JSON.
 *
 * The format is one JSON object whose keys are the names of the fields of
 * SimulationConfig, with genomeBounds as a nested object:
 *
 *   {
 *       "initialAgentCount": 50,
 *       "eatRadius": 1.5,
 *       ...
 *       "genomeBounds": {
 *           "min": { "maxSpeed": 0.5, "perceptionRadius": 0.0 },
 *           "max": { "maxSpeed": 50.0, "perceptionRadius": 50.0 }
 *       },
 *       "gridCellSize": 10.0
 *   }
 *
 * This header does not include the JSON library: callers only see strings
 * and paths, so the library stays an implementation detail of ConfigIO.cpp
 * (and could be replaced without touching anything else).
 */

/**
 * @brief Builds a configuration from JSON text.
 *
 * Rules, in this order:
 *  - The text must be valid JSON. Comments (// to the end of the line, or
 *    slash-star blocks) are allowed, so a configuration file can explain
 *    its values.
 *  - The top level must be an object.
 *  - Every key is optional: a missing key keeps the default value of
 *    SimulationConfig{}. "{}" gives the default configuration. Same inside
 *    genomeBounds, "min" and "max".
 *  - Every unknown key is an error, at any depth: a typo such as "eatRadus"
 *    must not be silently ignored (the default would be used instead, and
 *    nobody would notice).
 *  - A key may appear only once in each object: { "eatRadius": 1,
 *    "eatRadius": 2 } is an error, not a silent "last one wins".
 *  - The counts (initialAgentCount, initialFoodCount, maxFood) must be JSON
 *    integers >= 0 that fit in a std::size_t: -1, 2.5 or 2.0 are rejected
 *    (-0 is the integer 0, so it is accepted).
 *  - The float fields accept any JSON number (2 and 2.0 both work) that
 *    rounds to a finite float. 1e39 is rejected: converting a double out of
 *    the range of float is undefined behaviour. Beware: "3.4028235e+38"
 *    (the shortest text of the largest float) is slightly above that float
 *    as a double, yet must be accepted; only values at or above
 *    FLT_MAX + 2^103 round to infinity.
 *  - genomeBounds, min and max must be objects.
 *  - Finally, the result must pass validate().
 *
 * @param jsonText The JSON text.
 * @return The configuration. It always passes validate().
 * @throws std::invalid_argument on any of the errors above. The message
 *         names the faulty key with its full path, such as
 *         "genomeBounds.min.maxSpeed", or says that the JSON is malformed.
 */
[[nodiscard]] SimulationConfig parseConfig(std::string_view jsonText);

/**
 * @brief Writes a configuration as JSON text.
 *
 * Every field is written, in the declaration order of SimulationConfig
 * (not in alphabetical order), indented by 4 spaces, followed by a newline.
 * Each float is written with the shortest decimal form that reads back to
 * exactly the same float: 0.1f is written 0.1, not 0.10000000149011612.
 *
 * Round trip: parseConfig(toJson(c)) gives back exactly c, bit for bit,
 * for any c that passes validate().
 */
[[nodiscard]] std::string toJson(const SimulationConfig& config);

/**
 * @brief Reads a configuration from a JSON file.
 *
 * @throws std::runtime_error if the file cannot be opened or read; the
 *         message contains the path.
 * @throws std::invalid_argument if the content is invalid (see
 *         parseConfig()); the message contains the path, then the reason.
 */
[[nodiscard]] SimulationConfig loadConfig(const std::filesystem::path& path);

/**
 * @brief Writes toJson(config) to a file, replacing it if it exists.
 *
 * @throws std::runtime_error if the file cannot be opened or written; the
 *         message contains the path.
 */
void saveConfig(const SimulationConfig& config, const std::filesystem::path& path);

} // namespace ecosim
