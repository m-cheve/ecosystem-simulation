#include "ecosim/Camera.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace ecosim {

namespace
{

/// Throws std::invalid_argument naming @p name unless @p value is finite and > 0.
void requirePositive(float value, const std::string& name) {
    if (!(std::isfinite(value) && value > 0.0f)) {
        throw std::invalid_argument(name + " must be finite and > 0");
    }
}

/// Throws std::invalid_argument naming @p name unless @p value coordinates are finite and > 0.
void requirePositiveVec(Vec2 vec, const std::string& name) {
    requirePositive(vec.x, name + ".x");
    requirePositive(vec.y, name + ".y");
}

/// Throws std::invalid_argument unless every zoom in [kMinZoom, kMaxZoom] gives
/// a pixelsPerUnit() that is a finite, normal float (see the scale rule in Camera.hpp).
/// Both sizes must already be finite and > 0.
void requireValidScale(Vec2 worldSize, Vec2 viewportSize) {
    const float fitScale = std::min(viewportSize.x / worldSize.x, viewportSize.y / worldSize.y);
    if (!(fitScale * Camera::kMinZoom >= std::numeric_limits<float>::min() &&
          std::isfinite(fitScale * Camera::kMaxZoom))) {
        throw std::invalid_argument("the ratio of the viewport size to the world size is out of range");
    }
}

} // namespace


Camera::Camera(Vec2 worldSize, Vec2 viewportSize)
    :worldSize_(worldSize),
     viewportSize_(viewportSize)
{
    requirePositiveVec(worldSize, "worldSize");
    requirePositiveVec(viewportSize, "viewportSize");
    requireValidScale(worldSize, viewportSize);
    fit();
}

void Camera::setViewport(Vec2 origin, Vec2 size) {
    requirePositiveVec(size, "size");
    if (!(std::isfinite(origin.x) && (std::isfinite(origin.y)))) {
        throw std::invalid_argument("origin coordinates must be finite");
    }
    requireValidScale(worldSize_, size);

    viewportOrigin_ = origin;
    viewportSize_ = size;
}

Vec2 Camera::worldSize() const noexcept { return worldSize_; }
Vec2 Camera::viewportOrigin() const noexcept { return viewportOrigin_; }
Vec2 Camera::viewportSize() const noexcept { return viewportSize_; }
Vec2 Camera::center() const noexcept { return center_; }
float Camera::zoom() const noexcept { return zoom_; }

float Camera::pixelsPerUnit() const noexcept {
    const float fitscale = std::min(viewportSize_.x / worldSize_.x, viewportSize_.y / worldSize_.y);
    return fitscale * zoom_;
}

void Camera::fit() noexcept {
    center_ = worldSize_ * 0.5f;
    zoom_ = 1.0f;
}

Vec2 Camera::worldToScreen(Vec2 world) const noexcept {
    return viewportOrigin() + viewportSize() * 0.5f + (world - center()) * pixelsPerUnit();
}

Vec2 Camera::screenToWorld(Vec2 screen) const noexcept {
    return center() + (screen - viewportOrigin() - viewportSize() * 0.5f) * (1.0f / pixelsPerUnit());
}

void Camera::zoomAt(Vec2 screenPoint, float factor) {
    if (!(std::isfinite(screenPoint.x) && (std::isfinite(screenPoint.y)))) {
        throw std::invalid_argument("screenPoint coordinates must be finite");
    }
    requirePositive(factor, "factor");

    const Vec2 oldWorld = screenToWorld(screenPoint);

    zoom_ = std::clamp(zoom_ * factor, kMinZoom, kMaxZoom);

    center_ = oldWorld - (screenPoint - viewportOrigin() - viewportSize() * 0.5f) * (1.0f / pixelsPerUnit());
}

void Camera::pan(Vec2 screenDelta) {
    if (!(std::isfinite(screenDelta.x) && std::isfinite(screenDelta.y))) {
        throw std::invalid_argument("screenDelta coordinates must be finite");
    }
    center_ = center_ - screenDelta * (1.0f / pixelsPerUnit());
}

} // namespace ecosim
