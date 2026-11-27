#pragma once

#include <cstdint>

namespace ecosim {

/**
 * @brief The 2D simulation world.
 *
 * The world is a toroidal rectangle: an entity leaving through one edge
 * comes back through the opposite edge. It advances in fixed time steps
 * and knows nothing about rendering.
 */
class World {
public:
    /**
     * @brief Creates an empty world of the given size.
     *
     * @param width  Width of the world, in world units. Must be finite and > 0.
     * @param height Height of the world, in world units. Must be finite and > 0.
     * @throws std::invalid_argument if width or height is not finite
     *         (NaN or infinity) or not strictly positive.
     */
    World(float width, float height);

    /// @brief Returns the width of the world, in world units.
    [[nodiscard]] float width() const noexcept;

    /// @brief Returns the height of the world, in world units.
    [[nodiscard]] float height() const noexcept;

    /// @brief Returns how many times step() has been called since creation.
    [[nodiscard]] std::uint64_t tickCount() const noexcept;

    /// @brief Returns the total simulated time since creation, in seconds.
    [[nodiscard]] double elapsedTime() const noexcept;

    /**
     * @brief Advances the simulation by one fixed time step.
     *
     * Increments the tick counter and adds @p dt to the elapsed time.
     *
     * @param dt Duration of the step, in seconds. Must be finite and > 0.
     * @throws std::invalid_argument if dt is not finite (NaN or infinity)
     *         or not strictly positive.
     */
    void step(double dt);

    /**
     * @brief Wraps an x coordinate into the range [0, width).
     *
     * Examples with width = 100: 105 -> 5, -5 -> 95, 100 -> 0.
     *
     * @param x Any x coordinate, possibly outside the world.
     * @return The equivalent coordinate inside the world.
     */
    [[nodiscard]] float wrapX(float x) const noexcept;

    /**
     * @brief Wraps a y coordinate into the range [0, height).
     *
     * Same rule as wrapX(), using the height of the world.
     *
     * @param y Any y coordinate, possibly outside the world.
     * @return The equivalent coordinate inside the world.
     */
    [[nodiscard]] float wrapY(float y) const noexcept;

private:
    float width_ = 0.0f;           ///< Width of the world, in world units.
    float height_ = 0.0f;          ///< Height of the world, in world units.
    std::uint64_t tickCount_ = 0;  ///< Number of steps performed.
    double elapsedTime_ = 0.0;     ///< Total simulated time, in seconds.
};

} // namespace ecosim
