#pragma once

#include "ecosim/Vec2.hpp"

namespace ecosim {

/**
 * @brief Converts between world coordinates and screen pixels, with zoom and pan.
 *
 * Pure math, no graphics library: it is fully testable. The viewer draws the
 * world inside a rectangle of the window, the viewport; the camera decides
 * which part of the world appears there, and how big.
 *
 * Conventions:
 *  - World and screen have the same orientation: x grows to the right and
 *    y grows downwards (like screen pixels; the world has no "up").
 *  - center() is the world point drawn at the middle of the viewport.
 *  - zoom() is relative to the "fit" scale, the scale at which the whole
 *    world just fits in the viewport, keeping its proportions:
 *        fitScale      = min(viewportSize.x / worldSize.x, viewportSize.y / worldSize.y)
 *        pixelsPerUnit = fitScale * zoom()
 *    zoom 1 shows the whole world, zoom 2 shows it twice as big.
 *    Because the zoom is relative, resizing the window keeps the same view.
 *  - Converting a world point to the screen:
 *        screen = viewportOrigin + viewportSize / 2 + (world - center) * pixelsPerUnit
 *    and screenToWorld() is the exact inverse formula.
 *
 * The center is neither wrapped nor clamped: the user can pan away from the
 * world, and fit() brings it back.
 *
 * Scale rule: each size is checked alone, but their ratio matters too. A tiny
 * world in a huge viewport would give pixelsPerUnit() == infinity, a huge world
 * in a tiny viewport 0 (and screenToWorld() would divide by it). So the
 * constructor and setViewport() also require, for every possible zoom:
 *     fitScale * kMinZoom >= std::numeric_limits<float>::min()  (a normal float: its inverse is finite)
 *     fitScale * kMaxZoom is finite
 */
class Camera {
public:
    static constexpr float kMinZoom = 0.25f;  ///< Smallest zoom: the world at a quarter of the fit size.
    static constexpr float kMaxZoom = 64.0f;  ///< Largest zoom.

    /**
     * @brief Creates a camera showing the whole world: center() is the middle
     *        of the world and zoom() is 1.
     *
     * The viewport starts at origin {0, 0}.
     *
     * @param worldSize    Width and height of the world, in world units.
     * @param viewportSize Width and height of the viewport, in pixels.
     * @throws std::invalid_argument if a component of @p worldSize or of
     *         @p viewportSize is not finite or is <= 0, or if the two sizes
     *         break the scale rule of the class.
     */
    Camera(Vec2 worldSize, Vec2 viewportSize);

    /**
     * @brief Moves and resizes the viewport (called every frame by the viewer,
     *        since the window can be moved or resized at any time).
     *
     * center() and zoom() are kept, so the view stays the same relative to
     * the new viewport.
     *
     * @param origin Top-left corner of the viewport, in pixels. Must be finite.
     * @param size   Width and height of the viewport, in pixels. Must be finite and > 0.
     * @throws std::invalid_argument if a parameter is out of range, or if
     *         @p size and worldSize() break the scale rule of the class.
     *         The camera is left unchanged.
     */
    void setViewport(Vec2 origin, Vec2 size);

    /// @brief Returns the size of the world given at construction.
    [[nodiscard]] Vec2 worldSize() const noexcept;
    /// @brief Returns the top-left corner of the viewport, in pixels.
    [[nodiscard]] Vec2 viewportOrigin() const noexcept;
    /// @brief Returns the size of the viewport, in pixels.
    [[nodiscard]] Vec2 viewportSize() const noexcept;
    /// @brief Returns the world point shown at the middle of the viewport.
    [[nodiscard]] Vec2 center() const noexcept;
    /// @brief Returns the zoom, relative to the fit scale. Always in [kMinZoom, kMaxZoom].
    [[nodiscard]] float zoom() const noexcept;
    /// @brief Returns how many pixels one world unit takes on screen: fitScale * zoom().
    [[nodiscard]] float pixelsPerUnit() const noexcept;

    /// @brief Shows the whole world again: center() goes back to the middle of the world, zoom() to 1.
    void fit() noexcept;

    /// @brief Returns where the world point @p world is drawn, in pixels.
    [[nodiscard]] Vec2 worldToScreen(Vec2 world) const noexcept;

    /// @brief Returns the world point drawn at pixel @p screen (the inverse of worldToScreen()).
    [[nodiscard]] Vec2 screenToWorld(Vec2 screen) const noexcept;

    /**
     * @brief Zooms around a screen point, typically the mouse cursor.
     *
     * The zoom is multiplied by @p factor, then clamped to [kMinZoom, kMaxZoom].
     * The center moves so that the world point that was under @p screenPoint
     * is still under it after the zoom (with the clamped zoom if clamping
     * happened). This is how zooming feels in a map application.
     *
     * @param screenPoint The fixed point, in pixels. Must be finite.
     * @param factor      Zoom multiplier: > 1 zooms in, < 1 zooms out. Must be finite and > 0.
     * @throws std::invalid_argument if a parameter is out of range. The camera
     *         is left unchanged.
     */
    void zoomAt(Vec2 screenPoint, float factor);

    /**
     * @brief Moves the view by a mouse drag of @p screenDelta pixels.
     *
     * The world follows the mouse: after the call, every world point is drawn
     * @p screenDelta pixels away from where it was drawn before.
     *
     * @param screenDelta Mouse movement, in pixels. Must be finite.
     * @throws std::invalid_argument if a component is not finite. The camera
     *         is left unchanged.
     */
    void pan(Vec2 screenDelta);

private:
    Vec2 worldSize_;         ///< Size of the world, in world units.
    Vec2 viewportOrigin_;    ///< Top-left corner of the viewport, in pixels.
    Vec2 viewportSize_;      ///< Size of the viewport, in pixels.
    Vec2 center_;            ///< World point at the middle of the viewport.
    float zoom_ = 1.0f;      ///< Zoom relative to the fit scale.
};

} // namespace ecosim
