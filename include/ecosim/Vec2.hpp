#pragma once

namespace ecosim {

/**
 * @brief A 2D vector of floats, used for positions, velocities and directions.
 *
 * Plain data: the two coordinates are public and the struct has no invariant.
 * All operations are free functions declared below.
 */
struct Vec2 {
    float x = 0.0f; ///< Horizontal component.
    float y = 0.0f; ///< Vertical component.
};

/// @brief Component-wise addition: (a.x + b.x, a.y + b.y).
[[nodiscard]] Vec2 operator+(Vec2 a, Vec2 b) noexcept;

/// @brief Component-wise subtraction: (a.x - b.x, a.y - b.y).
[[nodiscard]] Vec2 operator-(Vec2 a, Vec2 b) noexcept;

/// @brief Multiplies both components by a scalar.
[[nodiscard]] Vec2 operator*(Vec2 v, float scalar) noexcept;

/// @brief Multiplies both components by a scalar (scalar on the left).
[[nodiscard]] Vec2 operator*(float scalar, Vec2 v) noexcept;

/// @brief Adds @p b to @p a in place and returns a reference to @p a.
Vec2& operator+=(Vec2& a, Vec2 b) noexcept;

/// @brief Exact component-wise equality. Prefer an approximate check for computed values.
[[nodiscard]] bool operator==(Vec2 a, Vec2 b) noexcept;

/**
 * @brief Returns the squared length x*x + y*y.
 *
 * Cheaper than length() because it needs no square root. Use it to compare
 * distances: a < b exactly when a*a < b*b, for non-negative a and b.
 */
[[nodiscard]] float lengthSquared(Vec2 v) noexcept;

/// @brief Returns the Euclidean length of @p v.
[[nodiscard]] float length(Vec2 v) noexcept;

/**
 * @brief Returns a vector with the same direction as @p v and a length of 1.
 *
 * @return The zero vector if @p v is the zero vector (there is no direction
 *         to keep, and dividing by zero would give NaN).
 */
[[nodiscard]] Vec2 normalized(Vec2 v) noexcept;

/**
 * @brief Returns @p v rotated counter-clockwise by @p angle radians.
 *
 * The length is preserved. Examples: rotating (1, 0) by pi/2 gives (0, 1);
 * a negative angle rotates clockwise.
 *
 * @param v     The vector to rotate.
 * @param angle The rotation angle, in radians.
 */
[[nodiscard]] Vec2 rotated(Vec2 v, float angle) noexcept;

} // namespace ecosim
