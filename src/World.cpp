#include "ecosim/World.hpp"

#include <cmath>
#include <stdexcept>

namespace ecosim {

namespace {

/// Returns @p size if it is finite and strictly positive, throws otherwise.
float validateSize(float size) {
    if (!(std::isfinite(size) && size > 0.0f)) {
        throw std::invalid_argument("The width and height must be finite and strictly positive");
    }
    return size;
}

/// Wraps @p value into the range [0, size). @p size must be finite and > 0.
float wrap(float value, float size) noexcept {
    if (value >= 0.0f && value < size) return value;

    float r = std::fmod(value, size);
    if (r < 0.0f) r += size;
    // A tiny negative r can round up to exactly size in float.
    if (r >= size) r = 0.0f;

    return r;
}

} // namespace

World::World(float width, float height)
    : width_(validateSize(width)), height_(validateSize(height)) {}

float World::width() const noexcept {
    return width_;
}

float World::height() const noexcept {
    return height_;
}

std::uint64_t World::tickCount() const noexcept {
    return tickCount_;
}

double World::elapsedTime() const noexcept {
    return elapsedTime_;
}

void World::step(double dt) {
    if (!(std::isfinite(dt) && dt > 0.0)) {
        throw std::invalid_argument("The elapsed time must be finite and strictly positive");
    }

    tickCount_++;
    elapsedTime_ += dt;
}

float World::wrapX(float x) const noexcept {
    return wrap(x, width_);
}

float World::wrapY(float y) const noexcept {
    return wrap(y, height_);
}

} // namespace ecosim
