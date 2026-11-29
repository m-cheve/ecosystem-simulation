#include "ecosim/Vec2.hpp"

#include <cmath>

namespace ecosim {

Vec2 operator+(Vec2 a, Vec2 b) noexcept {
    return {a.x + b.x, a.y + b.y};
}

Vec2 operator-(Vec2 a, Vec2 b) noexcept {
    return {a.x - b.x, a.y - b.y};
}

Vec2 operator*(Vec2 v, float scalar) noexcept {
    return {v.x * scalar, v.y * scalar};
}

Vec2 operator*(float scalar, Vec2 v) noexcept {
    return v * scalar;
}

Vec2& operator+=(Vec2& a, Vec2 b) noexcept {
    a.x += b.x;
    a.y += b.y;
    return a;
}

bool operator==(Vec2 a, Vec2 b) noexcept {
    return a.x == b.x && a.y == b.y;
}

float lengthSquared(Vec2 v) noexcept {
    return v.x * v.x + v.y * v.y;
}

float length(Vec2 v) noexcept {
    return std::sqrt(lengthSquared(v));
}

Vec2 normalized(Vec2 v) noexcept {
    float vectorLength = length(v);
    if (vectorLength == 0.0f) return {0.0f, 0.0f};

    return {v.x / vectorLength, v.y / vectorLength};
}

Vec2 rotated(Vec2 v, float angle) noexcept {
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return {v.x * c - v.y * s,
            v.x * s + v.y * c};
}

} // namespace ecosim
