#pragma once

#include "ecosim/FixedTimestep.hpp"
#include "ecosim/SimulationConfig.hpp"
#include "ecosim/StatsHistory.hpp"
#include "ecosim/Vec2.hpp"
#include "ecosim/World.hpp"

#include <cstddef>
#include <cstdint>

namespace ecosim {

/**
 * @brief Runs a World in real time for an interactive viewer: pause, speed,
 *        single step, restart, and the history of statistics for the plots.
 *
 * This is the only link between the simulation and the display. It knows
 * nothing about ImGui or OpenGL: the viewer calls update() once per frame
 * with the real duration of the frame, then reads world() and history() to
 * draw them. So everything here is testable without a window.
 *
 * The world always advances by kStepSeconds per step, whatever the frame
 * rate or the speed: the speed only changes how many steps run per frame.
 * Same configuration, same seed and same number of steps give exactly the
 * same world as a plain World stepped by hand.
 *
 * Sampling rule, used by update() and stepOnce(): after each step,
 *  - if tickCount() is a multiple of kStepsPerSecond, a sample
 *    {elapsedTime(), stats()} is pushed to history() (one per simulated second);
 *  - if that step killed the last agent (there were agents before the step,
 *    none after it), a sample is pushed (unless one was just pushed for this
 *    step), the controller pauses itself, and update() runs no further step
 *    in this frame. Extinction is then visible on screen and in the plots.
 */
class SimulationController {
public:
    static constexpr int kStepsPerSecond = 60;                    ///< Steps per second of simulated time.
    static constexpr double kStepSeconds = 1.0 / kStepsPerSecond; ///< Duration of one step.
    /// Upper bound of steps per frame: at 16x and 60 frames per second, 16 steps
    /// are due per frame, so 64 leaves room for slow frames before the
    /// simulation falls behind real time.
    static constexpr int kMaxStepsPerFrame = 64;
    static constexpr double kMinSpeed = 0.125;  ///< Slowest speed: 1/8 of real time.
    static constexpr double kMaxSpeed = 16.0;   ///< Fastest speed: 16 times real time.
    /// Ten minutes of simulated time at one sample per second.
    static constexpr std::size_t kDefaultHistoryCapacity = 600;

    /**
     * @brief Creates and populates a world, and records its first sample (at t = 0).
     *
     * The controller starts running (not paused), at speed 1.
     *
     * @param worldSize       Width and height of the world, passed to World.
     * @param config          Parameters of the simulation.
     * @param seed            Seed of the world.
     * @param historyCapacity Number of samples kept by history(). Must be > 0.
     * @throws std::invalid_argument if the world size, the configuration or
     *         the history capacity is invalid (same rules as World and StatsHistory).
     */
    SimulationController(Vec2 worldSize, const SimulationConfig& config, std::uint64_t seed,
                         std::size_t historyCapacity = kDefaultHistoryCapacity);

    /// @brief Returns the simulated world, to draw it.
    [[nodiscard]] const World& world() const noexcept;
    /// @brief Returns the recorded statistics, to plot them.
    [[nodiscard]] const StatsHistory& history() const noexcept;
    /// @brief Returns the seed of the current world.
    [[nodiscard]] std::uint64_t seed() const noexcept;

    /// @brief Returns true when update() does not advance the simulation.
    [[nodiscard]] bool paused() const noexcept;
    /// @brief Pauses or resumes the simulation.
    void setPaused(bool paused) noexcept;

    /// @brief Returns the speed: simulated seconds per real second.
    [[nodiscard]] double speed() const noexcept;
    /**
     * @brief Sets the speed: simulated seconds per real second.
     * @param speed Must be finite and in [kMinSpeed, kMaxSpeed].
     * @throws std::invalid_argument if @p speed is out of range. The speed is left unchanged.
     */
    void setSpeed(double speed);

    /**
     * @brief Advances the simulation for one rendered frame.
     *
     * When paused, does nothing and returns 0: the time of the frame is not
     * accumulated, so resuming does not make the simulation jump forward.
     *
     * Otherwise, asks the fixed timestep how many steps are due for
     * frameSeconds * speed() of simulated time (at most kMaxStepsPerFrame),
     * and runs them one by one, applying the sampling rule of the class.
     *
     * @param frameSeconds Real duration of the frame, in seconds. Must be finite and >= 0.
     * @return The number of steps actually run.
     * @throws std::invalid_argument if @p frameSeconds is negative or not
     *         finite. The controller is left unchanged.
     */
    int update(double frameSeconds);

    /**
     * @brief Runs exactly one step, paused or not (the "Step" button).
     *
     * Applies the sampling rule of the class. Does not touch the time
     * accumulated by update().
     */
    void stepOnce();

    /**
     * @brief Starts again from scratch with a new configuration and seed.
     *
     * Creates and populates a new world, clears the history and records the
     * first sample of the new world, and empties the fixed timestep's
     * accumulator. paused() and speed() are kept.
     *
     * Strong guarantee: if @p config is invalid, the exception is thrown
     * before anything changes, and the controller keeps running the old world.
     *
     * @throws std::invalid_argument if @p config is invalid.
     */
    void reset(const SimulationConfig& config, std::uint64_t seed);

private:
    /// @brief Runs one step and applies the sampling rule of the class.
    void runOneStep();

    Vec2 worldSize_;               ///< Size of the world, kept for reset().
    std::uint64_t seed_ = 0;       ///< Seed of the current world.
    World world_;                  ///< The simulation.
    FixedTimestep timestep_;       ///< Turns frame durations into steps.
    StatsHistory history_;         ///< Samples for the plots.
    bool paused_ = false;          ///< See paused().
    double speed_ = 1.0;           ///< See speed().
};

} // namespace ecosim
