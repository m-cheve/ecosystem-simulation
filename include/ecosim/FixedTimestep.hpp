#pragma once

namespace ecosim {

/**
 * @brief Turns variable frame durations into a whole number of fixed simulation steps.
 *
 * Frames (rendering, input...) never last exactly the same time, but the
 * simulation must always advance by the same dt to stay deterministic.
 * This class accumulates the real time spent in each frame and tells the
 * caller how many fixed steps are due.
 *
 * It does not read any clock itself: the caller measures the frame time and
 * passes it to advance(). This keeps the class fully testable.
 *
 * Typical use:
 * @code
 * const int steps = timestep.advance(frameSeconds);
 * for (int i = 0; i < steps; ++i) {
 *     world.step(timestep.stepSeconds());
 * }
 * @endcode
 */
class FixedTimestep {
public:
    /**
     * @brief Creates a timestep with an empty accumulator.
     *
     * @param stepSeconds      Duration of one simulation step, in seconds.
     *                         Must be finite and > 0.
     * @param maxStepsPerFrame Upper bound on the steps returned by one call to
     *                         advance(). Must be >= 1. It prevents the
     *                         "spiral of death": if the simulation is too slow,
     *                         it falls behind instead of freezing the program.
     * @throws std::invalid_argument if a parameter is out of range.
     */
    explicit FixedTimestep(double stepSeconds, int maxStepsPerFrame = 5);

    /// @brief Returns the duration of one simulation step, in seconds.
    [[nodiscard]] double stepSeconds() const noexcept;

    /// @brief Returns the maximum number of steps advance() can return.
    [[nodiscard]] int maxStepsPerFrame() const noexcept;

    /**
     * @brief Returns the time accumulated but not yet consumed by a step, in seconds.
     *
     * Always in the range [0, stepSeconds()).
     */
    [[nodiscard]] double accumulator() const noexcept;

    /**
     * @brief Returns how far we are between the last step and the next one.
     *
     * Equal to accumulator() / stepSeconds(), so always in the range [0, 1).
     * A renderer can use it to interpolate positions between two steps.
     */
    [[nodiscard]] double alpha() const noexcept;

    /**
     * @brief Adds the duration of a frame and returns how many steps are due.
     *
     * Each returned step consumes stepSeconds() from the accumulator; what is
     * left is kept for the next call.
     *
     * If more than maxStepsPerFrame() steps are due, only maxStepsPerFrame()
     * is returned and all the remaining accumulated time is discarded
     * (the accumulator goes back to 0).
     *
     * @param frameSeconds Real time spent since the previous call, in seconds.
     *                     Must be finite and >= 0.
     * @return The number of steps to run, in the range [0, maxStepsPerFrame()].
     * @throws std::invalid_argument if frameSeconds is negative or not finite.
     *         The state is left unchanged in that case.
     */
    int advance(double frameSeconds);

private:
    double stepSeconds_ = 0.0;   ///< Duration of one step, in seconds.
    int maxStepsPerFrame_ = 1;   ///< Upper bound for advance().
    double accumulator_ = 0.0;   ///< Time not yet consumed, in seconds.
};

} // namespace ecosim
