#include "ecosim/ConfigIO.hpp"
#include "ecosim/Stats.hpp"
#include "ecosim/World.hpp"

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>

namespace {

// The simulation always advances 60 times per second of simulated time.
constexpr int kStepsPerSecond = 60;
constexpr double kStepSeconds = 1.0 / kStepsPerSecond;

constexpr float kWorldSize = 200.0f;

/// Command-line options, with their default values.
struct Options {
    std::string outputPath = "stats.csv";
    std::uint64_t durationSeconds = 600; // 10 minutes of simulated time
    std::uint64_t seed = 0;
    std::string configPath;              // empty: the default configuration
};

/// Parses @p text as a whole unsigned integer. Returns false on any garbage
/// ("12abc", "-3", "", out of range).
bool parseUnsigned(std::string_view text, std::uint64_t& value) {
    const char* const end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, value);
    return error == std::errc{} && ptr == end;
}

void printUsage(const char* program) {
    std::cerr << "Usage: " << program << " [output.csv] [duration_seconds] [seed] [config.json]\n"
              << "Defaults: stats.csv, 600 s of simulated time, seed 0, default configuration.\n";
}

} // namespace

int main(int argc, char* argv[]) {
    Options options;
    if (argc > 5) {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    if (argc > 1) options.outputPath = argv[1];
    // The duration is converted to ticks (x 60): reject what would overflow.
    if (argc > 2 && !(parseUnsigned(argv[2], options.durationSeconds) &&
                      options.durationSeconds <= UINT64_MAX / kStepsPerSecond)) {
        std::cerr << "Invalid duration: " << argv[2] << '\n';
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    if (argc > 4) options.configPath = argv[4];
    if (argc > 3 && !parseUnsigned(argv[3], options.seed)) {
        std::cerr << "Invalid seed: " << argv[3] << '\n';
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }

    // Load the configuration before creating the CSV file: an invalid
    // configuration must not leave an empty file behind.
    ecosim::SimulationConfig config;
    if (!options.configPath.empty()) {
        try {
            config = ecosim::loadConfig(options.configPath);
        } catch (const std::exception& error) {
            std::cerr << "Error: " << error.what() << '\n';
            return EXIT_FAILURE;
        }
    }

    std::ofstream csv(options.outputPath);
    if (!csv) {
        std::cerr << "Cannot open " << options.outputPath << " for writing\n";
        return EXIT_FAILURE;
    }

    try {
        ecosim::World world(kWorldSize, kWorldSize, config, options.seed);
        world.populate();

        // Headless run: no rendering, so there is no frame time to keep up
        // with and no need for FixedTimestep here. The simulation runs as
        // fast as the CPU allows, always with the same fixed dt.
        // FixedTimestep comes back with the real-time display (ImGui).
        ecosim::writeCsvHeader(csv);
        ecosim::writeCsvRow(csv, world.elapsedTime(), world.stats()); // the state at t = 0

        const std::uint64_t totalTicks = options.durationSeconds * kStepsPerSecond;
        while (world.tickCount() < totalTicks) {
            world.step(kStepSeconds);

            // Once per second of simulated time. Counting ticks (an exact
            // integer) avoids the rounding errors of a sum of 1/60 in double.
            if (world.tickCount() % kStepsPerSecond == 0) {
                const ecosim::PopulationStats stats = world.stats();
                ecosim::writeCsvRow(csv, world.elapsedTime(), stats);

                if (stats.agentCount == 0) {
                    std::cout << "Extinction after " << world.elapsedTime() << " s\n";
                    break;
                }
            }
        }

        // ofstream reports write errors (disk full...) only through its state.
        csv.flush();
        if (!csv) {
            std::cerr << "Error while writing " << options.outputPath << '\n';
            return EXIT_FAILURE;
        }

        const ecosim::PopulationStats last = world.stats();
        std::cout << "Simulated " << world.elapsedTime() << " s (" << world.tickCount()
                  << " ticks), seed " << options.seed << ", configuration "
                  << (options.configPath.empty() ? "(default)" : options.configPath) << '\n'
                  << "Final population: " << last.agentCount << " agents, "
                  << last.foodCount << " food\n"
                  << "Mean speed: " << last.meanSpeed
                  << ", mean perception: " << last.meanPerception << '\n'
                  << "Statistics written to " << options.outputPath << '\n';
    } catch (const std::exception& error) {
        // An invalid world size, for instance.
        std::cerr << "Error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
