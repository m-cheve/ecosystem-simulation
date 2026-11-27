#include "ecosim/FixedTimestep.hpp"
#include "ecosim/World.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

int main() {
    // The simulation always advances 60 times per second of simulated time,
    // whatever the duration of a frame.
    constexpr int kStepsPerSecond = 60;
    constexpr double kStepSeconds = 1.0 / kStepsPerSecond;

    // Stop the program after this many steps (3 s of simulated time).
    // Counting ticks (an exact integer) avoids the rounding errors of
    // comparing a sum of 1/60 in double.
    constexpr std::uint64_t kRunTicks = 3 * kStepsPerSecond;

    // Fake "rendering" time per frame, to see the timestep at work.
    // Try 5 ms, 16 ms and 100 ms and watch the tick count.
    constexpr auto kFakeFrameTime = std::chrono::milliseconds(100);

    ecosim::World world(100.0f, 100.0f);
    ecosim::FixedTimestep timestep(kStepSeconds);

    // steady_clock is the right clock to measure durations: unlike
    // system_clock, it never jumps when the system time is changed.
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous = Clock::now();

    // Main loop: measure the frame, run the due steps, then "render".
    while (world.tickCount() < kRunTicks) {
        const auto current = Clock::now();
        const std::chrono::duration<double> frameTime = current - previous;
        previous = current;

        const int steps = timestep.advance(frameTime.count());

        for (int i = 0; i < steps; ++i) {
            world.step(timestep.stepSeconds());

            // Once per second of simulated time, exactly on the right tick.
            if (world.tickCount() % kStepsPerSecond == 0) {
                std::cout << "Tick count: " << world.tickCount()
                          << "; Elapsed time: " << world.elapsedTime() << '\n';
            }
        }

        std::this_thread::sleep_for(kFakeFrameTime);
    }

    std::cout << "Finished after " << world.tickCount() << " ticks ("
              << world.elapsedTime() << " s simulated)\n";
    return 0;
}
